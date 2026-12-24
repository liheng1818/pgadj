"""Topological traversal through the SQL API. No attribute projection."""
import numpy as np,re
from audit import GRAPHS,read,work,R
from analyze import draws,summary,ci

def sqlstats():
    records=[]
    for m,graph in enumerate(GRAPHS):
        data=read(R/f'topology{m}.json')
        assert data['config']==read(R/f'pg{m}.json')['config']
        assert data['idx'][0]==data['idx'][1]
        assert re.search(r'Bad checksums:\s+0\b',(R/f'checksums-t{m}.txt').read_text())
        v=np.empty((16,3,25))
        assert [(r['phase'],r['rep']) for r in data['rounds']]==[(ph,i) for ph,n in [('warm',12),('main',16)] for i in range(n)]
        for d in data['rounds']:
            assert sorted(z['i'] for z in d['rows'])==list(range(25))
            for z in d['rows']:
                values=[z[t]/1e6 for t in ['base','compact','covered']]
                assert min(values)>0
                if d['phase']=='main':v[d['rep'],:,z['i']]=values
        med,boot=summary(v,draws(np.random.default_rng(1482+m)))
        for j in range(6):
            sl=slice(5*j,5*j+5) if j<5 else slice(None)
            x,y,z=med[:,sl].sum(-1)/(5 if j<5 else 1)
            a,b,c=boot[:,:,sl].sum(-1)
            records.append(dict(graph=graph,query=f'G{j+1}' if j<5 else 'ALL',g1_ms=x,compact_ms=y,
                inline_ms=z,inline_over_g1=z/x,inline_over_compact=z/y,compact_over_g1=y/x,
                **ci('inline_over_g1',c/a),**ci('inline_over_compact',c/b)))
    return records
if __name__=='__main__':
    from audit import write
    stats=sqlstats()
    write('topology',stats)
    for x in stats:
        if x['query']=='ALL':print(x)
