"""Updates on the original SF1 persons, comments and KNOWS rows. Run after the 49."""
import hashlib,json,statistics,sys,time
from pathlib import Path
from load import connect

assert __debug__
v=sys.argv[1]
assert v in ('I','J')
db,c=connect()
def run(sql,args=None):
    c.execute(sql,args)
    return c.fetchall() if c.description else []
run("load 'pgadj'; set pgadj.enable_vm=on; set pgadj.dense_layout=direct;set statement_timeout='60s'")
sql="select * from pgadj.cypher('sfadj',%s,%s::jsonb) as t(n bigint)"
result={}
persons=run("select vid,id,birthday,fn from vertex where label_id=1 order by vid limit 45")
comments=run("select vid,id from vertex where label_id=3 order by vid limit 9")
edges=run("""select e.eid,a.id,b.id,e.ts from e join vertex a on a.vid=e.src join vertex b on b.vid=e.dst
 where e.eid between 1 and 4096 and e.type_id=1 order by e.eid limit 9""")
assert len(edges)==9
def measure(name,query,a,verify,expected):
    args=query,json.dumps(a)
    t=time.perf_counter_ns()
    rows=run(sql,args)
    dt=time.perf_counter_ns()-t
    assert rows==[(1,)] and run(*verify)==[(expected,True)],(name,rows,verify)
    result.setdefault(name,[]).append([dt,hashlib.sha256(json.dumps(args).encode()).hexdigest()])
for j in range(9):
    for i,(col,prop) in enumerate(zip(['birthday','ip','ts','fn','ln','content'],
                                       ['birthday','locationIP','creationDate','firstName','lastName','content'])):
        if i<5:
            vid,k,b,fn=persons[j*5+i]
            label='Person'
            value=[b+1,'2001:db8::'+str(j),1600000000000+j,'Q'*len(fn.encode()),'L'*512][i]
        else:
            vid,k=comments[j]
            label='Comment'
            value=hashlib.shake_256(str(j).encode()).hexdigest(6144)
        query="MATCH (p:"+label+" {id:$id}) SET p."+prop+"=$v RETURN count(*)"
        measure("VU"+str(i+1),query,dict(id=k,v=value),
                ("select "+col+",ctid=pgadj.vertex_tid('sfadj',vid) from vertex where vid=%s",(vid,)),value)
    eid,a,b,t=edges[j]
    measure("EU2","MATCH (a:Person {id:$a})-[r:KNOWS]->(b:Person {id:$b}) SET r.creationDate=$v RETURN count(*)",
            dict(a=a,b=b,v=t+1),("""select e.ts,e.ctid=x.visible_tid from e cross join lateral
                 pgadj.expand('sfadj',e.src,'OUT',1) x where e.eid=%s and x.eid=e.eid""",(eid,)),t+1)
for k,rows in result.items():
    print("PASS",k,round(statistics.median(x[0] for x in rows[2:])/1e6,3))
Path('results/updates-'+v+'.json').write_text(json.dumps(result))
db.close()
