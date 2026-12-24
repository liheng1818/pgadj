"""Pure Python offline gates. Recheck each observation, including warmup."""
import json,re,csv,hashlib
from collections import Counter
from pathlib import Path
ROOT=Path(__file__).resolve().parent
R=ROOT/'results'
REF=ROOT.parent/'g1/results'
def load(p):return json.loads(p.read_text())
work=load(REF/'work.json')
arms=['T','V','N','E','VE']
graphs=['KNOWS','MIXED']
def csvwrite(name,rows):
    with (R/(name+'.csv')).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        w.writeheader();w.writerows(rows)
def validate(d,i,a,k):
    x=work[i]
    assert d['e2e']>0
    if a=='SQL':
        assert set(d)=={'e2e'}
        return
    assert 0<d['ns']<=d['e2e']
    assert all(d[t]==x[t] for t in ('reached','expanded','examined'))
    assert d['esum']==(x['esum'] if a in ('E','VE') else 0)
    assert d['vsum']==(x['nsum'] if a=='N' else x['vsum'] if a in ('V','VE') else 0)
    ec=x['examined'] if a in ('E','VE') and k in ('neo','g1') else 0
    vc=x['reached'] if a in ('V','VE','N') else 0
    assert (d['ecount'],d['vcount'])==(ec,vc)
    if k!='neo':assert (d['evm'],d['vvm'])==(x['examined']-ec,x['reached']+1-vc)
def audit():
    if not __debug__:raise RuntimeError('Assertions required')
    assert len(work)==25 and sum(x['examined'] for x in work)==3369458
    assert len(load(R/'phaseA/g3.json'))==4 and len(load(R/'g3.json'))==13 and len(load(R/'phaseB/g3.json'))==9
    assert set(load(R/'g2.json'))=={f'G2-{i:02d}' for i in range(1,14)}
    summary=[]
    for m,g in enumerate(graphs):
        p=load(R/f'pg{m}.json');n=load(R/f'neo{m}.json')
        assert re.search(r'Bad checksums:\s+0\b',(R/f'checksums-p{m}.txt').read_text())
        c=p['config'];b=n['config'];graph=load(REF/f'input{m}.json')
        assert c['graph']==graph and b['counts']==[graph['nodes'],graph['edges']]
        assert b['store']=='block-block-1.1' and dict(b['server'])['server.memory.pagecache.size']=='128.00MiB'
        assert n['affinity']==[0,1] and n['mixed']==m
        assert list(sorted(c['checks']))==['compact','g1','g2','g3']
        for answers in c['checks'].values():assert answers==b['checks']==[x['answer'] for x in work]
        assert len(c['topology'])==len(c['property'])==len(c['direct'])==25
        assert sum(c['direct'])>0 and all(0<=x<=y[0] for x,y in zip(c['direct'],c['topology']))
        for i,(top,prop) in enumerate(zip(c['topology'],c['property'])):
            assert top==prop and 0<=top[0]<=top[2]==work[i]['examined']
        for k,v in c['branches'].items():
            assert v['settings']==c['branches']['g3']['settings']
            assert v['settings']['shared_buffers']=='16384' and v['settings']['block_size']=='8192'
            assert v['settings']['pgadj.enable_vm']==v['settings']['fsync']==v['settings']['data_checksums']=='on'
            assert v['values']==b['values']
            assert all(row[1]==0 for row in v['heap'].values())
            if k!='g3':
                assert v['store_bytes']==load(ROOT.parent/'g2/results'/f'pg{m}.json')['config']['store_bytes']['base' if k=='compact' else 'social']
        assert set(p['counters'])=={'paired','control'}
        for step,(start,end) in p['counters'].items():
            assert start==end and all(len(z)==(4 if step=='control' else 2) for z in start.values())
        for raw,kinds in [(p,['paired','control']),(n,['neo'])]:
            assert raw['begin']['cpu.max']=='200000 100000' and raw['begin']['memory.max']=='8589934592'
            assert raw['begin']['memory.events']==raw['end']['memory.events']
            assert [(r.get('kind','neo'),r['phase'],r['rep']) for r in raw['rounds']]==[(kind,ph,i) for kind in kinds for ph,l in [('warm',12),('main',16)] for i in range(l)]
            for kind in kinds:
                misses=calls=0
                for r in raw['rounds']:
                    if r.get('kind','neo')!=kind:continue
                    check=Counter()
                    for o in r['rows']:
                        i,a=o['i'],o['arm']
                        check[(i,a,o.get('sub',0))]+=1
                        obs=o['obs'] if kind!='neo' else {'neo':o}
                        expected={'neo'} if kind=='neo' else {'g2','g3'} if kind=='paired' else {'g1','g3'} if a=='E' else {'compact','g1','g3'}
                        assert set(obs)==expected
                        for k,d in obs.items():
                            validate(d,i,a,k)
                            if r['phase']=='main':
                                calls+=1;misses+=d.get('reads',0)
                    modes=arms if kind=='neo' else arms+['SQL'] if kind=='paired' else ['T','SQL','E']
                    assert check==Counter((i,a,j) for i in range(25) for a in modes for j in range(3 if kind=='control' and a!='E' else 1))
                summary.append(dict(graph=g,stage=kind,formal_calls=calls,loop_cache_misses=misses,checks='PASS',
                   examined=sum(x['examined'] for x in work),packed=sum(t[0] for t in c['topology']) if kind!='neo' else ''))
        prev=load(R/'phaseB'/f'pg{m}.json')
        assert prev['config']['checks']==c['checks'] and prev['config']['topology']==c['topology']
        assert prev['config']['branches']['g3']['store_bytes']==c['branches']['g3']['store_bytes']
        for kind,(start,end) in prev['counters'].items():assert start==end
        assert len(prev['rounds'])==56
        for r in prev['rounds']:
            for z in r['rows']:
                for k,item in z['obs'].items():validate(item,z['i'],z['arm'],k)
    return summary
if __name__=='__main__':print(audit())
