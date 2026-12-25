"""Resume the larger archive in independent stripes. Existing assets are immutable."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import relay

def fetch(args):
    dest, start, end = args
    hdr = dest.with_suffix('.headers')
    for k in range(7):
        cmd = ['curl','--fail','--silent','--show-error','--connect-timeout','15',
               '--max-time','80','--speed-limit','131072','--speed-time','20',
               '--range',f'{start}-{end}','--max-filesize',str(end-start+1),
               '-D',str(hdr),'-o',str(dest),relay.origin]
        result = subprocess.run(cmd,env=relay.env)
        headers = hdr.read_text().lower().splitlines() if hdr.is_file() else []
        if (not result.returncode and dest.stat().st_size==end-start+1 and
            f'content-range: bytes {start}-{end}/{relay.size}' in headers and
            f'etag: "{relay.etag}"' in headers):
            return dest
        print('retry',start,end,result.returncode,flush=True)
        time.sleep(min(20,2**k))
    raise RuntimeError('failed source range '+str(start))

def transfer(root, index, pool):
    file = root/f'{relay.prefix}.part{index:03d}'
    start = index*relay.PART
    stop = min(start+relay.PART,relay.size)
    chunk = 20*relay.M
    ranges = [(root/f'chunk-{offset}',offset,min(stop,offset+chunk)-1)
              for offset in range(start,stop,chunk)]
    sha = hashlib.sha256()
    with file.open('wb') as out:
        for part in pool.map(fetch,ranges):
            data = part.read_bytes()
            sha.update(data)
            out.write(data)
            part.unlink()
    return file,sha.hexdigest()

if __name__=='__main__':
    stripe = int(sys.argv[2])
    assert relay.sf=='100' and 0<=stripe<4
    existing = relay.list_assets()
    with tempfile.TemporaryDirectory() as td, ThreadPoolExecutor(4) as fetches, ThreadPoolExecutor(2) as uploads:
        root=Path(td)
        pending=[]
        for i in range(stripe,relay.total,4):
            a=existing.get(f'{relay.prefix}.part{i:03d}')
            if (a and a['state']=='uploaded' and a.get('digest','').startswith('sha256:')
                    and a['size']==min(relay.PART,relay.size-i*relay.PART)):
                print('retained',i,flush=True)
                continue
            if len(pending)>=3:
                pending.pop(0).result()
            part,sha=transfer(root,i,fetches)
            print('prepared',i,sha,flush=True)
            pending.append(uploads.submit(relay.send,part,sha))
        for job in pending: job.result()
