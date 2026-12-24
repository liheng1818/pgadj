"""One warm-up and three measured pairs on the same instance and indexes.
Only the graph-aware runtime rules change. Alternate which side executes first."""
from run import *
assert __debug__
modes=['off','on']
focus=['IC9','IC6','IC5','IC3']
for k in focus:prep(k)
samples=[]
for roundno in range(4):
    order=[(k,i) for k in focus for i in range(5)]
    random.Random(813+roundno).shuffle(order)
    trial=[]
    for k,i in order:
        pair={}
        for r in range(2):
            mode=modes[(roundno+i+r)%2]
            c.execute('set pgadj.enable_frontier_paths='+mode)
            pair[mode]=ex(k,i)
        assert pair['off'][3:]==pair['on'][3:]
        trial.append(pair)
    samples.append(trial)
    print('paired',roundno,len(trial),[round(sum(p[m][2] for p in trial)/1e9,2) for m in modes],flush=True)
Path('results/paired.json').write_text(json.dumps(samples)+'\n')
