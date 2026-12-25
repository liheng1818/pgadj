"""Stage only the pinned LDBC BI archives in pre-created v2 drafts."""

from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

REPO = "liheng1818/pgadj"
M = 1024**2
PART = 320 * M
PINS = {
    "1": (
        497530859,
        [
            (
                "bi-sf1-composite-merged-fk",
                216780094,
                "156cb1992bac4c9cbabf57aa47752b2e-26",
            ),
            ("bi-sf1-raw", 158791738, "c976d6c72efa4887945992f733ba5d41-19"),
            ("factors/factors-sf1", 9150532, "4cb110b810b140d6b625c2573dbffb16-2"),
        ],
    ),
    "10": (
        497531870,
        [
            (
                "bi-sf10-composite-merged-fk",
                2217411313,
                "ea9ecf7f9bfb4d0daeb9a24320e7cfe3-265",
            ),
            ("bi-sf10-raw", 1622708162, "5b0781f26ef846f4b035e1f6e864f252-194"),
            ("factors/factors-sf10", 42759117, "8bd05f6773514ffaa84df05805ba5a2c-6"),
        ],
    ),
    "100": (
        497531892,
        [
            (
                "bi-sf100-composite-merged-fk",
                22273326595,
                "2585491d8d134a0281852389f0914226-2656",
            ),
            ("factors/factors-sf100", 269306943, "23019b9682f34eeb995549ab27954c2a-33"),
        ],
    ),
}
sf = sys.argv[1]
release, archives = PINS[sf]
tag = "ldbc-snb-v2-sf" + sf
endpoint = f"repos/{REPO}/releases/{release}"
env = {k: v for k, v in os.environ.items() if k not in ("GH_TOKEN", "GITHUB_TOKEN")}
base = "https://datasets.ldbcouncil.org/bi-pre-audit/"


def api(path):
    for attempt in range(5):
        try:
            return json.loads(subprocess.check_output(["gh", "api", path], timeout=90))
        except (subprocess.SubprocessError, ValueError):
            if attempt == 4:
                raise
            time.sleep(3 * 2**attempt)


def list_assets():
    r = api(endpoint)
    if r["tag_name"] != tag or not r["draft"]:
        raise RuntimeError("expected the configured benchmark draft")
    return {a["name"]: a for a in r["assets"]}


def same(asset, length, digest):
    return (
        asset["size"] == length
        and asset["state"] == "uploaded"
        and asset.get("digest") == "sha256:" + digest
    )


def put(file, digest):
    for attempt in range(5):
        old = list_assets().get(file.name)
        if old:
            if same(old, file.stat().st_size, digest):
                return
            if old["state"] == "starter" and old["size"] == 0:
                subprocess.run(
                    [
                        "gh",
                        "api",
                        "-X",
                        "DELETE",
                        f"repos/{REPO}/releases/assets/{old['id']}",
                    ],
                    check=True,
                )
            else:
                raise RuntimeError("conflicting asset " + file.name)
        try:
            subprocess.run(
                ["gh", "release", "upload", tag, "--repo", REPO, str(file)],
                check=True,
                timeout=480,
            )
        except subprocess.SubprocessError:
            time.sleep(3 * 2**attempt)
        current = list_assets().get(file.name)
        if current and same(current, file.stat().st_size, digest):
            print("verified", file.name, file.stat().st_size, digest, flush=True)
            return
    raise RuntimeError("upload failed " + file.name)


def fetch(job):
    url, size, etag, path, start, end = job
    hdr = path.with_suffix(".hdr")
    length = end - start + 1
    for attempt in range(7):
        proc = subprocess.run(
            [
                "curl",
                "-fsS",
                "--connect-timeout",
                "20",
                "--max-time",
                "100",
                "--speed-limit",
                "131072",
                "--speed-time",
                "25",
                "--max-filesize",
                str(length),
                "--range",
                f"{start}-{end}",
                "-D",
                str(hdr),
                "-o",
                str(path),
                url,
            ],
            env=env,
        )
        headers = hdr.read_text().lower().splitlines() if hdr.exists() else []
        if (
            not proc.returncode
            and path.stat().st_size == length
            and (
                length == size
                or f"content-range: bytes {start}-{end}/{size}" in headers
            )
            and f'etag: "{etag}"' in headers
        ):
            return path
        print(
            "retry",
            url,
            start,
            end,
            proc.returncode,
            [
                line
                for line in headers
                if line.startswith(("http/", "etag", "content-range"))
            ],
        )
        time.sleep(min(2**attempt, 25))
    raise RuntimeError("range failed " + url)


def pieces(key, size):
    for pos in range(0, size, PART):
        yield (
            Path(key).name
            + ".tar.zst"
            + (f".part{pos // PART:03d}" if size > PART else ""),
            pos,
            min(size, pos + PART),
        )


def send(path, digest):
    put(path, digest)
    path.unlink()


def run(stripe):
    count = 4 if sf == "100" else 1
    assert 0 <= stripe < count
    old = list_assets()
    with (
        tempfile.TemporaryDirectory() as td,
        ThreadPoolExecutor(4) as fetches,
        ThreadPoolExecutor(2) as uploads,
    ):
        root = Path(td)
        pending = []
        for key, size, etag in archives:
            for i, (name, start, stop) in enumerate(pieces(key, size)):
                if i % count != stripe:
                    continue
                a = old.get(name)
                if (
                    a
                    and a["size"] == stop - start
                    and a["state"] == "uploaded"
                    and (a["digest"] or "").startswith("sha256:")
                ):
                    print("retained", name)
                    continue
                if len(pending) >= 3:
                    pending.pop(0).result()
                jobs = [
                    (
                        base + key + ".tar.zst",
                        size,
                        etag,
                        root / f"chunk-{off}",
                        off,
                        min(stop, off + 20 * M) - 1,
                    )
                    for off in range(start, stop, 20 * M)
                ]
                sha = hashlib.sha256()
                with (root / name).open("wb") as out:
                    for chunk in fetches.map(fetch, jobs):
                        data = chunk.read_bytes()
                        out.write(data)
                        sha.update(data)
                        chunk.unlink()
                print("prepared", name, sha.hexdigest())
                pending.append(uploads.submit(send, root / name, sha.hexdigest()))
        for p in pending:
            p.result()


if __name__ == "__main__":
    run(int(sys.argv[2]))
