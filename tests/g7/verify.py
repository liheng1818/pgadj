"""Offline artefact validation. No server or SF1 CSV files required."""
from analyze import *
from copy import deepcopy
assert __debug__
t,c,p,st,neo=load_all()
keys=[]
def reject(key,fn):
    a,b,d,n=deepcopy(t),deepcopy(c),deepcopy(st),deepcopy(neo)
    fn(a,b,d,n)
    try:check(a,b,p,d,n)
    except AssertionError:keys.append(key)
    else:raise AssertionError(key)
reject('wrong output',lambda a,b,d,n:a['rounds'][-1]['obs'][1].__setitem__(4,'bad'))
reject('missing variant',lambda a,b,d,n:a['rounds'][18]['obs'].pop())
reject('VID lookup',lambda a,b,d,n:b['IC1']['g7'][0].__setitem__('vid_probes',1))
reject('reverse mismatch',lambda a,b,d,n:d['IC1']['g7'][0].__setitem__('reverse_hits',0))
reject('different candidates',lambda a,b,d,n:d['IC1']['g7'][0].__setitem__('digest','bad'))
reject('wrong Block format',lambda a,b,d,n:n['meta'].__setitem__('store','standard'))
reject('different resources',lambda a,b,d,n:n['begin'].__setitem__('cpu.max','100000 100000'))
reject('different SQL',lambda a,b,d,n:a['meta']['queries']['IC1'].__setitem__('g7','select 1'))
counts={}
for name in 'g7 g6 g5 g4 g3 g2 f1 f2 f3 vm'.split():
    events=read(R/f'{name}.json')
    counts[name]=sum(len(x) for x in events.values())
phases=[read(R/f'g7{k}/g7.json') for k in 'ABCD']
for a,b in zip(phases,phases[1:]):assert a.keys()<b.keys()
assert read(R/'g7.json')==phases[-1]
files=list(R.glob('checksums-*.txt'))+list(R.glob('g7?/checksums-*.txt'))
assert len(files)==22 and all('Bad checksums:  0' in f.read_text() for f in files)
import analyze
analyze.R=R/'preD'
early=load_all()
mat,_,_=check(*early)
assert len(recheck(mat))==22 and len(topology())==14
analyze.R=R
def plan_features(plan):
    nodes=list(walk(plan['Plan']))
    return next(x['Plan Rows'] for x in nodes if x.get('Custom Plan Provider')=='pgadj candidates'),max(x['Actual Loops'] for x in nodes if x.get('CTE Name')=='links')
assert plan_features(early[2]['IC1']['g7'][2])==(10,20)
assert plan_features(p['IC1']['g7'][2])==(1000,1)
run()
for filename,n in [('samples',9920),('routes',24),('inputs',88),('summary',6),('effects',12),('repeat',22),('topology',18)]:
    assert len(list(csv.DictReader((R/(filename+'.csv')).open())))==n
result=dict(checksum_runs=len(files),regression_records=counts,rejected=keys,
    new_cases={k:[z for z in data if z.startswith('G7-'+k)] for k,data in zip('ABCD',phases)})
(R/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(result)
