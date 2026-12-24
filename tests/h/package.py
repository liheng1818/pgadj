"""Source and evidence bundle. Run after staging the tracked source files."""

from pathlib import Path
import subprocess, sys, hashlib, zipfile

out = Path(sys.argv[1]).resolve()
root = Path("../..").resolve()
name = "pgadj-H"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=root)


items = {p.name: p.read_bytes() for p in out.glob(name + "*") if p.suffix in [".html", ".md", ".csv"]}
assert len(items) == 4
prefix = "pgadj-h/"
groups = [
    "src",
    "include",
    "sql",
    "Makefile",
    "pgadj.control",
    "pgadj_cypher.control",
    "cypher",
    "tests/build.sh",
    "tests/h",
    "tests/ldbcprops/env.sh",
    "tests/ldbcprops/prep.py",
    "tests/ldbcprops/results/neo.json",
    "tests/g8/results/input.json",
    "tests/g8/results/cases.json",
    "tests/g8/results/business.json",
    "tests/g1/results/work.json",
    "docs/H.md",
]
for x in git("ls-files", "-z", *groups).decode().strip("\0").split("\0"):
    assert "/build/" not in x
    items[prefix + x] = (root / x).read_bytes()
for x in ["sql/pgadj_cypher--0.8.0.sql", "tests/h/results/plans.json", "tests/h/results/hot.json"]:
    items[prefix + x] = (root / x).read_bytes()
items[prefix + "README.md"] = (root / "tests/h/README.md").read_bytes()
items[prefix + "H-engine.patch"] = git(
    "diff",
    "4cffe46",
    "HEAD",
    "--",
    "src",
    "include",
    "sql",
    "Makefile",
    "pgadj_cypher.control",
    "cypher",
    "tests/h/run.py",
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
