"""Require a native openGauss server implementation, including in source ZIPs."""
import argparse
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[4]
NATIVE = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inc", ".inl", ".y", ".l"}

# Match complete quoted SQL bodies, including anonymous procedures.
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
            yield f"{name}:{number}: {category}: {item.splitlines()[0][:96]}"


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--strict", action="store_true", help="strict checks are always enabled")
    cli.parse_args()
    findings = list(inventory(ROOT))
    for message in findings:
        print(message, file=sys.stderr)
    print(f"openGauss static checks: {len(findings)} findings")
    return int(bool(findings))


if __name__ == "__main__":
    sys.exit(main())
