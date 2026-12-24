"""Private PG18 only. Python is an independent oracle, not a server dependency for parsing."""

import json, os, sys, hashlib
from pathlib import Path
import psycopg2

sys.path.insert(0, "../../cypher")
from parser import Parser

assert __debug__
db = psycopg2.connect("")
db.autocommit = True
c = db.cursor()


def val(q, args=()):
    c.execute(q, args)
    return c.fetchone()[0] if c.description else None


assert Path(val("show data_directory")) == Path(os.environ["PGDATA"])
assert Path(os.environ["PGHOST"]).parent == Path.cwd() / "build"
val(
    "create extension pgadj;set statement_timeout='15s'"
)


def get(q):
    raw = val("select pgadj._cypher_ir(%s)", (q,))
    return json.loads(raw, object_hook=lambda x: tuple(x["#"]) if "#" in x else x)


def tree(q):
    return val("select pgadj.cypher_ast(%s)", (q,))


def mismatch(a, b, path=""):
    if type(a) != type(b):
        return (path, type(a), type(b), str(a)[:80], str(b)[:80])
    if isinstance(a, (list, tuple, dict)):
        if len(a) != len(b):
            return (path, len(a), len(b), str(a)[:80], str(b)[:80])
        for i in a if isinstance(a, dict) else range(len(a)):
            if isinstance(b, dict) and i not in b:
                return (path, "key", i)
            if d := mismatch(a[i], b[i], path + "/" + str(i)):
                return d
    elif a != b:
        return (path, a, b)


def save(name, data):
    Path("results/" + name + ".json").write_text(json.dumps(data, indent=1, ensure_ascii=False) + "\n")


templates = {p.stem: p.read_text() for p in sorted(Path("../h/queries").glob("*.cypher"))}
known = {"IC1", "IC12", "IC13", "IC14", "G11"}
assert len(templates) == 33
evidence = {}
for group, items in (("J1", sorted(templates.keys() - known)), ("J2", sorted(known))):
    for k in items:
        q = templates[k]
        try:
            expected = Parser(q).query()
            got = get(q)
            if d := mismatch(expected, got):
                print("DIFF", k, d)
                Path("build/" + k + ".txt").write_text(repr(expected) + "\n" + repr(got))
                continue
            assert tree(q) == json.loads(json.dumps(expected))
            evidence[k] = dict(stage=group, ast=got, sha256=hashlib.sha256(q.encode()).hexdigest())
        except psycopg2.Error as ex:
            print("FAIL", k, ex.pgcode, ex.diag.message_primary)
    print(group, sum(r["stage"] == group for r in evidence.values()), len(items))
assert len(evidence) == 33
save("trees", evidence)

# Additional input variants and refusals, independent of stored query names.
extra = [
    "MATCH path=SHORTESTPATH((a)-[:X*..4]->(z)) RETURN length(path)",
    "MATCH p=allShortestPaths((a)<-[:X*0..]-(b)) RETURN p",
    "MATCH (u)-[:X|Y|Z*2..5]-(v) RETURN v",
    "MATCH (u)-[r:X*3]->(v) RETURN r",
    "MATCH (u)<-[:Y]-(v) RETURN v",
    "MATCH (u)-[:X*]-(v) RETURN v",
    "RETURN [x IN [1,2] WHERE x>1 | x+1] AS xs",
    "RETURN any(x IN [1, 2] WHERE x=1)",
    "RETURN reduce(n=0,x IN [1,2,3] | n+x)",
    "RETURN [(n:Person)-[:X]->(m) WHERE n.id=m.id | m.id]",
    "RETURN CASE WHEN $x IS NULL THEN 2 ELSE 1 END",
    "RETURN '张三' AS label, 8796093022357 AS id",
    "MATCH (n:Person {id:$id}) /* q */ RETURN n.id AS myId;",
    "RETURN EXISTS {MATCH (s)-[:A]-(d)} AS found",
]
for q in extra:
    assert not (d := mismatch(Parser(q).query(), get(q))), (q, d)
