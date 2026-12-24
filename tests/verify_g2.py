"""Reproduce G2 CSV results and reject inconsistent recorded experiments."""
import sys,csv,re,hashlib
from pathlib import Path
p=Path(__file__).resolve().parent/'g2'
sys.path.insert(0,str(p))
from audit import R,REF,read,work
from analyze import generate
from sqlstats import sqlstats
if not __debug__:raise RuntimeError('run without -O')

for folder in (R,REF):
    for entry in (folder/'SHA256SUMS').read_text().splitlines():
        sha,path=entry.split('  ',1)
        assert hashlib.sha256((folder/path).read_bytes()).hexdigest()==sha,path
for suite in ['g2filter','normal','vm','node','rxd','dense','f1','f2','f3']:
    assert read(R/f'{suite}.json')
    assert re.search(r'Bad checksums:\s+0\b',(R/f'checksums-{suite}.txt').read_text())
a,b=read(R/'g2filter.json')['G2-14']
assert a['mixed']==0 and b['mixed']==1
for d in [a,b]:
    assert 0<d['examined']<3369458 and 0<d['kept']<180623
    assert len(d['answers'])==25 and d['changed']==sum(x['answer']!=y for x,y in zip(work,d['answers']))>0
assert all(a[k]==b[k] for k in a if k!='mixed')
for name,records in dict(**generate(),topology=sqlstats()).items():
    with (R/(name+'.csv')).open() as f:
        stored=list(csv.DictReader(f))
    assert len(records)==len(stored)
    for left,right in zip(records,stored):
        assert set(left)==set(right)
        for k,v in left.items():
            if isinstance(v,str):assert v==right[k]
            else:assert abs(float(right[k])-v)<1e-8,(name,k,v,right[k])
print('PASS G2 functional and SQL checks, both iterations, G1 reference, bootstraps and target classifications')
