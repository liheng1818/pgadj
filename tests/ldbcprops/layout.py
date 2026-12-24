"""Read the stopped 2026.11 Block X1 file. No edits, no property relocation."""
from common import *
from collections import Counter,defaultdict
lab=Path('build/neo1')
assert not (lab/'run/neo4j.pid').exists()
base=lab/'data/databases/neo4j'
b=(base/'block.x1.db').read_bytes()
assert len(b)%128==0
tot=Counter();slots=Counter();depth=Counter()
for p in range(0,len(b),128):
    if not b[p]&128:continue
    xd=bool(b[p]&64)
    off=p+1+6*xd
    h=int.from_bytes(b[off:off+2],'little')
    assert not h&0x8000 and (h>>7)&127==3 and (b[off+2]&0xf0)==0x80
    l=int.from_bytes(b[off+3:off+5],'little')
    tot[l]+=1
    slots[l,int(xd),h&127]+=1
    if b[p+64]&128:depth[l,int(bool(b[p+64]&64))]+=1
assert sum(tot.values())==graph['nodes']
[person]=[k for k,n in tot.items() if n==9892]
data=dict(person_token=person,total=sum(tot.values()),persons=tot[person],
   person_xd=sum(n for (k,d,v),n in slots.items() if k==person and d),
   person_x1_zero=slots[person,1,0],all_xd=sum(n for (k,d,v),n in slots.items() if d),
   no_xd_nonzero=sum(n for (k,d,v),n in slots.items() if v and not d))
print(data)
data.update(labels=tot,slot_counts=[[*x,v] for x,v in sorted(slots.items())],files={x.name:x.stat().st_size for x in base.glob('block.*.db')})
save('results/neo-physical.json',data)
