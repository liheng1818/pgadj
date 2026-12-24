"""One median per seed. Resample paired PostgreSQL rounds and independent Block rounds."""
from audit import R,N,load,graphs,arms,modes,who,work,audit,csvwrite
import numpy as np
def draws(rng):
    return (rng.integers(8,size=(4000,8,1))*2+np.arange(2)).reshape(-1,16)
def values(p,a,metric,picks,block=False):
    names=['neo'] if block else who(a,'route_rows' in p['config']['stats']['g4'][0])
    repeats=3 if not block and a in ('T','SQL') else 1
    buf=np.zeros((len(names),16,25,repeats))
    for r in p['rounds']:
        if r['phase']!='main':continue
        for z in r['rows']:
            if z['arm']!=a:continue
            for j,k in enumerate(names):
                d=z if block else z['obs'][k]
                buf[j,r['rep'],z['i'],z.get('sub',0)]=d[metric]/1e6
    assert buf.min()>0
    ans={}
    for k,t in zip(names,np.median(buf,axis=3)):
        b=np.median(t[picks],axis=1) if picks is not None else None
        ans[k]=(np.median(t,axis=0),b,t)
    return ans
def row(v,g,q,a,scope,span,div):
    x,bs,t=v['g4']
    out=dict(graph=g,query=q,arm=a,scope=scope,g4_ms=x[span].sum()/div)
    for k in ['g3','off','neo']:
        if k not in v:continue
        # The second pair has its own measurement of the covered graph.
        x,bs,t=v['cover'] if k=='off' and 'cover' in v else v['g4']
        if k=='off':out['cover_ms']=x[span].sum()/div
        y,ref,u=v[k]
        key='over_'+k
        out[k+'_ms']=y[span].sum()/div
        out[key]=x[span].sum()/div/out[k+'_ms']
        out[key+'_lo'],out[key+'_hi']=np.quantile(bs[:,span].sum(1)/ref[:,span].sum(1),[.025,.975])
        for label,sl in [('first',slice(0,8)),('last',slice(8,16))]:
            out[key+'_'+label]=np.median(t[sl,span],axis=0).sum()/np.median(u[sl,span],axis=0).sum()
    return out
