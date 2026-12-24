"""Keep all SF1 rows for the four selected queries. Independent reference answers."""
import os,subprocess,json,collections,gzip,hashlib
from pathlib import Path
from collections import defaultdict
root=Path(os.environ['SF1_DIR'])
src={}
def sha(b):return hashlib.sha256(b).hexdigest()
def source(name):
    f=root/(name+'.csv.zst')
    src[name]=sha(f.read_bytes())
    out=subprocess.check_output(['zstd','-dc',str(f)]).decode().splitlines()[1:]
    assert all(not any(chr(c) in row for c in [9,34,92]) for row in out)
    return [row.split('|') for row in out]
def save(path,obj):Path(path).write_text(json.dumps(obj,ensure_ascii=False,indent=1))
V={};P={};C={};K=defaultdict(list);loc={};work=defaultdict(list);study=defaultdict(list)
name={};cls={};geo=defaultdict(list);orgs=defaultdict(list)
typeMap={'Person':1,'Tag':2,'City':3,'Country':4,'Continent':5,'Company':6,'University':7}
with open('build/1.nodes','w') as neo,open('build/1.v','w') as pg:
    print(':ID|:LABEL|id:long|firstName:string|lastName:string|gender:string|birthday:long|creationDate:long|locationIP:string|browserUsed:string|speaks:string[]|email:string[]|name:string|url:string',file=neo)
    for kind in ['Person','Tag','Place','Organisation']:
        for row in sorted(source(kind),key=lambda r:int(r[0])):
            u=int(row[0]);vid=len(V)+1;V[kind,u]=vid
            if kind=='Person':
                first,last,sex,bd,ts,ip,br,sp,mail=row[1:]
                P[u]=(first,last,sex,int(bd),int(ts),ip,br,sp.split(';'),mail.split(';'))
                label=kind;values=row[1:]+['','']
            else:
                label=kind if kind=='Tag' else (row[3] if kind=='Place' else row[1]).capitalize()
                nm,url=row[2:4] if kind=='Organisation' else row[1:3]
                values=['']*9+[nm,url];name[kind,u]=nm;cls[kind,u]=label
                if label=='Country':C[nm]=u
            print(vid,label,u,*values,sep='|',file=neo)
            print(vid,typeMap[label],u,*[s or r'\N' for s in values],sep='\t',file=pg)
ids=['Person_knows_Person','Person_hasInterest_Tag','Person_isLocatedIn_Place','Person_workAt_Organisation','Person_studyAt_Organisation','Organisation_isLocatedIn_Place','Place_isPartOf_Place']
rels=['KNOWS','HAS_INTEREST','IS_LOCATED_IN','WORK_AT','STUDY_AT','IS_LOCATED_IN','IS_PART_OF']
sizes={};eid=0
with open('build/1.rels','w') as neo,open('build/1.e','w') as pg:
    print(':START_ID|:END_ID|:TYPE|creationDate:long|workFrom:int|classYear:int',file=neo)
    for k,f in enumerate(ids,1):
        a,_,b=f.split('_')
        edges=source(f);sizes[f]=len(edges)
        for x,y,*r in edges:
            u,v=int(x),int(y);eid+=1
            ts=int(r[0]) if r else None
            if k==1: K[u].append((v,ts));K[v].append((u,ts))
            if k==3:loc[u]=v
            if k==4:work[u].append((v,ts))
            if k==5:study[u].append((v,ts))
            if k==6:
                geo[u]=v
                if cls['Organisation',u]=='Company':orgs[v].append(u)
            p=[ts if k==j else '' for j in [1,4,5]]
            print(V[a,u],V[b,v],rels[k-1],*p,sep='|',file=neo)
            print(eid,V[a,u],V[b,v],k,ts if ts is not None else r'\N',sep='\t',file=pg)
assert len(P)==len(loc)==9892 and all(len(nb)==len({u for u,_ in nb}) for nb in K.values())
def dist(u,d):
    seen={u:0};q=[u]
    for t in q:
        if seen[t]>=d:continue
        for v,_ in K[t]:
            if v not in seen:seen[v]=seen[t]+1;q.append(v)
    del seen[u];return seen
