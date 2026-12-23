"""Offline consistency checks on this release's evidence. No database needed."""
from pathlib import Path
import csv
import hashlib
import json
import re

if not __debug__:
    raise RuntimeError('Run without -O')
root=Path(__file__).resolve().parents[1]
r=root/'results'/'B'
def load(name):
    return json.loads((r/name).read_text())

a=load('lab.json')
normal=load('normal.json')
a['A11']=normal['A11']
b=load('node.json')
b['B11']=normal['B11']
assert set(a)=={f'A{i:02}' for i in range(1,13)}
assert set(b)=={f'B{i:02}' for i in range(1,12)}
assert a['A01'][0]['dependencies']==6 and a['A02'][-1]['reclaimed']
assert sum('crash' in x and len(x['redo'])==2 for x in a['A03'])==5
assert a['A04'][-1]['old_prepared_plan_reopened']
assert sum('restored' in x for x in a['A05'])==4
assert all(min(y[1:])>=1 for y in a['A06'][-1]['stats'])
assert a['A07'][0]['sqlstate']=='55P03' and a['A08'][-1]['extension_cleanup']=='complete'
assert [x['reclaimed'] for x in a['A09'] if 'reclaimed' in x]==[3,5,5]
assert a['A10'][0]['other_heap_left_untouched'] and not a['A11'][-1]['test_hooks']
assert len(a['A11'][-1]['redo'])==2 and 'Bad checksums:  0' in a['A12'][-1]['on_disk']
assert b['B01'][0]['settings']['block_size']=='8192'
vectors=[x for x in b['B01'] if 'vid' in x]
assert [x['vid'] for x in vectors]==[99,100,13107099,13107100,13500045,10092467,13500045]
for x in vectors:
    width=80 if x['layout']=='C32' else 104
    page,slot=divmod(x['vid'],8064//width)
    seg,within=divmod(page+1,131072)
    offset=128+width*slot
    assert x['address']==dict(block=page+1,slot=slot,offset=offset,segment=seg,
        in_segment=within,file_offset=within*8192+offset)
assert [x['after_restart'] for x in b['B01'] if x.get('cleanup') and x['sparse'] and
        'Bad checksums:  0' in x['checksum']]==[5,2]
assert b['B02'][-1]['W64_max_eid']==2**63-1
assert any(x.get('C32_max_eid')==2**32-1 and x['new']!=x['old'] for x in b['B02'])
assert [x['layout'] for x in b['B03'] if x.get('degrees')==[3,2,2,1,0]]==['C32','W64']
assert sum(x.get('parallel_preserved',False) for x in b['B04'])==2
assert any('loop' in x and len(x['both'])==2 and len(x['loop']['edges'])==3 for x in b['B04'])
for case,n in [('B04',1),('B05',11)]:
    assert sum(x.get('rollback',False) for x in b[case])==n
    assert all(x['sqlstate']=='55000' for x in b[case] if 'sqlstate' in x)
hot=b['B06'][-1]
assert hot['hot_after_vacuum'] and all(x!=y for x,y in zip(hot['vertex_edge_roots'],hot['visible']))
assert sum(x.get('sqlstate')=='55000' for x in b['B07'])==10
assert len(b['B08'])==2 and all(x['incidences']==720 and not x['mismatches'] for x in b['B08'])
first,aborted,last=b['B09']
assert first['generation']==aborted['restored']!=last['generation']
assert aborted['node_blocks']==aborted['reclaimed']==5 and aborted['cleanup_rollback'] and not aborted['repeat']
assert all(len(x['redo'])==2 and x['validated']==240 for x in b['B09'])
assert b['B10'][0]['sqlstate']=='55P03' and b['B10'][-1]['prepared_after']==4
assert [x['layout'] for x in b['B11']]==['C32','W64']
for x in b['B11']:
    assert not x['test_hooks'] and x['samples']==32
    assert x['control']==[32,32,32,0,0,0,0] and x['inline']==[64,32,32,0,0,32,32]
for mode in ('normal','lab','node'):
    assert re.search(r'Bad checksums:\s+0\b',(r/f'checksums-{mode}.txt').read_text())
with (r/'acceptance.csv').open(encoding='utf-8-sig') as f:
    cases=list(csv.reader(f))[1:]
assert len(cases)==len({x[0] for x in cases})==52
assert {x[0] for x in cases if x[4]=='通过'}==set(a)|set(b)
assert sum(x[4]=='待执行' for x in cases)==29
for x in cases:
    if x[4]=='通过':
        name,key=x[7].split('#')
        assert x[0]==key and key in json.loads((root/name).read_text())
manifest=root/'SHA256SUMS'
if manifest.exists():
    for line in manifest.read_text().splitlines():
        digest,name=line.split('  ',1)
        assert hashlib.sha256((root/name).read_bytes()).hexdigest()==digest,name
print('PASS 12 A + 11 B, 9 crash restarts, 7 address vectors, 29 pending. Offline evidence only.')
