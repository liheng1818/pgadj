"""Direct pgadj.bfs SQL test. Reuse fixture, avoid the instrumented BFS entrypoints."""
import random,time
def run(m,work,rows,args,digest,meta,states,save,idx):
    rows("""create function pgadj.old_bfs(text,bigint,int,text,int) returns table(neighbor bigint,distance int)
        as '$libdir/g1base','pgadj_bfs' language c volatile;
        revoke all on function pgadj.old_bfs(text,bigint,int,text,int) from public;""")
    qnames=['base','compact','covered']
    def call(i,k):
        arg=args(work[i])
        if k!='covered':arg=arg.replace("'social'","'base'")
        fn='old_bfs' if k=='base' else 'bfs'
        return f'pgadj.{fn}({arg})'
    refs=[]
    for i,x in enumerate(work):
        for k in qnames:
            answer=sorted(rows('select * from '+call(i,k)))
            assert digest(answer)==x['answer']
        refs.append((len(answer),sum(y[0] for y in answer),sum(y[1] for y in answer)))
    before=idx()
    trial=dict(config=meta,begin=states(),rounds=[])
    for phase,n in [('warm',12),('main',16)]:
        for rep in range(n):
            rng=random.Random(15791+rep+1000*(phase=='warm'))
            ids=list(range(len(work)));rng.shuffle(ids)
            block=[]
            for i in ids:
                # Cycle all six orderings over repetitions and seeds.
                q=(i+rep)%6
                order=qnames[q%3:]+qnames[:q%3]
                if q>=3:order=order[::-1]
                item=dict(i=i)
                for k in order:
                    sql='select count(*),coalesce(sum(neighbor),0)::bigint,coalesce(sum(distance),0) from '+call(i,k)
                    t=time.perf_counter_ns()
                    answer=rows(sql)
                    item[k]=time.perf_counter_ns()-t
                    assert answer==[refs[i]]
                block.append(item)
            trial['rounds'].append(dict(phase=phase,rep=rep,rows=block))
            print('topology',m,phase,rep+1,[round(sum(t[k] for t in block)/1e6) for k in qnames])
    after=idx()
    assert before==after
    trial.update(idx=[before,after],end=states())
    save(f'results/topology{m}.json',trial)
