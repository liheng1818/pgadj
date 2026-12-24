"""J4 A–E scope, binding and native plan gates in a private PG18 instance."""

import json, os, sys
from pathlib import Path
import psycopg2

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

# Inspect function language, installed runtime source, and actual backend calls.
assert not val("select exists(select from pg_language where lanname='plpython3u')")
val("create extension plpython3u;create extension pgadj_cypher")
runtime = val("select prosrc from pg_proc where oid='pgadj.cypher(text,text,jsonb)'::regprocedure")
assert "pgadj._bound_program" in runtime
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

passed = {s: [] for s in "ABCDE"}


def bind(q, args=None):
    r = val("select pgadj.cypher_bound('demo',%s,%s)", (q,json.dumps(args or {})))
    assert r["bound"]["binder"] == "age-pgadj-c"
    assert val("select pgadj.cypher_ast(%s)", (q,)) == r["tree"]
    return r["bound"]["events"]


def negative(phase,q,why,args=None):
    try:
        bind(q,args)
    except psycopg2.Error as e:
        assert e.pgcode=="22023" and why in e.diag.message_primary, (q,e)
        passed[phase].append(why)
    else:
        raise AssertionError(q)


def ok(phase,check,name):
    assert check,name
    passed[phase].append(name)


a = bind("MATCH (p:Person) RETURN EXISTS { MATCH (p)-[:KNOWS]-(f) } AS x")
ok("A",any(e.get("slot")==1 and e["op"]=="use" for e in a),"correlation")
negative("A","MATCH (p:Person) WITH p AS f RETURN p.id","unbound variable")
negative("A","MATCH (p:Person) RETURN EXISTS { MATCH (p)-[:KNOWS]-(f) } AS x,f.id","unbound variable")
negative("A","RETURN 1 AS x,2 AS x","duplicate variable")
ok("A",bind("MATCH (p:Person) WITH p AS a RETURN a.id")[-1]["columns"]==["id"],"alias")
a=bind("MATCH (p:Person) OPTIONAL MATCH (p)-[r:KNOWS]->(q) RETURN p.id,q.id AS target")
ok("B",{e["name"]:e["nullable"] for e in a if e["op"]=="slot" and e["clause"]<3}==
    {"p":False,"r":True,"q":True},"optional only extends")
negative("B","UNWIND [1] AS x MATCH (x) RETURN x","not a vertex")
negative("B","MATCH (a)-[a:KNOWS]-(b) RETURN b.id","relationship variable")
ok("B",bind("UNWIND [1,2] AS x WITH x WHERE x>0 RETURN x")[-1]["columns"]==["x"],"unwind")
a=bind(query,{"id":101})
props={e["key"]:e for e in a if e["op"]=="property"}
ok("C",props["firstName"]["attnum"]==4 and props["firstName"]["inline_candidate"] and
   props["since"]["attnum"]==5 and props["since"]["type_oid"]==20 and props["since"]["relation"]=="edge","bound columns")
ok("C",any(e.get("type_id")==17 and e.get("direction")=="BOTH" for e in a),"type id")
negative("C","MATCH (n:Other) RETURN n.id","unknown vertex label")
negative("C","MATCH (n)-[:BAD]->(z) RETURN n.id","unknown relationship")
negative("C","MATCH (n:Person) RETURN n.age","unknown vertex property")
negative("C","MATCH (n)-[r:KNOWS]->(z) RETURN r.age","unknown relationship property")
a=bind("MATCH (p:Person) RETURN p.id AS k, count(*) AS n")
ok("D",a[-1]["aggregate"] and a[-1]["keys"]==[1],"group by")
negative("D","MATCH (p:Person) WHERE count(*)>0 RETURN p.id","aggregate in invalid context")
negative("D","RETURN count(sum(1)) AS n","aggregate in invalid context")
negative("D","MATCH (p:Person) WHERE p.id RETURN p.id","expects boolean")
negative("D","RETURN unknownfn(1) AS n","unsupported function")
negative("D",query,"missing parameter")
negative("D",query,"expects number",{"id":"101"})
negative("D","RETURN 1+true AS x","expects number")
a=bind("MATCH path=shortestPath((a:Person)-[:KNOWS*1..5]-(b)) RETURN length(path)")
ok("E",any(e.get("min")==1 and e.get("max")==5 and e["selector"]=="shortestpath" for e in a),"path selector")
def plan(i):
    return val("select pgadj.cypher_plan('demo',%s,%s)",(query,json.dumps({"id":i})))
first=plan(101)
second=plan(105)
ok("E",first["bound_now"] and second["cache_hit"] and first["bound"]==second["bound"] and
   "pgadj.expand_project" in first["sql"],"native plan reuse")
ok("E",val("select pgadj.cypher('demo',%s,%s)",(query,'{"id":105}'))==dict(name="Lei",since=2025),"execution")
val("""select pgadj.bind_cypher('demo','{"labels":{"Person":7},"properties":{"id":"id","firstName":"lastname"},
       "relationships":{"KNOWS":[{"id":17,"property":"since"}]}}')""")
again=plan(101)
ok("E",again["revision"]>first["revision"] and again["bound_now"] and
   val("select pgadj.cypher('demo',%s,%s)",(query,'{"id":101}'))==dict(name="Chen",since=2025),"rebind")
print({k:len(v) for k,v in passed.items()})

here=Path.cwd()
sys.path.insert(0,str(here.parent/"i"))
os.chdir("../i")
from check import templates,params
os.chdir(here)
ddl=Path("../i/load.py").read_text().split('"""create table vertex(')[1].split('"""')[0]
val("create table vertex("+ddl)
val("create table e(src bigint,dst bigint,eid bigint,type_id int,ts bigint)")
cfg=json.loads(Path("../../cypher/snb.sql").read_text().split("$model$")[1])
cfg.update(snb=[9892,39,142],include=["id","fn","ln"],cover=5*65536+1,vertex_attr=3,
            v=val("select 'vertex'::regclass::oid"),e=val("select 'e'::regclass::oid"),graph=2,generation=1,revision=1)
def compiler(folder):
    ns={"__name__":"pgadj_cypher"}
    shared=Path("../../cypher")
    paths=[shared/"bind.py",shared/"batch.py"]+[folder/(k+".py") for k in ("planner","runtime","snb")]
    exec("\n".join(p.read_text() for p in paths),ns)
    return ns["compile_snb"]
old=compiler(Path("reference"))
new=compiler(Path("../../cypher"))
checked=[]
for k,q in templates.items():
    try:
        for i in range(5):
            x=params(k,i)
            raw=val("select pgadj._bind_native(%s,%s,%s,true)",(q,json.dumps(cfg),x))
            d=json.loads(raw,object_hook=lambda o:tuple(o["#"]) if "#" in o else o)
            args=(d["tree"],json.loads(x),cfg["snb"])
            assert old(*args)==new(*args,d["bound"]), (k,i)
            checked.append([k,i])
    except Exception as error:
        print(k,error)
        raise
print("SNB compiler pairs",len(checked))
Path("results/acceptance.json").write_text(json.dumps(dict(stages=passed,compilers=checked),indent=2)+"\n")
