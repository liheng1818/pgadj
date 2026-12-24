"""Compare equal typed results. Only test clients use Python on the J5 path."""
import hashlib
import itertools
import json
import os
from pathlib import Path
import random
import time
import psycopg2

assert __debug__
db=psycopg2.connect("")
db.autocommit=True
c=db.cursor()


def run(sql):
    c.execute(sql)
    return c.fetchall() if c.description else []


def one(sql):
    return run(sql)[0][0]


assert Path(one("show data_directory"))==Path(os.environ["PGDATA"])
run("load 'pgadj'; set jit=off; set max_parallel_workers_per_gather=0; set work_mem='32MB';"
    "set statement_timeout='10s'; set pgadj.enable_vm=on; set pgadj.dense_layout=direct;"
    "set plan_cache_mode=auto; set search_path=pg_catalog,public,pg_temp")
settings={k:one("show "+k) for k in ("server_version","jit","shared_buffers","work_mem","fsync",
                                     "plan_cache_mode","max_parallel_workers_per_gather")}
cases=json.loads(Path("../i/cases.json").read_text())
neo=json.loads(Path("../i/neo-answers.json").read_text())
people=[p["personIdSQ1"] for p in cases["IS1"]]
messages=[p["messageIdContent"] for p in cases["IS4"]]
comments=[r[0] for r in run("select id from vertex where label_id=3 order by vid limit 5")]
images=[r[0] for r in run("select id from vertex where label_id=2 and image is not null order by vid limit 5")]
missing=[(2**63-1)-i for i in range(5)]
caseset={}


def case(name,text,cols,sql,keys,param="id"):
    assert len(keys)==len(set(keys))==5
    caseset[name]=dict(cypher=text,cols=cols,sql=sql,keys=keys,param=param)


case("IS4",Path("../h/queries/IS4.cypher").read_text(),
     "ts bigint,body text","select ts,coalesce(content,image) from vertex where label_id in (2,3) and id=$1",messages,"messageId")
case("ID","MATCH (p:Person {id:$id}) RETURN p.id AS externalId",
     "uid bigint","select id from vertex where label_id=1 and id=$1",people)
case("Names","MATCH (p:Person {id:$id}) RETURN p.firstName AS firstName,p.lastName AS lastName",
     "fn text,ln text","select fn,ln from vertex where label_id=1 and id=$1",people)
case("Profile","MATCH (p:Person {id:$id}) RETURN p.firstName AS firstName,p.lastName AS lastName,"
     "p.birthday AS birthday,p.creationDate AS creationDate,p.locationIP AS ip,p.browserUsed AS browser,p.gender AS gender",
     "fn text,ln text,birth bigint,ts bigint,ip text,browser text,gender text",
     "select fn,ln,birthday,ts,ip,browser,gender from vertex where label_id=1 and id=$1",people)
case("Where","MATCH (p:Person) WHERE p.id=$id RETURN p.firstName AS firstName",
     "fn text","select fn from vertex where label_id=1 and id=$1",people)
case("Miss","MATCH (p:Person {id:$id}) RETURN p.lastName AS lastName",
     "ln text","select ln from vertex where label_id=1 and id=$1",missing)
case("Comment","MATCH (n:Comment {id:$id}) RETURN n.creationDate AS created,n.content AS body",
     "ts bigint,body text","select ts,content from vertex where label_id=3 and id=$1",comments)
case("Image","MATCH (p:Post {id:$id}) RETURN coalesce(p.content,p.imageFile) AS preview",
     "body text","select coalesce(content,image) from vertex where label_id=2 and id=$1",images)
keys=[(k,i) for k in caseset for i in range(5)]
sides=["J4","J5","SQL"]


def statements(k,i,prepared=False,suffix=""):
    item=caseset[k]
    cy="$cy$"+item["cypher"]+suffix+"$cy$"
    cols=item["cols"]
    arg=item["keys"][i]
    old="$1" if prepared else "'"+json.dumps({item["param"]:arg},separators=(",",":"))+"'::jsonb"
    key="$1" if prepared else str(arg)
    return [f"select * from pgadj.cypher_rows('sfadj',{cy},{old}) as t({cols})",
            f"select * from pgadj.cypher_native('sfadj',{cy},{key}) as t({cols})",
            item["sql"].replace("$1",key)+suffix]


def prepared_calls(k,i,override=None):
    arg=caseset[k]["keys"][i] if override is None else override
    old=json.dumps({caseset[k]["param"]:arg},separators=(",",":"))
    return [f"execute p{side}_{k}({v})" for side,v in enumerate(["'"+old+"'",arg,arg])]


def hashed(data):
    return hashlib.sha256(json.dumps(data,separators=(",",":"),ensure_ascii=False).encode()).hexdigest()


def nodes(plan):
    yield plan
    for child in plan.get("Plans",[]):
        yield from nodes(child)


