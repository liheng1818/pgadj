"""Verify the original G1 archive, recompute every CSV and exercise negative controls.
No PostgreSQL, Java, Neo4j or SF1 input required.
"""
import csv,hashlib,json,os,sys,tempfile,subprocess,shutil
from pathlib import Path
assert __debug__
source=Path(__file__).resolve().parent/'g1'
sys.path.insert(0,str(source))
from audit import check
results=source/'results'
for line in (results/'SHA256SUMS').read_text().splitlines():
    digest,file=line.split('  ')
    assert hashlib.sha256((results/file).read_bytes()).hexdigest()==digest,file
with tempfile.TemporaryDirectory(dir=source/'build' if (source/'build').is_dir() else source) as td:
    tmp=Path(td);(tmp/'results').mkdir()
    shutil.copytree(source/'ref',tmp/'ref')
    for f in results.iterdir():
        if f.suffix in ('.json','.txt'):shutil.copyfile(f,tmp/'results'/f.name)
    subprocess.run([sys.executable,str(source/'analyze.py')],cwd=tmp,check=True,
                   env=dict(os.environ,OPENBLAS_NUM_THREADS='1'))
    for f in results.glob('*.csv'):
        fresh=tmp/'results'/f.name
        assert f.read_bytes()==fresh.read_bytes(),f.name
x=json.loads((results/'work.json').read_text())
d=json.loads((results/'pg0.json').read_text())
r=next(r for p in d['rounds'] for r in p['rows'] if r['arm']=='VE')
for field in ('examined','reached','vsum','esum','vcount','ecount','evm','vvm'):
    broken={**r,field:r[field]+1}
    try:check(x[r['i']],broken,True)
    except AssertionError:pass
    else:raise AssertionError('accepted corruption in '+field)
print('PASS G1 offline reconstruction, 8 negative controls')
