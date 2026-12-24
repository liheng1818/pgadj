"""G5-C. Check the exact trials and exercise rejection of invalid records."""
from analyze import *
from copy import deepcopy
t=read(R/'times.json')
c=read(R/'counters.json')
p=read(R/'plans.json')
def invalid(key,change):
    a,b,d=deepcopy(t),deepcopy(c),deepcopy(p)
    change(a,b,d)
    try:check(a,b,d)
    except AssertionError:
        rejected.append(key)
    else:raise AssertionError('undetected '+key)
rejected=[]
invalid('wrong raw name digest',lambda a,b,d:a['rounds'][-1]['obs'][0].__setitem__(3,'bad'))
invalid('dropped timing',lambda a,b,d:a['rounds'][21]['obs'].pop())
invalid('changed heap count',lambda a,b,d:b['batch'][0]['stats'].__setitem__('vertex_heap',0))
invalid('wrong page grouping',lambda a,b,d:b['batch'][0]['stats'].__setitem__('heap_groups',1))
invalid('unexpected PK',lambda a,b,d:b['direct'][1].__setitem__('vid_probes',5))
invalid('shared read',lambda a,b,d:d['pk'][3]['Plan'].__setitem__('Shared Read Blocks',1))
invalid('different reference SQL',lambda a,b,d:a['meta']['queries'].__setitem__('pk','select 1'))
out=run()
assert sum(r['rows'] for r in t['meta']['checks'])==68336
assert all(z['rows']==sum(a[1] for a in z['physical_by_layer']) for z in (e['stats'] for e in c['batch']))
files=list(R.rglob('checksums-*.txt'))
assert len(files)>=14 and all('Bad checksums:  0' in f.read_text() for f in files)
counts={}
for name in ['g5','g4','g3','g2','f1','f2','f3','vm']:
    events=read(R/f'{name}.json')
    counts[name]=sum(len(x) for x in events.values())
assert read(R/'g5.json')==read(R/'phaseB/g5.json')
report=dict(regression_records=counts,checksum_runs=len(files),rejected=rejected,valid=True)
(R/'validation.json').write_text(json.dumps(report,indent=2))
print(report)
