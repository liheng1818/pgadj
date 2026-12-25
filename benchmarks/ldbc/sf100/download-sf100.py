#!/usr/bin/env python3
"""Download a pgadj LDBC SNB v1 dataset from GitHub Releases. Python 3.8+."""
import argparse
import concurrent.futures as futures
import hashlib
import http.client
import os
from pathlib import Path
import shutil
import sys
import time
import urllib.request

# Fixed release and hash of its per-part SHA-256 manifest.
SCALE = "100"
SIZE = 26149121596
SHA256 = "90922498832797c69a1bc11dbe6eade001f33bd03971ec9d282702a8c8918956"
MANIFEST = "6c493bc0319648f1ee373d997104958de9c92e7edd8b222db71bf82cbc45cb79"
BASE = "https://github.com/liheng1818/pgadj/releases/download/ldbc-snb-v1-sf" + SCALE + "/"
NAME = "social_network-sf" + SCALE + "-CsvComposite-LongDateFormatter.tar.zst"
PART = 320 * 1024 * 1024
BUF = 1024 * 1024

def digest(stream, n):
    sha = hashlib.sha256()
    while n:
        data = stream.read(min(n, BUF))
        if not data:
            raise OSError("truncated local file")
        sha.update(data)
        n -= len(data)
    return sha.hexdigest()

def retry(fn):
    for attempt in range(7):
        try:
            return fn()
        except (OSError, http.client.HTTPException) as exc:
            if attempt == 6:
                raise
            delay = min(30, 2 ** attempt)
            print(f"Retry in {delay}s ({exc})", file=sys.stderr, flush=True)
            time.sleep(delay)

def get(name):
    req = urllib.request.Request(BASE + name, headers={"User-Agent": "pgadj-SNB-download/1"})
    return urllib.request.urlopen(req, timeout=90)

def fetch_manifest():
    with get("SHA256SUMS.parts") as response:
        data = response.read(65536)
    if hashlib.sha256(data).hexdigest() != MANIFEST:
        raise OSError("bad manifest digest")
    hashes = []
    for i, line in enumerate(data.decode("ascii").splitlines()):
        sha, part = line.split()
        if part != f"{NAME}.part{i:03d}" or len(sha) != 64:
            raise ValueError("unexpected part name or hash")
        hashes.append(sha)
    if len(hashes) != (SIZE + PART - 1) // PART:
        raise ValueError("incorrect part count")
    return hashes

def verify(path):
    if path.stat().st_size != SIZE:
        return False
    with path.open("rb") as src:
        return digest(src, SIZE) == SHA256

def download(out, jobs):
    out.mkdir(parents=True, exist_ok=True)
    final = out / NAME
    partial = out / (NAME + ".partial")
    if final.exists():
        if verify(final):
            print("Already verified:", final)
            return
        raise ValueError(f"{final} exists with a different checksum. Move it before retrying.")
    hashes = retry(fetch_manifest)
    fresh = not partial.exists()
    if fresh:
        if shutil.disk_usage(out).free < SIZE:
            raise OSError(f"Need {SIZE:,} free bytes in {out}")
        with partial.open("xb") as f:
            f.truncate(SIZE)
    if partial.is_symlink() or partial.stat().st_size != SIZE:
        raise ValueError(f"Unexpected partial file: {partial}")
    def one(i):
        name = f"{NAME}.part{i:03d}"
        start = PART * i
        length = min(PART, SIZE - start)
        with partial.open("r+b") as dst:
            if not fresh:
                dst.seek(start)
                if digest(dst, length) == hashes[i]:
                    return i, "cached"
            def transfer():
                dst.seek(start)
                sha = hashlib.sha256()
                n = length
                with get(name) as response:
                    if response.status != 200:
                        raise OSError(f"{name} HTTP {response.status}")
                    while n:
                        data = response.read(min(n, BUF))
                        if not data:
                            raise OSError(f"{name} truncated")
                        dst.write(data)
                        sha.update(data)
                        n -= len(data)
                    if response.read(1) or sha.hexdigest() != hashes[i]:
                        raise OSError(f"{name} checksum mismatch")
                dst.flush()
                return i, "downloaded"
            return retry(transfer)
    with futures.ThreadPoolExecutor(max_workers=jobs) as workers:
        tasks = [workers.submit(one, i) for i in range(len(hashes))]
        try:
            for n, future in enumerate(futures.as_completed(tasks), 1):
                i, state = future.result()
                print(f"{n}/{len(hashes)} part{i:03d} {state}", flush=True)
        except BaseException:
            for task in tasks:
                task.cancel()
            raise
    if not verify(partial):
        raise OSError("archive checksum mismatch. Rerun to repair damaged parts.")
    if final.exists():
        raise FileExistsError(final)
    partial.rename(final)
    print("SHA256 OK", SHA256, final, flush=True)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("-j", "--jobs", type=int, choices=range(1, 13), default=4)
    p.add_argument("-o", "--out", type=Path, default=Path("."))
    args = p.parse_args()
    try:
        download(args.out, args.jobs)
    except (OSError, ValueError, http.client.HTTPException) as err:
        sys.exit("Download failed. Rerun the same command to resume. " + str(err))
