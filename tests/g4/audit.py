"""Recheck every trial, including warmup and the reused Neo4j measurements."""
import json,re,csv,hashlib
from pathlib import Path
from collections import Counter
ROOT=Path(__file__).resolve().parent
R=ROOT/'results'
N=ROOT.parent/'g3/results'
REF=ROOT.parent/'g1/results'
def load(p):return json.loads(p.read_text())
work=load(REF/'work.json')
modes=['T','V','E','VE','N']
arms=modes+['TV','SQL','P']
graphs=['KNOWS','MIXED']
def who(a,paired=False):
    if paired and a in ('T','SQL','V'):return ['g3','g4','off','cover']
    return ['g3','off','g4'] if a in ('T','SQL','V') else ['off','g4'] if a=='P' else ['g3','g4']
def csvwrite(name,rows):
    with (R/(name+'.csv')).open('w',newline='') as f:
        fields=list(dict.fromkeys(k for row in rows for k in row))
        w=csv.DictWriter(f,fieldnames=fields,lineterminator='\n')
        w.writeheader();w.writerows(rows)
def verify(root,only=()):
    found=set()
    for line in (root/'SHA256SUMS').read_text().splitlines():
        h,f=line.split('  ',1)
        if only and Path(f).name not in only:continue
        assert hashlib.sha256((root/f).read_bytes()).hexdigest()==h,f
        found.add(Path(f).name)
    assert found and set(only)<=found
def validate(d,i,a,k):
    x=work[i]
    assert d['e2e']>0
    if a in ('SQL','P'):
        assert set(d)=={'e2e'}
        return
    assert 0<d['ns']<=d['e2e']
    assert all(d[t]==x[t] for t in ('reached','expanded','examined'))
    assert d['esum']==(x['esum'] if a in ('E','VE') else 0)
    assert d['vsum']==(x['nsum'] if a=='N' else x['vsum'] if a in ('V','VE') else 0)
    ec=x['examined'] if k=='neo' and a in ('E','VE') else 0
    hot=a in ('V','VE') and k in ('g4','cover')
    vc=x['reached']+1 if a=='TV' else x['reached'] if a in ('V','VE','N') and not hot else 0
    assert (d['ecount'],d['vcount'])==(ec,vc)
    if k=='neo':return
    assert (d['evm'],d['vvm'])==(x['examined']-ec,x['reached']+1-vc)
    assert d['inline']==(x['reached'] if hot else 0)
    assert d['inits']==int(k!='g3' and a!='N' and vc>0)
def audit():
    if not __debug__:raise RuntimeError('Assertions required')
    verify(N,('neo0.json','neo1.json'))
    verify(REF,('work.json','input0.json','input1.json'))
    assert len(work)==25 and sum(x['examined'] for x in work)==3369458 and sum(x['reached'] for x in work)==135426
    for phase,count in zip('ABCDE',[3,7,13,15,17]):
        assert len(load(R/f'phase{phase}/g4.json'))==count
    for p in R.rglob('checksums-*.txt'):
        assert re.search(r'Bad checksums:\s+0\b',p.read_text()),p
    summaries=[]
    for m,g in enumerate(graphs):
        neo=load(N/f'neo{m}.json')
        graph=load(REF/f'input{m}.json')
        b=neo['config']
        assert b['store']=='block-block-1.1' and neo['mixed']==m and b['version'][0]==[['2026.11.0'],'community']
        assert dict(b['server'])['server.memory.pagecache.size']=='128.00MiB'
        assert dict(b['server'])['server.memory.heap.max_size']=='512.00MiB'
        assert b['counts']==[graph['nodes'],graph['edges']] and 'bench.props' in b['query']
        ref=load(N/f'pg{m}.json')['config']['branches']['g3']
        for stage,p in [('Block',neo),('C',load(R/f'phaseC/pg{m}.json')),('D',load(R/f'phaseD/pg{m}.json')),('E',load(R/f'pg{m}.json')),('reverse',load(R/f'reverse/pg{m}.json'))]:
            block=stage=='Block'
            assert p['affinity']==[0,1] and p['begin']['cpu.max']=='200000 100000'
            assert p['begin']['memory.max']=='8589934592' and p['begin']['memory.events']==p['end']['memory.events']
            if not block:
                c=p['config']
                assert p['before']==p['after'] and len(p['before'])==4
                assert c['graph']==graph and set(c['checks'])=={'g3','g4','off'}
                for ans in c['checks'].values():assert ans==b['checks']==[x['answer'] for x in work]
                assert list(c['branches'])==(['off','g4'] if stage=='reverse' else ['g4','off'])
                for k,v in c['branches'].items():
                    assert v['settings']==ref['settings'] and v['settings']['shared_buffers']=='16384'
                    assert v['values']==b['values'] and v['store_bytes']==ref['store_bytes']
                    assert all(row[1]==0 for row in v['heap'].values())
                    assert len(c['stats'][k])==25
                    for x,t in zip(work,c['stats'][k]):
                        assert t['edge_heap']==t['property_decodes']==0 and t['edge_vm']==x['examined']
                        assert t['vertex_inline']==(x['reached'] if k=='g4' else 0)
                        assert t['vertex_heap']==(0 if k=='g4' else x['reached'])
                        if stage=='E':
                            assert 0<=t['route_pages']<=t['route_rows']<=x['expanded']
                            if x['query']=='G4':assert t['route_rows']>0
                        assert t['vertex_fetch_inits']==int(t['vertex_heap']>0)
            assert [(r['phase'],r['rep']) for r in p['rounds']]==[(ph,i) for ph,l in [('warm',12),('main',16)] for i in range(l)]
            calls=misses=0
            for r in p['rounds']:
                check=Counter()
                for o in r['rows']:
                    i,a=o['i'],o['arm']
                    check[i,a,o.get('sub',0)]+=1
                    obs={'neo':o} if block else o['obs']
                    assert set(obs)==({'neo'} if block else set(who(a,stage=='E')))
                    if stage=='E' and 'cover' in obs:
                        pairs=list(obs)
                        assert {frozenset(pairs[:2]),frozenset(pairs[2:])}=={frozenset(['g3','g4']),frozenset(['off','cover'])}
                        assert obs['cover']['e2e']>0
                    for k,d in obs.items():
                        validate(d,i,a,k)
                        if r['phase']=='main':
                            calls+=1;misses+=d.get('reads',0)
                assert check==Counter((i,a,j) for i in range(25) for a in (modes if block else ['T','SQL','N'] if stage=='reverse' else arms)
                                      for j in range(3 if not block and a in ('T','SQL') else 1))
            assert calls==(2000 if block else 8000 if stage=='reverse' else 15200 if stage=='E' else 12400)
            summaries.append(dict(graph=g,stage=stage,formal_calls=calls,loop_misses=misses,checks='PASS',
                  reached=sum(x['reached'] for x in work),examined=sum(x['examined'] for x in work)))
    return summaries
if __name__=='__main__':print(audit())
