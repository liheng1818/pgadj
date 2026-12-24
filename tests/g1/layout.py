"""Read Neo4j block-block-1.1 X1 node headers on stopped database copies only."""
from pathlib import Path
from collections import Counter
import json
for m,n in [(0,9892),(1,35387)]:
    lab=Path(f'build/neo{m}')
    assert not (lab/'run/neo4j.pid').exists()
    b=(lab/'data/databases/neo4j/block.x1.db').read_bytes()
    assert len(b)%128==0
    c=Counter()
    for p in range(0,len(b),128):
        if not b[p]&128:continue
        hasxd=bool(b[p]&64)
        off=p+1+6*hasxd
        h=int.from_bytes(b[off:off+2],'little')
        assert not h&0x8000
        size=(h>>7)&127;props=h&127
        assert size==3 and (b[off+2]&0xf0)==0x80
        label=int.from_bytes(b[off+3:off+5],'little')
        c[label,hasxd,props]+=1
    assert sum(c.values())==n
    # The sole label present in the pure import is Person. Confirm the
    # unique group with the same cardinality in the mixed graph as well.
    labels=Counter()
    for (label,_,_),k in c.items():labels[label]+=k
    [person]=[l for l,v in labels.items() if v==9892]
    assert c[person,True,0]==9892
    x=dict(nodes=n,person=9892,person_xd_zero_x1=c[person,True,0],person_label_token=person,
           records=[dict(label=l,xd=d,x1_property_bytes=p,count=count) for (l,d,p),count in sorted(c.items())])
    print(m,x)
    Path(f'results/layout{m}.json').write_text(json.dumps(x,indent=2))
