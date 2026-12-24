"""Recheck every recorded parameter set and report paired hot timings."""
from pathlib import Path
import sys,json,csv
import numpy as np
sys.path.insert(0,'../ldbcprops')
import queries
assert __debug__
R=Path('results')
L=Path('../ldbcprops/results')
def read(f):return json.loads(f.read_text())
def tab(name,rows):
    with (R/(name+'.csv')).open('w',newline='') as fp:
        w=csv.DictWriter(fp,fieldnames=rows[0],lineterminator='\n');w.writeheader();w.writerows(rows)
def stat(x):return np.median(x,axis=0).mean(0)
def boots(x):
    n=len(x)//2
    pairs=(np.random.default_rng(7477+n).integers(n,size=(4000,n,1))*2+np.arange(2)).reshape(-1,n*2)
    return np.concatenate([np.median(x[z],axis=1).mean(1) for z in np.array_split(pairs,20)])
def ci(x):return np.quantile(x,[.025,.975])
def walk(p):
    yield p
    for child in p.get('Plans',[]):yield from walk(child)
def load_all():return [read(R/(z+'.json')) for z in ['times','counters','plans','stages']]+[read(L/'neo.json')]
cases=read(R/'cases.json')
def check(d,c,plans,st,neo):
    q=queries.suites()
    assert cases==read(L/'cases.json') and read(R/'input.json')==read(L/'input.json')
    assert d['meta']['queries']==q and d['affinity']==neo['affinity']==[0,1]
    assert d['meta']['counts']==neo['meta']['counts']==[35387,458693] and neo['meta']['store']=='block-block-1.1'
    prior=read(Path('../g6/results/times.json'))
    for key in ('settings','counts','store_bytes','visibility'):assert d['meta'][key]==prior['meta'][key]
    for obj in [d,neo]:
        assert obj['begin']['memory.events']==obj['end']['memory.events']
        assert obj['begin']['cpu.max']=='200000 100000' and obj['begin']['memory.max']=='8589934592'
    assert len(d['rounds'])==52 and len(neo['rounds'])==28
    mat={a:{k:np.zeros((40,len(cases[a]))) for k in q[a]} for a in q}
    samples=[];stages=[];prev={}
    expect=sorted((a,i,k) for a in q for k in q[a] for i in range(len(cases[a])))
    for pos,r in enumerate(d['rounds']):
        assert (r['phase'],r['rep'])==(('warm',pos) if pos<12 else ('main',pos-12))
        assert sorted((a,i,k) for a,i,k,n,h in r['obs'])==expect
        seq={}
        for ix,(a,i,k,n,h) in enumerate(r['obs']):
            assert n>0 and cases[a][i]['hash']==h
            seq.setdefault((a,i),[]).append(k)
            if r['phase']=='main':
                mat[a][k][r['rep'],i]=n/1e6
                samples.append(dict(query=a,arm=k,case=i+1,rep=r['rep']+1,position=ix+1,client_ns=n))
        if r['rep']%2:assert all(prev[j]==v[::-1] for j,v in seq.items())
        prev=seq
    for a in q:
        assert q[a]['g7']==prior['meta']['queries'][a]['auto']
        mat[a]['neo']=np.zeros((16,len(cases[a])))
        for arm in q[a]:
            for i,case in enumerate(cases[a]):
                p=plans[a][arm][i]['Plan'];probe=c[a][arm][i]
                assert p['Actual Rows']==case['rows'] and probe['reads']==p['Shared Read Blocks']==0
                assert probe['vid_probes']==sum(e['Actual Loops'] for e in walk(p) if e.get('Index Name')=='vertex_pkey')==0
                cs=[e for e in walk(p) if e.get('Custom Plan Provider')=='pgadj candidates']
                assert len(cs)==int(a=='IC1' and arm=='g7')
                if a in ('IS3','BN','BH'):
                    l=probe['last']
                    assert l['edge_heap']==0
                    if a=='BH':assert l['vertex_heap']==0 and l['rows']==l['vertex_inline']
                    else:assert l['vertex_heap']==l['rows']==l['direct_rows']+l['heap_batch_rows']
                if a not in ('IC1','IC11'):continue
                s=st[a][arm][i];old=st[a]['g6'][i]
                assert s['digest']==old['digest'] and s['rows']==old['rows'] and s['method']=='bfs_candidates'
                assert s['candidate_count']==old['candidate_count'] and s['edge_heap']==old['edge_heap']==0
                if a=='IC1':assert min(20,s['rows'])==case['rows']
                if cs:
                    z=cs[0]
                    assert z['Adaptive cost']<z['Forward cost'] and z['Estimated targets']==10
                    for label,key in [('Last depth','final_depth'),('Frontier','meet_frontier'),('Remaining','meet_remaining'),('Reverse probes','reverse_probes'),('Reverse edges','reverse_edges'),('Reverse hits','reverse_hits')]:
                        assert z[label]==s[key]
                    assert (z['Traversal']=='Forward + reverse')==s['meet_used']
                if arm=='g7':
                    assert s['reverse_hits']<=s['reverse_probes']<=s['meet_remaining']
                    if s['meet_used']:assert 4*s['meet_remaining']+8<s['meet_frontier']
                    stages.append(dict(query=a,case=i+1,plan='Custom Scan' if cs else 'Function Scan',output_estimate=cs[0]['Plan Rows'] if cs else '',
                         estimated_targets=cs[0]['Estimated targets'] if cs else '',targets=s['candidate_count'],
                         final_depth=s['final_depth'],frontier=s['meet_frontier'],remaining=s['meet_remaining'],
                         reverse_probes=s['reverse_probes'],reverse_edges=s['reverse_edges'],reverse_hits=s['reverse_hits'],
                         g6_edges=old['edge_vm'],g7_edges=s['edge_vm'],matches=s['rows']))
    for j,r in enumerate(neo['rounds']):
        assert (r['phase'],r['rep'])==(('warm',j) if j<12 else ('main',j-12))
        assert sorted((a,i) for a,i,*_ in r['obs'] if a in q)==sorted((a,i) for a in q for i in range(len(cases[a])))
        for a,i,ns,rows,h in r['obs']:
            if a not in q:continue
            assert cases[a][i]['hash']==h and rows==cases[a][i]['rows'] and ns>0
            if r['phase']=='main':
                assert not mat[a]['neo'][r['rep'],i]
                mat[a]['neo'][r['rep'],i]=ns/1e6
    assert all(v.min()>0 for arms in mat.values() for v in arms.values())
    return mat,samples,stages

