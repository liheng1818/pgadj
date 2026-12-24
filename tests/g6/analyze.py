"""Fixed-case latency, paired resampling for G5/G6. Block is a separate reference."""
from pathlib import Path
import sys,csv,json,statistics
sys.path.insert(0,'../ldbcprops')
import queries
import numpy as np
assert __debug__
R=Path('results')
L=Path('../ldbcprops/results')
def read(p):return json.loads(p.read_text())
def tab(name,rows):
    with (R/(name+'.csv')).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader();w.writerows(rows)
def stat(x):return np.median(x,axis=0).mean(axis=0)
def boots(x):
    pairs=len(x)//2
    idx=(np.random.default_rng(6128+pairs).integers(pairs,size=(4000,pairs,1))*2+np.arange(2)).reshape(-1,len(x))
    return np.concatenate([np.median(x[z],axis=1).mean(1) for z in np.array_split(idx,20)])
def ci(x):return np.quantile(x,[.025,.975])
def walk(plan):
    yield plan
    for y in plan.get('Plans',[]):yield from walk(y)
def check(d,c,plans,st,neo,final=True):
    cases=read(R/'cases.json')
    assert cases==read(L/'cases.json') and read(R/'input.json')==read(L/'input.json')
    q=d['meta']['queries']
    if final:assert q==queries.suites()
    assert d['affinity']==neo['affinity']==[0,1]
    for obj in [d,neo]:
        assert obj['begin']['memory.events']==obj['end']['memory.events']
        assert obj['begin']['cpu.max']=='200000 100000' and obj['begin']['memory.max']=='8589934592'
    assert len(d['rounds'])==36 and len(neo['rounds'])==28
    assert d['meta']['counts']==neo['meta']['counts']==[35387,458693]
    assert neo['meta']['store']=='block-block-1.1'
    prior=read(L/'pair.json')
    for k in ('visibility','settings','store_bytes','counts'):
        assert d['meta'][k]==prior['meta'][k]
    matrix={a:{k:np.zeros((24,len(cases[a]))) for k in q[a]} for a in q}
    samples=[];prev={}
    expect=sorted((a,i,k) for a in q for k in q[a] for i in range(len(cases[a])))
    for pos,r in enumerate(d['rounds']):
        assert (r['phase'],r['rep'])==(('warm',pos) if pos<12 else ('main',pos-12))
        assert sorted((a,i,k) for a,i,k,n,h in r['obs'])==expect
        seq={}
        for ix,(a,i,k,n,h) in enumerate(r['obs']):
            assert n>0 and cases[a][i]['hash']==h
            seq.setdefault((a,i),[]).append(k)
            if r['phase']=='main':
                matrix[a][k][r['rep'],i]=n/1e6
                samples.append(dict(query=a,arm=k,case=i+1,rep=r['rep']+1,position=ix+1,client_ns=n))
        if r['rep']%2:assert all(prev[j]==v[::-1] for j,v in seq.items())
        prev=seq
    for a in q:
        matrix[a]['neo']=np.zeros((16,len(cases[a])))
        for arm in q[a]:
            for i,case in enumerate(cases[a]):
                p=plans[a][arm][i]['Plan'];probe=c[a][arm][i];s=probe['last']
                assert p['Actual Rows']==case['rows'] and probe['reads']==p['Shared Read Blocks']==0
                assert probe['calls']==sum(z['Actual Loops'] for z in walk(p) if z['Node Type']=='Function Scan')
                assert probe['vid_probes']==sum(z['Actual Loops'] for z in walk(p) if z.get('Index Name')=='vertex_pkey')
                if arm=='auto':
                    assert probe['vid_probes']==0
                    assert probe['calls']==(3 if a in ('IC1','IC11') else 1)
                    if a in ('BH','BN','IS1','IS3'):
                        assert s['rows']==s['vertex_inline']+s['direct_rows']+s['heap_batch_rows']
                        assert s['rows']==(case['sum'][0] if a in ('BH','BN') else case['rows'])
                    if a=='BH':assert s['vertex_inline']==s['rows'] and not s['vertex_heap']
                    if a=='IS3':assert s['edge_vm']==s['rows'] and s['edge_heap']==0
                    if a=='BN':assert s['heap_batch_rows']>0
    for a,parts in st.items():
        for name,items in parts.items():
            assert len(items)==len(cases[a])
            for i,s in enumerate(items):
                if name=='bfs':
                    assert s['method']=='bfs_candidates' and min(s['rows'],20)==cases[a][i]['rows']
                else:
                    assert s['method']=='expand_project' and s['direct_rows']+s['vertex_inline']+s['heap_batch_rows']==s['rows']
    for r in neo['rounds']:
        for a,i,ns,rows,h in r['obs']:
            if a not in q:continue
            assert cases[a][i]['hash']==h and rows==cases[a][i]['rows'] and ns>0
            if r['phase']=='main':
                assert matrix[a]['neo'][r['rep'],i]==0
                matrix[a]['neo'][r['rep'],i]=ns/1e6
    assert all(x.min()>0 for maps in matrix.values() for x in maps.values())
    return matrix,samples
