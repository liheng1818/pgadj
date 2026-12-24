"""Separate diagnostics only. Do not execute SQL from the legacy binder."""

from load import connect
from pathlib import Path
import json, subprocess, os
from check import templates

if os.environ.get("AGE_PRIVATE_CLUSTER"):
    import psycopg2

    root = Path(os.environ["PGHOST"])
    db = psycopg2.connect("")
    db.autocommit = True
    c = db.cursor()
    c.execute("show data_directory")
    assert Path(c.fetchone()[0]) == root / "data" and root.parent == Path.cwd() / "build"
else:
    db, c = connect()
so = str(Path("build/parser-test.so").resolve())
subprocess.run(
    [
        "cc",
        "-O1",
        "-fPIC",
        "-shared",
        "-Wl,-Bsymbolic",
        "-I" + os.environ["PG18_INCLUDE"],
        "-Iage/src/include",
        "-Iage/src/include/parser",
        *sorted(Path("age/src/backend").glob("*.c")),
        "-o",
        so,
    ],
    check=True,
)
c.execute(
    "create function pg_temp.age_ast(text) returns jsonb as %s,'pgadj_parse' language c strict", (so,)
)
c.execute(
    "create function pg_temp.age_old(text,boolean) returns text as %s,'pgadj_compile' language c strict",
    (so,),
)
result = {}
for k, t in templates.items():
    z = {}
    for stage, proc in [("parser", "age_ast(%s)"), ("legacy_binder", "age_old(%s,true)")]:
        try:
            c.execute("select pg_temp." + proc, (t,))
            row = c.fetchone()[0]
            z[stage] = "ok"
            if stage == "parser":
                z["clauses"] = len(row)
                if k == "G3":
                    z["diagnostic_ast"] = row
        except Exception as e:
            z[stage] = e.diag.message_primary
            if stage == "parser":
                break
    result[k] = z
    print(k, z)
Path("results/age.json").write_text(json.dumps(result, indent=1, ensure_ascii=False) + "\n")
for stage in ["parser", "legacy_binder"]:
    print(stage, sum(v.get(stage) == "ok" for v in result.values()))
