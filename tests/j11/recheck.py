"""Fixed-data ABBA blocks for all 105 inputs, after the main benchmark."""
from run import *
assert __debug__
version,idx=sys.argv[1:]
assert version==['J11','J10','J10','J11'][int(idx)]
lib=Path('build/usr/lib/postgresql/18/lib/pgadj.so')
names=keys
for k in names:prep(k)
p=ex('IC6',1,True)['Plan']
assert ('Correlated source hits' in p)==(version=='J11')
assert 'ReverseKeyExpand' in p['Operators']
results=[]
for j in range(5):
    order=[(k,i) for k in names for i in range(5)]
    random.Random(510+j).shuffle(order)
    results.append([ex(k,i) for k,i in order])
data=dict(version=version,sha256=hashlib.sha256(lib.read_bytes()).hexdigest(),warm=2,formal=3,rounds=results)
Path('results/abba-'+idx+'.json').write_text(json.dumps(data))
print('verified',version,idx,len(results)*105,data['sha256'])
