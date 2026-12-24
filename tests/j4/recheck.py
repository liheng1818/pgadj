"""Repeat all items whose primary 7-round change exceeded +/-5% on this run.
Keep this independent result separate from the prespecified full suite."""
from pathlib import Path
import json,random
import pair as p

p.db,p.c=p.session()
p.c.execute(p.old_sql())
p.c.execute("prepare j_old(text,jsonb) as select * from pg_temp.j_old('sfadj',$1,$2)")
p.expected={(k,i):p.digest(p.ref[f"{k}-{i}"]) for k,i in p.keys}
keys=[(k,i) for k in ["IS7","IS3","G1"] for i in range(5)]
cols={k:p.explain(1,p.templates[k],p.params(k,0))["columns"] for k,i in keys if i==0}
rounds=[]
for j in range(4+32):
    order=keys.copy()
    random.Random(22010+j).shuffle(order)
    row=[]
    for k,i in order:
        first=(keys.index((k,i))+j)%2
        times=[None,None]
        for side in [first,1-first]:
            times[side],h=p.invoke(side,k,i,p.templates[k],cols[k],p.params(k,i))
        row.append([k,i,first,*times,h])
    rounds.append(row)
Path("build/recheck.json").write_text(json.dumps(dict(warm=4,formal=32,rounds=rounds)))
print("validated",len(rounds)*len(keys)*2,"requests")
p.db.close()