def topo(directory):
    work=read(Path('../g1/results/work.json'))
    out=[]
    for m in (0,1):
        d=read(directory/f'topo{m}.json')
        assert d['graph']==m and d['begin']['memory.events']==d['end']['memory.events']
        assert len(d['rounds'])==56
        mat=np.zeros((48,25,2))
        for r in d['rounds']:
            assert len(r['obs'])==len({(i,k) for i,k,t in r['obs']})==50
            if r['phase']=='main':
                for i,k,t in r['obs']:mat[r['rep'],i,k]=t/1e6
        assert mat.min()>0
        for query in ['G1','G2','G3','G4','G5','ALL']:
            x=mat[:,[i for i,u in enumerate(work) if query=='ALL' or u['query']==query],:]
            a,b=stat(x);s=boots(x);lo,hi=ci(100*(s[:,1]/s[:,0]-1))
            out.append(dict(graph=['KNOWS','MIX'][m],query=query,g5=a,g6=b,change_pct=100*(b/a-1),lo=lo,hi=hi))
    return out
def load_all(directory=R):
    return [read(directory/(s+'.json')) for s in ['times','counters','plans','stages']]+[read(L/'neo.json')]
def run():
    cases=read(R/'cases.json')
    d,c,p,st,neo=load_all()
    mat,samples=check(d,c,p,st,neo)
    prior,_=check(*load_all(R/'preD'),final=False)
    assert d['meta']['settings']==read(R/'preD/times.json')['meta']['settings']
    summaries=[];inputs=[];effects=[];paths=[];routes=[];first=[]
    for a,arms in mat.items():
        med={k:np.median(x,axis=0) for k,x in arms.items()}
        v={k:stat(x) for k,x in arms.items()}
        b={k:boots(x) for k,x in arms.items()}
        lo,hi=ci(100*(1-b['auto']/b['g5']))
        summaries.append(dict(query=a,inputs=len(cases[a]),g5=v['g5'],g6=v['auto'],neo=v['neo'],
            faster_pct=100*(1-v['auto']/v['g5']),lo=lo,hi=hi,neo_over_g6=v['neo']/v['auto'],
            g5_p95=np.quantile(arms['g5'],.95),g6_p95=np.quantile(arms['auto'],.95),
            wins=int((med['auto']<med['g5']).sum()),direct=v['direct'],batch=v['batch']))
        for k,x in arms.items():
            if k in ('auto','neo'):continue
            low,high=ci(100*(1-b['auto']/b[k]))
            effects.append(dict(query=a,base=k,base_ms=v[k],auto_ms=v['auto'],saved_pct=100*(1-v['auto']/v[k]),lo=low,hi=high))
        for i,case in enumerate(cases[a]):
            q=c[a]['auto'][i];old=c[a]['g5'][i]
            inputs.append(dict(query=a,case=i+1,personId=case['args']['personId'],params=json.dumps(case['args'],ensure_ascii=False),
              rows=case['rows'],g5=med['g5'][i],g6=med['auto'][i],neo=med['neo'][i],direct=med['direct'][i],batch=med['batch'][i],
              change_pct=100*(med['auto'][i]/med['g5'][i]-1),g5_calls=old['calls'],g6_calls=q['calls'],g5_probes=old['vid_probes'],g6_probes=q['vid_probes']))
        parts=st.get(a,{'main':[x['last'] for x in c[a]['auto']]})
        for step,lst in parts.items():
            attrs=['rows','vertex_inline','direct_rows','heap_batch_rows','heap_groups','edge_vm','edge_heap','decision_pages','decision_rows','sparse_chunks','final_depth','candidate_count']
            for i,s in enumerate(lst):
                routes.append(dict(query=a,stage=step,case=i+1,**{k:s[k] for k in attrs}))
            paths.append(dict(query=a,stage=step,**{k:sum(s[k] for s in lst) for k in attrs[:-2]}))
        first.append(dict(query=a,g5=stat(prior[a]['g5']),auto=stat(prior[a]['auto']),neo=v['neo']))
    t=topo(R)
    for name,rows in [('summary',summaries),('inputs',inputs),('effects',effects),('routes',routes),('paths',paths),('samples',samples),('topology',t),('first',first)]:
        tab(name,rows)
    (R/'analysis.json').write_text(json.dumps(dict(summary=summaries,topology=t,effects=effects,first=first,paths=paths),indent=2))
    return summaries
if __name__=='__main__':run()
