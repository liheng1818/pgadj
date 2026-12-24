import sys,json,os,random,time,hashlib,statistics,platform
from pathlib import Path
def load(path):return json.loads(Path(path).read_text())
def save(path,obj):
    dest=Path(path)
    temp=dest.with_suffix('.tmp')
    temp.write_text(json.dumps(obj,ensure_ascii=False,separators=(',',':'),default=str))
    temp.replace(dest)
def sha(b):return hashlib.sha256(b).hexdigest()
graph=load('results/input.json');cases=load('results/cases.json')
def digest(answer):
    return sha(json.dumps(answer,ensure_ascii=False,separators=(',',':')).encode())
def validate(a,i,rows):
    answer=[list(r) for r in rows]
    if a=='IC1':
        for r in answer:
            r[11]=sorted(r[11]);r[12]=sorted(r[12])
    h=digest(answer)
    c=cases[a][i]
    if len(answer)!=c['rows'] or h!=c['hash']:
        save('build/mismatch.json',dict(arm=a,case=i,c=c,actual=answer))
        raise AssertionError((a,i,c,len(answer),answer[:1]))
    return h
def state():return {n:Path('/sys/fs/cgroup/'+n).read_text().strip() for n in ('cpu.max','memory.max','memory.events','cpu.stat')}
def run(engine,meta,query):
    assert __debug__ and os.sched_getaffinity(0)=={0,1}
    checks=[]
    for a,cs in cases.items():
        for i,c in enumerate(cs):
            checks.append([a,i,validate(a,i,query(a,c['args']))])
        print(engine,a,len(cs),'full outputs checked')
    data=dict(engine=engine,meta=meta,checks=checks,begin=state(),rounds=[],affinity=sorted(os.sched_getaffinity(0)))
    # Keep paired projections adjacent and shuffled, equally in both engines.
    groups=[['IS1'],['IS3'],['IC1'],['IC11'],['T','V','E','VE'],['B','BH','BN'],['W','WE']]
    for ph,n in [('warm',12),('main',16)]:
        for rep in range(n):
            rng=random.Random(647+rep+(1000 if ph=='main' else 0))
            items=[(g,i) for g in groups for i in range(len(cases[g[0]]))]
            rng.shuffle(items);traces=[]
            for group,i in items:
                arms=group[:];rng.shuffle(arms)
                for a in arms:
                    c=cases[a][i]
                    t=time.perf_counter_ns()
                    result=query(a,c['args'])
                    dt=time.perf_counter_ns()-t
                    h=validate(a,i,result)
                    traces.append([a,i,dt,len(result),h])
            data['rounds'].append(dict(phase=ph,rep=rep,obs=traces))
            print(engine,ph,rep+1,'ms',round(sum(r[2] for r in traces)/1e6,2),flush=True)
            if rep%4==3:save(f'build/{engine}.json',data)
    data['end']=state()
    assert data['begin']['memory.events']==data['end']['memory.events']
    save(f'results/{engine}.json',data)
