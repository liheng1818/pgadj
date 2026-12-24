"""Offline paired warm-cache statistics. Do not mix diagnostics with LDBC results."""
from common import *
import csv,collections
import numpy as np
R=Path('results')
def table(name,rows):
    with (R/(name+'.csv')).open('w',newline='') as f:
        w=csv.DictWriter(f,list(rows[0]),lineterminator='\n')
        w.writeheader();w.writerows(rows)
def flatten(p,engine):
    yield p
    for c in p.get('Plans' if engine=='pg' else 'children',[]):yield from flatten(c,engine)
meaning={'IS1':'个人资料','IS3':'好友列表','IC1':'三跳同名好友','IC11':'工作推荐','T':'一跳计数','V':'一跳姓名','E':'一跳好友时间','VE':'一跳姓名和好友时间','B':'两跳去重','BH':'两跳点创建时间','BN':'两跳姓名','W':'国家下工作关系','WE':'工作年份'}
def analyze():
    raw={k:load(R/(k+'.json')) for k in ('pg','neo')}
    physical=load(R/'neo-physical.json')
    assert physical['persons']==9892==physical['person_x1_zero']==physical['person_xd']
    assert raw['neo']['meta']['store']=='block-block-1.1'
    assert dict(raw['neo']['meta']['server'])['server.memory.pagecache.size']=='128.00MiB'
    assert raw['pg']['meta']['settings']['shared_buffers']=='16384'
    assert raw['pg']['meta']['settings']['pgadj.enable_vm']=='on'
    assert raw['pg']['meta']['graph']['vertex_coverage'] and raw['pg']['meta']['graph']['coverage']
    samples=[];per=[];summary=[];deltas=[];profiles=[];mat={};saved={}
    expected={(a,i):c for a in cases for i,c in enumerate(cases[a])}
    assert len(expected)==200
    for eng,r in raw.items():
        assert r['meta']['counts']==[graph['nodes'],graph['edges']]
        assert r['affinity']==[0,1] and r['begin']['memory.max']=='8589934592' and r['begin']['cpu.max']=='200000 100000'
        assert r['begin']['memory.events']==r['end']['memory.events']
        assert r['checks']==[[a,i,c['hash']] for (a,i),c in expected.items()]
        assert [(p['phase'],p['rep']) for p in r['rounds']]==[(ph,i) for ph,n in [('warm',12),('main',16)] for i in range(n)]
        mat[eng]={a:np.zeros((16,len(cs))) for a,cs in cases.items()}
        for rr in r['rounds']:
            assert len(rr['obs'])==len(expected)
            assert {(a,i) for a,i,*_ in rr['obs']}==set(expected)
            for idx,(a,i,ns,n,h) in enumerate(rr['obs']):
                c=expected[a,i]
                assert h==c['hash'] and n==c['rows'] and ns>0
                if rr['phase']=='main':mat[eng][a][rr['rep'],i]=ns/1e6
                samples.append(dict(engine=eng,phase=rr['phase'],rep=rr['rep']+1,order=idx+1,query=a,case=i+1,sequence=c['seq'],rows=n,client_ns=ns))
    for p,q in zip(raw['pg']['rounds'],raw['neo']['rounds']):
        assert [r[:2] for r in p['obs']]==[r[:2] for r in q['obs']]
    pgplan=load(R/'pg-plans.json');neoplan=load(R/'neo-plans.json')
    metrics=load(R/'pg-counters.json')
    for (a,i),c in expected.items():
        pp=pgplan[a][i];plan=list(flatten(pp['Plan'],'pg'));ops=list(flatten(neoplan[a][i],'neo'))
        st=metrics['last'][a][i]
        assert pp['Plan']['Actual Rows']==c['rows']==ops[0]['rows']
        if a in ['B','BH','BN']:
            assert st['rows']==c['sum'][0]
            assert st['vertex_inline']==0 if a!='BH' else st['vertex_inline']+st['vertex_heap'] in (st['rows'],st['rows']+1)
            assert any('Expand' in x['operatorType'] for x in ops)
        if a in ['T','V','E','VE','IS3']:
            assert st['rows']==(c['sum'][0] if a!='IS3' else c['rows'])
            assert st['edge_vm']+st['edge_heap']==st['rows']
            assert any('Expand' in x['operatorType'] for x in ops)
        if a in ['W','WE']:
            assert any('Expand' in x['operatorType'] for x in ops)
        if a=='WE':
            counts=metrics['work_at'][i]
            assert [sum(u[k] for u in counts) for k in ['rows','years']]==c['sum']
            assert all(u['rows']==u['stats']['edge_heap'] for u in counts)
        single=a in ['IS1','IS3','T','V','E','VE','B','BH','BN']
        profiles.append(dict(query=a,case=i+1,sequence=c['seq'],pg_hits=pp['Plan'].get('Shared Hit Blocks',0),pg_reads=pp['Plan'].get('Shared Read Blocks',0),
             pg_ops=' / '.join(x['Node Type']+':'+str(x.get('Relation Name',x.get('Function Name',''))) for x in plan),
             pg_graph_calls=sum(x['Actual Loops'] for x in plan if x['Node Type']=='Function Scan'),
             pg_inline_vertex=st['vertex_inline'] if single else '',pg_graph_vertex_heap=st['vertex_heap'] if single else '',
             pg_graph_edge_heap=st['edge_heap'] if single else sum(u['stats']['edge_heap'] for u in counts) if a=='WE' else '',
             pg_graph_edge_vm=st['edge_vm'] if single else '',pg_decodes=st['property_decodes'] if single else '',
             neo_ops=' / '.join(x['operatorType'].split('@')[0] for x in ops),
             neo_db_hits=sum(x.get('dbHits',0) for x in ops),neo_misses=sum(x.get('pageCacheMisses',0) for x in ops)))
    for idx,engine in enumerate(['pg','neo']):
        rng=np.random.default_rng(68261+idx)
        picks=(rng.integers(8,size=(4000,8,1))*2+np.arange(2)).reshape(-1,16)
        saved[engine]={}
        for a,values in mat[engine].items():
            assert values.min()>0
            med=np.median(values,axis=0)
            saved[engine][a]=(med.mean(),np.median(values[picks],axis=1).mean(1))
            for i,c in enumerate(cases[a]):
                per.append(dict(engine=engine,query=a,case=i+1,sequence=c['seq'],args=json.dumps(c['args'],ensure_ascii=False),output_rows=c['rows'],
                    scanned=c['sum'][0] if 'sum' in c else '',median_ms=med[i],p95_ms=np.quantile(values[:,i],.95)))
            summary.append(dict(engine=engine,query=a,meaning=meaning[a],cases=len(cases[a]),calls=values.size,mean_median_ms=med.mean(),
                pooled_p50_ms=np.median(values),pooled_p95_ms=np.quantile(values,.95),first8_ms=np.median(values[:8],axis=0).mean(),last8_ms=np.median(values[8:],axis=0).mean()))
        for base,a in [('T','V'),('T','E'),('T','VE'),('V','VE'),('B','BH'),('B','BN'),('W','WE')]:
            x,b=saved[engine][a];y,ref=saved[engine][base]
            lo,hi=np.quantile(b/ref-1,[.025,.975])
            deltas.append(dict(engine=engine,base=base,query=a,base_ms=y,with_ms=x,change_ms=x-y,pct=100*(x/y-1),low=lo*100,high=hi*100,
                  n=sum(c['sum'][0] for c in cases[a])))
    comparison=[]
    for a in meaning:
        p,b=saved['pg'][a];n,r=saved['neo'][a];lo,hi=np.quantile(b/r,[.025,.975])
        comparison.append(dict(query=a,meaning=meaning[a],pg_ms=p,neo_ms=n,pg_div_neo=p/n,lo=lo,hi=hi))
    for k,rows in [('summary',summary),('effects',deltas),('comparison',comparison),('samples',samples),('inputs',per),('profiles',profiles)]:
        table(k,rows)
    print('Verified',len(samples),'timed and warm calls,',len(profiles),'paired plan samples')
    for a in ['IS1','IS3','T','V','E','VE','B','BH','BN','W','WE','IC1','IC11']:
        items=[r for r in profiles if r['query']==a]
        print(a,*[sum(r[k] or 0 for r in items) for k in ['pg_reads','pg_graph_calls','pg_inline_vertex','pg_graph_vertex_heap','pg_graph_edge_heap','pg_graph_edge_vm','pg_decodes','neo_misses']])
if __name__=='__main__':analyze()
