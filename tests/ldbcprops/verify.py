"""Offline checks and recomputation in a temporary analysis directory."""
import tempfile,os,sys,re,hashlib,csv,subprocess
from pathlib import Path
import analyze as an,paired_analysis as pa
from common import load,cases
if not __debug__:raise RuntimeError('Enable Python assertions')
root=Path(__file__).resolve().parent
os.chdir(root)
for line in (root/'results/SHA256SUMS').read_text().splitlines():
    h,k=line.split('  ',1)
    assert hashlib.sha256((root/'results'/k).read_bytes()).hexdigest()==h,k
for p in (root/'results').glob('checksums-*.txt'):assert re.search(r'Bad checksums:\s+0\b',p.read_text())
assert sum(len(cases[k]) for k in ('IS1','IS3','IC1','IC11'))==56
def checkfile(fn,rows):
    ref=list(csv.DictReader(open(root/'results'/(fn+'.csv'))))
    assert len(ref)==len(rows)
    for a,b in zip(rows,ref):
        assert set(a)==set(b)
        for k,v in a.items():
            if isinstance(v,(float,an.np.floating)):assert abs(float(b[k])-v)<1e-8
            else:assert str(v)==b[k]
an.table=pa.table=checkfile
an.analyze()
pa.paired_summary()
print('PASS offline results and all CSVs')