def topology():
    work=read(Path('../g1/results/work.json'));rows=[]
    for g in range(2):
        for extra in (([0,1,2] if g else [0])+([3] if (R/f'confirm{g}.json').exists() else [])):
            kinds=(('G1','G2','G4') if g==0 else ('G1',)) if extra==3 else ('G2',)
            p=R/(f'confirm{g}.json' if extra==3 else 'long1.json' if extra==2 else ('repeat' if extra else 'topo')+str(g)+'.json')
            obj=read(p)
            labels=[x for x in work if not extra or x['query'] in kinds]
            assert obj['graph']==g and obj['begin']['memory.events']==obj['end']['memory.events']
            if extra:
                base=read(R/f'topo{g}.json')
                assert obj['queries']==[q for q,x in zip(base['queries'],work) if x['query'] in kinds]
            n=320 if extra==3 else 640 if extra==2 else 160 if extra else 48
            assert len(obj['rounds'])==n+(12 if extra else 8)
            m=np.zeros((n,len(labels),2))
            for j,r in enumerate(obj['rounds']):
                w=12 if extra else 8
                assert (r['phase'],r['rep'])==(('warm',j) if j<w else ('main',j-w))
                assert sorted((i,k) for i,k,t in r['obs'] if t>0)==[(i,k) for i in range(len(labels)) for k in [0,1]]
                if j%2:assert [(i,k) for i,k,t in r['obs']]==[(i,1-k) for i,k in sequence]
                sequence=[(i,k) for i,k,t in r['obs']]
                assert len(r['obs'])==len({(i,k) for i,k,t in r['obs']})==len(labels)*2
                if r['phase']=='main':
                    for i,k,t in r['obs']:m[r['rep'],i,k]=t/1e6
            assert m.min()>0
            for a in (kinds if extra else ['G1','G2','G3','G4','G5','ALL']):
                x=m[:,[i for i,z in enumerate(labels) if a=='ALL' or z['query']==a],:]
                a0,a1=stat(x);b=boots(x);lo,hi=ci(100*(b[:,1]/b[:,0]-1))
                rows.append(dict(graph=['KNOWS','MIX'][g],query=a,rounds=n,g6=a0,g7=a1,change_pct=100*(a1/a0-1),lo=lo,hi=hi))
    return rows
