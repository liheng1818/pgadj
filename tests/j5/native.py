"""Only the core extension is installed. Assert real PostgreSQL plans and results."""
from common import *
import json

demo()
passed={k:[] for k in "ABCD"}


def check(phase,name,ok):
    assert ok, (phase,name)
    passed[phase].append(name)


def reject(phase,name,sql,codes=("22023","0A000","42601")):
    try:
        rows(sql)
    except psycopg2.Error as ex:
        assert ex.pgcode in codes,(name,ex.pgcode,ex)
        passed[phase].append(name)
    else:
        raise AssertionError(("accepted invalid",name))


literal=native("MATCH (p:Person {id:101}) RETURN p.firstName")
check("A","core only",val("select count(*) from pg_extension where extname in ('age','pgadj_cypher','plpython3u')")==0)
check("A","literal lookup",rows(literal)==[("Lei",)])
check("A","CTE nesting",rows("with one as ("+literal+") select upper(name) from one")==[("LEI",)])
check("A","subquery nesting",val("select count(*) from ("+literal+") l")==1)
rows("create schema other; create function other.cypher_native(text,text) returns setof record language sql as 'select 42'")
check("A","foreign marker ignored",val("select * from other.cypher_native('x','y') as x(n integer)")==42)
reject("A","query text must be constant","prepare dyn(text) as select * from pgadj.cypher_native('demo',$1) as r(x text)")
reject("A","wrong output type",native("MATCH (p:Person {id:101}) RETURN p.id"),("42804",))
reject("A","wrong column count",native("MATCH (p:Person {id:101}) RETURN p.id,p.firstName"))
check("B","bigint literal and null fallback",
      rows(native("MATCH (p:Person) WHERE p.id=4398046511333 RETURN coalesce(p.firstName,p.lastName) AS name"))==[("Long",)])
check("B","null property",rows(native("MATCH (p:Person {id:4398046511333}) RETURN p.firstName"))==[(None,)])
check("B","unicode and zero",val(native("MATCH (p:Person {id:0}) RETURN p.firstName"))=="张三")
check("B","map and WHERE",rows(native("MATCH (p:Person {id:101}) WHERE p.active=true RETURN p.firstName"))==[("Lei",)])
check("B","typed boolean",rows(native("MATCH (p:Person {id:105}) RETURN p.active","flag boolean"))==[(False,)])
check("B","multi-column and alias",rows(native("MATCH (p:Person) WHERE 101=p.id RETURN p.id AS userId,p.lastName AS family","uid bigint,family text"))==[(101,"Li")])
check("B","extra filter mismatch",not rows(native("MATCH (p:Person {id:101, firstName:'other'}) RETURN p.firstName")))
check("B","map duplicate id across labels",val(native("MATCH (n:Company {id:101}) RETURN n.name"))=="Company")
check("B","label union",sorted(rows(native("MATCH (p:Entity {id:101}) RETURN p.name")))==[("Company",),("Lei",)])
check("B","WHERE AND",val(native("MATCH (p:Person) WHERE p.id=101 AND p.active=true RETURN p.firstName"))=="Lei")
register("demo","ByName",[7],dict(key="fn",family="ln"),"key")
check("B","text parameter",val(native("MATCH (n:ByName {key:$key}) RETURN n.family",value="'Lei'::text"))=="Li")
for name,q in [
    ("unbound variable","MATCH (p:Person {id:101}) RETURN a.firstName"),
    ("unknown label","MATCH (p:Alien {id:1}) RETURN p.fn"),
    ("no key","MATCH (p:Person) RETURN p.firstName"),
    ("path rejected","MATCH (p:Person {id:101})-[:KNOWS]->(b) RETURN b.firstName"),
    ("unsupported expression","MATCH (p:Person {id:101}) RETURN upper(p.firstName)"),
    ("unmapped property","MATCH (p:Person {id:101}) RETURN p.fn"),
    ("hidden column","MATCH (p:Person {id:101}) RETURN p.ctid"),
    ("duplicate key","MATCH (p:Person {id:101,id:105}) RETURN p.firstName"),
    ("mismatched type","MATCH (p:Person {id:'101'}) RETURN p.firstName"),
    ("missing param","MATCH (p:Person {id:$id}) RETURN p.firstName"),
    ("write","CREATE (p:Person) RETURN p.firstName"),
    ("multiple statements","MATCH (p:Person {id:101}) RETURN p.firstName; DELETE p"),
    ("disjunction","MATCH (p:Person) WHERE p.id=101 OR p.id=105 RETURN p.firstName"),
]:
    reject("C",name,native(q))
