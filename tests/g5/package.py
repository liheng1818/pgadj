from pathlib import Path
import subprocess,sys,hashlib,zipfile
out=Path(sys.argv[1]).resolve()
root=Path('../..').resolve()
name='pgadj-G5-tid'
def git(*args):
    return subprocess.check_output(['git',*args],cwd=root)
items={p.name:p.read_bytes() for p in out.glob(name+'*') if p.suffix in ['.html','.md','.csv']}
assert len(items)==5
prefix='pgadj-g5/'
groups=['include','src','sql','pgadj.control','Makefile','docs/G5-tid.md','tests/g5','tests/g3/codec.c','tests/build.sh','tests/run.sh','tests/g1/ref','tests/g1/env.sh','tests/g1/prep.py']
groups+=['tests/'+k+'.py' for k in 'g5 g4 g3 g2 f1 f2 f3 vm accept normal node dense degree rxd'.split()]
groups+=['tests/g1/results/'+k+'.json' for k in ['input0','input1','work']]
groups+=['tests/ldbcprops/'+k for k in ['env.sh','prep.py','common.py','pgquery.py','point.py','results/cases.json','results/input.json','results/pair.json','results/neo.json']]
for x in git('ls-files','-z',*groups).decode().strip('\0').split('\0'):
    assert '/build/' not in x
    items[prefix+x]=(root/x).read_bytes()
items[prefix+'README.md']=(root/'tests/g5/README.md').read_bytes()
items[prefix+'tests/g5/baseline.tar.gz']=git('archive','--format=tar.gz','9376a29','src','include')
items[prefix+'G5-engine.patch']=git('diff','9376a29','a52cfd3','--','src','include','sql','tests/g5.py','tests/run.sh')
items['SHA256SUMS']=''.join(hashlib.sha256(v).hexdigest()+'  '+k+'\n' for k,v in sorted(items.items())).encode()
with zipfile.ZipFile(out/(name+'.zip'),'w',compression=zipfile.ZIP_DEFLATED,compresslevel=7) as z:
    for k,v in items.items():
        attr=zipfile.ZipInfo(k)
        attr.compress_type=zipfile.ZIP_DEFLATED
        attr.external_attr=(0o100755 if k.endswith('.sh') else 0o100644)<<16
        z.writestr(attr,v)
print(len(items),'files')
