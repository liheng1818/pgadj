"""Latency summaries. Each input has equal weight; keep PG/Neo runs independent."""
from audit import audit,load,write
import numpy as np

ARMS=['T','V','N','E','VE']
DIAG=['T','VF','V','EF','E']
def matrix(src,phase,arms,metric):
    rounds=[d for d in src['rounds'] if d['phase']==phase]
    result=np.empty((len(rounds),len(arms),25))
    for d in rounds:
        for r in d['rows']: result[d['rep'],arms.index(r['arm']),r['i']]=r[metric]/1e6
    return result

def summary(mat,rng):
    # Resample full consecutive pairs. Each draw uses the same rounds
    # for all seeds and arms of one engine.
    n=len(mat)
    blocks=rng.integers(n//2,size=(4000,n//2))
    draws=(2*blocks[:,:,None]+np.arange(2)).reshape(-1,n)
    med=np.median(mat,axis=0)
    boot=np.array([np.median(mat[:,i,:][draws],axis=1) for i in range(mat.shape[1])])
    return med,boot

def ci(k,v):
    lo,hi=np.quantile(v,[.025,.975])
    return {k+'_lo':float(lo),k+'_hi':float(hi)}
def output():
    audit()
    work=load('work.json')
    R=[];D=[];S=[];H=[]
    for m in (0,1):
        name=['KNOWS','MIXED'][m]
        p=load(f'pg{m}.json');n=load(f'neo{m}.json')
        for metric in ('ns','e2e'):
            scope='loop' if metric=='ns' else 'client'
            pg=matrix(p,'main',ARMS,metric);neo=matrix(n,'main',ARMS,metric)
            rng=np.random.default_rng(19623+m)
            pm,pb=summary(pg,rng);nm,nb=summary(neo,rng)
            for i,x in enumerate(work):
                for k,a in enumerate(ARMS):
                    S.append(dict(graph=name,scope=scope,query=x['query'],case=x['case'],original=x['original'],
                      vid=x['vid'],arm=a,pg_ms=pm[k,i],neo_ms=nm[k,i],ratio=pm[k,i]/nm[k,i],
                      pg_added=pm[k,i]-pm[0,i],neo_added=nm[k,i]-nm[0,i],
                      reached=x['reached'],examined=x['examined']))
            for j in range(6):
                isall=j==5
                query='ALL' if isall else f'G{j+1}'
                idx=slice(None) if isall else slice(5*j,5*j+5)
                # ALL is total cost for 25 inputs. G1..G5 are mean costs for five.
                div=1 if isall else 5
                vcount=sum(x['reached'] for x in work[idx])/div
                ecount=sum(x['examined'] for x in work[idx])/div
                P=pm[:,idx].sum(-1)/div;N=nm[:,idx].sum(-1)/div
                B=pb[:,:,idx].sum(-1)/div;C=nb[:,:,idx].sum(-1)/div
                for k,a in enumerate(ARMS):
                    den=vcount if a in ('V','N') else ecount if a=='E' else None
                    r=dict(graph=name,scope=scope,query=query,arm=a,pg_ms=P[k],neo_ms=N[k],
                      ratio=P[k]/N[k],**ci('ratio',B[k]/C[k]),pg_added=P[k]-P[0],neo_added=N[k]-N[0],
                      **ci('pg_added',B[k]-B[0]),**ci('neo_added',C[k]-C[0]),
                      pg_vs_T=P[k]/P[0],neo_vs_T=N[k]/N[0],
                      pg_ns_per_access=(P[k]-P[0])*1e6/den if den else None,
                      neo_ns_per_access=(N[k]-N[0])*1e6/den if den else None,
                      pg_vertex_fetch=vcount if a in ('V','N','VE') else 0,
                      pg_edge_fetch=ecount if a in ('E','VE') else 0,
                      pg_faster_inputs=int((pm[k,idx]<nm[k,idx]).sum()))
                    for title,sub in [('first',slice(0,8)),('last',slice(8,16))]:
                        r[title+'_ratio']=np.median(pg[sub,k,idx],axis=0).sum()/np.median(neo[sub,k,idx],axis=0).sum()
                    R.append(r)
            if scope=='loop':
                for tag,obj,mat in [('pg',p,pg),('neo',n,neo)]:
                    for phase in ['warm','main']+(['isolate'] if tag=='pg' else []):
                        for d in obj['rounds']:
                            if d['phase']!=phase:continue
                            h=dict(graph=name,engine=tag,phase=phase,rep=d['rep'],reads=sum(x['reads'] for x in d['rows']))
                            for a in ARMS+['VF','EF']:
                                h[a]=sum(x['ns'] for x in d['rows'] if x['arm']==a)/1e6
                            H.append(h)
                dm,db=summary(matrix(p,'isolate',DIAG,'ns'),rng)
                for label,k,key in [('vertex',1,'reached'),('edge',3,'examined')]:
                    count=sum(x[key] for x in work)
                    sums=dm.sum(-1);bs=db.sum(-1)
                    fetch=sums[k]-sums[0];total=sums[k+1]-sums[0]
                    D.append(dict(graph=name,kind=label,count=count,T_ms=sums[0],fetch_ms=sums[k],
                      project_ms=sums[k+1],fetch_increment_ms=fetch,project_increment_ms=total-fetch,
                      fetch_ns=fetch*1e6/count,total_ns=total*1e6/count,share=fetch/total,
                      **ci('share',(bs[k]-bs[0])/(bs[k+1]-bs[0])),
                      **ci('project_increment_ms',bs[k+1]-bs[k])))
    write('summary',R);write('isolate',D);write('seeds',S);write('rounds',H)
    write('inputs',[{k:v for k,v in x.items() if k!='levels'} for x in work])
    assert len(R)==120 and len(S)==500 and len(D)==4 and len(H)==128
    for r in R:
        if r['query']=='ALL':print(r['graph'],r['scope'],r['arm'],*[round(r[k],3) for k in ('pg_ms','neo_ms','ratio','pg_added','neo_added')])
    for d in D: print(d)
if __name__=='__main__':output()
