"""Check phase gates, historical controls and deliberate corruptions."""
from analyze import *
from copy import deepcopy
assert __debug__
counts={k:sum(map(len,read(k).values())) for k in 'g8 g7 g6 g5 g4 g3 g2 f1 f2 f3 vm'.split()}
phases=[read('accept-'+k) for k in 'ABC']+[read('g8')]
for x,y in zip(phases,phases[1:]):
    assert x.keys()<y.keys()
    assert all(v==y[k] for k,v in x.items())
assert all(len([k for k in phases[-1] if k.startswith('G8-'+a)])==n for a,n in zip('ABCD',[3,3,6,2]))
assert phases[-1]['G8-C4'][0]['recovery']
sizes=[prior['store_bytes']]+[read('phase'+k)['meta']['store_bytes'] for k in 'ABC']
assert [x[2]//8192 for x in sizes]==[2643,1842,1817,1817]
assert all(x[:2]==sizes[0][:2] for x in sizes)
assert read('phaseC')['counters']==read('phaseB')['counters']
files=list(R.glob('checksums-*.txt'))
assert len(files)==28 and all('Bad checksums:  0' in f.read_text() for f in files)
physical=read('../../ldbcprops/results/neo-physical')
assert physical['total']==manifest['nodes'] and physical['persons']==physical['person_xd']==physical['person_x1_zero']==9892
def candidate_plans(plan):
    if plan.get('Custom Plan Provider')=='pgadj candidates':yield plan
    for child in plan.get('Plans',[]): yield from candidate_plans(child)
for name in ('business','confirm','props'):
    rows=[x for x in read(name+'-plans') if x['query']=='IC1']
    assert len(rows)==16
    hits=[0,0]
    for x,y in zip(rows[::2],rows[1::2]):
        assert x['i']==y['i'] and y['arm']=='G8'
        a,=candidate_plans(x['plan']['Plan'])
        b,=candidate_plans(y['plan']['Plan'])
        for key in ['Traversal','Frontier','Remaining','Reverse edges','Reverse hits','Actual Rows']:
            assert a.get(key)==b.get(key)
        for i,c in enumerate((a,b)): hits[i]+=c['Shared Hit Blocks']
    print(name,'IC1 paired candidate block hits',hits)
t=read('business')
p=read('business-plans')
def reject(name,fn):
    a,b=deepcopy(t),deepcopy(p)
    fn(a,b)
    try:check(a,b)
    except AssertionError:rejected.append(name)
    else:raise AssertionError(name)
rejected=[]
reject('bad output',lambda a,b:a['rounds'][12]['obs'][0].__setitem__(4,'bad'))
reject('missing result',lambda a,b:a['rounds'][44]['obs'].pop())
reject('SQL drift',lambda a,b:a['queries'].__setitem__('BN','select 1'))
reject('changed memory',lambda a,b:a['begin'].__setitem__('memory.max','max'))
reject('projection not enabled',lambda a,b:a['meta']['G8']['info'].__setitem__('node_include',[]))
reject('read during replay',lambda a,b:b[0]['plan']['Plan'].__setitem__('Shared Read Blocks',1))
reject('different physical build',lambda a,b:a['meta']['G8']['sizes'].__setitem__(2,0))
reject('incorrect heap count',lambda a,b:b[0]['stats'].__setitem__('vertex_heap',-1))
run()
for case in ('IS3','BN'):
    for name in ('business','props','confirm'):
        z=read(name+'-plans')
        a=[x['stats'] for x in z if x['query']==case and x['arm']=='G8']
        assert sum(x['vertex_inline'] for x in a)==(1663 if case=='IS3' else 67902)
        assert sum(x['vertex_heap'] for x in a)==(26 if case=='IS3' else 434)
for n in (0,1):
    def byquery(prefix):
        return {(z['query'],z['i'],z['arm']):z['stats'] for z in read(prefix+str(n)+'-plans')}
    assert byquery('rt')==byquery('t')
    assert read('t'+str(n))['meta']['G8']['sizes']==read('rt'+str(n))['meta']['G8']['sizes']
validation=dict(checksums=len(files),records=counts,rejected=rejected,
    groups={a:sum(k.startswith('G8-'+a) for k in phases[-1]) for a in 'ABCD'})
(R/'validation.json').write_text(json.dumps(validation,indent=2)+'\n')
print(validation)
