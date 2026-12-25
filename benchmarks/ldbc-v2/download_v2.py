#!/usr/bin/env python3
"""Get pinned LDBC Datagen BI inputs used by the Interactive v2 driver."""

import argparse
import hashlib
import json
import subprocess
import tempfile
from pathlib import Path

# A Release copy of this script embeds its own manifest.
EMBEDDED = None
BASE = "https://github.com/liheng1818/pgadj/releases/download/ldbc-snb-v2-sf"


def digest(stream, n):
    h = hashlib.sha256()
    while n:
        chunk = stream.read(min(n, 1024 * 1024))
        if not chunk:
            raise IOError("truncated archive")
        h.update(chunk)
        n -= len(chunk)
    return h.hexdigest()


def verify(path, item):
    if path.stat().st_size != item["size"]:
        raise IOError(f"wrong length: {path}")
    with path.open("rb") as f:
        if digest(f, item["size"]) != item["sha256"]:
            raise IOError(f"SHA-256 mismatch: {path}")


def fetch(root, sf, item):
    name = item["name"]
    target = root / name
    if target.exists():
        verify(target, item)
        return target
    partial = root / (name + ".partial")
    with partial.open("a+b") as dest:
        offset = 0
        for part in item["parts"]:
            n = part["size"]
            if partial.stat().st_size >= offset + n:
                dest.seek(offset)
                if digest(dest, n) == part["sha256"]:
                    offset += n
                    continue
            dest.truncate(offset)
            url = f"{BASE}{sf}/{part['name']}"
            print(f"Downloading {url}", flush=True)
            with tempfile.TemporaryFile(dir=root) as piece:
                subprocess.run(
                    [
                        "curl",
                        "-fsSL",
                        "--proto",
                        "=https",
                        "--proto-redir",
                        "=https",
                        "--retry",
                        "5",
                        "--connect-timeout",
                        "30",
                        "--max-filesize",
                        str(n),
                        url,
                    ],
                    stdout=piece,
                    check=True,
                )
                piece.seek(0)
                if digest(piece, n) != part["sha256"] or piece.read(1):
                    raise IOError(f"Invalid part: {part['name']}")
                piece.seek(0)
                while data := piece.read(1024 * 1024):
                    dest.write(data)
            dest.flush()
            offset += n
        dest.truncate(offset)
    verify(partial, item)
    partial.rename(target)
    return target


def unpack(target, root):
    directory = target.name.removesuffix(".tar.zst")
    dest = root / directory
    marker = dest / ".verified-archive"
    if dest.exists():
        if marker.is_file() and marker.read_text() == target.name:
            return
        raise FileExistsError(
            f"Refusing to overwrite {dest}. Use a new data directory."
        )
    with tempfile.TemporaryDirectory(dir=root) as td:
        subprocess.run(
            [
                "tar",
                "--zstd",
                "--no-same-owner",
                "--no-same-permissions",
                "-xf",
                str(target),
                "-C",
                td,
            ],
            check=True,
        )
        tree = Path(td) / directory
        if not tree.is_dir() or tree.is_symlink():
            raise ValueError(f"missing directory {directory}")
        (tree / marker.name).write_text(target.name)
        tree.rename(dest)


def manifest(sf):
    info = EMBEDDED or json.loads(
        (Path(__file__).resolve().parent / "data" / f"sf{sf}.json").read_text()
    )
    if info["sf"] != sf or info["version"] != 2:
        raise ValueError("Mismatched scale/version")
    return info


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--sf",
        type=int,
        choices=[1, 10, 100],
        default=EMBEDDED["sf"] if EMBEDDED else 1,
    )
    parser.add_argument("--data", type=Path, default=Path("ldbc-v2"))
    parser.add_argument("--extract", action="store_true")
    parser.add_argument("--verify-only", action="store_true")
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args()
    info = manifest(args.sf)
    root = args.data.resolve()
    if args.sf == 100:
        print(
            "SF100: upstream publishes CSV and factors only. No upstream raw Parquet is included."
        )
    for item in info["files"]:
        print(item["name"], item["size"], item["sha256"], flush=True)
        if args.list:
            continue
        root.mkdir(parents=True, exist_ok=True)
        if args.verify_only:
            file = root / item["name"]
            verify(file, item)
        else:
            file = fetch(root, args.sf, item)
        if args.extract:
            unpack(file, root)
        print("Verified", file, flush=True)


if __name__ == "__main__":
    main()
