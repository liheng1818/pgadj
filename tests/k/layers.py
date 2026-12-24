from supply import *
assert __debug__
def node(i=1):return run('select pgadj.node(\'supply\',%s)',(i,))[0][0]
def action(op,keys=None,col=None,val=None,tab=None):
    return run("select pgadj.mutate('supply',%s,%s,%s,%s,%s)",(op,keys,col,val,tab))[0][0]
def size():
    return run("select pg_relation_size(rxd),pg_relation_size(dense),generation from pgadj.registry")[0]
def data(q,t='x text'):
    return run("select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as s("+t+")",(q,))
def check():
    r=node()
    assert sorted(e['eid'] for e in r['edges'])==[v[0] for v in run("select eid from flows where src=1 or dst=1 order by eid")]
    assert run("select count(*) from pgadj.expand('supply',1)")==[(len(r['edges']),)]
    return r
run("set pgadj.dense_layout='direct'")
run("select pgadj.reserve_vertices('supply',1400)")
run("create temp table v(like assets);create temp table e(like flows)")
run("insert into v select i,13,i,'unit'||i,'Z',i*10,true,null from generate_series(41,1400) i")
assert action('vinsert',tab='v')['changed']==1360
assert node(1399)['vid']==1399
print('PASS K7 reserved VID insert')
run("insert into e select 10000+i,1,i,23,i from generate_series(41,1200)i")
assert action('einsert',tab='e')['owners']==1161
before=size()
r=check()
assert r['dense'][0]>0 and len(r['edges'])==1163,r['dense']
assert action('eset',[10041,10042,11199],'val','999')['owners']==4
assert data("MATCH (s:Asset {code:1})-[r:ROUTES]->(t:Asset) WHERE r.cost=999 RETURN t.code AS k ORDER BY k",'n bigint')==[(41,),(42,),(999,),(1199,)]
assert data("MATCH (s:Asset {code:41})<-[r:ROUTES]-(t:Asset) RETURN r.cost",'n bigint')==[(999,)]
print('PASS K4 dense covered property, incoming/outgoing')
action('edelete',list(range(10200,11201)))
r=check()
assert r['dense'][0] and r['dense'][1]==65535,r['dense']
print('PASS K6 Dense multi-page to direct leaf')
action('edelete',list(range(10060,10200)))
r=check()
assert not r['dense'][0] and r['rxd'][0] and len(r['edges'])==22
for name in ['a','孙'*6,'b'*32,'C'*128,'D'*512,None,'short']:
    action('vset',[1],'t',name)
    assert data('MATCH (a:Asset {code:1}) RETURN a.title')==[(name,)]
action('vset',[1],'detail','t'*16000)
action('vset',[1],'stamp',None)
assert data('MATCH (a:Asset {code:1}) RETURN a.tick,a.descr','n bigint,t text')==[(None,'t'*16000)]
print('PASS K3 XD inline text, multibyte, overflow, NULL, TOAST')
action('edelete',list(range(10041,10060))+[1])
r=check()
assert not r['dense'][0] and not r['rxd'][0] and len(r['edges'])==2
print('PASS K6 Dense to XD to Inline')
run('vacuum (freeze, analyze) assets')
run('vacuum (freeze, analyze) flows')
run('vacuum (freeze, analyze) pgadj.slot_history')
assert data('MATCH (s:Asset {code:1}) RETURN s.title')==[('short',)]
pre=size()
expected=check()['edges']
run("select pgadj.compact('supply')")
post=size()
assert post[2]!=pre[2] and post[1]<pre[1] and run("select count(*) from pgadj.slot_history")==[(0,)]
assert check()['edges']==expected
print('PASS K6 reclamation',pre,post)
assert action('vdelete',[1200])['changed']==1
assert node(1200)==None
run("truncate v;insert into v values(1200,13,1200,'reborn','Z',12,false,'new')")
assert action('vinsert',tab='v')['changed']==1
assert data("MATCH (s:Asset {code:1200}) RETURN s.title")==[('reborn',)]
print('PASS K7 vertex delete + reuse')
db.close()