reject("C","duplicate result name",native("MATCH (p:Person {id:101}) RETURN p.firstName AS a,p.lastName AS a","x text,y text"))
reject("C","two parameters",native("MATCH (p:Person {id:$x}) WHERE p.id=$y RETURN p.firstName",value="101"))
reject("C","unknown graph",native("MATCH (p:Person {id:101}) RETURN p.firstName",g="missing"))
arg=native("MATCH (p:Person {id:$id}) RETURN p.firstName AS name",value="$1")
check("D","explicit bigint cast",val(arg.replace("$1","101::bigint"))=="Lei")
check("D","scalar SQL subquery",val("select ("+literal+")")=="Lei")
reject("D","external expression rejected",arg.replace("$1","nextval('pgadj.ids')"))
rows("create role j5_reader;grant usage on schema pgadj to j5_reader;"
     "grant execute on function pgadj.cypher_native(text,text) to j5_reader;"
     "grant select on people to j5_reader;set role j5_reader")
reject("D","non-admin rejected despite marker grant",literal,("42501",))
rows("reset role")
with psycopg2.connect("") as fresh:
    with fresh.cursor() as alt:
        alt.execute("load 'pgadj'")
        alt.execute(literal)
        check("D","fresh connection hook",alt.fetchall()==[("Lei",)])
rows("SET plan_cache_mode=force_generic_plan; PREPARE person(bigint) AS "+arg)
check("D","parameter changes",rows("EXECUTE person(105)")==[("Lin",)] and rows("EXECUTE person(101)")==[("Lei",)])
check("D","null and missing key",not rows("EXECUTE person(null)") and not rows("EXECUTE person(-99)"))
rows("set search_path=pg_catalog;create temporary table people(vid bigint,label_id int,id bigint,fn text)")
check("D","schema shadow ignored",val(literal)=="Lei")
rows("reset search_path")
plan="\n".join(x[0] for x in rows("EXPLAIN (VERBOSE,COSTS OFF) EXECUTE person(101)"))
check("D","native table plan", "people" in plan and "Function Scan" not in plan and "$1" in plan and "One-Time Filter" in plan)
rows("begin;delete from pgadj.vertex_model where label='Person'")
reject("D","stale model","EXECUTE person(105)",("55000",))
rows("rollback")
check("D","rollback restores binding",val("EXECUTE person(105)")=="Lin")
rows("delete from pgadj.vertex_model where label='Person'")
register("demo","Person",[7],dict(id="id",firstName="ln"))
reject("D","replaced mapping","EXECUTE person(101)",("55000",))
check("D","new plan new mapping",val(literal)=="Li")
rows("deallocate person;prepare person(bigint) as "+arg)
check("D","fresh prepare",val("execute person(101)")=="Li")
rows("select pgadj.rebuild_graph('demo')")
reject("D","graph replacement","EXECUTE person(101)",("55000","22023"))
check("D","binding removed on rebuild",val("select count(*) from pgadj.vertex_model")==0)
check("D","no server Python",not val("select exists(select from pg_language where lanname='plpython3u')"))
print({k:len(v) for k,v in passed.items()})
Path("results/native.json").write_text(json.dumps(dict(tests=passed,plan=plan),ensure_ascii=False,indent=2)+"\n")
