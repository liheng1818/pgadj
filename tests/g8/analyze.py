"""Verify and summarise the paired static SF1 runs. No database required."""
import json,csv,sys
from pathlib import Path
import numpy as np
assert __debug__
R=Path('results')
def read(k):return json.loads((R/(k+'.json')).read_text())
cases=read('cases')
work=read('block/work')
manifest=read('input')
assert cases==read('../../ldbcprops/results/cases') and manifest==read('../../ldbcprops/results/input')
assert all(all(full[k]==v for k,v in r.items()) for r,full in zip(work,read('../../g1/results/work'),strict=True))
prior=read('../../g7/results/times')['meta']
def tab(name,data):
    with open(R/(name+'.csv'),'w',newline='') as fp:
        w=csv.DictWriter(fp,fieldnames=data[0],lineterminator='\n')
        w.writeheader();w.writerows(data)
def env(d):
    assert d['affinity']==[0,1]
    assert d['begin']['memory.events']==d['end']['memory.events']
    assert d['begin']['memory.max']=='8589934592' and d['begin']['cpu.max']=='200000 100000'
def block():
    d=read('../../ldbcprops/results/neo')
    env(d)
    assert len(d['rounds'])==28 and d['meta']['store']=='block-block-1.1' and d['meta']['counts']==prior['counts']
    data={}
    for j,z in enumerate(d['rounds']):
        assert (z['phase'],z['rep'])==(('warm',j) if j<12 else ('main',j-12))
        for a,i,t,n,h in z['obs']:
            assert t>0 and (n,h)==(cases[a][i]['rows'],cases[a][i]['hash'])
            if j>=12:data.setdefault(('business',a,i),[]).append(t/1e6)
    for m in (0,1):
        d=read('block/neo'+str(m));env(d)
        c=d['config'];g=read('block/graph'+str(m))
        assert c['store']=='block-block-1.1' and d['mixed']==m and c['counts']==[g['nodes'],g['edges']]
        assert g['files']==read('../../g1/results/input'+str(m))['topology']
        assert [e[1] for e in c['checks']]==[x['answer'] for x in work]
        assert len(d['rounds'])==34
        for j,z in enumerate(d['rounds']):
            assert z['warm']==(j<18)
            if z['warm']:continue
            assert sorted(x['i'] for x in z['rows'])==list(range(25))
            for x in z['rows']:
                a=work[x['i']]
                assert 'RETURN count(*)' in c['queries'][a['query']]
                data.setdefault(('rt'+str(m),a['query'],a['case']-1),[]).append(x['e2e']['ns']/1e6)
    assert all(len(row)==16 and min(row)>0 for row in data.values())
    return {k:float(np.median(v)) for k,v in data.items()}
def check(d,details):
    name=d['mode'];env(d)
    top=name[-1] in '01'
    arms=['B','G8'] if name=='props' else ['G7','G8']
    assert list(d['meta'])==arms
    m,n=d['meta'].values()
    assert m['visibility']==n['visibility'] and m['settings']==n['settings']==prior['settings']
    assert m['sizes'][:2]==n['sizes'][:2]
    assert m['sizes'][2]>=n['sizes'][2]
    assert n['info']['node_include']==['personid' if top else 'id','firstname','lastname']
    assert not m['info'].get('node_include')
    if top:
        g=read('block/graph'+name[-1])
        groups=['G1'] if name.startswith(('check','multi')) else ['G1','G2','G3','G4','G5']
        assert all(('sum(' in q)==(not name.startswith('rt')) for q in d['queries'].values())
        expected={(x['query'],x['case']-1):x['answer'] for x in work if x['query'] in groups}
    else:
        g=manifest
        groups=['IS3','BN','IC1','IC11'] if name=='confirm' else ['IS3','BN','IS1','IC11','IC1','BH']
        assert d['queries']=={a:prior['queries'][a]['g7'] for a in groups}
        assert m['visibility']==prior['visibility'] and n['sizes']==read('phaseC')['meta']['store_bytes']
        assert m['sizes']==(n['sizes'] if name=='props' else prior['store_bytes'])
        expected={(a,i):r['hash'] for a in groups for i,r in enumerate(cases[a])}
    assert list(d['queries'])==groups
    for z in [m,n]:
        assert [z['info']['build_vertex_roots'],z['info']['build_edge_roots']]==[g['nodes'],g['edges']]
    nr=640 if name.startswith('multi') else 320 if name.startswith(('check','multi')) else 160 if name in ('rt0','rt1','confirm') else 80 if top else 60
    if name.startswith('multi'):
        assert len(d['rotations'])==8 and len({i for z in d['rotations'] for i in z['pids']})==16
        assert all(z['warm_checks']==120 for z in d['rotations'])
    assert len(d['rounds'])==nr+12
    mat={a:np.zeros((nr,5 if top else len(cases[a]),2)) for a in groups}
    want=sorted((a,i,k) for a,i in expected for k in arms)
    for pos,z in enumerate(d['rounds']):
        assert (z['phase'],z['rep'])==(('warm',pos) if pos<12 else ('main',pos-12))
        seq=[(a,i,k) for a,i,k,_,_ in z['obs']]
        assert sorted(seq)==want
        if pos%2:assert seq==[(a,i,arms[1-arms.index(k)]) for a,i,k in prev]
        prev=seq
        for a,i,k,t,h in z['obs']:
            assert t>0 and h==expected[a,i]
            if pos>=12:mat[a][pos-12,i,arms.index(k)]=t/1e6
    assert sorted((x['query'],x['i'],x['arm']) for x in details)==want
    for x in details:
        p=x['plan']['Plan'];s=x['stats'];a=x['query'];i=x['i'];k=x['arm']
        assert p['Actual Rows']==(1 if top else cases[a][i]['rows']) and p['Shared Read Blocks']==0
        if top:
            assert s['edge_heap']==0 and s['rows']==next(v['reached'] for v in work if v['query']==a and v['case']==i+1)
        if a in ['BN','IS3','BH','IS1']:
            assert s['edge_heap']==0 and s['vertex_inline']+s['vertex_heap']==s['rows']
            if a in ('IS3','BN') and k!='G8':assert s['vertex_inline']==0
            if a=='BH':assert s['vertex_heap']==0
    return arms,mat
