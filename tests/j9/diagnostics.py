"""Separate runs. Verification reads every first-hop edge and is excluded from timing."""
from run import *
from statistics import median,mean
focus=['IC9','IC6','IC5','IC3']
reuse=['IC10','IC12','IC14']
for k in focus+reuse:prep(k)
c.execute('set pgadj.verify_frontier_estimates=on')
oracle={}
for k in focus:
    for i in range(5):
        p=ex(k,i,True)['Plan']
        assert p['Verified sources']==p['Frontier rows']>0
        oracle[f'{k}-{i}']={m:p[m] for m in ('Verified forward edges','Estimated forward edges',
           'Sampled sources','Verified sources','Minimum sample degree','Maximum sample degree','Capped samples','Graph decisions')}
    print('verified',k,flush=True)
Path('results/estimates.json').write_text(json.dumps(oracle,indent=1))
c.execute('set pgadj.verify_frontier_estimates=off')
for label,guc,ks in [('reuse','enable_trail_batch',reuse),('frontier','enable_frontier_paths',focus)]:
    samples=[]
    for roundno in range(4):
        order=[(k,i) for k in ks for i in range(5)]
        random.Random(813+roundno).shuffle(order)
        trial=[]
        for k,i in order:
            pair={}
            for r in range(2):
                mode=['off','on'][(roundno+i+r)%2]
                c.execute('set pgadj.'+guc+'='+mode)
                pair[mode]=ex(k,i)
            assert pair['off'][3:]==pair['on'][3:]
            trial.append(pair)
        samples.append(trial)
        print(label,roundno,len(trial),[round(sum(p[m][2] for p in trial)/1e9,2) for m in ['off','on']],flush=True)
        Path('results/'+label+'.json').write_text(json.dumps(samples)+'\n')
    c.execute('set pgadj.'+guc+'=on')
print('PASS',len(oracle),'verified estimates and 140 pairs')
