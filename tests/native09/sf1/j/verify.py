"""Check stored measurements. --collect LAB saves the final, isolated runs."""
import csv
import gzip
import hashlib
import json
from pathlib import Path
from statistics import median,mean
import sys

assert __debug__
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent))
import report as gate

out=here/'results'
source=gate.dest
previous=here.parent/'i/results'
def load(p):
    return json.loads(gzip.decompress(p.read_bytes()) if p.suffix=='.gz' else p.read_bytes())

def collect(lab):
    out.mkdir(exist_ok=True)
    gate.dest=out
    root=lab/'tests/l5/results'
    gate.collect('pg09',root)
    for v in ('I','J'):
        prefix=lab/'pilot' if v=='I' else lab
        raw=prefix/'tests/l5/results'
        assert 'Bad checksums:  0' in (raw/'checksums.txt').read_text()
        assert 'Bad checksums:  0' in (lab/f'maint-{v}.log').read_text()
        data={name:load(raw/f'{name}-{v}.json') for name in ('updates','complex','d1')}
        data['maintenance']=load(lab/f'maint-{v}.json')
        data['paired']=[load(root/f'paired-{v}{i}.json') for i in range(1,5)]
        data['batches']=[load(root/f'batch-{v}{i}.json') for i in [1,2]]
        data['log']=(lab/f'maint-{v}.log').read_text().splitlines()
        data['checksums']=(raw/'checksums.txt').read_text().splitlines()
        data['library']=hashlib.sha256((lab/('base/build/pgadj.so' if v=='I' else 'gate-library.so')).read_bytes()).hexdigest()
        gate.dumpzip(out/f'followup-{v}.json.gz',data)

def collect_replay(lab):
    replay={}
    for b in ('I1','J1','J2','I2','J3','I3','I4','J4'):
        m=load(lab/f'edge-{b}.json')
        assert 'Bad checksums:  0' in (lab/f'edge-{b}.log').read_text()
        replay[b]=m
    gate.dumpzip(out/'edges.json.gz',replay)
    small=(lab/'matrix29.log').read_text().splitlines()
    assert small.count('Bad checksums:  0')==29
    stages=(lab/'b-g.log').read_text().splitlines()
    assert stages.count('Bad checksums:  0')==1
    (out/'regression.txt').write_text('\n'.join(
        x for x in stages+small if x.startswith('PASS ') or x=='Bad checksums:  0')+'\n')

def replay():
    raw=load(out/'edges.json.gz')
    assert len(raw)==8
    for key,m in raw.items():
        assert m['conflict'][0]==('timeout' if key[0]=='I' else 'committed')
        assert all(len(t)==31 for t in m['samples'].values())
        if key[0]=='J':
            assert m['plans']['EU5']['Plan']['Dense local edits']==1
            assert m['plans']['EU6']['Plan']['Dense local edits']==64
    with (out/'edge-replay.csv').open('w',newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['query','I_ms','J_ms','J_vs_I_pct','J_wins_of_4'])
        for k in sorted(raw['I1']['samples']):
            i,j=[[median(raw[v+str(b)]['samples'][k][6:])/1e6 for b in range(1,5)] for v in ('I','J')]
            w.writerow([k,round(median(i),4),round(median(j),4),
                        round(100*(median(j)/median(i)-1),2),sum(b<a for a,b in zip(i,j))])
    assert (out/'regression.txt').read_text().splitlines().count('Bad checksums:  0')==30

def compare():
    data={}
    for v,folder,e in [('I',previous,'pg09'),('J',out,'pg09'),('Block',source,'block')]:
        gate.dest=folder
        r=gate.load(e,'reads')
        if v=='I':ref=r
        for k in ('queries','inputs','affinity','warm','formal'):
            assert r[k]==ref[k]
        if v=='J':
            assert r['settings']==ref['settings']
            gate.check_reads('legacy09')
        samples=gate.check_reads(e)
        w,cycles=gate.check_writes(e)
        samples.update(w)
        assert len(samples)==49
        data[v]={k:mean(median(t) for t in samples[k]) for k in gate.keys}
        print(v,'26 operations, median ms',round(median(cycles),3))
    with (out/'sf1.csv').open('w',newline='') as f:
        writer=csv.writer(f,lineterminator='\n')
        writer.writerow(['query','I_ms','J_ms','Block_ms','J_vs_I_pct','J_over_Block'])
        for k in gate.keys:
            i,j,b=[d[k] for d in data.values()]
            writer.writerow([k,*[round(x,4) for x in [i,j,b,100*(j/i-1),j/b]]])
    for label,keys in [('Read',gate.read),('Write',gate.write),*[(k,[q for q in gate.keys if q.startswith(k)]) for k in gate.groups]]:
        print(label,*[round(mean(d[k] for k in keys),3) for d in data.values()],
              'J wins',*[sum(data['J'][k]<data[v][k] for k in keys) for v in ('I','Block')])
    assert load(out/'pg09.json')['storage']==load(previous/'pg09.json')['storage']
    return data

