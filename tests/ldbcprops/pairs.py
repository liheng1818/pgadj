from common import *
import pgquery,point
def paired(meta,sql,val):
    plain=meta['queries']
    variants={a:point.point(a) for a in cases}
    assert set(k for k in cases if variants[k]==plain[k])=={'T','E','B','BH'}
    for a,t in variants.items():sql('prepare alt_'+a+' as '+t)
    def query(prefix,a,args,profile=False):
        params=pgquery.vals(a,args)
        cmd='execute '+prefix+'_'+a+'('+','.join(['%s']*len(params))+')'
        if profile:cmd='explain (analyze,buffers,format json,timing off) '+cmd
        return sql(cmd,params)
    def both(a):return ['q','alt'] if plain[a]!=variants[a] else ['q']
    data=dict(meta=meta,queries=variants,affinity=sorted(os.sched_getaffinity(0)),begin=state(),rounds=[])
    for a,cs in cases.items():
        for i,c in enumerate(cs):
            for who in both(a):validate(a,i,query(who,a,c['args']))
        print(a,'paired full answers checked',flush=True)
    for ph,n in [('warm',12),('main',16)]:
        for rep in range(n):
            rng=random.Random(647+rep+(1000 if ph=='main' else 0))
            groups=[['IS1'],['IS3'],['IC1'],['IC11'],['T','V','E','VE'],['B','BH','BN'],['W','WE']]
            items=[(g,i) for g in groups for i in range(len(cases[g[0]]))]
            rng.shuffle(items);traces=[]
            for group,i in items:
                arms=group[:];rng.shuffle(arms)
                for a in arms:
                    seq=both(a)
                    if (rep+i)%2:seq.reverse()
                    c=cases[a][i];times={};checks={}
                    for who in seq:
                        t=time.perf_counter_ns();rows=query(who,a,c['args']);times[who]=time.perf_counter_ns()-t
                        checks[who]=validate(a,i,rows)
                    traces.append([a,i,times,checks])
            data['rounds'].append(dict(phase=ph,rep=rep,obs=traces))
            print('paired',ph,rep+1,round(sum(sum(x[2].values()) for x in traces)/1e6,1))
            if rep%4==3:save('build/pair.json',data)
    data['end']=state();save('results/pair.json',data)
    plans={};stats={}
    for a,cs in cases.items():
        plans[a]=[];stats[a]=[]
        for i,c in enumerate(cs):
            obs={};s={}
            for who in both(a):
                validate(a,i,query(who,a,c['args']))
                s[who]=val('select pgadj.last_scan()')
                obs[who]=query(who,a,c['args'],True)[0][0][0]
            plans[a].append(obs);stats[a].append(s)
        print(a,'paired plans complete')
    save('results/pair-plans.json',plans)
    save('results/pair-counters.json',stats)