def metrics(x):
    base,new=np.median(x,axis=0).mean(0)
    n=len(x)//2
    rng=np.random.default_rng(7731+n)
    draws=(rng.integers(n,size=(4000,n,1))*2+np.arange(2)).reshape(-1,2*n)
    b=np.concatenate([np.median(x[z],axis=1).mean(1) for z in np.array_split(draws,40)])
    lo,hi=np.quantile(100*(1-b[:,1]/b[:,0]),[.025,.975])
    return dict(base_ms=base,g8_ms=new,saved_pct=100*(1-new/base),lo=lo,hi=hi,
        base_p95=np.quantile(x[:,:,0],.95),g8_p95=np.quantile(x[:,:,1],.95))
modes='business props t0 t1 rt0 rt1 check0 check1 confirm multi0 multi1'.split()
def run(modes=modes):
    ref=block()
    summaries=[];inputs=[];counts=[];stores=[]
    for mode in modes:
        d=read(mode);detail=read(mode+'-plans')
        arms,mat=check(d,detail)
        print(mode,'checked',flush=True)
        for k,z in d['meta'].items():
            node,rxd,dense=[v/1048576 for v in z['sizes']]
            stores.append(dict(mode=mode,arm=k,node=node,rxd=rxd,dense=dense,total=node+rxd+dense,build_ms=z['build_ms']))
        for a,x in mat.items():
            total=dict(mode=mode,query=a,base=arms[0],n=x.shape[1],rounds=len(x),**metrics(x))
            times=[]
            for i,v in enumerate(np.median(x,axis=0)):
                old,new=v
                neo=ref.get((mode,a,i),'')
                if neo:times.append(neo)
                args=next({k:z[k] for k in ['vid','depth','dir']} for z in work if z['query']==a and z['case']==i+1) if a.startswith('G') else cases[a][i]['args']
                inputs.append(dict(mode=mode,query=a,case=i+1,args=json.dumps(args,ensure_ascii=False),base=arms[0],
                  base_ms=old,g8_ms=new,neo_ms=neo,saved_pct=100*(1-new/old)))
            total['neo_ms']=np.mean(times) if times else ''
            summaries.append(total)
            for k in arms:
                rows=[z['stats'] for z in detail if z['arm']==k and z['query']==a]
                if a in ('IC1','IC11'):continue
                cols='rows vertex_heap vertex_inline edge_heap edge_vm directories leaves heap_groups heap_batch_rows direct_rows'.split()
                counts.append(dict(mode=mode,query=a,arm=k,**{f:sum(r[f] for r in rows) for f in cols}))
    for name,obj in [('summary',summaries),('inputs',inputs),('counters',counts),('storage',stores)]:tab(name,obj)
if __name__=='__main__':run(sys.argv[1:] or modes)
