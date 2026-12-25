"""Read the original and changed SF1 through prepared Cypher. Called by old_snapshot."""
from run import *
def focus(phase):
    # All Person rows get the same new firstName. IC14 never projects this
    # field. IS3 orders by friendship time and ID, so order is unchanged.
    pairs=[(k,i) for i in range(5) for k in ['IC14','IS3']]
    plans={}
    for k,i in pairs:
        plan=ex(k,i,True)['Plan']
        plans[f'{k}-{i}']={name:plan[name] for name in ['Vertex inline','Vertex heap','Operators','Results']}
    rounds=[]
    for j in range(10):
        order=pairs.copy()
        random.Random(84700+j).shuffle(order)
        times=[]
        for k,i in order:
            a=args(k,i)
            expected=ref[f'{k}-{i}']
            if k=='IS3' and phase!='old':
                expected=[[row[0],'Lchanged',*row[2:]] for row in expected]
            start=time.perf_counter_ns()
            c.execute(f'execute q{k}(%s,%s,%s,%s)',a)
            rows=[list(r) for r in c.fetchall()]
            ns=time.perf_counter_ns()-start
            h=digest(canonical(k,rows))
            assert h==digest(expected),(k,i,phase)
            times.append([k,i,ns,h])
        rounds.append(times)
    Path(f'results/focus-{phase}.json').write_text(json.dumps(dict(phase=phase,plans=plans,rounds=rounds)))
    print('PASS focused read',phase, 'IC14 and IS3 100 answers', flush=True)
