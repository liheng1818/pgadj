"""Rebuild F3 inputs from source, check the original topology, then enrich in place."""
import hashlib,json,os,subprocess,statistics
from pathlib import Path
from collections import defaultdict
assert __debug__
p=Path('build')
src=Path(os.environ['SF1_DIR'])
def save(name,x):Path('results/'+name+'.json').write_text(json.dumps(x,indent=1))
def read(name):return json.loads(Path('ref/'+name+'.json').read_text())
def sha(b):return hashlib.sha256(b).hexdigest()
def load(name):
    f=src/(name+'.csv.zst')
    assert sha(f.read_bytes())==ref['input'][name]
    data=subprocess.check_output(['zstd','-dc',str(f)]).decode().splitlines()[1:]
    assert all(not any(chr(c) in row for c in [9,34,92]) for row in data)
    return [row.split('|') for row in data]
nodes=['Person','Tag','Place','Organisation']
rels=['Person_knows_Person','Person_hasInterest_Tag','Person_isLocatedIn_Place','Person_workAt_Organisation','Person_studyAt_Organisation']
types=['KNOWS','HAS_INTEREST','IS_LOCATED_IN','WORK_AT','STUDY_AT']
maps={}; v=[]; e=[]; both=defaultdict(list);out=defaultdict(list)
for m in range(2):
    ref=read(f'graph{m}')
    for i in ([0] if not m else range(1,5)):
        if i<4:
            name=nodes[i]
            a=sorted(load(name),key=lambda r:int(r[0]))
            if i==0:
                people=[None]+a
                assert all(len(row)==10 and all(row) for row in a)
            maps[name]={int(row[0]):len(v)+j+1 for j,row in enumerate(a)}
            assert len(maps[name])==len(a)
            v.extend((k,i+1) for k in maps[name].values())
        dst=maps[rels[i].split('_')[-1]]
        for a,b,*fields in load(rels[i]):
            u=maps['Person'][int(a)];w=dst[int(b)]
            d=int(fields[0]) if i==0 else None
            e.append((len(e)+1,u,w,i+1,d))
            if i==0:
                assert u!=w and d>0
                both[u].append((w,d));both[w].append((u,d));out[u].append((w,d))
    assert (len(v),len(e))==(ref['nodes'],ref['edges'])
    # Exact SHA of F3 PostgreSQL COPY files before the new columns.
    for key,rows in [('v',v),('e',(row[:4] for row in e))]:
        h=hashlib.sha256()
        for row in rows:h.update(('\t'.join(map(str,row))+'\n').encode())
        assert h.hexdigest()==ref['files'][f'{m}.{key}']
    with open(p/f'{m}.v','w') as f,open(p/f'{m}.nodes','w') as g:
        print('vid:ID|:LABEL|personId:long|firstName:string|lastName:string|gender:string|birthday:long|creationDate:long|locationIP:string|browserUsed:string|speaks:string|email:string',file=g)
        for k,i in v:
            a=people[k] if i==1 else ['']*10
            print(k,i,*[s or r'\N' for s in a],sep='\t',file=f)
            print(k,nodes[i-1],*a,sep='|',file=g)
    with open(p/f'{m}.e','w') as f,open(p/f'{m}.rels','w') as g:
        print('eid:long|:START_ID|:END_ID|:TYPE|creationDate:long',file=g)
        for k,u,w,i,d in e:
            print(k,u,w,i,d or r'\N',sep='\t',file=f)
            print(k,u,w,types[i-1],d or '',sep='|',file=g)
    save(f'input{m}',dict(nodes=len(v),edges=len(e),knows=180623,person=9892,
                          files={f.name:sha(f.read_bytes()) for f in p.glob(f'{m}.*') if f.suffix in ['.v','.nodes','.e','.rels']},
                          topology=ref['files'],source=ref['input']))
    print('PASS exact F3 topology',m,len(v),len(e))
work=read('work')
for x in work:
    root=x['vid'];assert maps['Person'][x['original']]==root
    adj=out if x['dir']=='OUT' else both
    visited={root:0};q=[root];expanded=examined=edge=0
    for u in q:
        if visited[u]==x['depth']: continue
        expanded+=1
        for t,stamp in adj[u]:
            edge+=stamp;examined+=1
            if t not in visited:visited[t]=visited[u]+1;q.append(t)
    del visited[root]
    assert sha(str(sorted(visited.items())).encode())==x['answer']
    assert (len(visited),expanded,examined)==(x['reached'],x['expanded'],x['examined'])
    x.update(vsum=sum(int(people[k][5]) for k in visited),nsum=sum(len(people[k][1]) for k in visited),esum=edge)
assert len(work)==25 and sum(x['examined'] for x in work)==3369458
save('work',work)
names=sorted(len(row[1].encode()) for row in people[1:])
save('names',{'nonascii':sum(not row[1].isascii() for row in people[1:]),'min':min(names),'median':statistics.median(names),'p95':names[int(.95*len(names))],'max':max(names)})
print('PASS 25 distance digests, values and visit counts')
