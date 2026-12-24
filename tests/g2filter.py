"""Non-instrumented SQL API vs an independent chronological subgraph."""
import os
from pathlib import Path
from collections import defaultdict
import hashlib,json
from accept import root,db,rows,val,note,events

fixtures=Path(os.getenv("G3_INPUT",root/"tests/g2/build"))
refs=root/'tests/g1/results'
work=json.loads((refs/'work.json').read_text())
rows("create extension pgadj; set statement_timeout='180s'; set work_mem='8MB'")
for m in (0,1):
    graph=json.loads((refs/f'input{m}.json').read_text())
    rows("""create table vertex(vid bigint primary key,label_id int not null,personId bigint,
        firstName text,lastName text,gender text,birthday bigint,creationDate bigint,
        locationIP text,browserUsed text,speaks text,email text);
        create table edge(eid bigint primary key,src bigint not null,dst bigint not null,
        type_id int not null,creationDate bigint)""")
    for h in ['vertex','edge']:
        p=fixtures/f'{m}.{h[0]}'
        assert hashlib.sha256(p.read_bytes()).hexdigest()==graph['files'][p.name]
        with p.open() as f,db.cursor() as c:c.copy_from(f,h)
        rows('vacuum (freeze,analyze,disable_page_skipping) '+h)
    rows("select pgadj.create_graph_index('social','vertex','edge','C32',1,'creationdate')")
    knows=[]
    with (fixtures/f'{m}.e').open() as f:
        for line in f:
            eid,src,dst,kind,prop=line.split()
            if kind=='1':knows.append((int(src),int(dst),int(prop)))
    assert len(knows)==180623
    cut=sorted(t for _,_,t in knows)[len(knows)//2]
    out=defaultdict(list);both=defaultdict(list)
    for u,v,t in knows:
        if t>=cut:
            out[u].append(v);both[u].append(v);both[v].append(u)
    kept=sum(map(len,out.values()))
    assert kept==val('select count(*) from edge where type_id=1 and creationdate>=%s',(cut,))
    answers=[];examined=changed=0
    for x in work:
        q=[x['vid']]
        adj=out if x['dir']=='OUT' else both
        dist={x['vid']:0}
        for u in q:
            if dist[u]<x['depth']:
                for v in adj[u]:
                    if v not in dist:
                        dist[v]=dist[u]+1;q.append(v)
        del dist[x['vid']]
        ref=sorted(dist.items())
        answers.append(hashlib.sha256(str(ref).encode()).hexdigest())
        changed+=int(answers[-1]!=x['answer'])
        counters=[]
        for enabled in (True,False):
            rows('set pgadj.enable_vm='+('on' if enabled else 'off'))
            actual=rows("select * from pgadj.bfs_min('social',%s,%s,%s,1,%s) order by 1",
                         (x['vid'],x['depth'],x['dir'],cut))
            assert actual==ref
            st=val('select pgadj.last_scan()')
            assert st['edge_heap' if enabled else 'edge_vm']==0
            counters.append(st['edge_vm' if enabled else 'edge_heap'])
        assert counters[0]==counters[1]
        examined+=counters[0]
    assert 0<examined<3369458 and changed>0
    note('G2-14',mixed=m,minimum=cut,kept=kept,changed=changed,examined=examined,answers=answers)
    rows("select pgadj.drop_graph_index('social'); drop table vertex,edge")
assert events['G2-14'][0]['answers']==events['G2-14'][1]['answers']
(root/'build/g2filter.json').write_text(json.dumps(events,indent=1))
db.close()
