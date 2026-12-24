from cases import *
import time,sys,io,shutil
from load_core import connect
assert __debug__
db,c=connect()
c.execute("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct';set statement_timeout='4min';set work_mem='32MB';set temp_tablespaces=''")
def row(q,args=()):
    c.execute(q,args)
    return c.fetchone()
def scalar(q,args=()):return row(q,args)[0]
def free():
    mb=shutil.disk_usage('.').free//1048576
    print('free MB',mb,flush=True)
    assert mb>=15
def space():
    return row("""select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense),
        pg_total_relation_size('pgadj.slot_history'),pg_total_relation_size(v),pg_total_relation_size(e)
        from pgadj.registry where name='sfadj'""")
def checkpoint():
    c.execute('checkpoint')
    free()
def stats():return row("select pg_current_wal_insert_lsn()::text")
cases=build()
vs,es=fixture(cases)
if sys.argv[1]=='load':
    free()
    assert scalar('select count(*) from vertex')==3181724 and scalar('select count(*) from e')==17256038
    before=space()
    c.execute("""create temp table kv(like vertex);create temp table ke(like e)""")
    c.copy_expert('copy kv(vid,id,label_id,ts) from stdin',io.StringIO(''.join(f'{v}\t{v}\t42\t1\n' for v in vs)))
    c.copy_expert('copy ke(src,dst,eid,type_id,ts) from stdin',io.StringIO(''.join(f'{u}\t{v}\t{i}\t1\t42\n' for u,v,i in es)))
    for op,stage,n in [('vinsert','kv',len(vs)),('einsert','ke',len(es))]:
        got=scalar("select pgadj.mutate('sfadj',%s,null,null,null,%s)",(op,stage))
        print('fixture',op,got)
        assert got['changed']==n
        checkpoint()
    c.execute('vacuum (analyze) pgadj.slot_history')
    checkpoint()
    Path('results/prepared.json').write_text(json.dumps(dict(before=before,prepared=space(),fixture=[len(vs),len(es)],sha=key(cases))))
    db.close();sys.exit()
def node(v):
    return scalar("select pgadj.node('sfadj',%s)",(v,))
def reverse(v,eid):
    return scalar("select count(*) from pgadj.expand('sfadj',%s,'IN') where eid=%s",(v,eid))
def layer(i):
    n=node(i)
    return 'Dense' if n['dense'][0] else 'XD' if n['rxd'][0] else 'Inline'
report=json.load(open('results/prepared.json'))
assert report['sha']==key(cases)
evidence=[]
for x in cases:
    k=x['key']
    if k.startswith('VU'):
        assert scalar('select id from vertex where vid=%s',(x['vid'],))==x['id']
    elif 'src' in x:
        u,v=row('select src,dst from e where eid=%s',(x['eid'],))
        assert scalar('select id from vertex where vid=%s',(u,))==x['src']
        assert scalar('select id from vertex where vid=%s',(v,))==x['dst']
    else:
        l=layer(x['vid'])
        assert l==('Inline' if x['degree']<=2 else 'XD' if x['degree']<=126 else 'Dense'),(k,l)
samples=[]
for x in cases:
    k=x['key'];vid=x.get('vid');n=x['count']
    ids=[vid] if k[0]=='V' else list(range(x['eid'],x['eid']+n))
    if k.startswith('VD') and k!='VD1':
        cmd="select pgadj.detach_delete('sfadj',%s::bigint[])";args=(ids,)
    else:
        op=k[0].lower()+('set' if k[1]=='U' else 'delete')
        cmd="select pgadj.mutate('sfadj',%s,%s::bigint[],%s,%s)"
        args=(op,ids,x['pg'] if k[1]=='U' else None,str(x['value']) if k[1]=='U' else None)
    start=stats()[0]
    t=time.perf_counter_ns()
    ans=scalar(cmd,args)
    elapsed=time.perf_counter_ns()-t
    wal=int(scalar("select pg_wal_lsn_diff(pg_current_wal_insert_lsn(),%s)",(start,)))
    assert ans.get('vertices',ans)['changed']==n,(k,ans)
    if k.startswith('VU'):
        assert scalar("select "+x['pg']+" from vertex where vid=%s",(vid,))==x['value']
        assert node(vid)['vid']==vid
    elif k.startswith('EU'):
        assert scalar("select count(*) from e where eid=any(%s) and "+x['pg']+"=%s",(ids,x['value']))==n
        u,v=row("select src,dst from e where eid=%s",(ids[0],))
        assert reverse(v,ids[0])==1
        assert scalar("select count(*) from pgadj.expand('sfadj',%s,'OUT') where eid=%s",(u,ids[0]))==1
    elif k.startswith('ED'):
        assert scalar('select count(*) from e where eid=any(%s)',(ids,))==0
        assert len(node(vid)['edges'])==x['degree']-n
        assert reverse(vid+1,ids[0])==0
        if k in ['ED4','ED5']:assert layer(vid)==('XD' if k=='ED4' else 'Inline')
    else:
        assert node(vid)==None and scalar("select count(*) from vertex where vid=%s",(vid,))==0
        if x['degree']:
            assert ans['edges']['changed']==x['degree']
            assert scalar("select count(*) from e where eid between %s and %s",(x['eid'],x['eid']+x['degree']-1))==0
            assert reverse(vid+1,x['eid'])==0
    samples.append([k,x['round'],elapsed,n])
    evidence.append([k,x['round'],wal,ans])
    if len(samples)%24==0:print('verified',len(samples),flush=True);free()
report.update(samples=samples,counters=evidence,warm=WARM,engine='pgadj K',after=space())
Path('results/pg24.json').write_text(json.dumps(report))
checkpoint()
print('PASS 24 workloads',len(samples),key(cases))
db.close()
