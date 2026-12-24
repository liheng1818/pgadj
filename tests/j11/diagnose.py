"""Warm the same three queries with and without each general rule, then alternate."""
from run import *
import statistics
assert __debug__
modes={'IC14':['correlate'],'IC12':['predicate_cache','reach_sets'],'IC5':['sorted_routes']}
out={}
for k in modes:prep(k)
def flip(k,flag):
    for opt in modes[k]:
        c.execute('set pgadj.enable_'+opt+'='+('on' if flag=='on' or flag==opt else 'off'))
def variants(k):
    return ['off','on']+(modes[k] if len(modes[k])>1 else [])
for k in modes:
    for flag in variants(k):
        flip(k,flag)
        for i in range(5):
            out[k,flag,i]={'plan':ex(k,i,True),'warm':[],'samples':[]}
for j in range(9):
    pairs=[(k,i) for k in modes for i in range(5)]
    rng=random.Random(235+j)
    rng.shuffle(pairs)
    for k,i in pairs:
        order=variants(k)
        if len(order)>2:rng.shuffle(order)
        elif (j+i)%2:order.reverse()
        for flag in order:
            flip(k,flag)
            out[k,flag,i]['warm' if j<2 else 'samples'].append(ex(k,i))
    print('warm' if j<2 else 'hot',j+1,flush=True)
for k in modes:
    for flag in variants(k):
        print(k,flag,statistics.mean(statistics.median(x[2] for x in out[k,flag,i]['samples'])/1e6 for i in range(5)))
with gzip.open('results/diagnose.json.gz','wt') as f:json.dump({'-'.join(map(str,key)):val for key,val in out.items()},f)
