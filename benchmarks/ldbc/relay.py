"""Transfer pinned SNB benchmark archives to the existing draft releases.
Never publish from the worker. A separate review checks the artifacts.
"""
import concurrent.futures as cf
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

REPO = 'liheng1818/pgadj'
M = 1024**2
UNIT = 5*M
PART = 320*M
PINS = {
    '10': (497232230, 2509444825, 'baf99a4a775331a494f00854447228a6-479'),
    '100': (497233164, 26149121596, 'c9758e5e249ac7af28977f05ed00d754-4988'),
}
sf = sys.argv[1]
release, size, etag = PINS[sf]
prefix = 'social_network-sf'+sf+'-CsvComposite-LongDateFormatter.tar.zst'
origin = 'https://datasets.ldbcouncil.org/snb-interactive-v1/'+prefix
tag = 'ldbc-snb-v1-sf'+sf
endpoint = f'repos/{REPO}/releases/{release}'
total = (size+PART-1)//PART
env = {k:v for k,v in os.environ.items() if k not in ('GH_TOKEN','GITHUB_TOKEN')}

def api(path):
    for attempt in range(5):
        try:
            return json.loads(subprocess.check_output(['gh','api',path],timeout=90))
        except (subprocess.SubprocessError,ValueError):
            if attempt==4: raise
            time.sleep(3*2**attempt)

def list_assets():
    r=api(endpoint)
    if r['tag_name']!=tag or not r['draft']:
        raise RuntimeError('expected the configured benchmark draft')
    return {a['name']:a for a in r['assets']}

def same(asset, length, digest):
    return (asset['size']==length and asset['state']=='uploaded'
            and asset.get('digest')=='sha256:'+digest)

def put(file, digest):
    for attempt in range(5):
        old=list_assets().get(file.name)
        if old:
            if same(old,file.stat().st_size,digest): return
            if old['state']=='starter' and old['size']==0:
                subprocess.run(['gh','api','-X','DELETE',f"repos/{REPO}/releases/assets/{old['id']}"],check=True)
            else:
                raise RuntimeError('conflicting asset '+file.name)
        try:
            subprocess.run(['gh','release','upload',tag,'--repo',REPO,str(file)],check=True,timeout=480)
        except subprocess.SubprocessError:
            time.sleep(3*2**attempt)
        current=list_assets().get(file.name)
        if current and same(current,file.stat().st_size,digest):
            print('verified',file.name,file.stat().st_size,digest,flush=True)
            return
    raise RuntimeError('upload failed '+file.name)

def get(i):
    start=i*PART
    end=min(size,start+PART)-1
    file=work/f'{prefix}.part{i:03d}'
    hdr=file.with_suffix('.headers'+str(i))
    for attempt in range(6):
        rc=subprocess.run(['curl','--silent','--show-error','--fail','--connect-timeout','30',
            '--max-time','300','--speed-limit','65536','--speed-time','45',
            '--max-filesize',str(end-start+1),'--range',f'{start}-{end}',
            '-D',str(hdr),'-o',str(file),origin],env=env).returncode
        headers=hdr.read_text().lower().splitlines() if hdr.exists() else []
        if (not rc and file.stat().st_size==end-start+1 and
            f'content-range: bytes {start}-{end}/{size}' in headers and
            f'etag: "{etag}"' in headers):
            return file
        print('retry range',i,rc,[h for h in headers if h.startswith(('http/','etag','content-range'))],flush=True)
        time.sleep(2**attempt)
    raise RuntimeError('source range failed '+str(i))

def send(file, digest):
    put(file,digest)
    file.unlink()

if __name__=='__main__':
    src=Path(__file__).parent/('sf'+sf)/'SOURCE.txt'
    assert all(s in src.read_text() for s in (origin,etag,str(size)))
    put(src,hashlib.sha256(src.read_bytes()).hexdigest())
    sha=hashlib.sha256()
    multipart=hashlib.md5(usedforsecurity=False)
    blocks=0
    manifest=[]
    with tempfile.TemporaryDirectory() as tmp, cf.ThreadPoolExecutor(4) as fetch, cf.ThreadPoolExecutor(3) as uploads:
        work=Path(tmp)
        arrivals={i:fetch.submit(get,i) for i in range(min(5,total))}
        sent=[]
        for i in range(total):
            if i>=5: sent[i-5].result()
            file=arrivals.pop(i).result()
            if i+5<total: arrivals[i+5]=fetch.submit(get,i+5)
            part=hashlib.sha256()
            with file.open('rb') as f:
                while data:=f.read(UNIT):
                    sha.update(data)
                    part.update(data)
                    multipart.update(hashlib.md5(data,usedforsecurity=False).digest())
                    blocks+=1
            manifest.append(part.hexdigest()+'  '+file.name)
            print('hashed',i+1,'/',total,flush=True)
            sent.append(uploads.submit(send,file,part.hexdigest()))
        for job in sent: job.result()
        actual=multipart.hexdigest()+'-'+str(blocks)
        print('archive sha256',sha.hexdigest(),'source multipart ETag',actual,flush=True)
        if actual!=etag: raise RuntimeError('full source ETag mismatch')
        for name,lines in [('SHA256SUMS.parts',manifest),('SHA256SUMS',[sha.hexdigest()+'  '+prefix])]:
            file=work/name
            file.write_text('\n'.join(lines)+'\n')
            put(file,hashlib.sha256(file.read_bytes()).hexdigest())
        assets=list_assets()
        for i,line in enumerate(manifest):
            digest,name=line.split()
            assert same(assets[name],min(PART,size-i*PART),digest)
        print('READY',tag,total,size,sha.hexdigest())
