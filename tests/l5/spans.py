"""Cross-separator changes, sibling redistribution and versioned branch order."""
from driver import *
assert __debug__
run("set statement_timeout='60s'")
other=psycopg2.connect('')
x=other.cursor()
x.execute("begin isolation level repeatable read")
def check(cur,vid=1,d='OUT'):
    cur.execute("select eid,neighbor,visible_tid from pgadj.expand('supply',%s,%s) order by eid",(vid,d))
    r=cur.fetchall()
    where="dst,ctid from flows where src" if d=='OUT' else "src,ctid from flows where dst"
    cur.execute("select eid,"+where+"=%s order by eid",(vid,))
    assert r==cur.fetchall(),(vid,d)
    cur.execute("select pgadj.dense_info('supply',%s,%s)",(vid,37 if vid==1 else 23))
    return r
def change(op,ids,cap):
    s=run("select pgadj.mutate('supply',%s,%s::bigint[],'val','88')",(op,ids))[0][0]
    assert s['changed']==len(ids) and s['scanned_arcs']<cap,s
    print(op,s)
a=check(x)
b=check(x,10002,'IN')
change('eset',[1,5001,9900],2000)
change('eset',[20002,25001,29900],2000)
change('edelete',list(range(281,602)),4000)
change('edelete',list(range(22900,23420)),5000)
assert len(check(c))==19679 and len(check(c,10002,'IN'))==9480
assert check(x)==a and check(x,10002,'IN')==b
other.close()
print("PASS range delete, packed IN / ordinary OUT, redistribution, RR old roots")
run("create temp table changes(like flows);insert into changes select 60000+i,1,i,37,i from generate_series(2,890,3)i")
added=run("select pgadj.mutate('supply','einsert',null,null,null,'changes')")[0][0]
assert added['scanned_arcs']<5000,added
assert len(check(c))==19679+added['changed']
print("PASS cross-leaf inserts",added)
