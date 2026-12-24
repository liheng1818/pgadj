"""Matched rounds within each PG comparison. Block sampled independently."""
from audit import R,REF,load,arms,graphs,work,audit,csvwrite
import numpy as np
def draws(rng):
    return (rng.integers(8,size=(4000,8,1))*2+np.arange(2)).reshape(-1,16)

def values(raw,kind,arm,engines,metric,picks):
    repeats=3 if kind=='control' and arm in ('SQL','T') else 1
    mat=np.zeros((len(engines),16,25,repeats))
    for r in raw['rounds']:
        if r.get('kind','neo')!=kind or r['phase']!='main':continue
        for z in r['rows']:
            if z['arm']!=arm:continue
            for k,who in enumerate(engines):
                obs=z['obs'][who] if kind!='neo' else z
                mat[k,r['rep'],z['i'],z.get('sub',0)]=obs[metric]/1e6
    assert mat.min()>0
    v=np.median(mat,axis=3)
    return {name:(np.median(t,axis=0),np.median(t[picks],axis=1),t) for name,t in zip(engines,v)}

def aggregates(v,span,div):
    return {k:(x[span].sum()/div,b[:,span].sum(-1)/div,u[:,span]) for k,(x,b,u) in v.items()}

def ratio(out,v,k):
    if k not in v:return
    x,b,t=v['g3']
    y,c,l=v[k]
    key='over_'+k
    out[k+'_ms']=y;out[key]=x/y
    out[key+'_lo'],out[key+'_hi']=np.quantile(b/c,[.025,.975])
    for label,sl in [('first',slice(0,8)),('last',slice(8,16))]:
        out[key+'_'+label]=np.median(t[sl],axis=0).sum()/np.median(l[sl],axis=0).sum()
def generate():
    gates=audit()
    rows=[];controls=[];seeds=[];diagnostics=[];spaces=[];targets=[];raw=[];earlier=[]
    for m,g in enumerate(graphs):
        p=load(R/f'pg{m}.json');n=load(R/f'neo{m}.json')
        rng=np.random.default_rng(8309+m)
        pr,ct,nr=draws(rng),draws(rng),draws(rng)
        branches=p['config']['branches']
        # Same input and T/SQL/E repetitions. Retain the earlier pass and
        # normalize each version to the references in its own run.
        for label,rawpg in [('B',load(R/'phaseB'/f'pg{m}.json')),('C',p)]:
            for d in rawpg['rounds']:
                assert len(d['rows'])==(150 if d['kind']=='paired' else 175)
            for arm in ['T','SQL','E']:
                engines=['g1','g3'] if arm=='E' else ['g1','compact','g3']
                primary=values(rawpg,'control',arm,engines,'e2e' if arm=='SQL' else 'ns',ct)
                times={name:x[0].sum() for name,x in primary.items()}
                earlier.append(dict(stage=label,graph=g,arm=arm,g1_ms=times['g1'],g3_ms=times['g3'],
                    compact_ms=times.get('compact',''),over_g1=times['g3']/times['g1'],
                    over_compact=times['g3']/times['compact'] if 'compact' in times else ''))
        for engine in ['compact','g2','g3']:
            store=branches[engine]['store_bytes']
            spaces.append(dict(graph=g,layout=engine,node=store[0],rxd=store[1],dense=store[2],total=sum(store),
                over_g2=sum(store)/sum(branches['g2']['store_bytes']),
                over_compact=sum(store)/sum(branches['compact']['store_bytes'])))
        for i,w in enumerate(work):
            t=p['config']['topology'][i]
            diagnostics.append(dict(graph=g,query=w['query'],case=w['case'],vid=w['vid'],depth=w['depth'],direction=w['dir'],
                examined=t[2],packed=t[0],direct=p['config']['direct'][i],dense_leaves=t[1],covered_decodes=p['config']['property'][i][2],reached=w['reached']))
        for r in p['rounds']+n['rounds']:
            kind=r.get('kind','neo')
            for z in r['rows']:
                for k,item in (z['obs'] if kind!='neo' else {'neo':z}).items():
                    x=work[z['i']]
                    raw.append(dict(graph=g,kind=kind,phase=r['phase'],round=r['rep']+1,repeat=1+z.get('sub',0),
                        query=x['query'],case=x['case'],arm=z['arm'],engine=k,loop_ns=item.get('ns',''),client_ns=item['e2e'],
                        examined=item.get('examined',''),edge_heap=item.get('ecount','') if k!='neo' else '',
                        vertex_heap=item.get('vcount','') if k!='neo' else '',reads=item.get('reads','')))
        for a in arms+['SQL']:
            for metric in (['e2e'] if a=='SQL' else ['ns','e2e']):
                scope='sql' if a=='SQL' else 'loop' if metric=='ns' else 'client'
                v=values(p,'paired',a,['g2','g3'],metric,pr)
                if a!='SQL':v.update(values(n,'neo',a,['neo'],metric,nr))
                for i,x in enumerate(work):
                    seeds.append(dict(graph=g,scope=scope,query=x['query'],case=x['case'],vid=x['vid'],arm=a,
                        g2_ms=v['g2'][0][i],g3_ms=v['g3'][0][i],neo_ms=v['neo'][0][i] if a!='SQL' else ''))
                c=None
                if a in ('T','SQL','E') and scope!='client':
                    c=values(p,'control',a,['g1','g3'] if a=='E' else ['g1','compact','g3'],metric,ct)
                for j in range(6):
                    q='ALL' if j==5 else f'G{j+1}'
                    span=slice(None) if j==5 else slice(5*j,5*j+5)
                    div=1 if j==5 else 5
                    y=aggregates(v,span,div)
                    item=dict(graph=g,query=q,arm=a,scope=scope,g3_ms=y['g3'][0])
                    ratio(item,y,'g2');ratio(item,y,'neo')
                    rows.append(item)
                    if c:
                        y=aggregates(c,span,div)
                        item=dict(graph=g,query=q,arm=a,scope=scope,g3_ms=y['g3'][0])
                        ratio(item,y,'g1');ratio(item,y,'compact')
                        controls.append(item)
                        if j==5:
                            for k in (['g1'] if a=='E' else ['g1','compact']):
                                key='over_'+k;v0=item[key];limit=.50 if a=='E' else 1.05
                                targets.append(dict(graph=g,arm=a,reference=k,limit=limit,ratio=v0,lower=item[key+'_lo'],
                                  upper=item[key+'_hi'],change_pct=100*(v0-1),result='PASS' if v0<=limit else 'MISS'))
    assert [len(rows),len(controls),len(seeds),len(raw)]==[132,36,550,51800]
    return dict(iterations=earlier,acceptance=gates,summary=rows,controls=controls,targets=targets,space=spaces,seeds=seeds,
        diagnostics=diagnostics,samples=raw)
if __name__=='__main__':
    results=generate()
    for k,items in results.items():csvwrite(k,items)
    for r in results['targets']:print(r['graph'],r['arm'],r['reference'],round(r['change_pct'],2),r['result'])
