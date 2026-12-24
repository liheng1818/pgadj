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
reject('inline bypass',lambda a,b,d,n:b['BH']['auto'][1]['last'].__setitem__('vertex_heap',1))
reject('edge fallback',lambda a,b,d,n:b['IS3']['auto'][1]['last'].__setitem__('edge_heap',1))
reject('extra graph open',lambda a,b,d,n:b['IC1']['auto'][0].__setitem__('calls',113))
reject('wrong candidate cutoff',lambda a,b,d,n:d['IC1']['bfs'][0].__setitem__('rows',1))
reject('reused Block with wrong format',lambda a,b,d,n:n['meta'].__setitem__('store','standard'))
reject('changed params',lambda a,b,d,n:n['begin'].__setitem__('cpu.max','100000 100000'))
counts={}
for name in ['g6','g5','g4','g3','g2','f1','f2','f3','vm']:
    events=read(R/f'{name}.json')
    counts[name]=sum(len(x) for x in events.values())
phases=[read(R/f'g6{k}/g6.json') for k in 'ABCD']
for a,b in zip(phases,phases[1:]):assert a.keys()<b.keys()
assert read(R/'g6.json')==phases[-1]
files=list(R.rglob('checksums-*.txt'))
assert len(files)==21 and all('Bad checksums:  0' in f.read_text() for f in files)
run()
from repeat import recheck
recheck()
result=dict(checksum_runs=len(files),regression_records=counts,rejected=keys,
    new_cases={k:[z for z in data if z.startswith('G6-'+k)] for k,data in zip('ABCD',phases)})
(R/'validation.json').write_text(json.dumps(result,indent=2))
print(result)
