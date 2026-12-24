"""Run via cluster.sh diagnostics.py IC9 IC6 IC5 IC3 in an SF1 test instance."""
from run import *

fields = ['Operators', 'Results', 'Frontier rows', 'Sampled sources',
          'Estimated forward edges', 'Edges examined', 'Seed heap rows',
          'Vertex heap', 'Edge heap', 'Reverse input edges', 'Property range rows',
          'Property matches', 'Set matches', 'Budget fallbacks', 'Trail batches']
for k in dict.fromkeys(sys.argv[1:] or ['IC9','IC6','IC5','IC3']):
    assert k in keys
    prep(k)
    for i in range(5):
        plan=ex(k,i,True)['Plan']
        print(json.dumps(dict(query=k,case=i,ms=ex(k,i)[2]/1e6,
                              counters={a:plan[a] for a in fields})),flush=True)
