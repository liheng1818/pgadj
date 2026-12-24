"""Recompute the F3 tables and threshold decisions on a clean copy."""
import csv,json,os,re,subprocess,sys,tempfile,zipfile
from pathlib import Path
assert __debug__
here=Path(__file__).resolve().parent
evidence=here.parent/'results/F3'
def read(name):
    return json.loads((evidence/(name+'.json')).read_text())
cases=read('f3')
for layout in ['C32','W64']:
    rows=[x for x in cases['F3-01'] if x['layout']==layout]
    assert [r['vertices'] for r in rows]==[31,32,7999,8200]
    assert rows[0]['pages']==0 and rows[1]['pages']==1
    assert rows[2]['low_memory_fallback'] and rows[3]['heap_only']
    assert all(r['fifo'] for r in rows)
    assert any(x['layout']==layout and x['cases']==36 and x['mixed_vm'] and x['ordered']
               for x in cases['F3-02'])
assert sum(x.get('sqlstate')=='55000' for x in cases['F3-03'])==10
assert cases['F3-03'][-1]['clean_rebuild']
assert cases['F3-04'][0]['checked']==261548
for kind,key in [('node','B10'),('dense','D09'),('rxd','C11'),('f1','F1-04'),('f2','F2-04'),('vm','VM05')]:
    assert read(kind)[key]
with tempfile.TemporaryDirectory() as tmp:
    r=Path(tmp)/'results'
    with zipfile.ZipFile(evidence/'raw.zip') as f:f.extractall(tmp)
    checks=[*evidence.glob('checksums*.txt'),*r.glob('checksums*.txt')]
    assert len(checks)==17 and all(re.search(r'Bad checksums:\s+0\b',p.read_text()) for p in checks)
    for fun in ['pgadj_bfs','bench_bfs']:
        for arm in ['before','f3']:
            s=(r/(arm+'-'+fun+'.asm')).read_text()
            assert '<stream_init>' in s and '<memset@plt>' not in s
            for fn in ('<validate_terminals>','<stream_batch>'):
                assert (fn in s)==(arm=='f3')
    for name in ['analyze','analyze_focus','analyze_goals','analyze_replica','analyze_long']:
        subprocess.run([sys.executable,str(here/'f3analysis'/(name+'.py'))],cwd=tmp,stdout=subprocess.DEVNULL,
                       check=True,env=dict(os.environ,OPENBLAS_NUM_THREADS='1'))
    for file in evidence.glob('*.csv'):
        assert file.read_bytes()==(r/file.name).read_bytes(),file.name
    for name,n in [('samples',8000),('focus-samples',2560),('replica-samples',1600),('long-samples',6400)]:
        with (r/(name+'.csv')).open(encoding='utf-8-sig') as f:
            data=[row for row in csv.DictReader(f) if row.get('phase')!='warm']
        assert len(data)==n and all(row['reads'] in ('','0') for row in data)
    goals=json.loads((r/'goals.json').read_text())
    misses=[(x['graph'],x['query'],x['phase']) for x in goals if not x['passed']]
    assert misses==[('MIXED','G5','main')]
print('Evidence reproduced: F3-01..04, 17 checksums, 18,560 measured runs, 9/10 initial bounds passed.')
