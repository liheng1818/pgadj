"""Recheck all measurements and derive the tables without a running server."""
from pathlib import Path
import sys, csv, json, hashlib
import numpy as np
assert __debug__
R=Path('results')
L=Path('../ldbcprops/results')
def read(p):return json.loads(p.read_text())
def tab(name,items):
    with (R/(name+'.csv')).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=items[0]);w.writeheader();w.writerows(items)
def picks(n):
    return (np.random.default_rng(8521+n).integers(n//2,size=(4000,n//2,1))*2+np.arange(2)).reshape(-1,n)
def metric(x):return np.median(x,axis=0).mean(0)
def bootstrap(x):
    return np.concatenate([np.median(x[p],axis=1).mean(1) for p in np.array_split(picks(len(x)),10)])
def ci(x):return list(np.quantile(x,[.025,.975]))
def nodes(plan):
    yield plan
    for sub in plan.get('Plans',[]):yield from nodes(sub)
def check(t,ct,plans):
    cases=read(R/'cases.json')
    assert cases==read(L/'cases.json') and read(R/'input.json')==read(L/'input.json')
    assert t['begin']['memory.events']==t['end']['memory.events']
    assert t['affinity']==[0,1]
    meta=t['meta'];N=len(cases['B'])
    assert N==16 and len(meta['checks'])==N
    assert meta['queries']['b']==read(L/'pair.json')['meta']['queries']['B']
    assert meta['queries']['pk']==read(L/'pair.json')['queries']['BN']
    assert all(meta['checks'][i]['rows']==c['sum'][0] for i,c in enumerate(cases['BN']))
    assert len(t['rounds'])==66
    arms=list(meta['queries'])
    assert arms==['g4','b','g4pk','pk','direct','batch','raw_pk','raw_direct','raw_batch']
    mats={k:np.zeros((16 if k.startswith('raw_') else 32,N)) for k in arms}
    samples=[];prev={}
    for r in t['rounds']:
        ag=r['group']=='agg'
        assert r['phase'] in ('main','warm') and r['group'] in ('agg','raw')
        segment=arms[:6] if ag else arms[6:]
        assert sorted((k,i) for k,i,n,h in r['obs'])==sorted((k,i) for i in range(N) for k in segment)
        for i in range(N):
            seq=[k for k,j,n,h in r['obs'] if j==i]
            if r['rep']%2:assert seq==prev[i][::-1]
            prev[i]=seq
        for pos,(k,i,ns,h) in enumerate(r['obs']):
            assert ns>0
            expected=cases['B' if k in ('b','g4') else 'BN'][i] if ag else meta['checks'][i]
            assert h==expected['hash']
            if r['phase']=='main':
                assert mats[k][r['rep'],i]==0
                mats[k][r['rep'],i]=ns/1e6
            samples.append(dict(group=r['group'],phase=r['phase'],rep=r['rep']+1,position=pos+1,arm=k,case=i+1,client_ns=ns))
    assert all(a.min()>0 for a in mats.values())
    for k in arms[:6]:
        for i,c in enumerate(cases['BN']):
            n=c['sum'][0]
            z=ct[k][i];s=z['stats'];pl=plans[k][i]['Plan']
            assert z['reads']==pl['Shared Read Blocks']==0 and z['hits']==pl['Shared Hit Blocks']
            assert z['vid_probes']==sum(x['Actual Loops'] for x in nodes(pl) if x.get('Index Name')=='vertex_pkey')==(n if k.endswith('pk') else 0)
            assert s['rows']==n and s['vertex_heap']==(n if k in ('direct','batch') else 0)
            assert not s['edge_heap'] and not s['result_spilled'] and s['edge_vm']==ct['g4'][i]['stats']['edge_vm']
            if k=='batch':
                layers=s['physical_by_layer']
                assert sum(x[1] for x in layers)==n
                assert s['heap_groups']==sum(x[2] for x in layers if x[0]==2 or s['route_rows'])
                assert s['heap_batch_rows']==sum(x[1] for x in layers if x[0]==2 or s['route_rows'])
    return mats,samples
def historical(t):
    ref=read(L/'pair.json');neo=read(L/'neo.json')
    for k in ('settings','visibility','store_bytes','counts'):assert t['meta'][k]==ref['meta'][k]
    assert neo['meta']['store']=='block-block-1.1' and neo['meta']['counts']==t['meta']['counts']
    assert neo['affinity']==ref['affinity']==t['affinity']
    for k in ('cpu.max','memory.max'):assert neo['begin'][k]==ref['begin'][k]==t['begin'][k]
    cases=read(R/'cases.json')
    out={}
    for eng,d in [('history',ref),('neo',neo)]:
        values=np.zeros((16,16,2))
        for rec in d['rounds']:
            if rec['phase']!='main':continue
            for a,i,ns,h,*rest in rec['obs']:
                if a not in ['B','BN']:continue
                if eng=='history':
                    which='alt' if a=='BN' else 'q'
                    ns,h=ns[which],h[which]
                else:h=rest[0]
                assert h==cases[a][i]['hash']
                values[rec['rep'],i,int(a=='BN')]=ns/1e6
        assert values.min()>0
        b,n=metric(values);out[eng]=[b,n,n-b]
    assert round(out['history'][2],3)==5.287
    return out
def topologies():
    work=read(Path('../g1/results/work.json'))
    result=[]
    for g in range(2):
        obj=read(R/f'topo{g}.json')
        assert obj['graph']==g and len(obj['rounds'])==40
        assert obj['begin']['memory.events']==obj['end']['memory.events']
        mat=np.zeros((32,25,2))
        for r in obj['rounds']:
            assert len(set((i,k) for i,k,ns in r['obs']))==50
            if r['phase']=='main':
                for i,k,ns in r['obs']:mat[r['rep'],i,k]=ns/1e6
        assert mat.min()>0
        for query in ['G1','G2','G3','G4','G5','ALL']:
            a=mat[:,[i for i,x in enumerate(work) if query=='ALL' or x['query']==query],:]
            t0,t1=metric(a);sd=bootstrap(a);lo,hi=ci(100*(sd[:,1]/sd[:,0]-1))
            result.append(dict(graph=['KNOWS','MIX'][g],query=query,inputs=a.shape[1],g4_ms=t0,g5_ms=t1,
                               change_pct=100*(t1/t0-1),low=lo,high=hi))
    extra=read(R/'extra-g2.json')
    assert extra['graph']==0 and len(extra['rounds'])==140
    assert extra['queries']==[q for x,q in zip(work,read(R/'topo0.json')['queries']) if x['query']=='G2']
    assert extra['begin']['memory.events']==extra['end']['memory.events']
    mat=np.zeros((128,5,2))
    for r in extra['rounds']:
        assert len(set((i,k) for i,k,ns in r['obs']))==10
        if r['phase']=='main':
            for i,k,ns in r['obs']:mat[r['rep'],i,k]=ns/1e6
    assert mat.min()>0
    t0,t1=metric(mat);sd=bootstrap(mat);lo,hi=ci(100*(sd[:,1]/sd[:,0]-1))
    result.append(dict(graph='KNOWS',query='G2-extra',inputs=5,g4_ms=t0,g5_ms=t1,
                       change_pct=100*(t1/t0-1),low=lo,high=hi))
    return result
def run():
    t=read(R/'times.json');c=read(R/'counters.json');p=read(R/'plans.json')
    historical_values=historical(t)
    x,samples=check(t,c,p)
    vals={k:metric(v) for k,v in x.items()}
    boot={k:bootstrap(v) for k,v in x.items()}
    summary=[];comp=[]
    for k,m in x.items():
        h=len(m)//2
        summary.append(dict(arm=k,calls=m.size,mean_median_ms=vals[k],first_half_ms=metric(m[:h]),second_half_ms=metric(m[h:]),pooled_p95_ms=np.quantile(m,.95)))
    for k in ['g4pk','pk','direct','batch']:
        b='g4' if k=='g4pk' else 'b'
        delta=vals[k]-vals[b];dv=boot[k]-boot[b]
        lo,hi=ci(dv)
        frac=100*(1-delta/(vals['pk']-vals['b']))
        fl,fh=ci(100*(1-dv/(boot['pk']-boot['b'])))
        comp.append(dict(arm=k,delta_ms=delta,low=lo,high=hi,less_pct=frac,less_lo=fl,less_hi=fh,
                         scaled_to_historical=historical_values['history'][2]*(1-frac/100)))
    inputs=[]
    for i,item in enumerate(read(R/'cases.json')['BN']):
        s=c['batch'][i]['stats']
        med={k:np.median(m[:,i]) for k,m in x.items()}
        inputs.append(dict(case=i+1,personId=item['args']['personId'],vertices=item['sum'][0],**med,
            pk_delta=med['pk']-med['b'],direct_delta=med['direct']-med['b'],batch_delta=med['batch']-med['b'],
            grouped=s['heap_batch_rows'],groups=s['heap_groups'],direct_rows=s['rows']-s['heap_batch_rows'],
            vid_probes=c['pk'][i]['vid_probes'],pk_hits=c['pk'][i]['hits'],direct_hits=c['direct'][i]['hits'],batch_hits=c['batch'][i]['hits']))
    effects=[]
    for b,k in [('g4','b'),('pk','direct'),('pk','batch'),('direct','batch'),('raw_pk','raw_batch'),('raw_direct','raw_batch')]:
        low,high=ci(boot[b]-boot[k]);fl,fh=ci(100*(1-boot[k]/boot[b]))
        effects.append(dict(base=b,variant=k,saved_ms=vals[b]-vals[k],ms_lo=low,ms_hi=high,
                     saved_pct=100*(1-vals[k]/vals[b]),pct_lo=fl,pct_hi=fh,
                     wins=sum(int(row[b]>row[k]) for row in inputs)))
    topo=topologies()
    out=dict(historical=historical_values,arms=vals,projection=comp,effects=effects,topology=topo)
    for key,l in [('summary',summary),('projection',comp),('effects',effects),('inputs',inputs),('samples',samples),('topology',topo)]:tab(key,l)
    (R/'analysis.json').write_text(json.dumps(out,indent=2))
    return out
if __name__=='__main__':run()
