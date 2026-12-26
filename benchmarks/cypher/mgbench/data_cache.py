"""Fetch data only from the pinned workload registry, before starting servers."""
from contextlib import closing
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import time
import urllib.request
import zipfile

from catalog import REGISTRY, cases, directory

POKEC_SMALL = '3e64bffd118c18a23342233f30fc710b753f4ea173a2d166351a28b44976c308'


def checksum(path):
    digest = hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda: source.read(1024*1024), b''):
            digest.update(block)
    return digest.hexdigest()


def download(url, dest, offline, expected=None):
    """Replace only complete files. Other sizes are pinned locally on first fetch."""
    if not url.startswith('https://'):
        raise ValueError('Expected HTTPS dataset URL')
    manifest = dest.with_name(dest.name+'.sha256')
    if not expected and manifest.exists():
        expected = manifest.read_text().strip()
    if dest.is_file():
        actual = checksum(dest)
        if actual == expected or (not expected and not manifest.exists()):
            if not manifest.exists():
                manifest.write_text(actual+'\n')
            return dict(path=str(dest),sha256=actual,source=url,cache_hit=True)
        if offline:
            raise ValueError(f'Dataset checksum mismatch: {dest}')
    if offline:
        raise FileNotFoundError(dest)
    for attempt in range(3):
        try:
            with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as part:
                temp = Path(part.name)
                with urllib.request.urlopen(url, timeout=90) as response:
                    if not response.geturl().startswith('https://'):
                        raise ValueError('Insecure dataset redirect')
                    shutil.copyfileobj(response,part,1024*1024)
                    size = response.headers.get('Content-Length')
                    if not part.tell() or (size and part.tell()!=int(size)):
                        raise OSError('Incomplete dataset download')
            actual = checksum(temp)
            if expected and actual != expected:
                raise ValueError(f'Unexpected dataset checksum for {url}: {actual}')
            temp.replace(dest)
            manifest.write_text(actual+'\n')
            return dict(path=str(dest),sha256=actual,source=url,cache_hit=False)
        except OSError:
            if attempt==2:
                raise
            time.sleep(2**attempt)
        finally:
            if 'temp' in locals():
                temp.unlink(missing_ok=True)


def unpack(path, target, variant, params):
    """Stream regular files into a private directory. Never extract links."""
    def copy(name,stream):
        rel=Path(name)
        if rel.is_absolute() or '..' in rel.parts:
            raise ValueError(f'Invalid archive path: {name}')
        if params:
            if not (rel.match('interactive_*.txt') or rel.match('bi-*.csv')):
                return
            if path.suffix=='.zip' and 'parameters-'+variant not in rel.parts:
                return
            rel=Path(rel.name)
        dest=target/rel
        dest.parent.mkdir(parents=True,exist_ok=True)
        with dest.open('xb') as out:
            shutil.copyfileobj(stream,out,1024*1024)
    if path.suffix=='.zip':
        with zipfile.ZipFile(path) as z:
            for item in z.infolist():
                if not item.is_dir():
                    with z.open(item) as stream:
                        copy(item.filename,stream)
    else:
        with subprocess.Popen(['zstd','-dc','--',str(path)],stdout=subprocess.PIPE) as process:
            with closing(process.stdout),tarfile.open(fileobj=process.stdout,mode='r|') as archive:
                for item in archive:
                    if item.isfile():
                        with archive.extractfile(item) as stream:
                            copy(item.name,stream)
            if process.wait():
                raise ValueError(f'Cannot unpack {path}')
    if not any(target.iterdir()):
        raise ValueError(f'No matching data in {path}')


def prepare_data(config):
    if config['fixture']!='upstream':
        return []
    sources=[]
    seen=set()
    for case in cases(config['patterns']):
        if not case.suite.startswith(('pokec','ldbc')):
            continue
        root=directory(config,case)
        if root in seen:
            continue
        seen.add(root)
        root.mkdir(parents=True, exist_ok=True)
        cls=REGISTRY[case.suite][0]
        with (root/'.download.lock').open('a') as lock:
            fcntl.flock(lock,fcntl.LOCK_EX)
            if (root/'vertices.jsonl').is_file() or (root/'users.csv').is_file():
                sources.append(dict(path=str(root),local=True))
                continue
            if case.suite.startswith('pokec'):
                url=cls.URL_FILE[case.variant]
                expected=POKEC_SMALL if case.variant=='small' else None
                sources.append(download(url,root/url.split('/')[-1],config['offline'],expected))
                continue
            for attr,name in [('URL_CSV','snapshot'),('QUERY_PARAMETERS','parameters')]:
                target=root/name
                if target.exists() or (name=='snapshot' and
                        (next(root.rglob('person_0_0.csv'),None) or next(root.rglob('initial_snapshot'),None))):
                    sources.append(dict(path=str(target),local=True))
                    continue
                url=getattr(cls,attr).get(case.variant)
                if not url:
                    raise ValueError(f'Supply {target} for {case.variant}, no upstream URL')
                path=root/url.split('/')[-1]
                sources.append(download(url,path,config['offline']))
                with tempfile.TemporaryDirectory(dir=root) as tmp:
                    unpack(path,Path(tmp),case.variant,name=='parameters')
                    Path(tmp).rename(target)
    return sources


if __name__=='__main__':
    import sys
    from catalog import parse
    print(json.dumps(prepare_data(parse(sys.argv[1:])),indent=2))
