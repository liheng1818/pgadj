"""Report the extra 128 rounds on MIXED separately. Resample contiguous blocks."""
from analyze import read,emit,f,work
from pathlib import Path
import numpy as np,json
samples=[]
def matrix(engine):
    data=read('long-'+engine)
    assert data['engine']==engine and data['mixed']==1 and data['affinity']==[0,1]
    assert data['begin']['cpu.max']=='200000 100000' and data['begin']['memory.max']=='8589934592'
    ref=read(engine+'1')['config']
    for k in (('checks','hash','settings','store_bytes') if engine=='pg' else ('checks','server','store')):
        assert data['config'][k]==ref[k]
    assert [x['phase'] for x in data['rounds']]==['warm']*18+['long']*128
    rows=[];order=[]
    for r in data['rounds'][18:]:
        a=r['rows'];order.append([z['i'] for z in a])
        assert sorted(order[-1])==list(range(25))
        for j,z in enumerate(a):
            t=z['loop'];w=work[z['i']]
            assert t['ns']>0 and t['reads']==0
            samples.append(dict(engine=engine,rep=r['rep']+1,seq=j+1,query=w['query'],root=w['original'],ns=t['ns'],reads=t['reads']))
        rows.append([z['loop']['ns']/1e6 for z in sorted(a,key=lambda z:z['i'])])
    return np.array(rows),order
pg,x=matrix('pg');neo,y=matrix('neo');assert x==y
rng=np.random.default_rng(14721)
def avg(arr):return np.median(arr,axis=-2).mean(axis=-1)
def bs(arr):
    # Use small chunks to keep resampling below 50 MiB.
    return np.concatenate([avg(arr.reshape(16,8,5)[rng.integers(16,size=(500,16))].reshape(500,128,5)) for _ in range(40)])
results=[];blocks=[]
for k in range(5):
    a,b=[z[:,5*k:5*k+5] for z in (pg,neo)]
    q='G'+str(k+1)
    dist=100*(bs(a)/bs(b)-1)
    lo,hi,upper=np.percentile(dist,[2.5,97.5,99.5])
    chunks=100*(avg(a.reshape(8,16,5))/avg(b.reshape(8,16,5))-1)
    blocks.extend(dict(query=q,block=j+1,first=j*16+1,last=(j+1)*16,gap_pct=f(t)) for j,t in enumerate(chunks))
    row=dict(query=q,f3_ms=f(avg(a)),neo_ms=f(avg(b)),gap_pct=f(100*(avg(a)/avg(b)-1)),lo95=f(lo),hi95=f(hi),upper995_pct=f(upper),
             windows_faster=int((chunks<0).sum()),roots_faster=int((np.median(a,axis=0)<np.median(b,axis=0)).sum()),max_window_pct=f(max(chunks)))
    print(row);results.append(row)
emit('long',results);emit('long-samples',samples);emit('windows',blocks)
Path('results/long.json').write_text(json.dumps(results,indent=1))
