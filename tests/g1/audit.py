"""Offline regression gate for all observations including warm-up and diagnostics."""
import json,csv,hashlib
from pathlib import Path
from collections import Counter
R=Path('results')
def load(f):return json.loads((R/f).read_text())
def write(name,rows):
    with (R/(name+'.csv')).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0]))
        w.writeheader();w.writerows(rows)
def check(x,r,pg):
    a=r['arm']
    v=x['reached'] if a in ['V','N','VE','VF'] else 0
    e=x['examined'] if a in ['E','VE','EF'] else 0
    assert r['vcount']==v and r['ecount']==e
    assert r['vsum']==(x['nsum'] if a=='N' else x['vsum'] if a in ('V','VE') else 0)
    assert r['esum']==(x['esum'] if a in ('E','VE') else 0)
    assert all(r[k]==x[k] for k in ['reached','expanded','examined'])
    assert 0<r['ns']<=r['e2e'] and r['reads']>=0
    if pg:
        assert r['vvm']+v==x['reached']+1 and r['evm']+e==x['examined']
def audit():
    assert __debug__
    items=[];samples=[]
    def gate(k,s,detail):
        items.append(dict(id='G1-'+k,stage=s,evidence=detail,result='PASS'))
    work=load('work.json')
    ref=json.loads(Path('ref/work.json').read_text())
    assert len(work)==len(ref)==25
    assert all(x.items()<=y.items() for x,y in zip(ref,work))
    assert sum(x['examined'] for x in work)==3369458
    assert sum(x['expanded'] for x in work)==96245
    gate('01','输入','25 个 F3 起点、方向、跳数、终点距离散列与工作量一致')
    assert all(x['vsum']>0 and x['esum']>0 and x['nsum']>0 for x in work)
    assert load('names.json')['nonascii']>0
    gate('02','输入','真实 Person 与 KNOWS 时间戳及含非 ASCII 字符的名字均有独立期望值')
    for m in (0,1):
        inp=load(f'input{m}.json');old=json.loads(Path(f'ref/graph{m}.json').read_text())
        assert inp['topology']==old['files'] and inp['source']==old['input']
        assert load(f'layout{m}.json')['person_xd_zero_x1']==9892
        assert (inp['nodes'],inp['edges'])==[(9892,180623),(35387,449284)][m]
        pg=load(f'pg{m}.json');neo=load(f'neo{m}.json')
        pc,nc=pg['config'],neo['config']
        assert pc['values']==nc['values'] and pc['values'][0]==9892 and pc['values'][3]==180623
        assert nc['store']=='block-block-1.1' and nc['counts']==[inp['nodes'],inp['edges']]
        assert pc['settings']['shared_buffers']=='16384' and pc['settings']['block_size']=='8192'
        assert dict(nc['server'])['server.memory.pagecache.size']=='128.00MiB'
        assert pc['settings']['pgadj.enable_vm']=='on' and pc['settings']['fsync']=='on'
        assert all(c[3]==0 and c[0]>=c[1]>=c[2]>0 for c in pc['coverage'].values())
        assert pc['checks']==nc['checks']==[x['answer'] for x in work]
        assert pc['vm_off']['evm']==pc['vm_off']['vvm']==0
        assert pc['vm_off']['vsum']==work[6]['vsum'] and pc['vm_off']['esum']==work[6]['esum']
        extra=load(f'extra{m}.json')
        assert extra['idx_before']==extra['idx_after'] and len(extra['idx_before'])==2
        assert extra['hot']=={'tv':1,'te':1} and extra['ve']['vsum']==101 and extra['ve']['esum']==173
        assert extra['name']['vsum']==3 and extra['ve']['reached']==1 and extra['ve']['examined']==2
        assert 'Bad checksums:  0' in (R/f'checksums-p{m}.txt').read_text() or 'Bad checksums: 0' in (R/f'checksums-p{m}.txt').read_text()
        for engine,obj in [('pg',pg),('neo',neo)]:
            assert obj['affinity']==[0,1] and obj['begin']['cpu.max']=='200000 100000' and obj['begin']['memory.max']=='8589934592'
            assert 'end' in obj
            plan={'warm':12,'main':16}
            if engine=='pg':plan['isolate']=8
            assert Counter(d['phase'] for d in obj['rounds'])==plan
            for phase,count in plan.items():
                assert [d['rep'] for d in obj['rounds'] if d['phase']==phase]==list(range(count))
            for d in obj['rounds']:
                arms=['T','V','N','E','VE'] if d['phase']!='isolate' else ['T','VF','V','EF','E']
                assert len(d['rows'])==125
                assert {(r['i'],r['arm']) for r in d['rows']}=={(i,a) for i in range(25) for a in arms}
                for pos,r in enumerate(d['rows']):
                    x=work[r['i']]
                    check(x,r,engine=='pg')
                    samples.append(dict(graph=m,engine=engine,phase=d['phase'],rep=d['rep'],position=pos,
                      query=x['query'],case=x['case'],vid=x['vid'],**{k:r.get(k,'') for k in ('arm','ns','e2e','reads','reached','expanded','examined','vcount','ecount','vsum','esum','vvm','evm','batched','leaves')}))
        for a,b in zip(pg['rounds'],neo['rounds']):
            assert [(r['i'],r['arm']) for r in a['rows']]==[(r['i'],r['arm']) for r in b['rows']]
    for num,stage,detail in [
        (3,'输入','两张子图原文件与拓扑散列、节点数、边数匹配 F3'),
        (4,'输入','两库全表时间戳总和及姓名字符数一致'),
        (5,'布局','两图均有 9892 个 Person 的 X1 使用 XD 且 X1 属性区为零'),
        (6,'遍历','F3 FIFO 与探针一致，两库均对照 25 组完整终点及距离'),
        (7,'遍历','T 模式 pgadj 点边业务行取行数均为零'),
        (8,'点','V 模式每个去重终点读取一次时间戳，排除起点'),
        (9,'点','N 模式姓名字符数与 Python 一致，含 UTF-8 专项'),
        (10,'边','E 模式每个匹配的邻接项读取一次边时间戳，保留重复访问'),
        (11,'组合','VE 同时取点和边属性，两组校验和及工作量一致'),
        (12,'归因','VF 和 EF 只取行并验键，不累计属性，数量与 V、E 一致'),
        (13,'可见性','VM 全可见覆盖、取行计数守恒、VM 关闭后结果一致'),
        (14,'可见性','构建前点边 HOT 最新值、平行边和同一终点去重'),
        (15,'路径','计时前后点边主键索引扫描数不变'),
        (16,'热测','双核限制、缓存大小、模式顺序和所有轮次匹配'),
        (17,'完整性','两次独立 PG 实例停库校验均无坏页')]:
        gate(f'{num:02d}',stage,detail)
    assert len(samples)==16000
    write('samples',samples);write('acceptance',items)
    print('PASS',len(items),'gates;',len(samples),'observations')
if __name__=='__main__':audit()
