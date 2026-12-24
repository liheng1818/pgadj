"""Independent SF1 check across each consecutive depth and direction.
Read the two heaps once as a reference, outside all timing windows."""
import sys,json
from collections import defaultdict
from pathlib import Path
sys.path.insert(0,str(Path.cwd()))
from check import session,cases
db,c=session()
c.execute("select id,vid from vertex where label_id=1")
ids=dict(c.fetchall())
c.execute("select src,dst from e where type_id=1")
edges=c.fetchall()
assert len(ids)==9892 and len(edges)==180623
out={}
for name,head,tail in [('OUT','-','->'),('IN','<-','-'),('BOTH','-','-')]:
    adj=defaultdict(set)
    for a,b in edges:
        if name!='IN':adj[a].add(b)
        if name!='OUT':adj[b].add(a)
    for t in cases['G2']:
        src=t['u']
        seen=front={ids[src]}
        for depth in range(1,9):
            front={v for u in front for v in adj[u]}-seen
            seen=seen|front
            q=(f'MATCH (u:Person {{id:$u}}){head}[:KNOWS*1..{depth}]{tail}(x) '
               'WHERE x<>u WITH DISTINCT x RETURN count(*)')
            c.execute("select * from pgadj.cypher_native('sfadj',%s,%s::bigint) as q(n bigint)",(q,src))
            result,=c.fetchone()
            assert result==len(seen)-1,(src,depth,result,len(seen)-1)
            out[f'{name}-{src}-{depth}']=result
assert len(out)==120
Path('build/j6-depth.json').write_text(json.dumps(out,indent=2)+'\n')
print('Checked',len(out),'SF1 reachability counts')
