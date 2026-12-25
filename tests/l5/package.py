"""Source and evidence bundle. Run after staging the tracked source files."""

from pathlib import Path
import subprocess, sys, hashlib, zipfile

out = Path(sys.argv[1]).resolve()
root = Path("../..").resolve()
name = "pgadj-L5"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=root)


items = {p.name: p.read_bytes() for p in out.glob(name + "*") if p.suffix in [".html", ".md", ".csv"]}
assert len(items) == 5
prefix = "pgadj-l5/"
groups = [
    "src",
    "include",
    "sql",
    "Makefile",
    "pgadj.control",
    "pgadj_cypher.control",
    "cypher",
    "tests/build.sh",
    "tests/i",
    "tests/j",
    "tests/j4",
    "tests/j5",
    "tests/j6",
    "tests/j7",
    "tests/j9",
    "tests/j10",
    "tests/j11",
    "tests/k",
    "tests/l",
    "tests/l2",
    "tests/l3",
    "tests/l4",
    "tests/l5",
    "docs/L5.md",
    "docs/L4.md",
    "docs/L3.md",
    "docs/L2.md",
    "docs/L.md",
    "docs/K.md",
    "docs/J11.md",
    "docs/J10.md",
    "docs/J9.md",
    "tests/j8",
    "docs/J8.md",
    "README.md",
    "docs/J7.md",
    "docs/J6.md",
    "docs/J5.md",
    "docs/J4.md",
    "tests/h/queries",
    "tests/h/README.md",
    "tests/ldbcprops/env.sh",
    "docs/J.md",
    "docs/I.md",
]
for x in git("ls-files", "-z", *groups).decode().strip("\0").split("\0"):
    assert "/build/" not in x
    items[prefix + x] = (root / x).read_bytes()
for x in ["sql/pgadj_cypher--0.8.0.sql"]:
    items[prefix + x] = (root / x).read_bytes()
items[prefix + "L5-engine.patch"] = git(
    "diff",
    "3024c08",
    "HEAD",
    "--",
    "src",
    "include",
    "sql",
    "Makefile",
    "tests/build.sh",
    "pgadj.control",
    "pgadj_cypher.control",
    "cypher",
)
items["SHA256SUMS"] = "".join(
    hashlib.sha256(v).hexdigest() + "  " + k + "\n" for k, v in sorted(items.items())
).encode()
with zipfile.ZipFile(out / (name + ".zip"), "w", compression=zipfile.ZIP_DEFLATED, compresslevel=7) as z:
    for k, v in items.items():
        attr = zipfile.ZipInfo(k)
        attr.compress_type = zipfile.ZIP_DEFLATED
        attr.external_attr = (0o100755 if k.endswith(".sh") else 0o100644) << 16
        z.writestr(attr, v)
print(len(items), "files")
