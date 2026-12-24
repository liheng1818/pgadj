"""Cross-check instrumented counters against SF1 work and independent RXD simulation."""
from pathlib import Path
import statistics,csv,json
r=Path('results')
aggregate=[]
vol=list(csv.DictReader((r/'volume.csv').open()))
work=json.load((r/'work.json').open())
for m in range(2):
    rows=json.load((r/f'detail{m}.json').open())['records']
    assert len(rows)==12*25*2
    for q in ['G1','G2','G3','G4','G5','total']:
        which=[i for i,x in enumerate(work) if x['query']==q or q=='total']
        facts=[vol[m*25+i] for i in which]
        def counter(k):return sum(int(v[k]) for v in facts)
        result=dict(graph=['KNOWS','MIXED'][m],query=q)
        for k in ['slots','copied_bytes','selected_bytes','nonmatch_bytes','padding_bytes','metadata_bytes','rxd_edges','dense_edges','inline_edges','empty_slots','rxd_groups']:
            result[k]=counter(k)
        result['expanded']=sum(work[i]['expanded'] for i in which)
        result['examined']=sum(work[i]['examined'] for i in which)
        for t in ['before','f2']:
            sample=[[z for z in rows if z['rep']==rep and z['arm']==t and (z['query']==q or q=='total')]for rep in range(8)]
            for rr in sample:
                assert len(rr)==len(which)
                for z in rr:
                    i=(int(z['query'][1])-1)*5+z['case']-1
                    v=vol[m*25+i]
                    assert i in which and z['slots']==int(v['slots']) and z['groups']==int(v['rxd_groups'])
                    assert z['copy_bytes']==(0 if t=='f2' else int(v['copied_bytes']))
                    assert z['decoded']==int(v['rxd_edges']) and not (z['edge_heap'] or z['vertex_heap'] or z['read'])
                    assert z['examined']==z['edge_calls']==work[i]['examined']
            def times(key):return [sum(z[key] for z in rr) for rr in sample]
            result[t+'_copy_bytes']=times('copy_bytes')[0]
            for k in ['ns','rxd_ns','directory_ns','leaf_ns']:
                result[t+'_'+k]=statistics.median(times(k))
            result[t+'_vm_ns_per_sample']=round(statistics.median(a/b for a,b in zip(times('vm_sample_ns'),times('edge_samples'))),3)
        aggregate.append(result)
        print(m,q,result['slots'],*(round(result[t+'_'+k]/1e6,3) for k in ['rxd_ns','directory_ns','leaf_ns']for t in ['before','f2']))
with (r/'detail.csv').open('w',encoding='utf-8-sig') as f:
    w=csv.DictWriter(f,list(aggregate[0]));w.writeheader();w.writerows(aggregate)
(r/'detail.json').write_text(json.dumps(aggregate,indent=1))
