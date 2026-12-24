"""Paired, order-balanced comparison. Same SF1 DB, only the batching GUC changes."""
from run import *
from statistics import median,mean
k='IC5'
prep(k)
pairs={}
for j in range(5):
    order=list(range(5));random.Random(812+j).shuffle(order)
    for i in order:
        for r in range(2):
            b=(i+j+r)%2
            c.execute('set pgadj.enable_trail_batch='+('on' if b else 'off'))
            v=ex(k,i)
            if j: pairs.setdefault(str(i)+'-'+str(b),[]).append(v)
    print('round',j,flush=True)
for x,rows in pairs.items():
    print(x,round(median(v[2]/1e6 for v in rows),3))
for b in [0,1]:
    print('mean',b,mean(median(v[2]/1e6 for v in pairs[str(i)+'-'+str(b)]) for i in range(5)))
Path('results/trail.json').write_text(json.dumps(pairs)+'\n')
