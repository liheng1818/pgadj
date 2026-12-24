"""Package the ordinary pgadj build and this experiment, without DB files."""
from pathlib import Path
import subprocess,hashlib,zipfile,sys
root=Path('../..').resolve()
out=Path(sys.argv[1] if len(sys.argv)>1 else '../../../../output').resolve()
base='pgadj-G4-ldbc'
cmd=['git','ls-files','-z','--','Makefile','docs/G4-ldbc.md','include','src','sql','pgadj.control','tests/build.sh','tests/ldbcprops']
files=subprocess.check_output(cmd,cwd=root).decode().strip('\0').split('\0')
items={'pgadj-g4/'+k:root/k for k in files}
for f in out.glob(base+'*'):
    if f.suffix in ('.md','.csv','.html'):items[f.name]=f
assert 'pgadj-g4/tests/ldbcprops/results/pg.json' in items
with zipfile.ZipFile(out/(base+'.zip'),'w',compression=zipfile.ZIP_DEFLATED) as archive:
    hashes=[]
    for k,f in sorted(items.items()):
        assert '/build/' not in k and f.suffix not in ['.gz','.so','.jar','.db']
        archive.write(f,k);hashes.append(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+k)
    archive.writestr('SHA256SUMS','\n'.join(hashes)+'\n')
with zipfile.ZipFile(out/(base+'.zip')) as archive:
    assert archive.testzip() is None
    print(len(archive.namelist()),'archive entries')
