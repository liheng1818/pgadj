from driver import *
import statistics,random,time
queries={}
def cy(label,txt):
    queries[label]="select * from pgadj.cypher_native('supply',$cy$"+txt+"$cy$,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(v bigint)"
for target in (10001,10002):
    cy(f'into_{target}',f'MATCH (s:Asset {{code:1}}),(m:Asset {{code:{target}}}) MATCH (s)-[:USES]->(m) RETURN count(*)')
    queries[f'seek_{target}']=f"select count(*) from pgadj.walk_into('supply',1,{target},'OUT',37)"
start='MATCH (s:Asset {code:1})-[:USES]->(m) '
cy('anon',start+'RETURN count(*)')
cy('named',start.replace('[:','[r:')+'RETURN count(*)')
cy('endpoint',start.replace('[:','[r:')+'RETURN count(startNode(r))')
cy('projected',start.replace('[:','[r:')+'RETURN count(r.cost)')
cy('limit_one',start+'RETURN 1 LIMIT 1')
cy('all_rows',start+'RETURN 1')
cy('unused_with',start+'WITH m,m.title AS spare RETURN count(*)')
cy('plain_with',start+'WITH m RETURN count(*)')
cy('v_attr',start+'RETURN count(m.title)')
cy('v_tail_code',start+'RETURN count(m.code)')
cy('v_hot',start+'RETURN count(m.tick)')
cy('dead_expr',start+'WITH m,m.title AS spare RETURN count(m)')
cy('live_only',start+'WITH m RETURN count(m)')
cy('named_limit',start.replace('[:','[r:')+'RETURN 1 LIMIT 1')
cy('v_limit',start+'RETURN m.code LIMIT 1')
cy('two_bound_unnamed','MATCH (s:Asset {code:1}),(m:Asset {code:10001}) WHERE (s)-[:USES]->(m) RETURN count(*)')
queries['has_edge']="select pgadj.has_edge('supply',1,10001,'OUT',37)::int"
meta={}
for k,sql in queries.items():
    rows=run(sql)
    plan=run('explain (analyze,timing off,buffers,format json) '+sql)[0][0][0]['Plan']
    if k.startswith('seek') or k=='has_edge':plan=run('select pgadj.last_scan()')[0][0]
    if k.startswith(('seek','into')):assert rows==([(2,)] if k.endswith('10001') else [(0,)])
    elif k=='v_limit':assert len(rows)==1
    elif k in ('limit_one','named_limit','two_bound_unnamed','has_edge'):assert rows==[(1,)]
    elif k=='all_rows':assert len(rows)==20000
    else:assert rows==[(20000,)],(k,rows[:2])
    meta[k]=dict(sql=sql,plan=plan,rows=len(rows),first=rows[0],samples=[])
for j in range(20):
    names=list(queries)
    random.Random(999+j).shuffle(names)
    for k in names:
        t=time.monotonic_ns()
        a=run(queries[k])
        dur=time.monotonic_ns()-t
        if j>=5:meta[k]['samples'].append(dur/1e6)
for k,x in meta.items():
    p=x['plan']
    x['median']=statistics.median(x['samples'])
    print(k,round(x['median'],4),*[p.get(t,'-') for t in ('Dense leaves','Edges examined','Edge heap','Edge inline','Vertex heap','Vertex inline','Results','leaves','probes')])
Path('results/dense.json').write_text(json.dumps(meta,indent=1))

def metric(k,key):return meta[k]['plan'][key]
assert metric('anon','Dense leaves')>1
for key in ('named','endpoint','named_limit'):
    assert metric(key,'Edge heap')==0
assert metric('projected','Edge heap')==20000
assert metric('unused_with','Vertex heap')==metric('plain_with','Vertex heap')
assert metric('dead_expr','Pruned columns')==1
for key in ('limit_one','v_limit','named_limit','two_bound_unnamed'):
    assert metric(key,'Dense leaves')==metric(key,'Edges examined')==1
for key,n in (('into_10001',2),('into_10002',0)):
    assert metric(key,'Target seeks')==1 and metric(key,'Edges examined')==n
    assert metric(key,'Dense leaves')<=1
print('J10 B/C high-degree checks PASS')
# Mix VIDs across heap blocks, then read two attributes of each bound vertex.
# Count the repeated property independently to check row-local sharing.
cmd="select * from pgadj.cypher_native('supply',$cy$"+start+"""WITH m ORDER BY m.tick % 97,m.tick
RETURN count(m.title),count(m.code),count(m.title)$cy$,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(a bigint,b bigint,c bigint)"""
tid={}
for mode in ('on','off'):
    run('set pgadj.enable_batch_tid='+mode)
    p=run('explain (analyze,timing off,buffers,format json) '+cmd)[0][0][0]['Plan']
    assert p['Shared expressions']==20000
    tid[mode]=dict(plan=p,samples=[])
for j in range(12):
    for mode in (['off','on'] if j%2 else ['on','off']):
        run('set pgadj.enable_batch_tid='+mode)
        t=time.monotonic_ns()
        a=run(cmd)
        dur=time.monotonic_ns()-t
        assert a==[(20000,20000,20000)]
        if j>=3:tid[mode]['samples'].append(dur/1e6)
for group in tid.values():group['median']=statistics.median(group['samples'])
assert tid['on']['plan']['TID windows']>0 and not tid['off']['plan']['TID windows']
assert tid['on']['plan']['Vertex heap block runs']<tid['off']['plan']['Vertex heap block runs']
Path('results/tid.json').write_text(json.dumps(dict(sql=cmd,**tid),indent=1))
print('TID scatter PASS',[(x['plan']['Vertex heap block runs'],x['median']) for x in tid.values()])
