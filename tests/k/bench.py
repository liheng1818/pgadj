"""Execute from tests/k via cluster.sh. Never time a digest or EXPLAIN."""
from run import *

suffix='aug' if sys.argv[1:]==['aug'] else 'bench'
prefix='aug-' if suffix=='aug' else ''
for k in keys:prep(k)
settings={}
for key in ['server_version','shared_buffers','work_mem','max_parallel_workers_per_gather',
            'jit','pgadj.enable_vm','pgadj.dense_layout','fsync','temp_tablespaces','pgadj.enable_frontier_paths','pgadj.enable_trail_batch',
            'pgadj.enable_graph_costs','pgadj.verify_frontier_estimates','pgadj.enable_batch_tid','pgadj.enable_plan_cache','pgadj.enable_pattern_search','pgadj.enable_bidirectional','pgadj.enable_correlate','pgadj.enable_sorted_routes','pgadj.enable_reach_sets','pgadj.enable_predicate_cache','pgadj.enable_factor']:
    c.execute('show '+key)
    settings[key]=c.fetchone()[0]
c.execute('select extname from pg_extension order by 1')
settings['extensions']=[x[0] for x in c.fetchall()]
c.execute("select count(*) from pg_language where lanname like 'plpython%'")
assert c.fetchone()==(0,)
c.execute("select pg_relation_size('vertex_labels')")
settings['label_index_bytes']=c.fetchone()[0]
settings['affinity']=sorted(os.sched_getaffinity(0))
data={'warm':3,'formal':7,'settings':settings,'rounds':[],
      'query_sha256':{k:hashlib.sha256(templates[k].encode()).hexdigest() for k in keys}}
print(settings,flush=True)
pairs=[(k,i) for k in keys for i in range(5)]
assert settings['pgadj.enable_graph_costs']=='on' and settings['pgadj.verify_frontier_estimates']=='off'
plans={}
for k in keys:
    for i in range(5):
        t=ex(k,i,True)
        p=t['Plan']
        assert p['Actual Loops']==1 and not p.get('Plans') and p['Vertex heap scans']==0
        assert p['Results']==p['Actual Rows'] and not p['Verified sources']
        assert p['Graph planner'].startswith('AST work=')
        token=dict(IC3='ReverseSetExpand',IC5='EdgePropertyFilter',IC6='ReverseKeyExpand',IC9='OrderedPropertyExpand').get(k)
        if token:assert token in p['Operators'] and not p['Budget fallbacks'],(k,i,p)
        if k=='IS7':assert p['Seed heap rows']<=2 and p['Vertex index seeks']>=1,p
        if k=='IC13':assert p['Bidirectional searches']==1 and p['Distance answers']==1
        if k=='IC14':assert p['Bidirectional searches']==1 and p['Correlated source builds']>0 and p['Correlated source hits']>0
        if k=='IC12':assert p['Reachability hits']>0
        if k=='IC5' and p['Results']:assert p['Reduced groups'] and p['Trail batches'] and p['Route keys']>p['Route blocks']
        plans[f'{k}-{i}']=t
    print('checked plans',k,plans[f'{k}-0']['Plan']['Operators'],flush=True)
assert len(set(x['Plan']['Plan Rows'] for x in plans.values()))>=4
assert len(set(x['Plan']['Total Cost'] for x in plans.values()))>=10
with gzip.open(f'results/{prefix}plans.json.gz','wt') as f:json.dump(plans,f)
for j in range(data['warm']+data['formal']):
    order=pairs.copy()
    random.Random(82700+j).shuffle(order)
    samples=[]
    for k,i in order:
        z=ex(k,i)
        assert z[4]==plans[f'{k}-{i}']['Plan']['Results']
        samples.append(z)
    data['rounds'].append(samples)
    Path(f'results/{suffix}.json').write_text(json.dumps(data))
    print('warm' if j<data['warm'] else 'hot',j+1,len(samples),round(sum(x[2] for x in samples)/1e9,3),flush=True)
print('PASS',len(pairs),'plans',len(pairs)*len(data['rounds']),'answers')
