"""G2 latency aggregates. Within-PG paired blocks, independent Neo4j replay."""
from audit import ARMS,GRAPHS,R,REF,audit,read,work,write
import numpy as np

def matrix(src,engine,metric):
    mat=np.empty((16,len(ARMS),25))
    for d in src['rounds']:
        if d['phase']!='main':continue
        for x in d['rows']:
            z=x if engine=='neo' else x[engine]
            mat[d['rep'],ARMS.index(x['arm']),x['i']]=z[metric]/1e6
    return mat

def draws(rng):
    return (2*rng.integers(8,size=(4000,8,1))+np.arange(2)).reshape(-1,16)

def summary(data,picks):
    return np.median(data,axis=0),np.array([np.median(m[picks],axis=1) for m in data.transpose(1,0,2)])

def ci(name,x):
    lo,hi=np.quantile(x,[0.025,0.975])
    return {name+'_lo':float(lo),name+'_hi':float(hi)}

def comparisons(values):
    g1,g2,neo=values
    return dict(g1_ms=g1,g2_ms=g2,neo_ms=neo,g2_over_g1=g2/g1,g2_over_neo=g2/neo,
                saved_pct=100*(1-g2/g1),speedup=g1/g2)

def generate():
    gates=audit()
    rows=[];seeds=[];space=[];first=[];rounds=[];yielded=[];samples=[]
    for m,graph in enumerate(GRAPHS):
        p=read(R/f'pg{m}.json')
        n=read(REF/f'neo{m}.json')
        initial=read(R/'initial'/f'pg{m}.json')
        for tag,src,key in [('G1',p,'base'),('initial',initial,'social'),('G2',p,'social')]:
            v=src['config']['store_bytes'][key]
            assert v[0]==p['config']['store_bytes']['base'][0]
            space.append(dict(graph=graph,layout=tag,node_bytes=v[0],rxd_bytes=v[1],dense_bytes=v[2],
                      total_bytes=sum(v),growth_pct=100*(sum(v)/sum(p['config']['store_bytes']['base'])-1)))
        for tag,src in [('base',p),('next',p),('neo',n)]:
            for d in src['rounds']:
                r=dict(graph=graph,engine=tag,phase=d['phase'],rep=d['rep']+1)
                for a in ARMS:
                    r[a]=sum((v if tag=='neo' else v[tag])['ns'] for v in d['rows'] if v['arm']==a)/1e6
                rounds.append(r)
                for v in d['rows']:
                    z=v if tag=='neo' else v[tag]
                    x=work[v['i']]
                    samples.append(dict(graph=graph,engine=tag,phase=d['phase'],rep=d['rep']+1,
                            query=x['query'],case=x['case'],vid=x['vid'],arm=v['arm'],
                            loop_ns=z['ns'],client_ns=z['e2e'],examined=z['examined'],reached=z['reached'],
                            vertex_heap=z['vcount'] if tag!='neo' else '',
                            edge_heap=z['ecount'] if tag!='neo' else '',
                            neo_vertex_props=z['vcount'] if tag=='neo' else '',
                            neo_edge_props=z['ecount'] if tag=='neo' else '',
                            vertex_vm=z.get('vvm',''),edge_vm=z.get('evm',''),
                            vsum=z['vsum'],esum=z['esum'],reads=z['reads']))
        for metric,scope in [('ns','loop'),('e2e','client')]:
            rng=np.random.default_rng(80702+m)
            pi,ni=draws(rng),draws(rng)
            sets=[matrix(p,'base',metric),matrix(p,'next',metric),matrix(n,'neo',metric)]
            stats=[summary(x,k) for x,k in zip(sets,[pi,pi,ni])]
            for k,a in enumerate(ARMS):
                for i,x in enumerate(work):
                    seeds.append(dict(graph=graph,scope=scope,query=x['query'],case=x['case'],vid=x['vid'],
                        arm=a,**comparisons([u[k,i] for u,_ in stats]),reached=x['reached'],examined=x['examined']))
                for j in range(6):
                    idx=slice(5*j,5*j+5) if j<5 else slice(None)
                    div=5 if j<5 else 1
                    q=f'G{j+1}' if j<5 else 'ALL'
                    times=[x[k,idx].sum()/div for x,_ in stats]
                    added=[t-x[0,idx].sum()/div for t,(x,_) in zip(times,stats)]
                    b,c,d=[y[k,:,idx].sum(-1)/div for _,y in stats]
                    r=dict(graph=graph,scope=scope,query=q,arm=a,**comparisons(times),
                        **ci('g2_over_g1',c/b),**ci('g2_over_neo',c/d),
                        g1_added_ms=added[0],g2_added_ms=added[1],neo_added_ms=added[2],
                        g1_edge_fetch=sum(x['examined'] for x in work[idx])/div if 'E' in a else 0,
                        g2_edge_fetch=0,pg_vertex_fetch=sum(x['reached'] for x in work[idx])/div if a in ('N','V','VE') else 0,
                        faster_than_g1=int((stats[1][0][k,idx]<stats[0][0][k,idx]).sum()),
                        faster_than_neo=int((stats[1][0][k,idx]<stats[2][0][k,idx]).sum()))
                    for label,span in [('first',slice(0,8)),('last',slice(8,16))]:
                        base,new,neo=[np.median(s[span,k,idx],axis=0).sum() for s in sets]
                        r[label+'_over_g1']=new/base
                        r[label+'_over_neo']=new/neo
                    rows.append(r)
                    if j==5:
                        print(graph,scope,a,*[round(v,3) for v in times+[r['g2_over_g1'],r['g2_over_neo']]])
                        if scope=='loop':
                            orig=[np.median(matrix(initial,t,metric)[:,k,:],axis=0).sum() for t in ['base','next']]
                            first.append(dict(graph=graph,arm=a,initial_g1_ms=orig[0],initial_g2_ms=orig[1],
                                initial_ratio=orig[1]/orig[0],final_g1_ms=times[0],final_g2_ms=times[1],final_ratio=times[1]/times[0]))
                            if a in ('T','E'):
                                for field,limit in ([('g2_over_g1',1.10)] if a=='T' else [('g2_over_g1',.50),('g2_over_neo',1.20)]):
                                    yielded.append(dict(graph=graph,arm=a,metric=field,limit=limit,value=r[field],
                                         ci_low=r[field+'_lo'],ci_high=r[field+'_hi'],result='PASS' if r[field]<=limit else 'MISS'))
    assert (len(rows),len(seeds),len(space),len(first),len(rounds),len(yielded))==(120,500,6,10,168,6)
    assert len(samples)==21000
    return dict(samples=samples,acceptance=gates,summary=rows,seeds=seeds,space=space,initial=first,rounds=rounds,targets=yielded)
if __name__=='__main__':
    for name,items in generate().items():write(name,items)
