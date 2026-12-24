import os,sys,json,random,statistics,time,hashlib,platform
from pathlib import Path
m=int(sys.argv[1]);assert m in (0,1) and __debug__
def load(f):return json.loads(Path(f).read_text())
graph=load(f'results/input{m}.json')
work=load('results/work.json')
assert len(work)==25
def digest(obj):return hashlib.sha256(str(obj).encode()).hexdigest()
def save(f,obj):
    dest=Path(f);tmp=dest.with_suffix('.tmp')
    tmp.write_text(json.dumps(obj,ensure_ascii=False,separators=(',',':'),default=str))
    tmp.replace(dest)
def states():
    return {k:Path('/sys/fs/cgroup/'+k).read_text().strip() for k in ('cpu.max','memory.max','cpu.stat','memory.events','memory.current')}
arms=['T','V','N','E','VE']
def verify(i,a,r,engine):
    x=work[i]
    vs=x['nsum'] if a=='N' else x['vsum'] if a in ('V','VE') else 0
    es=x['esum'] if a in ('E','VE') else 0
    assert [r[k] for k in ('reached','expanded','examined','vsum','esum')]==[x['reached'],x['expanded'],x['examined'],vs,es],(i,a,r,x)
    vc=x['reached'] if a in ('V','N','VE','VF') else 0
    ec=x['examined'] if a in ('E','VE','EF') else 0
    assert (r['vcount'],r['ecount'])==(vc,ec),(i,a,r)
    if engine=='pg':
        assert (r['vvm'],r['evm'])==(x['reached']+1-vc,x['examined']-ec),(i,a,r)
    assert r['ns']>0 and r['e2e']>=r['ns'] and r['reads']>=0
def run(engine,sample,meta):
    assert os.sched_getaffinity(0)=={0,1}
    result=dict(engine=engine,mixed=m,config=meta,affinity=list(os.sched_getaffinity(0)),host=platform.release(),begin=states(),rounds=[])
    fname=f'results/{engine}{m}.json'
    start=time.perf_counter()
    phases=[('warm',12,arms),('main',16,arms)]
    if engine=='pg':phases.append(('isolate',8,['T','VF','V','EF','E']))
    for phase,n,modes in phases:
        for rep in range(n):
            rng=random.Random(10951+rep+1000*['main','warm','isolate'].index(phase))
            order=list(range(len(work)));rng.shuffle(order)
            rows=[]
            for i in order:
                seq=modes[:];rng.shuffle(seq)
                for a in seq:
                    row=sample(i,a)
                    verify(i,a,row,engine)
                    rows.append(dict(i=i,arm=a,**row))
            result['rounds'].append(dict(phase=phase,rep=rep,rows=rows))
            print(engine,m,phase,rep+1,'loop ms',round(sum(x['ns'] for x in rows)*1e-6,1),'miss',sum(x['reads'] for x in rows),'s',round(time.perf_counter()-start,1),flush=True)
            if (rep+1)%4==0:save(fname,result)
    result['end']=states();save(fname,result)
