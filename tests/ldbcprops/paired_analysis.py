from analyze import *
def paired_summary():
    r=load(R/'pair.json');ref=load(R/'pg.json')
    assert r['affinity']==[0,1] and r['begin']['memory.events']==r['end']['memory.events']
    for key in ('settings','store_bytes','counts','queries'):assert r['meta'][key]==ref['meta'][key]
    assert r['begin']['cpu.max']==ref['begin']['cpu.max'] and r['begin']['memory.max']==ref['begin']['memory.max']
    assert len(r['rounds'])==len(ref['rounds'])==28
    plans=load(R/'pair-plans.json')
    counts=load(R/'pair-counters.json')
    changed={a for a in cases if r['queries'][a]!=ref['meta']['queries'][a]}
    assert set(cases)-changed=={'T','E','B','BH'}
    samples=[];ops=[];by_input=[]
    store={k:{a:np.zeros((16,len(cs))) for a,cs in cases.items()} for k in ['q','alt']}
    for p,b in zip(r['rounds'],ref['rounds']):
        assert p['phase']==b['phase'] and p['rep']==b['rep'] and len(p['obs'])==len(b['obs'])==200
        for index,(obs,x) in enumerate(zip(p['obs'],b['obs'])):
            a,i,ts,checks=obs
            assert (a,i)==tuple(x[:2])
            assert set(ts)==set(checks)==({'q','alt'} if a in changed else {'q'})
            assert all(h==x[4] for h in checks.values())
            if a in changed:assert list(ts)[0]==('alt' if (i+p['rep'])%2 else 'q')
            for key,t in ts.items():
                assert t>0
                samples.append(dict(variant=key,phase=p['phase'],rep=p['rep']+1,position=index+1,query=a,case=i+1,client_ns=t))
            if b['phase']=='main':
                for key in store:store[key][a][b['rep'],i]=ts.get(key,ts['q'])/1e6
    for a in cases:
        for i,c in enumerate(cases[a]):
            for variant,plan in plans[a][i].items():
                pl=plan['Plan']
                assert pl['Actual Rows']==c['rows']
                tree=list(flatten(pl,'pg'))
                st=counts[a][i][variant]
                if a in ('IS3','VE','E'):assert st['rows']==st['edge_heap']+st['edge_vm']
                scans=sum(x['Actual Loops'] for x in tree if x.get('Relation Name')=='vertex' and x['Node Type']=='Seq Scan')
                probes=sum(x['Actual Loops'] for x in tree if x.get('Index Name')=='vertex_pkey')
                ops.append(dict(query=a,case=i+1,variant=variant,seq_loops=scans,vid_probes=probes,
                    graph_calls=sum(x['Actual Loops'] for x in tree if x['Node Type']=='Function Scan'),shared_reads=pl.get('Shared Read Blocks',0),
                    hits=pl.get('Shared Hit Blocks',0),pg_ops=' / '.join(x['Node Type']+':'+str(x.get('Index Name',x.get('Relation Name',x.get('Function Name','')))) for x in tree)))
    rng=np.random.default_rng(8590)
    picks=(rng.integers(8,size=(4000,8,1))*2+np.arange(2)).reshape(-1,16)
    data={};diff=[]
    for key in store:
        for a,m in store[key].items():
            assert m.min()>0
            data[key,a]=np.median(m,axis=0).mean(),np.median(m[picks],axis=1).mean(1)
            for i,x in enumerate(np.median(m,axis=0)):
                by_input.append(dict(query=a,case=i+1,variant=key,median_ms=x,rows=cases[a][i]['rows']))
    def compare(a,k0,k1,base,mode):
        x,b=data[k1,a];y,d=data[k0,base];lo,hi=np.quantile(b/d-1,[.025,.975])
        diff.append(dict(mode=mode,base=base,query=a,baseline=y,variant=x,ms=x-y,pct=100*(x/y-1),lo=100*lo,hi=100*hi))
    for a in cases:
        if a in changed:compare(a,'q','alt',a,'rewrite')
    for base,a in [('T','V'),('T','E'),('T','VE'),('V','VE'),('B','BH'),('B','BN'),('W','WE')]:
        compare(a,'alt','alt',base,'projection')
    for k,v in [('pair-samples',samples),('pair-inputs',by_input),('pair-plans',ops),('pair-effects',diff)]:table(k,v)
    for a in ['IS1','IS3','IC1','IC11','V','BN']:
        print(a,[[sum(x[k] for x in ops if x['query']==a and x['variant']==who) for k in ['seq_loops','vid_probes','graph_calls']] for who in ['q','alt']])
    for x in diff:print(x['mode'],x['base'],x['query'],*[round(x[k],3) for k in ['baseline','variant','pct','lo','hi']])
    print('PASS',len(samples),'samples')
if __name__=='__main__':paired_summary()