def recheck(mat):
    y=read(R/'ic1.json')
    z=read(R/'times.json')
    for key in ('counts','settings','visibility','store_bytes'):
        assert z['meta'][key]==y['meta'][key]
    assert y['meta']['queries']=={'IC1':{k:z['meta']['queries']['IC1'][k] for k in ['g6','g7']}}
    assert len(y['rounds'])==172 and y['affinity']==[0,1]
    assert y['begin']['memory.events']==y['end']['memory.events']
    x=np.zeros((160,8,2))
    for j,r in enumerate(y['rounds']):
        assert (r['phase'],r['rep'])==(('warm',j) if j<12 else ('main',j-12))
        seq=[(i,k) for a,i,k,t,h in r['obs']]
        assert sorted(seq)==[(i,k) for i in range(8) for k in ['g6','g7']]
        if j%2:assert seq==[(i,'g6' if k=='g7' else 'g7') for i,k in prev]
        prev=seq
        for a,i,k,t,h in r['obs']:
            assert a=='IC1' and h==cases[a][i]['hash'] and t>0
            if j>=12:x[j-12,i,int(k=='g7')]=t/1e6
    rows=[]
    for m in [np.stack([mat['IC1'][k] for k in ['g6','g7']],axis=2),x]:
        for label,idx in [('all',list(range(8))),('reverse',[0,7]),('early',list(range(1,7)))]+[(i+1,[i]) for i in range(8)]:
            u=m[:,idx,:];a,b=stat(u);v=boots(u)
            lo,hi=ci(100*(1-v[:,1]/v[:,0]))
            rows.append(dict(group=label,rounds=len(m),g6=a,g7=b,saved_pct=100*(1-b/a),lo=lo,hi=hi))
    return rows
def run():
    mat,samples,stages=check(*load_all())
    summary=[];inputs=[];effects=[]
    for a,arms in mat.items():
        m={k:np.median(x,axis=0) for k,x in arms.items()}
        v={k:stat(x) for k,x in arms.items()}
        b={k:boots(x) for k,x in arms.items() if k!='neo'}
        lo,hi=ci(100*(1-b['g7']/b['g6']))
        summary.append(dict(query=a,inputs=len(cases[a]),g6=v['g6'],g7=v['g7'],neo=v['neo'],
            saved_pct=100*(1-v['g7']/v['g6']),lo=lo,hi=hi,neo_over_g7=v['neo']/v['g7'],
            g6_p95=np.quantile(arms['g6'],.95),g7_p95=np.quantile(arms['g7'],.95),
            wins=int((m['g7']<m['g6']).sum()),wins_vs_neo=int((m['g7']<m['neo']).sum()),
            first_half=stat(arms['g7'][:20]),last_half=stat(arms['g7'][20:])))
        for k in b:
            if k=='g7':continue
            lower,upper=ci(100*(1-b['g7']/b[k]))
            effects.append(dict(query=a,base=k,base_ms=v[k],g7=v['g7'],saved_pct=100*(1-v['g7']/v[k]),lo=lower,hi=upper))
        for i,c in enumerate(cases[a]):
            u=arms['g6'][:,i:i+1];w=arms['g7'][:,i:i+1]
            low,high=ci(100*(1-boots(w)/boots(u)))
            inputs.append(dict(query=a,case=i+1,personId=c['args']['personId'],params=json.dumps(c['args'],ensure_ascii=False),
                  rows=c['rows'],g6=m['g6'][i],g7=m['g7'][i],neo=m['neo'][i],saved_pct=100*(1-m['g7'][i]/m['g6'][i]),
                  lo=low,hi=high,**{k:m[k][i] if k in m else '' for k in ['forward','meet','auto']}))
    for key,rows in [('summary',summary),('inputs',inputs),('effects',effects),('samples',samples),('routes',stages),('topology',topology()),('repeat',recheck(mat))]:
        tab(key,rows)
if __name__=='__main__':run()