def jobs(dic,u):
    return sorted([[name['Organisation',v],y,name['Place',geo[v]]] for v,y in dic[u]])
def expect(a,x):
    u=x['personId']
    if a=='IS1':
        fn,ln,gender,bd,ts,ip,br,sp,mail=P[u]
        return [[fn,ln,bd,ip,br,loc[u],gender,ts]]
    if a=='IS3':
        return sorted([[v,*P[v][:2],y] for v,y in K[u]],key=lambda z:(-z[3],z[0]))
    if a=='IC1':
        d=dist(u,3)
        top=sorted((v for v in d if P[v][0]==x['firstName']),key=lambda v:(d[v],P[v][1],v))[:20]
        out=[]
        for v in top:
            fn,ln,gender,bd,ts,ip,br,sp,mail=P[v]
            out.append([v,ln,d[v],bd,ts,gender,br,ip,mail,sp,name['Place',loc[v]],jobs(study,v),jobs(work,v)])
        return out
    if a=='IC11':
        out=[[v,*P[v][:2],nm,y] for v in dist(u,2) for nm,y,country in jobs(work,v) if country==x['countryName'] and y<x['workFromYear']]
        out.sort(key=lambda z:z[3],reverse=True)
        out.sort(key=lambda z:(z[4],z[0]))
        return out[:10]
    if a in ('W','WE'):
        values=[y for emp in work for comp,y in work[emp] if geo[comp]==C[x['countryName']]]
        return [[len(values),sum(values) if a=='WE' else 0]]
    if a in ('B','BH','BN'):
        d=dist(u,2)
        return [[len(d),sum(P[v][4] if a=='BH' else len(P[v][0])+len(P[v][1]) if a=='BN' else 0 for v in d)]]
    assert a in ('T','V','E','VE')
    return [[len(K[u]),sum(len(P[v][0])+len(P[v][1]) for v,_ in K[u]) if 'V' in a else 0,sum(t for _,t in K[u]) if 'E' in a else 0]]
cases=defaultdict(list)
with gzip.open(root.parent/'validation.gz','rb') as fp:
    for seq,line in enumerate(fp,1):
        x=json.loads(line.split(b'|')[0])
        for a,field,quota in [('IS1','personIdSQ1',16),('IS3','personIdSQ3',16),('IC1','personIdQ1',8),('IC11','personIdQ11',16)]:
            if field not in x or len(cases[a])>=quota:continue
            u=x.pop(field);x.pop('limit',None)
            if u not in P or any(t['args']['personId']==u for t in cases[a]):continue
            x['personId']=u
            assert a!='IC11' or x['countryName'] in C
            cases[a].append(dict(seq=seq,args=x))
        if sum(map(len,cases.values()))==56:break
assert sum(map(len,cases.values()))==56
print('base',len(V),eid,sizes)
for a in ('T','V','E','VE','B','BH','BN','W','WE'):
    cases[a]=[dict(seq=t['seq'],args=t['args']) for t in cases['IC11' if a.startswith('W') else 'IS3']]
for a,probes in cases.items():
    for c in probes:
        ans=expect(a,c['args'])
        c['rows']=len(ans);c['hash']=sha(json.dumps(ans,ensure_ascii=False,separators=(',',':')).encode())
        if a in ['T','V','E','VE','B','BH','BN','W','WE']:c['sum']=ans[0]
    print(a,[x['rows'] if 'sum' not in x else x['sum'][0] for x in probes])
print('orgs',[len(orgs[C[t['args']['countryName']]]) for t in cases['W']])
save('results/cases.json',cases)
save('results/input.json',dict(nodes=len(V),edges=eid,people=len(P),labels=typeMap,relations=sizes,src=src,
   files={k:sha(Path('build/1.'+k).read_bytes()) for k in ['v','e','nodes','rels']},validation=sha((root.parent/'validation.gz').read_bytes())))
