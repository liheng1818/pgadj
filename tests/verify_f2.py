"""Check F2 evidence offline with Python and NumPy. No database access."""
import csv,json,os,re,sys,subprocess,tempfile,zipfile
from pathlib import Path
assert __debug__
here=Path(__file__).resolve().parent
data=here.parent/'results/F2'
cases=json.loads((data/'f2.json').read_text())
for k in ('F2-01','F2-02','F2-03','F2-04'):
    assert [z['layout'] for z in cases[k] if 'layout' in z]==['C32','W64']
assert all(z['groups']==16 and z['typed_cases']==78 and z['exact_tid'] for z in cases['F2-01'])
assert [z['boundaries'] for z in cases['F2-02']]==[[[4,128],[126,2048],[127,0]],[[4,128],[84,2048],[85,0]]]
assert sum(z.get('sqlstate')=='55000' for z in cases['F2-03'])==40
assert all(len(z['rolled_back'])==20 and z['post_error_read'] for z in cases['F2-03'] if 'layout' in z)
assert sum(z['mixed_cases'] for z in cases['F2-04'])==30
for name,key in [('vm','VM05'),('rxd','C11'),('dense','D09'),('f1','F1-04')]:
    assert json.loads((data/(name+'.json')).read_text())[key]
with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(data/'raw.zip') as raw:raw.extractall(tmp)
    r=Path(tmp)/'results'
    checks=[*data.glob('checksums-*.txt'),*r.glob('checksums-*.txt')]
    assert len(checks)==11 and all(re.search(r'Bad checksums:\s+0\b',p.read_text()) for p in checks)
    for fun in ['pgadj_bfs','bench_bfs']:
        for arm in ['before','f2']:
            s=(r/(arm+'-'+fun+'.asm')).read_text()
            assert '<stream_init>' in s and '<memset@plt>' not in s
    for name in ['analyze.py','analyze_focus.py','analyze_detail.py','analyze_replica.py']:
        subprocess.run([sys.executable,str(here/'f2analysis'/name)],cwd=tmp,stdout=subprocess.DEVNULL,
                       check=True,env=dict(os.environ,OPENBLAS_NUM_THREADS='1'))
    for name in ['summary.csv','inputs.csv','focus.csv','rounds.csv','detail.csv','replica.csv']:
        assert (data/name).read_bytes()==(r/name).read_bytes(),name
    for file,expected in [('samples.csv',8000),('focus-samples.csv',2560),('replica-samples.csv',1600)]:
        with (r/file).open(encoding='utf-8-sig') as f:
            rows=[z for z in csv.DictReader(f) if z['phase']!='warm']
        assert len(rows)==expected and all(z['reads'] in ('','0') for z in rows)
    for g in [0,1]:
        d=json.loads((r/f'detail{g}.json').read_text())['records']
        assert sum(z['rep']>=0 for z in d)==400
        assert not any(z['copy_bytes'] for z in d if z['arm']=='f2')
print('PASS F2-01..04, 11 checksums, 12,160 timed queries plus 800 instrumented calls, exact summaries')
