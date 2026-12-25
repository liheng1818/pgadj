"""Read the draft back in order and compare with the source R2 multipart ETag."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import subprocess
import tempfile
import time
import relay as r

def download(args):
    root,i,asset=args
    path=root/asset['name']
    expected=min(r.PART,r.size-i*r.PART)
    for attempt in range(4):
        try:
            with path.open('wb') as f:
                subprocess.run(['gh','api',f"repos/{r.REPO}/releases/assets/{asset['id']}",
                                '-H','Accept: application/octet-stream'],stdout=f,
                               check=True,timeout=240)
            if path.stat().st_size==expected:
                return path
        except subprocess.SubprocessError:
            pass
        time.sleep(4*(attempt+1))
    raise RuntimeError('failed readback '+asset['name'])

def main():
    sha=hashlib.sha256()
    multipart=hashlib.md5(usedforsecurity=False)
    blocks=0
    lines=[]
    start=time.monotonic()
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(4) as pool:
        root=Path(tmp)
        files={}
        next_part=0
        while next_part<r.total:
            if time.monotonic()-start>3600:
                raise RuntimeError('not all parts arrived')
            assets=r.list_assets()
            for i in range(next_part,min(next_part+8,r.total)):
                name=f'{r.prefix}.part{i:03d}'
                a=assets.get(name)
                if i not in files and a and a['state']=='uploaded':
                    files[i]=pool.submit(download,(root,i,a)),a
            if next_part not in files:
                print('Waiting for',next_part,flush=True)
                time.sleep(25)
                continue
            while next_part in files:
                pending,a=files.pop(next_part)
                file=pending.result()
                part=hashlib.sha256()
                with file.open('rb') as f:
                    while data:=f.read(r.UNIT):
                        part.update(data)
                        sha.update(data)
                        multipart.update(hashlib.md5(data,usedforsecurity=False).digest())
                        blocks+=1
                if not r.same(a,file.stat().st_size,part.hexdigest()):
                    raise RuntimeError('bad asset '+file.name)
                lines.append(part.hexdigest()+'  '+file.name)
                file.unlink()
                next_part+=1
                print('read back',next_part,'/',r.total,flush=True)
        actual=multipart.hexdigest()+'-'+str(blocks)
        print('original and readback',r.etag,actual,'archive SHA-256',sha.hexdigest())
        if actual!=r.etag:
            raise RuntimeError('multipart origin checksum mismatch')
        for name,records in [('SHA256SUMS.parts',lines),('SHA256SUMS',[sha.hexdigest()+'  '+r.prefix])]:
            file=root/name
            file.write_text('\n'.join(records)+'\n')
            r.put(file,hashlib.sha256(file.read_bytes()).hexdigest())
        print('READY',r.tag,r.total,r.size,sha.hexdigest())

if __name__=='__main__':
    main()
