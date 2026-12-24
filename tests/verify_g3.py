"""Verify published raw traces, negative controls and numeric aggregates."""
from pathlib import Path
import csv,hashlib,sys,re
sys.path.insert(0,str(Path(__file__).resolve().parent/'g3'))
from audit import R,REF,load,validate,work
from analyze import generate
if not __debug__:raise RuntimeError('Use Python with assertions')
for root in (R,REF):
    for line in (root/'SHA256SUMS').read_text().splitlines():
        sha,fn=line.split('  ',1)
        assert hashlib.sha256((root/fn).read_bytes()).hexdigest()==sha,fn
for p in R.rglob('checksums-*.txt'):
    assert re.search(r'Bad checksums:\s+0\b',p.read_text()),p.name
for suite in ('g3','g2','normal','node','rxd','dense','f1','f2','f3','vm','g2filter'):
    assert (R/f'checksums-{suite}.txt').is_file() and load(R/f'{suite}.json')
a,b=load(R/'g2filter.json')['G2-14']
assert len(a['answers'])==25 and a['answers']==b['answers']
assert [a,b]==load(R.parent.parent/'g2/results/g2filter.json')['G2-14']
d=load(R/'pg0.json')
obs=next(o for r in d['rounds'] for o in r['rows'] if o['arm']=='VE')
for key in ['examined','reached','esum','vsum','ecount','vcount','evm','vvm']:
    broken=dict(obs['obs']['g3'])
    broken[key]+=1
    try:validate(broken,obs['i'],'VE','g3')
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
print('PASS G3 phases A/B/C, loop and SQL samples, 8 negative controls, graph answers, storage and target classifications')
