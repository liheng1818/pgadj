from pathlib import Path
import hashlib,subprocess,sys,zipfile
root=Path('../..').resolve()
out=Path(sys.argv[1] if len(sys.argv)>1 else '../../../../output').resolve()
name='pgadj-0.8-G4'
files=subprocess.check_output(['git','ls-files','-z'],cwd=root).decode().strip('\0').split('\0')
items={'pgadj08-g4/'+k:root/k for k in files}
for sha,tag in [('571e377','baseline'),('f038bdf','phaseC'),('4c05aa1','phaseD')]:
    dst=Path('build')/(tag+'.tar.gz')
    dst.parent.mkdir(exist_ok=True)
    dst.write_bytes(subprocess.check_output(['git','archive','--format=tar.gz',sha,'src','include','sql','pgadj.control'],cwd=root))
    items['pgadj08-g4/tests/g4/'+dst.name]=dst
for f in out.glob(name+'*'):
    if f.suffix in ('.md','.html','.csv'):items[f.name]=f
assert 'pgadj08-g4/tests/g4/results/pg1.json' in items
with zipfile.ZipFile(out/(name+'.zip'),'w',compression=zipfile.ZIP_DEFLATED) as z:
    lines=[]
    for k,v in sorted(items.items()):
        assert '/build/' not in k and v.suffix not in ('.so','.jar','.zst')
        z.write(v,k);lines.append(hashlib.sha256(v.read_bytes()).hexdigest()+'  '+k)
    z.writestr('SHA256SUMS','\n'.join(lines)+'\n')
with zipfile.ZipFile(out/(name+'.zip')) as z:
    assert z.testzip() is None
    for line in z.read('SHA256SUMS').decode().splitlines():
        h,f=line.split('  ',1)
        assert hashlib.sha256(z.read(f)).hexdigest()==h
    print('PASS',len(z.namelist()),'entries')
