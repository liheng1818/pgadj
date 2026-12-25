"""Fetch fixed sources, validate artifacts and compile the paired clients."""

import argparse
import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SOURCES = {
    "driver": (
        "ldbc/ldbc_snb_interactive_v2_driver",
        "30a73a28614b3da326c851d7833ced9b17f11987",
    ),
    "impl": (
        "ldbc/ldbc_snb_interactive_v2_impls",
        "cf9eb70be5016f05da0d81944a1c8892c85ebfe5",
    ),
    "linkbench": (
        "facebookarchive/linkbench",
        "ac67d54bf291eb9546d5480ffa4b2c2ef9ff0740",
    ),
}
NEO = "neo4j-community-5.26.12"


def run(*cmd, **kw):
    subprocess.run(cmd, check=True, **kw)


def obtain(path, url, digest):
    candidate = path
    if not path.exists():
        candidate = path.with_suffix(".pending")
        run(
            "curl",
            "-fSL",
            "--retry",
            "4",
            "--proto",
            "=https",
            "--proto-redir",
            "=https",
            "-o",
            candidate,
            url,
        )
    with candidate.open("rb") as f:
        h = hashlib.sha256()
        for block in iter(lambda: f.read(1048576), b""):
            h.update(block)
    if h.hexdigest() != digest:
        raise ValueError(f"SHA256 mismatch: {path}")
    if candidate != path:
        candidate.rename(path)


def bootstrap(home, neo=None):
    for name in ("src", "bin", "lib"):
        (home / name).mkdir(exist_ok=True, parents=True)
    for key, (repo, commit) in SOURCES.items():
        src = home / "src" / key
        if not src.exists():
            with tempfile.TemporaryDirectory(dir=home) as tmp:
                repo_dir = Path(tmp) / "repo"
                run("git", "init", "-q", repo_dir)
                run(
                    "git",
                    "fetch",
                    "--depth=1",
                    "https://github.com/" + repo + ".git",
                    commit,
                    cwd=repo_dir,
                )
                run("git", "checkout", "-q", "--detach", commit, cwd=repo_dir)
                repo_dir.rename(src)
        if (
            subprocess.check_output(
                ["git", "rev-parse", "HEAD"], cwd=src, text=True
            ).strip()
            != commit
        ):
            raise ValueError(src)
        run("git", "diff", "--exit-code", "HEAD", "--", cwd=src)
    for line in (ROOT / "java-deps.lock").read_text().splitlines():
        digest, artifact = line.split()
        obtain(
            home / "lib" / Path(artifact).name,
            "https://repo.maven.apache.org/maven2/" + artifact,
            digest,
        )
    if not neo:
        neo = home / NEO
        if not neo.exists():
            tarball = home / (NEO + "-unix.tar.gz")
            obtain(
                tarball,
                "https://dist.neo4j.org/" + tarball.name,
                "63a686fc7cd28cbbfeb7cb5a98c6d47569914546f23a571390a9d1a1a65bd286",
            )
            run("tar", "--no-same-owner", "-xzf", tarball, "-C", home)
    if not (neo / "lib/neo4j-5.26.12.jar").is_file():
        raise ValueError("Need Neo4j Community 5.26.12")
    (home / "neo.path").write_text(str(neo.resolve()))
    compile_clients(home, neo.resolve())


def classpath(home, neo):
    return f"{home}/bin:{home}/lib/*:{neo}/lib/*"


def compile_clients(home, neo):
    src = home / "src"
    out = home / "bin"
    with tempfile.TemporaryDirectory(dir=home) as tmp:
        base = Path(tmp)
        work = base / "work"
        work.mkdir()
        (work / "impl").symlink_to(src / "impl")
        run(sys.executable, ROOT / "tools/ldbcjava.py", cwd=base)
        sources = []
        for tree in [src / "linkbench", src / "driver", src / "impl/common"]:
            for path in (tree / "src/main/java").rglob("*.java"):
                if tree.name == "linkbench" and any(
                    s in path.name for s in ("HBase", "Rocks", "DriverMR")
                ):
                    continue
                if (
                    tree.name == "common"
                    and "test" in str(path.relative_to(tree)).lower()
                ):
                    continue
                # Separate update counters; allow slow startup of the upstream stream readers.
                patches = {
                    "LinkBenchRequest.java": (
                        "boolean found1 = linkStore.addLink(dbid, link, true);",
                        "boolean found1 = linkStore.updateLink(dbid, link, true);",
                    ),
                    "OperationStreamBuffer.java": (
                        "poll(2, TimeUnit.SECONDS)",
                        "poll(180, TimeUnit.SECONDS)",
                    ),
                }
                if path.name in patches:
                    old, new = patches[path.name]
                    text = path.read_text()
                    if text.count(old) != 1:
                        raise ValueError("upstream changed " + str(path))
                    path = work / path.name
                    path.write_text(text.replace(old, new))
                sources.append(path)
        sources.extend((work / "clients").glob("*.java"))
        sources.extend((ROOT / "java").glob("*.java"))
        run(
            "javac",
            "-J-XX:TieredStopAtLevel=1",
            "-J-XX:ActiveProcessorCount=2",
            "-proc:none",
            "-cp",
            classpath(home, neo),
            "-d",
            out,
            *sorted(sources),
        )
        run("cp", "-r", str(src / "driver/src/main/resources") + "/.", out)
        run(
            "g++",
            "-std=c++17",
            "-O3",
            ROOT / "tools/edge.cc",
            "-o",
            out / "edge",
            "-lz",
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--home", type=Path, default=Path("bench-work"))
    p.add_argument("--neo", type=Path, help="Existing Neo4j 5.26.12 distribution")
    a = p.parse_args()
    bootstrap(a.home.resolve(), a.neo)
