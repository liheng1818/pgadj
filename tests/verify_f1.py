"""Offline verification of the F1 evidence. Requires Python 3 and NumPy."""
import csv,json,os,re,sys,subprocess,tempfile,zipfile
from pathlib import Path
assert __debug__
here=Path(__file__).resolve().parent
data=here.parent/'results/F1'
cases=json.loads((data/'f1.json').read_text())
for k in ('F1-01','F1-02','F1-03','F1-04'):
    assert [z['layout'] for z in cases[k]]==['C32','W64']
assert all(z['stats']['leaves']>=5 and z['stats']['directories']>=3 and z['stats']['edge_heap']==0 for z in cases['F1-01'])
assert sum(z['typed_and_untyped'] for z in cases['F1-02'])==270
assert sum(len(z['depths']) for z in cases['F1-03'])==16
assert sum(z['checked'] for z in cases['F1-04'])==32
assert all(json.loads((data/(name+'.json')).read_text()) for name in ('vm','dense'))
with tempfile.TemporaryDirectory() as tmp:
    with zipfile.ZipFile(data/'raw.zip') as raw:raw.extractall(tmp)
    r=Path(tmp)/'results'
    checks=[*data.glob('checksums-*.txt'),*r.glob('checksums-*.txt')]
    assert len(checks)==7 and all(re.search(r'Bad checksums:\s+0\b',p.read_text()) for p in checks)
    for fun in ['pgadj_bfs','bench_bfs']:
        for arm in ['before','f1']:
            s=(r/(arm+'-'+fun+'.asm')).read_text()
            assert '<stream_init>' in s and ('<memset@plt>' in s)==(arm=='before')
    for name in ['analyze.py','analyze_focus.py']:
        subprocess.run([sys.executable,str(here/'f1analysis'/name)],cwd=tmp,stdout=subprocess.DEVNULL,
                       check=True,env=dict(os.environ,OPENBLAS_NUM_THREADS='1'))
    for name in ['summary.csv','inputs.csv','focus.csv','rounds.csv']:
        assert (data/name).read_bytes()==(r/name).read_bytes(),name
    for file,expected in [('samples.csv',8000),('focus-samples.csv',2560)]:
        with (r/file).open(encoding='utf-8-sig') as f:
            rows=[z for z in csv.DictReader(f) if z['phase']!='warm']
        assert len(rows)==expected and all(z['reads'] in ('','0') for z in rows)
print('PASS F1-01..04, 320 BFS calls, 7 checksums, 10,560 measurements, exact summary files')
