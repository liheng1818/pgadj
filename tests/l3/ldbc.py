"""Interactive v2 write templates against SF1 plus a connected, deterministic test thread."""
from pathlib import Path
import sys,json,time,hashlib
assert __debug__
eng=sys.argv[1]
pg=eng=='pg'
P,F,M,C,R=[900000000000000+i for i in range(5)]
A=933
T=1600000000000
labels={P:1,F:4,M:2,C:3,R:3,A:1}
rel='- KNOWS HAS_CREATOR REPLY_OF IS_LOCATED_IN CONTAINER_OF HAS_MODERATOR HAS_MEMBER LIKES HAS_TAG HAS_INTEREST STUDY_AT WORK_AT'.split()
# The three zero IDs refer to disjoint labels (Country, Company, Tag).
def params(x):
    return dict(personId=P,personFirstName='Alice',personLastName='L3',gender='female',
        birthday=631152000000,creationDate=T,locationIP='192.0.2.1',browserUsed='Example',
        languages=['en','es'],emails=['a@example.org'],cityId=111,tagIds=[0,1],studyAt=[[1575,2011]],
        workAt=[[0,2012]],forumId=F,forumTitle='Album L3',moderatorPersonId=P,postId=M,
        authorPersonId=A if x=='U7r' else P,commentId=R if x=='U7r' else C,
        countryId=0,language='en',content='test',imageFile='',length=4,
        replyToPostId=0 if x=='U7r' else M,replyToCommentId=C if x=='U7r' else 0,
        person1Id=P,person2Id=A)
def spec(x):
    u=params(x)
    z=u['commentId']
    if x=='U1':return P,[(P,4,111),(P,10,0),(P,10,1),(P,11,1575),(P,12,0)]
    if x=='U4':return F,[(F,6,P),(F,9,0),(F,9,1)]
    if x=='U6':return M,[(M,2,P),(F,5,M),(M,4,0),(M,9,0),(M,9,1)]
    if x.startswith('U7'):return z,[(z,2,u['authorPersonId']),(z,3,C if z==R else M),(z,4,0),(z,9,0),(z,9,1)]
    return None,[{'2':(P,8,M),'3':(P,8,C),'5':(F,7,P),'8':(P,1,A)}[x[1]]]
def prop(k):
    return {1:T,7:T,8:T,11:2011,12:2012}.get(k)
if pg:
    from load_core import connect
    db,c=connect()
    c.execute("load 'pgadj';set pgadj.enable_vm=on;set pgadj.dense_layout='direct';create temp table iv(like vertex);create temp table ie(like e)")
    def rows(q,*args):
        c.execute(q,args)
        return c.fetchall()
    def one(q,*args):
        a,=rows(q,*args)
        return a[0]
    def vid(i,label=None):
        return one("select vid from vertex where id=%s and label_id=%s",i,label or labels[i])
    def endpoints(u,k,v):
        return vid(u),vid(v,{4:5,9:7,10:7,11:6,12:6}.get(k))
    def adj(v,k,d='OUT'):
        return {r[0] for r in rows("select neighbor from pgadj.expand('sfadj',%s,%s,%s)",v,d,k)}
    def cascade(x):
        start=vid({'D1':P,'D4':F,'D6':M,'D7':C}[x])
        forums=set()
        msgs=set()
        if x=='D1':
            forums={f for f in adj(start,6,'IN') if one("select split_part(title,' ',1) in ('Album','Wall') and position(' ' in title)>0 from vertex where vid=%s",f)}
            msgs=adj(start,2,'IN')
        elif x=='D4':forums={start}
        else:msgs={start}
        for f in forums:msgs.update(adj(f,5))
        todo=list(msgs)
        while todo:
            more=adj(todo.pop(),3,'IN')-msgs
            msgs.update(more)
            todo.extend(more)
        ids=sorted({start}|forums|msgs)
        r=one("select pgadj.detach_delete('sfadj',%s::bigint[])",ids)
        return r['vertices']['changed'],r['edges']['changed']
    vseq=iter(range(3209901,3210000))
    eseq=iter(range(19000001,20000000))
    all_edges={}
    def apply(x):
        if x in ('D1','D4','D6','D7'):return cascade(x)
        i,edges=spec(x)
        if x.startswith('D'):
            u,k,v=edges[0]
            a,b=endpoints(u,k,v)
            ids=[e for e, in rows("select eid from pgadj.expand('sfadj',%s,%s,%s) where neighbor=%s",a,'BOTH' if k==1 else 'OUT',k,b)]
            return 0,one("select pgadj.mutate('sfadj','edelete',%s::bigint[])",ids)['changed']
        if i:
            a=params(x)
            attrs=dict(vid=next(vseq),label_id=labels[i],id=i,ts=T)
            if i==P:attrs.update(fn=a['personFirstName'],ln=a['personLastName'],gender=a['gender'],birthday=a['birthday'],speaks=';'.join(a['languages']),email=';'.join(a['emails']))
            if i==F:attrs.update(title=a['forumTitle'])
            else:attrs.update(ip=a['locationIP'],browser=a['browserUsed'])
            if i==M:attrs.update(lang=a['language'])
            if i in (M,C,R):attrs.update(content=a['content'],length=a['length'])
            c.execute('delete from iv;insert into iv('+','.join(attrs)+') values %s',(tuple(attrs.values()),))
            assert one("select pgadj.mutate('sfadj','vinsert',null,null,null,'iv')")['changed']==1
        c.execute("delete from ie")
        for u,k,v in edges:
            a,b=endpoints(u,k,v)
            e=next(eseq)
            all_edges[e]=(a,b,u,k,v)
            c.execute("insert into ie(src,dst,eid,type_id,ts) values(%s,%s,%s,%s,%s)",(a,b,e,k,prop(k)))
        return int(bool(i)),one("select pgadj.mutate('sfadj','einsert',null,null,null,'ie')")['changed']
    def check():
        assert sorted(nodes)==[a for a, in rows('select id from vertex where id=any(%s)',[P,F,M,C,R])]
        got=[]
        for e,(a,b,u,k,v) in all_edges.items():
            cur=rows("select src,dst,type_id,ts from e where eid=%s",e)
            if cur:
                assert cur==[(a,b,k,prop(k))]
                got.append((u,k,v))
            for src,dst,d in ((a,b,'OUT'),(b,a,'IN')):
                if (src==a and u not in nodes) or (src==b and v>=P and v not in nodes):continue
                assert one("select count(*) from pgadj.expand('sfadj',%s,%s,%s) where eid=%s and neighbor=%s",src,d,k,e,dst)==len(cur)
        return got
