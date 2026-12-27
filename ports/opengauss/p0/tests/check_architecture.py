"""Detect additions to the pre-V1 openGauss SQL dependencies, also in source ZIPs."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import re
import sys

BASELINE = Path(__file__).with_name("legacy-sql.txt")
ROOT = Path(__file__).resolve().parents[4]
NATIVE = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inc", ".inl", ".y", ".l"}

# Match complete quoted SQL bodies, including modifications inside old functions.
# Keep LANGUAGE C registrations, declarative DDL and grants out of the inventory.
SQL = re.compile(r"""
    \b(?:AS|DO)\s+(?P<tag>\$\w*\$).*?(?P=tag)
  | \bAS\s+'(?:''|[^'])*'(?=\s*LANGUAGE\s+['"]?SQL\b)
  | \bLANGUAGE\s+['"]?(?:SQL|PL/SQL|PL\w*)\b
  | ^[ \t]*(?:DO\b|EXECUTE\b|SELECT\b|INSERT\s+INTO\b|DELETE\s+FROM\b|UPDATE\s+\w+\s+SET\b)[^\n]*
""", re.I | re.M | re.S | re.X)
SPI = re.compile(r'\bSPI_\w+|\bSPITupleTable\b|[<"/]spi7?\.h\b')
WRAPPER = re.compile(
    r'\b(?:Statement|Dml|Query)\s+[a-zA-Z_]\w*'
    r'|\b(?:sql|q|catalog|params|ids|matches|lookup|seek|ends|insert)\s*(?:\.|->)\s*'
    r'(?:run|execute|exec|perform)\s*\('
)
SQL_TEXT = re.compile(
    r'"\s*(?:SELECT|WITH|INSERT\s+INTO|UPDATE|DELETE\s+FROM|MERGE\s+INTO|'
    r'CREATE|ALTER|DROP|TRUNCATE|JOIN)(?:\s|$)', re.I
)


def matches(path, text):
    if path.suffix.lower() == ".sql":
        for match in SQL.finditer(text):
            yield text.count("\n", 0, match.start()) + 1, "sql", match.group().strip()
        return
    for number, line in enumerate(text.splitlines(), 1):
        line = line.strip()
        if line.startswith(("//", "/*", "* ")) and "*/" not in line:
            continue
        for category, rule in (("spi", SPI), ("sql-text", SQL_TEXT), ("wrapper", WRAPPER)):
            if rule.search(line):
                yield number, category, line
                break


def sources(root):
    port = root / "ports/opengauss"
    for path in port.rglob("*"):
        if {"tests", "results"}.intersection(path.relative_to(port).parts):
            continue
        if path.suffix.lower() in NATIVE | {".sql"} and path.is_file():
            yield path
    # Shared frontend used by the openGauss Makefile, not PostgreSQL-only executors.
    parser = root / "src/cypher"
    for name in ("cypher_parser.c", "cypher_keywords.c", "names.inc", "hop_bounds.h"):
        yield parser / name
    for folder in ("grammar", "include", "generated"):
        for path in (parser / folder).rglob("*"):
            if path.suffix.lower() in NATIVE and path.is_file():
                yield path


def inventory(root):
    for path in sorted(sources(root)):
        name = path.relative_to(root).as_posix()
        for number, category, item in matches(path, path.read_text(encoding="utf-8")):
            # Bind each exception to the file, exact spelling and occurrence count.
            digest = sha256(item.encode()).hexdigest()[:24]
            yield f"{name} {category} {digest}", f"{name}:{number}: {category}: {item.splitlines()[0][:96]}"


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--strict", action="store_true", help="require zero findings")
    mode.add_argument("--prune", action="store_true", help="only remove resolved entries")
    args = cli.parse_args()
    old = Counter() if args.strict else Counter(BASELINE.read_text().splitlines())
    current = Counter()
    for key, message in inventory(ROOT):
        current[key] += 1
        if current[key] > old[key]:
            print(message, file=sys.stderr)
    added = sum((current - old).values())
    removed = sum((old - current).values())
    print(f"openGauss static checks: {sum(current.values())} findings, {added} unapproved, {removed} resolved")
    if added:
        return 1
    if removed:
        if not args.prune:
            print("Review resolved dependencies, then run python3 tests/check_architecture.py --prune", file=sys.stderr)
            return 1
        BASELINE.write_text("".join(key + "\n" for key in sorted(current.elements())))
    return 0


if __name__ == "__main__":
    sys.exit(main())
