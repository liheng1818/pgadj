"""Create the lab archive from the tracked G2 tree plus verified report files."""
from pathlib import Path
import hashlib,sys,zipfile,subprocess
root=Path('../..').resolve()
out=Path(sys.argv[1] if len(sys.argv)>1 else '../../../../output').resolve()
base='pgadj-0.8-G2'
files=subprocess.check_output(['git','ls-files','-z'],cwd=root).decode().strip('\0').split('\0')
items={'pgadj08-g2/'+n:root/n for n in files}
for sha,name in [('629a8c5','base'),('fc04fa4','initial')]:
    target=Path('build')/(name+'.tar.gz')
    target.parent.mkdir(exist_ok=True)
    target.write_bytes(subprocess.check_output(['git','archive','--format=tar.gz',sha,'src','include','sql','tests/g2.py'],cwd=root) if name=='initial' else
                       subprocess.check_output(['git','archive','--format=tar.gz',sha,'src','include'],cwd=root))
    items['pgadj08-g2/tests/g2/'+target.name]=target
for f in out.glob(base+'*'):
    if f.suffix in ['.md','.html','.csv']:items[f.name]=f
assert 'pgadj08-g2/tests/g2/results/pg1.json' in items
with zipfile.ZipFile(out/(base+'.zip'),'w',compression=zipfile.ZIP_DEFLATED) as z:
    lines=[]
    for k,v in sorted(items.items()):
        assert '/build/' not in k and not k.endswith(('.so','.jar','.zst'))
        z.write(v,k);lines.append(hashlib.sha256(v.read_bytes()).hexdigest()+'  '+k)
    z.writestr('SHA256SUMS','\n'.join(lines)+'\n')
with zipfile.ZipFile(out/(base+'.zip')) as z:
    assert z.testzip()==None
    print('PASS archive',len(z.namelist()))