def verify(v,d):
    assert 'Bad checksums:  0' in d['checksums'] and 'Bad checksums:  0' in d['log']
    m=d['maintenance']
    times={}
    for key,rows in d['updates'].items():
        assert len(rows)==9 and all(t>0 and len(sig)==64 for t,sig in rows)
        times[key]=median(t for t,_ in rows[2:])/1e6
    for key,rows in m['samples'].items():
        assert len(rows)==(9 if key.startswith('EU') else 7)
        times[key]=median(rows[2:])/1e6
    assert all(f'{t}{n}' in times for t in ('EU','VU') for n in range(1,7))
    for mode in ('B1000','B10000','V1000','V10000'):
        times['SF1-'+mode]=median(t for a in d['batches'] for t in a['samples'][mode][2:])/1e6
        assert all(len(a['samples'][mode])==5 for a in d['batches'])
        p=m['plans'][mode]['Plan']
        assert p['Heap write batches']==(int(mode[1:]) if mode[0]=='V' and v=='I' else 1)
        if v=='J':
            assert p['Vector assignments']==int(mode[1:])*(mode[0]=='V')
            for a in d['batches']:
                assert a['plans'][mode]['Plan']['Heap write batches']==1
    if v=='J':
        assert d['library']==load(out/'pg09.json')['library_sha256']
        for n in (33,64,512,513):
            assert m['plans']['locks'+str(n)]['Plan']['Locked write targets']==(n if n<=512 else 0)
        for prefix in ('','delete-'):
            for name,count in [('dense',8),('sparse',4)]:
                assert m['plans'][prefix+name]['Plan'][name.capitalize()+' local edits']==count
    assert len(m['space'])==16
    for i in range(4):
        a=[x[1][i] for x in m['space'][5:]]
        assert max(a)-min(a)<=8192
    assert len(d['paired'])==4
    for trial in d['paired']:
        for k in ('pairs','query'):
            assert trial[k]==d['complex'][k]
        assert len(trial['runs'])==4
        for a,b in zip(trial['runs'],d['complex']['runs']):
            assert all(a[k]==b[k] for k in ('workers','n','hot'))
            n,count,hot=a['n'],a['workers'],a['hot']
            assert len(a['samples'])==n*count and a['elapsed']>0
            delta=(n+1)*(count if hot else 1)
            assert a['after']==[[x+delta,y+delta] for x,y in a['before']]
            if hot:assert len({x[1] for x in a['samples']})==n*count
    cases=d['complex']['runs']
    assert [r['workers'] for r in cases]==[1,4,16,16]
    for r in cases:
        n,count,hot=r['n'],r['workers'],r['hot']
        assert len(r['samples'])==n*count and len(r['before'])==(1 if hot else count)
        delta=(n+1)*(count if hot else 1)
        assert r['after']==[[a+delta,b+delta] for a,b in r['before']]
        if hot:assert len({x[1] for x in r['samples']})==n*count
        print(v,count,'hot' if hot else 'disjoint',round(n*count*1e9/r['elapsed'],1),
              'p95',round(sorted(x[0] for x in r['samples'])[(n*count*95-1)//100]/1e6,3))
    diag=d['d1']
    assert [x[:3]+x[4:] for x in diag['rows']]==[x[:3]+x[4:] for x in gate.old]
    assert len(diag['profiles'])==10
    for x in diag['profiles']:
        p=x['Plan']
        assert [p[k] for k in ('Delete vertex inputs','Unique detach expands','Unique edge deletes')]==[60,5,23]
        if v=='J':assert p['Heap and indexes WAL bytes']+p['Graph maintenance WAL bytes']<=p['WAL Bytes']
    return times

if __name__=='__main__':
    if len(sys.argv)>1:
        assert len(sys.argv)==3 and sys.argv[1]=='--collect'
        collect(Path(sys.argv[2]))
        collect_replay(Path(sys.argv[2]))
    replay()
    compare()
    d=[load(out/f'followup-{v}.json.gz') for v in ('I','J')]
    assert d[0]['complex']['pairs']==d[1]['complex']['pairs']
    assert d[0]['complex']['query']==d[1]['complex']['query']
    assert len({a['start'] for x in d for a in x['batches']})==4
    for key in d[0]['updates']:
        assert [s for _,s in d[0]['updates'][key]]==[s for _,s in d[1]['updates'][key]]
    i,j=[verify(v,x) for v,x in zip(('I','J'),d)]
    with (out/'concurrency.csv').open('w',newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['clients','mode','I_tps','J_tps','J_vs_I_pct','I_p95_ms','J_p95_ms'])
        for idx,(count,mode) in enumerate([(1,'disjoint'),(4,'disjoint'),(16,'disjoint'),(16,'hot')]):
            tps=[];p95=[]
            for records in d:
                a=[t['runs'][idx] for t in records['paired']]
                tps.append(median(r['n']*count*1e9/r['elapsed'] for r in a))
                p95.append(median(sorted(x[0] for x in r['samples'])[(r['n']*count*95-1)//100]/1e6 for r in a))
            w.writerow([count,mode,*[round(t,3) for t in [*tps,100*(tps[1]/tps[0]-1),*p95]]])
    with (out/'updates.csv').open('w',newline='') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['case','data','I_ms','J_ms','J_vs_I_pct'])
        for k in sorted(i):
            source_name='SF1' if k in d[0]['updates'] or k.startswith('SF1-') else 'fixture'
            w.writerow([k,source_name,round(i[k],4),round(j[k],4),round(100*(j[k]/i[k]-1),2)])
    print('PASS SF1 49, diagnostics, 12 property operations, batches, concurrency and reclamation')
