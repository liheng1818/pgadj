"""Offline checks for pgadj's frozen graph VM experiment, no server required."""
import csv,json,re,statistics,subprocess,sys
from pathlib import Path
if not __debug__:
    raise RuntimeError('Run without -O')
base=Path(__file__).resolve().parents[1]
root=base/'results/E-VM'
subprocess.run([sys.executable,str(base/'tests/verify_d.py'),'--vm-regression'],check=True)
def load(s):
    return json.loads((root/(s+'.json')).read_text())
def check(stats,v,e,vh,eh):
    assert [stats[x] for x in ('vertex_vm','edge_vm','vertex_heap','edge_heap','checks')]==[v,e,vh,eh,eh]
for mode in ('vm','vmbench','vmcoverage'):
    assert re.search(r'Bad checksums:\s+0\b',(root/('checksums-'+mode+'.txt')).read_text())
data=load('vm')
for row,expected in zip(data['VM01'][0]['cases'],[(0,0,1,1800),(0,1800,1,0),(1,1800,0,0),(0,0,1,1800)],strict=True):
    check(row['stats'],*expected)
e=data['E02'][-1]
assert e['roots']==['(0,1)']*2 and all(a!=b for a,b in zip(e['roots'],e['visible']))
assert e['exact_tid_before_after'] and 0<e['dirty_edges']<1800
d=e['dirty_edges']
check(e['vertex_only'],1,1800-d,0,d)
check(e['partial'],0,1800-d,1,d)
check(e['vacuum'],1,1800,0,0)
assert data['E02'][0]['sqlstate'] in ('P0002','55000')
p=data['VM02'][-1]
assert p['topology_oracles']==180 and p['bfs_oracles']==120 and p['max_depth']==7
assert data['VM03'][0]['sqlstate']=='55P03' and data['VM03'][1]['rollback']
assert [x['sqlstate'] for x in data['VM04'][:-1]]==['55000']*4+['0A000','42501','42501']
assert len(data['VM04'][-1]['redo'])==2
check(data['VM04'][-1]['after'],1,1800,0,0)
assert data['VM05'][0]['stale_rejected'] in ('55000','P0002') and data['VM05'][0]['fresh']==1800
bench=load('vmbench')
assert [x['vertices'] for x in bench['fixtures']]==[1000004,137257]
for blockset in bench['fixtures']:
    assert all(x['blocks']==x['all_visible'] for x in blockset['tables'].values())
expect={'walk-100000':(1,100000,[100000,50000900000]),'degree-100000':(1,100000,[100000]),
        'walk-1000000':(1,1000000,[1000000,500004500000]),'degree-1000000':(1,1000000,[1000000]),
        'point':(1,1,[1,765434]),'merge':(2,1100000,[100000,50000900000]),
        'seek':(2,128,[64,20800256]),'bfs-6':(137257,137256,[137256,9419810652,800667])}
assert [x['name'] for x in bench['VM06']]==list(expect)
samples=[]
def times(row,n,label):
    for arm in ['off','on']:
        t=row['timings'][arm]
        assert len(t)==n and min(t)>0 and statistics.median(t)==row['median_ms'][arm]
        samples.append((label,arm,t,row['sql']))
    assert row['speedup']==row['median_ms']['off']/row['median_ms']['on']
for r in bench['VM06']:
    v,e,res=expect[r['name']]
    assert r['result']==res
    check(r['scan']['off'],0,0,v,e)
    check(r['scan']['on'],v,e,0,0)
    assert r['table_stats']['on'][:5]==r['table_stats']['off'][:5]
    assert r['table_stats']['off'][3:]==[0,0,v,e] and r['table_stats']['on'][3:]==[0,0,1,1]
    assert r['scan']['off']['result_spilled']==r['scan']['on']['result_spilled']
    times(r,40 if r['name'] in ('point','seek') else 8,r['name'])
curve=load('vmcoverage')
assert [r['pct'] for r in curve['VM07']]==[100,90,75,50,25,0,100]
hot=curve['updates'][0]
assert hot['total']==hot['hot']==hot['pages']>0
for i,r in enumerate(curve['VM07']):
    hit=r['visible_entries']
    assert abs(hit/1000-r['pct'])<1 and r['fetches']==100000-hit
    check(r['scan']['off'],0,0,1,100000)
    check(r['scan']['on'],1,hit,0,100000-hit)
    assert r['blocks']['on'][5:]==[1,100001-hit]
    times(r,12,'coverage-'+str(i))
with (root/'timings.csv').open(encoding='utf-8-sig') as f:
    raw=list(csv.reader(f))[1:]
for line,(label,arm,t,sql) in zip(raw,samples,strict=True):
    assert line[0:2]==[label,arm] and json.loads(line[-1])==t and line[-2]==sql
with (root/'acceptance.csv').open(encoding='utf-8-sig') as f:
    cases=list(csv.reader(f))[1:]
assert len(cases)==len({r[0] for r in cases})==71
assert sum(r[4]=='待执行' for r in cases)==19
for r in cases:
    if r[4]=='通过':
        name,key=r[7].split('#')
        assert key==r[0] and json.loads((base/name).read_text())[key]
assert sum(r[4]=='通过' for r in cases)==52
print('PASS E02 (frozen), VM01–07,',sum(len(t) for _,_,t,_ in samples),'timings. Offline evidence only.')
