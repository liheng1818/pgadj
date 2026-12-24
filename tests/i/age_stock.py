"""Drive the upstream AGE syntax rules in an empty private PG instance."""

import psycopg2, os, json
from pathlib import Path
from check import templates

db = psycopg2.connect("")
db.autocommit = True
c = db.cursor()
c.execute("show data_directory")
root = Path(os.environ["PGHOST"])
assert Path(c.fetchone()[0]) == root / "data" and root.parent == Path.cwd() / "build"
c.execute(
    "create function pg_temp.stock(text) returns jsonb as %s,'pgadj_parse' language c strict",
    (str(root / "stock.so"),),
)
result = {}
for k, t in templates.items():
    try:
        c.execute("select pg_temp.stock(%s)", (t,))
        ast = c.fetchone()[0]
        result[k] = dict(parser="ok", clauses=len(ast))
        if k == "G3":
            result[k]["diagnostic_ast"] = ast
    except psycopg2.errors.SyntaxError as e:
        result[k] = dict(parser=e.diag.message_primary, code=e.pgcode)
        print(k, result[k])
print(sum(r["parser"] == "ok" for r in result.values()), "parsed")
Path("results/age-stock.json").write_text(json.dumps(result, indent=1) + "\n")
db.close()
