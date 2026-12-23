"""Offline audit of 0.8-A evidence. Only Python standard library required."""
from pathlib import Path
import hashlib, json, csv, re
if not __debug__:
    raise RuntimeError("Run without -O")
p=Path(__file__).resolve().parents[1]
def load(name):
    return json.loads((p/'results'/name).read_text())
a=load('acceptance.json')
a.update(load('normal.json'))
assert set(a)=={f'A{i:02}' for i in range(1,13)}
assert a['A01'][0]['dependencies']==6
assert len({o[3] for o in a['A01'][0]['objects']})==5
for j,x in enumerate(a['A02'][:3]):
    assert x['sizes']==[1073758208]*(j+1)+[8192]*(2-j)
    assert x['blocks']==[131071,131072,131073] and x['marker_sum']==3000000*(j+1)+393216
assert a['A02'][-1]['reclaimed'] and 'restart' in a['A02'][-2]
crashes=[x for x in a['A03'] if 'crash' in x]
assert len(crashes)==5 and all(len(x['redo'])==2 for x in crashes)
assert crashes[2]['restored']==crashes[3]['restored']!=crashes[4]['recovered']['generation']
assert a['A04'][-1]['old_prepared_plan_reopened']
assert all(r['sqlstate']=='55000' for r in a['A04'][:-1])
assert sum('restored' in r for r in a['A05'])==4
assert all(min(x[1:])>=1 for x in a['A06'][-1]['stats'])
assert a['A07'][0]['sqlstate']=='55P03'
assert a['A08'][-1]['extension_cleanup']=='complete'
assert [x['reclaimed'] for x in a['A09'] if x.get('rollback_preserves') and not x['repeat']]==[3,5,5]
assert a['A10'][0]['other_heap_left_untouched'] and [x['sqlstate'] for x in a['A10'][1:]]==['55000','42501']
assert not a['A11'][-1]['test_hooks'] and a['A11'][-1]['remaining_after_single_drop']==5
assert len(a['A11'][-1]['redo'])==2
assert len(a['A12'])==7 and 'Bad checksums:  0' in a['A12'][-1]['on_disk']
for t in ['normal','lab']:
    assert re.search(r'Bad checksums:\s+0\b',(p/'results'/('checksums-'+t+'.txt')).read_text())
with (p/'results/acceptance.csv').open(encoding='utf-8-sig') as f:
    rows=list(csv.reader(f))[1:]
assert len(rows)==46 and {x[0] for x in rows if x[4]=='通过'}==set(a)
assert len([x for x in rows if x[4]=='待执行'])==34
if (p/'SHA256SUMS').exists():
    for line in (p/'SHA256SUMS').read_text().splitlines():
        digest,name=line.split('  ',1)
        assert hashlib.sha256((p/name).read_bytes()).hexdigest()==digest,name
print('PASS: 12 stage A cases, 6 crash restarts, 34 pending B-H cases. Offline evidence only.')