def generate():
    tables={'acceptance':audit(),'summary':[],'targets':[],'seeds':[],'diagnostics':[],'space':[],'iterations':[],'samples':[],'crosscheck':[]}
    for m,g in enumerate(graphs):
        old=load(R/f'phaseC/pg{m}.json')
        p=load(R/f'pg{m}.json')
        n=load(N/f'neo{m}.json')
        rng=np.random.default_rng(8404+m)
        pr,nr=draws(rng),draws(rng)
        # Repeat only topology and the non-covered text control after
        # reversing the physical build order. Keep the two runs separate.
        rev=load(R/f'reverse/pg{m}.json')
        phase_d=load(R/f'phaseD/pg{m}.json')
        rp=draws(rng)
        for a in ('T','SQL','N'):
            metric='ns' if a!='SQL' else 'e2e'
            original=values(phase_d,a,metric,pr)
            flipped=values(rev,a,metric,rp)
            for j in range(6):
                span=slice(None) if not j else slice(5*(j-1),5*j)
                q='ALL' if not j else 'G'+str(j)
                for ref in (['g3','off'] if a!='N' else ['g3']):
                    def relative(t):
                        x,b,_=t['g4']
                        y,c,_=t[ref]
                        return x[span].sum()/y[span].sum(),b[:,span].sum(1)/c[:,span].sum(1)
                    a0,b0=relative(original)
                    a1,b1=relative(flipped)
                    lo,hi=np.quantile(np.sqrt(b0*b1),[.025,.975])
                    tables['crosscheck'].append(dict(graph=g,query=q,arm=a,reference=ref,main=a0,reverse=a1,
                        geomean=np.sqrt(a0*a1),lower=lo,upper=hi,reverse_g4_ms=flipped['g4'][0][span].sum()/(5 if j else 1),
                        reverse_ref_ms=flipped[ref][0][span].sum()/(5 if j else 1)))
        for k,info in p['config']['branches'].items():
            st=info['store_bytes']
            tables['space'].append(dict(graph=g,layout=k,node=st[0],rxd=st[1],dense=st[2],total=sum(st)))
        for i,w in enumerate(work):
            z=p['config']['stats']['g4'][i];base=p['config']['stats']['off'][i]
            tables['diagnostics'].append(dict(graph=g,query=w['query'],case=w['case'],vid=w['vid'],depth=w['depth'],direction=w['dir'],
                reached=w['reached'],examined=w['examined'],vertex_inline=z['vertex_inline'],vertex_heap=z['vertex_heap'],
                off_heap=base['vertex_heap'],off_inits=base['vertex_fetch_inits'],edge_heap=z['edge_heap'],
                packed=z['packed_keys'],direct=z['direct_keys'],terminal=z['terminal_rows'],leaves=z['leaves'],route_rows=z['route_rows'],route_pages=z['route_pages']))
        for src in (p,n):
            for r in src['rounds']:
                for z in r['rows']:
                    w=work[z['i']]
                    for k,d in z.get('obs',{'neo':z}).items():
                        tables['samples'].append(dict(graph=g,phase=r['phase'],round=r['rep']+1,repeat=z.get('sub',0)+1,
                            query=w['query'],case=w['case'],arm=z['arm'],engine=k,loop_ns=d.get('ns',''),client_ns=d['e2e'],
                            examined=d.get('examined',''),reads=d.get('reads',''),inline=d.get('inline',''),
                            vertex_heap=d.get('vcount','') if k!='neo' else '',edge_heap=d.get('ecount','') if k!='neo' else ''))
        for a in arms:
            for scope in (['sql'] if a in ('SQL','P') else ['loop','client']):
                metric='ns' if scope=='loop' else 'e2e'
                v=values(p,a,metric,pr)
                if a in modes:v.update(values(n,a,metric,nr,True))
                if scope!='client':
                    for label,d in [('C',values(old,a,metric,None)),('D',values(phase_d,a,metric,None)),('E',v)]:
                        times={k:t[0].sum() for k,t in d.items()}
                        tables['iterations'].append(dict(graph=g,stage=label,arm=a,g4_ms=times['g4'],g3_ms=times.get('g3',''),
                            off_ms=times.get('off',''),over_g3=times['g4']/times['g3'] if 'g3' in d else '',
                            cover_ms=times.get('cover',times['g4']) if 'off' in d else '',over_off=times.get('cover',times['g4'])/times['off'] if 'off' in d else ''))
                for i,w in enumerate(work):
                    d=dict(graph=g,query=w['query'],case=w['case'],vid=w['vid'],arm=a,scope=scope)
                    for k,t in v.items():d[k+'_ms']=t[0][i]
                    tables['seeds'].append(d)
                for j in range(6):
                    span=slice(None) if not j else slice(5*(j-1),5*j)
                    q='ALL' if not j else 'G'+str(j)
                    if j:assert all(w['query']==q for w in work[span])
                    out=row(v,g,q,a,scope,span,1 if not j else 5)
                    tables['summary'].append(out)
                    if (a,scope) in (('T','loop'),('SQL','sql')):
                        for k in ('g3','off'):
                            key='over_'+k
                            tables['targets'].append(dict(graph=g,query=q,arm=a,reference=k,ratio=out[key],lo=out[key+'_lo'],hi=out[key+'_hi'],
                                point='PASS' if out[key]<=1.05 else 'MISS',upper='PASS' if out[key+'_hi']<=1.05 else 'UNCERTAIN'))
    return tables
if __name__=='__main__':
    for name,data in generate().items():
        csvwrite(name,data)
        print(name,len(data))
