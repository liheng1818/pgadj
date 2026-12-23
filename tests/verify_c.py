"""Check the release evidence and zipped file manifest. No server is started."""
import csv,hashlib,json,re
from pathlib import Path
if not __debug__:
    raise RuntimeError("Run without -O")
base=Path(__file__).resolve().parents[1]
root=base/'results/C'
def load(name):
    return json.loads((root/name).read_text())
records={}
for name in ('lab','normal','node','rxd'):
    data=load(name+'.json')
    assert not set(data)&set(records)
    records.update(data)
    assert re.search(r'Bad checksums:\s+0\b',(root/f'checksums-{name}.txt').read_text())
assert set(records)=={f'{stage}{n:02}' for stage,count in zip('ABC',[12,11,11]) for n in range(1,count+1)}
assert records['A01'][0]['dependencies']==6 and records['A02'][-1]['reclaimed']
assert records['A04'][-1]['old_prepared_plan_reopened']
assert sum('restored' in x for x in records['A05'])==4
assert all(min(x[1:])>0 for x in records['A06'][-1]['stats'])
assert records['A07'][0]['sqlstate']=='55P03'
assert records['A08'][-1]['extension_cleanup']=='complete'
assert [x['reclaimed'] for x in records['A09'] if 'reclaimed' in x]==[3,5,5]
assert records['A10'][0]['other_heap_left_untouched'] and not records['A11'][-1]['test_hooks']
assert 'Bad checksums:  0' in records['A12'][-1]['on_disk']
assert [x['after_restart'] for x in records['B01'] if x.get('cleanup') and 'Bad checksums:  0' in x['checksum']]==[5,2]
assert records['B02'][-1]['W64_max_eid']==2**63-1
assert sum(x.get('degrees')==[3,2,2,1,0] for x in records['B03'])==2
assert sum(x.get('parallel_preserved',False) for x in records['B04'])==2
assert sum('fault' in x for x in records['B05'])==11
assert records['B06'][-1]['hot_after_vacuum']
assert sum('promoted' in x for x in records['B07'])==2
assert sum(x.get('sqlstate')=='55000' for x in records['B07'])==8
assert [x['mismatches'] for x in records['B08']]==[0,0]
assert [x['validated'] for x in records['B09']]==[240]*3
assert records['B10'][0]['sqlstate']=='55P03'
assert [x['inline'] for x in records['B11']]==[[64,32,32,0,0,32,32]]*2
widths=[128,192,256,384,512,768,1024,1536,2048]
for rec,layout in zip(records['C01'][1:],('C32','W64'),strict=True):
    assert rec['layout']==layout and rec['threshold']==[3,4]
    assert [x[0] for x in rec['cases']]==[w+offset for w in widths for offset in (-8,0,8)]
    for original,slot,used,moved in rec['cases']:
        assert moved==int(original>2048)
        assert slot==(next(x for x in widths if x>=used) if used else 0)
        if not moved: assert used==original
assert [x['lookups'] for x in records['C02'] if not x['differences']]==[117,117]
w=records['C03'][0]
assert (w['input_bytes'],w['used'],w['slot'],w['dense_type'],w['dense_count'])==(3184,776,1024,3,100)
assert w['raw_verified'] and len({x['fault'] for x in records['C03'] if x.get('rollback')})==17
assert sum(x.get('sqlstate')=='55000' for x in records['C03'])==17
pool=records['C04'][-1]
assert pool['unique']==128 and pool['capacity']==[63,63,2]
assert pool['final']==[1,0,65535] and pool['after'][:2]!=[1,0] and pool['quarantined']
assert [x['sqlstate'] for x in records['C04'][:-1]]==['55P03','55000']
assert [x['sparse_class'] for x in records['C05'] if x['incoming']==x['outgoing']==70]==[0,128,0,192]
assert records['C06'][-1]['repeat_migration'] and all(x['moved']==2 for x in records['C06'][:2])
assert [x['delta'] for x in records['C07'] if not x['test_hooks'] and x['runs']==8]==[
    [16,16,16,0,0,8,8],[16,8,24,0,0,8,800],[16,16,24,0,0,8,1048],[16,16,16,0,0,8,0]]
assert [x['incidences'] for x in records['C08'] if 'space=Disk' in x['sort'] and not x['mismatches']]==[12000]*2
first,aborted,last=records['C09']
assert first['generation']==aborted['restored']!=last['generation']
assert aborted['reclaimed']==5 and aborted['rollback']
assert [x['validated'] for x in records['C09']]==[2620]*3
assert [x['overflow'] for x in records['C10'] if 'overflow' in x]==[505,337]
assert records['C10'][-1]['rolled_back_files']==5
assert [x['capacities'] for x in records['C11'] if x['data_pages']==18]==[[8064//w for w in widths]]*2
assert sum(len(x.get('redo',[]))==2 for rows in records.values() for x in rows)==12
with (root/'acceptance.csv').open(encoding='utf-8-sig') as f:
    cases=list(csv.reader(f))[1:]
assert len(cases)==len({x[0] for x in cases})==58
assert {x[0] for x in cases if x[4]=='通过'}==set(records)
assert sum(x[4]=='待执行' for x in cases)==24
for row in cases:
    if row[4]=='通过':
        name,key=row[7].split('#')
        assert key==row[0] and records[key]==json.loads((base/name).read_text())[key]
manifest=base/'SHA256SUMS'
if manifest.exists():
    for line in manifest.read_text().splitlines():
        digest,name=line.split('  ',1)
        assert hashlib.sha256((base/name).read_bytes()).hexdigest()==digest,name
print("PASS 12 A + 11 B + 11 C, 12 crash replays, 54 class boundaries, 24 pending. Offline evidence only.")