assert tree("MATCH (a)-[:A|:B]->(b) RETURN b") == tree("MATCH (a)-[:A|B]->(b) RETURN b")
assert tree("MATCH (p:Person) RETURN p.id") == tree("MATCH (p:`Person`) RETURN p.`id`")
bad = [
    "MATCH p=differentPath((a)-->(b)) RETURN p",
    "MATCH (a)-[:X*4..1]->(b) RETURN b",
    "MATCH (a)-[:X|]->(b) RETURN b",
    "MATCH (a {id:1,id:2}) RETURN a",
    "MATCH (p) SET p.x=1 RETURN p",
    "MATCH (p) DELETE p",
    "CREATE (:X)",
    "RETURN 1; RETURN 2",
    "RETURN 1 UNION RETURN 2",
    "RETURN pg_catalog.pg_sleep(1)",
    "RETURN EXISTS {MATCH (a)-[:X]->(b) WHERE b.x=1}",
    "EXPLAIN MATCH (p) RETURN p",
    "RETURN `a#b`",
    "RETURN " + "v" * 64,
    "RETURN 1" + " " * 65536,
    "MATCH (x RETURN x",
    "RETURN $",
    "",
]
errors = {}
for q in bad:
    try:
        tree(q)
    except psycopg2.Error as ex:
        assert ex.pgcode in ("42601", "42602", "42622", "0A000", "22023", "54000"), (q[:60], ex.pgcode, ex)
        errors[q[:80]] = dict(code=ex.pgcode, message=ex.diag.message_primary[:120])
    else:
        raise AssertionError(q[:80])
assert len(errors) == len(bad)
# Inspect function language, installed runtime source, and actual backend calls.
assert not val("select exists(select from pg_language where lanname='plpython3u')")
val("create extension plpython3u;create extension pgadj_cypher")
runtime = val("select prosrc from pg_proc where oid='pgadj.cypher(text,text,jsonb)'::regprocedure")
assert "class Parser" not in runtime and "Parser(query)" not in runtime and "pgadj._bound_program" in runtime
assert (
    val(
        "select lanname from pg_proc p join pg_language l on l.oid=p.prolang where p.oid='pgadj._cypher_ir(text)'::regprocedure"
    )
    == "c"
)
assert not val("select exists(select from pg_extension where extname='age')")
assert tree("RETURN 1")
val("set pgadj.enable_vm=on;set pgadj.dense_layout=direct")
val("""create table people(vid bigint primary key,label_id int not null,id bigint,firstname text,lastname text,created bigint);
       create table links(eid bigint primary key,src bigint not null,dst bigint not null,type_id int not null,since bigint);
       insert into people values(1,7,101,'Lei','Li',1),(2,7,105,'Lin','Chen',2);
       insert into links values(1,1,2,17,2025)""")
val("vacuum(freeze,analyze) people")
val("vacuum(freeze,analyze) links")
val(
    """select pgadj.create_graph_index('demo','people','links','C32',17,'since','created',ARRAY['id','firstname','lastname'])"""
)
val("""select pgadj.bind_cypher('demo','{"labels":{"Person":7},"properties":{"id":"id","firstName":"firstname"},
       "relationships":{"KNOWS":[{"id":17,"property":"since"}]}}')""")
query = "MATCH (p:Person {id:$id})-[e:KNOWS]-(f) RETURN f.firstName AS name,e.since AS since"
val("begin; set local track_functions='all'")


def calls():
    return val(
        "select coalesce(sum(calls),0)::int from pg_stat_xact_user_functions where funcid='pgadj._bind_native(text,jsonb,jsonb,boolean)'::regprocedure"
    )


trace = [calls()]
for fun in ("cypher_plan", "cypher", "cypher_rows"):
    stmt = "select * from pgadj." + fun + "('demo',%s,%s)"
    if fun == "cypher_rows":
        stmt += " as t(name text,since bigint)"
    for i, id in enumerate([101, 105]):
        result = val(stmt, (query, json.dumps({"id": id})))
        if fun == "cypher_plan":
            assert result["frontend"] == "pgadj-age-c" and result["parsed_now"] == (i == 0)
            assert result["cache_hit"] == (i == 1) and "pgadj.expand_project" in result["sql"]
        else:
            name = ["Lin", "Lei"][i]
            assert result == (dict(name=name, since=2025) if fun == "cypher" else name)
        trace.append(calls())
assert trace == [0, 1, 1, 2, 2, 3, 3], trace
val("commit")
# Backticks are accepted by the native lexer only, exercising the live execution path.
quoted = query.replace("Person", "`Person`").replace("f.firstName", "f.`firstName`")
assert val("select * from pgadj.cypher('demo',%s,%s)", (quoted, '{"id":101}')) == dict(
    name="Lin", since=2025
)
print("J3", trace, "variants", len(extra) + 2, "refusals", len(errors))
save(
    "acceptance",
    dict(
        trace=trace,
        frontend="pgadj-age-c",
        python_parser_in_extension=False,
        ast_before_installing_plpython=True,
        variants=extra,
        quoted=quoted,
        errors=errors,
    ),
)
