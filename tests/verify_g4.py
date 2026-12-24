"""Reproduce every summary and ensure corrupted observations are rejected."""
from pathlib import Path
import csv,sys
sys.path.insert(0,str(Path(__file__).resolve().parent/'g4'))
from audit import R,verify,load,validate
from analyze import generate
if not __debug__:raise RuntimeError('Use Python with assertions')
verify(R)
for stage in ('phaseA','phaseB','phaseC','phaseD','phaseE'):
    assert (R/stage/'checksums-g4.txt').is_file()
for suite in ('g3','g2','normal','node','rxd','dense','f1','f2','f3','vm'):
    assert (R/f'checksums-{suite}.txt').is_file() and load(R/f'{suite}.json')
for directory in (R,R/'phaseC',R/'phaseD',R/'reverse'):
    for m in (0,1):
        assert (directory/f'checksums-p{m}.txt').is_file()
d=load(R/'pg0.json')
obs=next(o for r in d['rounds'] for o in r['rows'] if o['arm']=='VE')
for key in ['examined','reached','esum','vsum','ecount','vcount','evm','vvm','inline','inits']:
    broken=dict(obs['obs']['g4'])
    broken[key]+=1
    try:validate(broken,obs['i'],'VE','g4')
    except AssertionError:continue
    raise RuntimeError('failed to detect a changed '+key)
for name,items in generate().items():
    with (R/(name+'.csv')).open() as f:
        reader=csv.DictReader(f)
        n=0
        for n,b in enumerate(reader,1):
            a=items[n-1]
            for k,v in b.items():
                if k not in a:assert not v
                elif isinstance(a[k],str):assert v==a[k]
                else:assert abs(float(v)-a[k])<1e-8,(name,k,v)
            assert a.keys()<=b.keys()
        assert n==len(items)
print('PASS G4 A/B/C/D/E, raw samples, 10 negative controls, graph answers, space and target classifications')
