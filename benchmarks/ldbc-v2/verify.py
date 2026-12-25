from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import json
import subprocess
import tempfile
import time
import mirror as m


def download(asset):
    name = asset["name"]
    path = root / name
    for attempt in range(5):
        try:
            with path.open("wb") as stream:
                subprocess.run(
                    [
                        "gh",
                        "api",
                        f"repos/{m.REPO}/releases/assets/{asset['id']}",
                        "-H",
                        "Accept: application/octet-stream",
                    ],
                    stdout=stream,
                    check=True,
                    timeout=360,
                )
            if path.stat().st_size == asset["size"]:
                return path
        except subprocess.SubprocessError:
            pass
        time.sleep(5 * (attempt + 1))
    raise RuntimeError(name)


def attach(filename, body):
    f = root / filename
    f.write_text(body)
    m.put(f, hashlib.sha256(f.read_bytes()).hexdigest())


def check(key, size, etag):
    name = Path(key).name + ".tar.zst"
    source = m.base + key + ".tar.zst"
    spec = list(m.pieces(key, size))
    waiting = time.monotonic()
    while True:
        current = m.list_assets()
        ready = [
            n
            for n, start, end in spec
            if n in current
            and current[n]["size"] == end - start
            and current[n]["state"] == "uploaded"
        ]
        print(name, len(ready), "/", len(spec))
        if len(ready) == len(spec):
            break
        if time.monotonic() - waiting > 5400:
            raise TimeoutError(name)
        time.sleep(25)
    parts = []
    sha = hashlib.sha256()
    with (
        ThreadPoolExecutor(4) as pool,
        subprocess.Popen(
            ["zstd", "-tq", "-"], stdin=subprocess.PIPE, env=m.env
        ) as test,
    ):
        jobs = {}
        for i, (n, start, end) in enumerate(spec):
            for j in range(i, min(len(spec), i + 5)):
                if j not in jobs:
                    jobs[j] = pool.submit(download, current[spec[j][0]])
            file = jobs.pop(i).result()
            h = hashlib.sha256()
            with file.open("rb") as f:
                while data := f.read(1024**2):
                    h.update(data)
                    sha.update(data)
                    test.stdin.write(data)
            if not m.same(current[n], end - start, h.hexdigest()):
                raise IOError(n)
            parts.append(dict(name=n, size=end - start, sha256=h.hexdigest()))
            file.unlink()
            print("Read back", n, h.hexdigest())
        test.stdin.close()
        if test.wait():
            raise IOError(name)
    return dict(
        name=name,
        size=size,
        sha256=sha.hexdigest(),
        source=source,
        etag=etag,
        parts=parts,
    )


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    files = [check(*archive) for archive in m.archives]
    info = dict(sf=int(m.sf), version=2, files=files)
    attach("manifest.json", json.dumps(info, indent=2) + "\n")
    attach("SHA256SUMS", "".join(f"{f['sha256']}  {f['name']}\n" for f in files))
    attach(
        "SHA256SUMS.parts",
        "".join(f"{p['sha256']}  {p['name']}\n" for f in files for p in f["parts"]),
    )
    attach(
        "urls.txt",
        "".join(
            f"https://github.com/{m.REPO}/releases/download/{m.tag}/{p['name']}\n"
            for f in files
            for p in f["parts"]
        ),
    )
    attach(
        "SOURCE.txt",
        "Independent mirror of LDBC Datagen BI pre-audit inputs for the SNB Interactive v2 driver. Original bytes, split at 320 MiB.\nhttps://ldbcouncil.org/benchmarks/snb/datasets/#snb-business-intelligence\n"
        + (
            "SF100 includes composite CSV and factors. Upstream raw Parquet is unavailable for this scale.\n"
            if m.sf == "100"
            else ""
        )
        + "".join(
            f"{f['source']}\n{f['size']} bytes, ETag {f['etag']}\n" for f in files
        ),
    )
    code = Path(__file__).with_name("download_v2.py").read_text()
    assert "EMBEDDED = None" in code
    attach(
        "download_v2.py", code.replace("EMBEDDED = None", "EMBEDDED = " + repr(info))
    )
    print("Verified", m.tag)
