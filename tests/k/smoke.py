from supply import *
assert __debug__
def mutate(action,ids,key=None,val=None,stage=None):
    return run("select pgadj.mutate('supply',%s,%s,%s,%s,%s)",(action,ids,key,val,stage))[0][0]
def node(i):
    return run("select pgadj.node('supply',%s)",(i,))[0][0]
def cy(q,cols='x text, y bigint,z bigint'):
    return run("select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x("+cols+")",(q,))
q="MATCH (s:Asset {code:1})-[e:ROUTES]->(t:Asset) RETURN s.title,e.cost,t.code AS k ORDER BY k,e.cost"
print(cy(q))
hot=mutate('vset',[1],'detail','abc')
assert hot['hot']==1 and hot['owners']==0,hot
assert cy('MATCH (s:Asset {code:1}) RETURN s.descr','v text')==[('abc',)]
print('PASS K1',hot)
hot=mutate('eset',[1],'memo','ok')
assert hot['hot']==1 and hot['owners']==0,hot
assert run('select memo from flows where eid=1')==[('ok',)]
print('PASS K2',hot)
print(mutate('vset',[1],'t','xyz'))
print(cy(q))
assert cy(q)[0][0]=='xyz'
print('PASS K3')
print(mutate('eset',[1],'val','9876'))
assert cy(q)[1]==('xyz',9876,11),cy(q)
assert cy("MATCH (s:Asset {code:11})<-[r:ROUTES]-(t:Asset) WHERE t.code=1 RETURN r.cost AS cost ORDER BY cost",'n bigint')==[(107,),(9876,)]
assert mutate('eset',[20],'val','271')['owners']==2
assert cy('MATCH (n:Asset {code:11})-[r:USES]->(d:Asset) RETURN r.cost','n bigint')==[(271,)]
assert cy("MATCH (n:Asset {code:1})-[r:ROUTES]->(d:Asset) WHERE d.code=11 RETURN r.cost AS c ORDER BY c",'n bigint')==[(107,),(9876,)]
print('PASS K4 covered and uncovered type share one column')
print(mutate('edelete',[1]))
assert len(cy(q))==2
run("create temp table ins(like flows);insert into ins(eid,src,dst,type_id,val) values(501,1,11,23,212),(502,1,1,23,55)")
print(mutate('einsert',None,stage='ins'))
print(cy(q),node(1))
assert len(cy(q))==4
print('PASS K5')
run("select pgadj.detach_delete('supply',array[1]::bigint[])")
assert not cy(q) and node(1)==None
assert not run("select * from flows where src=1 or dst=1")
print('PASS K7')
db.close()
