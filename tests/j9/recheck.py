"""Fixed-data ABBA blocks for historical slowdowns, after the main benchmark."""
from run import *
assert __debug__
version,idx=sys.argv[1:]
assert version==['J9','J8','J8','J9'][int(idx)]
lib=Path('build/usr/lib/postgresql/18/lib/pgadj.so')
names=['IS4','IC6','IC8','IS3','IC9']
for k in names:prep(k)
p=ex('IC6',1,True)['Plan']
assert ('Graph planner' in p)==(version=='J9')
assert 'ReverseKeyExpand' in p['Operators']
results=[]
for j in range(18):
    order=[(k,i) for k in names for i in range(5)]
    random.Random(510+j).shuffle(order)
    results.append([ex(k,i) for k,i in order])
data=dict(version=version,sha256=hashlib.sha256(lib.read_bytes()).hexdigest(),warm=3,formal=15,rounds=results)
Path('results/abba-'+idx+'.json').write_text(json.dumps(data))
print('verified',version,idx,len(results)*25,data['sha256'])