def explain(sql):
    return one("explain (analyze,timing off,buffers,format json) "+sql)[0]


expected={}
diag={}
preflight={}
for k,item in caseset.items():
    for side,text in enumerate(statements(k,0,True)):
        typ="jsonb" if side==0 else "bigint"
        run(f"prepare p{side}_{k}({typ}) as "+text)
    for i in range(5):
        direct=statements(k,i)
        truth=run(direct[2])
        assert len(truth)==(0 if k=="Miss" else 1),(k,i)
        if k=="IS4":
            assert [list(row[::-1]) for row in truth]==neo[k+"-"+str(i)]
        expected[k,i]=truth
        for text in direct+prepared_calls(k,i):
            assert run(text)==truth,(k,i,text)
        plans=[explain(s) for s in direct]
        j5=list(nodes(plans[1]["Plan"]))
        assert all(n["Node Type"] not in ("Function Scan","Custom Scan","Nested Loop","Hash Join","Merge Join")
                   for n in j5), (k,i,plans[1])
        assert any(n.get("Index Name")=="vertex_lookup" for n in j5),(k,i,plans[1])
        assert any("One-Time Filter" in n for n in j5)
        assert any(n.get("Function Name")=="cypher_rows" for n in nodes(plans[0]["Plan"]))
        preflight[f"{k}-{i}"]=dict(result=hashed(truth),plans=plans)
    c.execute("select pgadj.cypher_plan('sfadj',%s,%s,false)",
              (item["cypher"],json.dumps({item["param"]:item["keys"][0]})))
    old=c.fetchone()[0]
    assert old["binder"]=="age-pgadj-c"
    diag[k]=old["sql"]
    print("PASS",k)
Path("results/plans.json").write_text(json.dumps(preflight,indent=1)+"\n")
out=dict(cases=caseset,settings=settings,j4_sql=diag,sides=sides,warm=6,formal=30,
         times={},ids={k:[hashed(expected[k,i]) for i in range(5)] for k in caseset})
# Separate the modes. Within each mode rotate all six permutations equally
# for each individual input, shuffling the 40 pairs in each round.
perms=list(itertools.permutations(range(3)))
for mode in ["prepared","repeat","new"]:
    trials=[]
    for j in range(out["warm"]+out["formal"]):
        trials.append([])
        order=keys.copy()
        random.Random(7100+j).shuffle(order)
        for k,i in order:
            suffix=f"\n/* new point {j}-{i} */" if mode=="new" else ""
            text=prepared_calls(k,i) if mode=="prepared" else statements(k,i,suffix=suffix)
            timing=[0]*3
            perm=(keys.index((k,i))+j)%6
            for side in perms[perm]:
                sql=text[side]
                start=time.perf_counter_ns()
                c.execute(sql)
                got=c.fetchall()
                timing[side]=time.perf_counter_ns()-start
                assert got==expected[k,i],(mode,j,k,i,side,got)
            trials[-1].append([k,i,perm,*timing])
    out["times"][mode]=trials
    print("validated",mode,len(trials)*len(keys)*3)
out["usage"]=run("select name,generic_plans,custom_plans from pg_prepared_statements where name like 'p%\\_%' order by name")
Path("results/samples.json").write_text(json.dumps(out,ensure_ascii=False)+"\n")

# Stress a different parameter distribution without changing the main suite.
# Warm every sampled key once and rotate all six permutations across it.
rng=random.Random(90317)
def pick(label,n):
    low,high,count=run(f"select min(vid),max(vid),count(*) from vertex where label_id={label}")[0]
    assert high-low+1==count
    vids=rng.sample(range(low,high+1),n)
    c.execute("select id from vertex where vid=any(%s::bigint[]) order by vid",(vids,))
    vals=[x[0] for x in c.fetchall()]
    assert len(vals)==len(set(vals))==n
    return vals

extra={"Profile":pick(1,512),"IS4":pick(2,256)+pick(3,256)}
assert all(len(set(v))==512 for v in extra.values())
rotating=[(k,key) for k,vals in extra.items() for key in vals]
indexes={pair:i for i,pair in enumerate(rotating)}
series=[]
for j in range(7):
    trials=[]
    rng.shuffle(rotating)
    for k,key in rotating:
        texts=prepared_calls(k,0,key)
        perm=(indexes[k,key]+j)%6
        times=[0]*3
        result=[None]*3
        for side in perms[perm]:
            text=texts[side]
            start=time.perf_counter_ns()
            c.execute(text)
            result[side]=c.fetchall()
            times[side]=time.perf_counter_ns()-start
        assert result[0]==result[1]==result[2] and len(result[2])==1,(k,key)
        trials.append([k,key,perm,*times])
    series.append(trials)
print("validated",len(series)*len(rotating)*3,"rotating requests")
Path("results/rotating.json").write_text(json.dumps(dict(warm=1,formal=6,times=series))+"\n")
db.close()