else:
    from neo4j import GraphDatabase
    db=GraphDatabase.driver('bolt://127.0.0.1:7764',auth=None)
    s=db.session(database='neo4j')
    def check():
        got=[]
        actual=[]
        for i,l in [(P,'Person'),(M,'Post'),(C,'Comment'),(R,'Comment'),(F,'Forum')]:
            rec=s.run('MATCH (n:'+l+' {id:$i}) OPTIONAL MATCH (n)-[e]->(m) RETURN n.creationDate,type(e),m.id,coalesce(e.classYear,e.workFrom,e.creationDate)',i=i).values()
            if rec:actual.append(i)
            for t,r,v,y in rec:
                assert t==T
                if r:
                    k=rel.index(r)
                    assert y==prop(k)
                    got.append((i,k,v))
        assert sorted(actual)==sorted(nodes)
        return got
steps='U1 U4 U5 U6 U7 U7r U2 U3 U8 D2 D3 D5 D8 D7 U7 U7r D6 U6 U7 U7r D4 U4 U6 U7 U7r D1'.split()
nodes=set()
edges=set()
result=[]
assert not check()
for x in steps:
    template='interactive-'+('update' if x[0]=='U' else 'delete')+'-'+x[1]+'.cypher'
    q=Path('queries',template).read_text()
    args=params(x)
    before=len(nodes),len(edges)
    if x.startswith('U'):
        i,es=spec(x)
        if i:nodes.add(i)
        edges.update(es)
    elif x in ('D2','D3','D5','D8'):
        edges.remove(spec(x)[1][0])
    else:
        gone={'D7':{C,R},'D6':{M,C,R},'D4':{F,M,C,R},'D1':{P,F,M,C,R}}[x]
        nodes-=gone
        edges={e for e in edges if not gone.intersection((e[0],e[2]))}
    expect=(abs(len(nodes)-before[0]),abs(len(edges)-before[1]))
    t=time.perf_counter_ns()
    if pg:
        c.execute('begin')
        counts=apply(x)
        c.execute('commit')
    else:
        z=s.run(q,args).consume().counters
        counts=(z.nodes_created+z.nodes_deleted,z.relationships_created+z.relationships_deleted)
    elapsed=time.perf_counter_ns()-t
    assert counts==expect,(x,counts,expect)
    assert sorted(check())==sorted(edges),x
    result.append([x,*counts,elapsed,hashlib.sha256(q.encode()).hexdigest()])
    print('PASS',x,counts,flush=True)
assert not nodes and not edges
if not pg:s.close()
db.close()
Path('results/'+eng+'-ldbc.json').write_text(json.dumps(result,indent=1))
