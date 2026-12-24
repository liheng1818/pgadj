from pathlib import Path
import hashlib,subprocess,sys,zipfile
root=Path('../..').resolve()
out=Path(sys.argv[1] if len(sys.argv)>1 else '../../../../output').resolve()
name='pgadj-0.8-G3'
files=subprocess.check_output(['git','ls-files','-z'],cwd=root).decode().strip('\0').split('\0')
items={'pgadj08-g3/'+k:root/k for k in files}
for sha,tag in [('629a8c5','one'),('b6c0f5e','two'),('edf4bc1','phaseB')]:
    dst=Path('build')/(tag+'.tar.gz')
    dst.parent.mkdir(exist_ok=True)
    paths=['src','include','sql','pgadj.control']
    if tag=='phaseB': paths+=['tests/g3/pg.py','tests/g3.py']
    dst.write_bytes(subprocess.check_output(['git','archive','--format=tar.gz',sha,*paths],cwd=root))
    items['pgadj08-g3/tests/g3/'+dst.name]=dst
for f in out.glob(name+'*'):
    if f.suffix in ('.md','.html','.csv'):items[f.name]=f
assert 'pgadj08-g3/tests/g3/results/pg1.json' in items
with zipfile.ZipFile(out/(name+'.zip'),'w',compression=zipfile.ZIP_DEFLATED) as z:
    lines=[]
    for k,v in sorted(items.items()):
        assert '/build/' not in k and v.suffix not in ('.so','.jar','.zst')
        z.write(v,k);lines.append(hashlib.sha256(v.read_bytes()).hexdigest()+'  '+k)
    z.writestr('SHA256SUMS','\n'.join(lines)+'\n')
with zipfile.ZipFile(out/(name+'.zip')) as z:
    assert z.testzip() is None
    print('PASS',len(z.namelist()),'entries')
