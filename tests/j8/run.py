"""Client only. No SQL generation from Cypher, no server-side Python.
Queries, parameter sets and the independent reference live under tests/i and h."""
import sys,os,time,gzip,random,json,hashlib
from pathlib import Path
from psycopg2.extras import register_composite
from check import connect,templates,params,digest,ref,canonical
assert __debug__
db,c=connect()
c.execute("load 'pgadj';set temp_tablespaces='';set statement_timeout='120s';set pgadj.enable_vm=on;set pgadj.dense_layout=direct")
c.execute("select extname from pg_extension order by 1")
assert c.fetchall()==[('pgadj',),('plpgsql',)]
register_composite('pgadj.text_int_text',db)
keys=['IS'+str(i) for i in range(1,8)]+['IC'+str(i) for i in range(1,15)]
layout=dict(zip(keys,'ttittiti itiiitt itti it itt ititt itiittb itiiitttlltcc ittiti ittiii ti ti ti ittiitib ittiit ittiti ittitt ittti ittli i ad'.split()))
types=dict(i='bigint',t='text',b='boolean',l='text[]',c='pgadj.text_int_text[]',a='bigint[]',d='float8')
def stmt(k,template=None):
    cols=','.join(f'c{j} {types[t]}' for j,t in enumerate(layout[k]))
    return ("select * from pgadj.cypher_native('sfadj',$cy$"+(template or templates[k])+
            "$cy$,$1,$2,$3,$4) as res("+cols+")")
def prep(k):
    c.execute(f'prepare q{k}(text[],bigint[],text[],text[]) as '+stmt(k))
def args(k,i):
    p=json.loads(params(k,i))
    ns=[n for n in p if isinstance(p[n],int)]
    ts=[n for n in p if isinstance(p[n],str)]
    return ns,[p[x] for x in ns],ts,[p[x] for x in ts]
def ex(k,i,plan=False):
    a=args(k,i)
    sql=('explain (analyze,format json,timing off,buffers) ' if plan else '')+f'execute q{k}(%s,%s,%s,%s)'
    t=time.perf_counter_ns()
    c.execute(sql,a)
    if plan:
        top=c.fetchone()[0][0]
        p=top['Plan']
        assert p['Node Type']=='Custom Scan' and p['Custom Plan Provider']=='GraphExpandPipeline'
        return top
    rows=[list(r) for r in c.fetchall()]
    ns=time.perf_counter_ns()-t
    ans=canonical(k,rows)
    h=digest(ans)
    expected=ref[f'{k}-{i}']
    if h!=digest(expected):
        print('MISMATCH',k,i,len(ans),len(expected))
        for j in range(max(len(ans),len(expected))):
            x=ans[j] if j<len(ans) else None
            y=expected[j] if j<len(expected) else None
            if digest(x)!=digest(y):
                print('row',j,str(x)[:490],str(y)[:490]);break
        raise AssertionError((k,i,h))
    return [k,i,ns,h,len(rows)]
def main():
    mode=sys.argv[1]
    qs=sys.argv[2:] or keys
    for k in qs:prep(k)
    failures=[]
    for k in qs:
        for i in range(1 if mode=='probe' else 5):
            try:
                v=ex(k,i)
                print(k,i,v[-1],round(v[2]/1e6,2),flush=True)
            except Exception as err:
                print("FAIL",k,i,str(err)[:260],flush=True)
                failures.append((k,i))
                if db.closed:raise
                break
    assert not failures,failures
if __name__=='__main__':main()
