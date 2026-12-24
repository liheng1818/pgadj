"""Check the uncompressed bytes of the 31 source files before staging the heaps."""
from pathlib import Path
import hashlib
import json
import os
import subprocess

from model import V, E

manifest = json.loads(Path("manifest.json").read_text())
assert __debug__ and len(manifest) == 31 and set(manifest) == set(V) | set(E)
for k, v in manifest.items():
    path = Path(os.environ["SF1_DIR"]) / (k + ".csv.zst")
    with subprocess.Popen(["zstd", "-qdc", path], stdout=subprocess.PIPE) as p:
        assert hashlib.file_digest(p.stdout, "sha256").hexdigest() == v["sha256"], k
        assert p.wait() == 0
print("Verified 31 source hashes")
