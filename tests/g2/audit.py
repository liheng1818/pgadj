"""Offline gates for G2. Read both iterations and the frozen G1 Neo4j observations."""
from pathlib import Path
import csv,json,re
from itertools import product
HERE=Path(__file__).resolve().parent
REF=HERE.parent/'g1/results'
R=HERE/'results'
ARMS=['T','V','N','E','VE']
GRAPHS=['KNOWS','MIXED']
def read(path):return json.loads(path.read_text())
work=read(REF/'work.json')
def write(name,data):
    with (R/(name+'.csv')).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(data[0]),lineterminator='\n')
        w.writeheader();w.writerows(data)
def audit():
    if not __debug__:raise RuntimeError("Python assertions required")
    assert (len(work),sum(x['examined'] for x in work),sum(x['reached'] for x in work))==(25,3369458,135426)
    for i,x in enumerate(work):
        assert x['query']==f'G{i//5+1}' and x['depth']==[1,2,3,5,8][i//5]
    checks=[]
    for folder in (R/'initial',R):
        cases=read(folder/'g2.json')
        assert set(cases)=={f'G2-{i:02d}' for i in range(1,13+(folder==R))}
        for test in ('g2','p0','p1'):
            assert re.search(r'Bad checksums:\s+0\b',(folder/f'checksums-{test}.txt').read_text())
        for m,name in enumerate(GRAPHS):
            p=read(folder/f'pg{m}.json')
            n=read(REF/f'neo{m}.json')
            g=read(REF/f'input{m}.json')
            a=p['config'];b=n['config']
            assert a['checks']==b['checks']==[x['answer'] for x in work]
            assert a['values']==b['values'] and b['counts']==[g['nodes'],g['edges']]
            assert all(not v[1] and v[2]==g['edges' if k[0]=='e' else 'nodes'] for k,v in a['coverage'].items())
            assert a['store_bytes']['base']==read(REF/f'pg{m}.json')['config']['store_bytes']
            assert a['settings']['shared_buffers']=='16384' and a['settings']['block_size']=='8192'
            assert a['settings']['pgadj.enable_vm']==a['settings']['g1base.enable_vm']=='on'
            assert b['store']=='block-block-1.1' and dict(b['server'])['server.memory.pagecache.size']=='128.00MiB'
            assert len(p['idx'][0])==4 and p['idx'][0]==p['idx'][1]
            for src in (p,n):
                assert src['begin']['cpu.max']=='200000 100000' and src['begin']['memory.max']=='8589934592'
                assert src['begin']['memory.events']==src['end']['memory.events']
                assert [(r['phase'],r['rep']) for r in src['rounds']]==[(ph,i) for ph,t in [('warm',12),('main',16)] for i in range(t)]
                for r in src['rounds']:
                    assert len(r['rows'])==125 and {(v['i'],v['arm']) for v in r['rows']}==set(product(range(25),ARMS))
                    for v in r['rows']:
                        x=work[v['i']];arm=v['arm']
                        for tag in (['base','next'] if src is p else ['neo']):
                            item=v[tag] if src is p else v
                            assert all(item[k]==x[k] for k in ('expanded','reached','examined'))
                            assert item['vsum']==(x['nsum'] if arm=='N' else x['vsum'] if 'V' in arm else 0)
                            assert item['esum']==(x['esum'] if 'E' in arm else 0)
                            assert item['vcount']==(x['reached'] if arm in ('V','VE','N') else 0)
                            assert item['ecount']==(x['examined'] if 'E' in arm and tag!='next' else 0)
                            if src is p:
                                assert item['vvm']+item['vcount']==x['reached']+1
                                assert item['evm']+item['ecount']==x['examined']
                            assert 0<item['ns']<=item['e2e']
                            if r['phase']=='main':assert item['reads']==0
            checks.append(dict(iteration='final' if folder==R else 'initial',graph=name,pg_samples=7000,
                neo_reference_samples=3500,checksums='OK',answers=25,edge_heap_base_E=3369458,
                edge_heap_next_E=0,primary_key_scans_added=0,main_cache_misses=0,result='PASS'))
    return checks
if __name__=='__main__':print(audit())
