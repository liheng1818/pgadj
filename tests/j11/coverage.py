"""List every expanded official scenario including exclusions. No pass inflation."""
from collections import Counter
from pathlib import Path
import csv,gzip,json
assert __debug__
def load(path):
    with gzip.open(path,'rt') as stream:return json.load(stream)
catalog=load('inventory.json.gz')
def cases(suffix):
    items=load('results/language'+suffix+'.json.gz')['results']
    return {v['id']:v for v in items}
before,now=cases('-j10'),cases('')
assert set(before)==set(now)=={i for i,t in enumerate(catalog['tests']) if t['category']=='execute'}
assert all(now[i]['status']=='pass' for i in before if before[i]['status']=='pass')
counts=Counter()
def spreadsheet(value):
    s=str(value)
    return "'"+s if s.lstrip().startswith(('=','+','-','@')) else s
with Path('results/language-coverage.csv').open('w',newline='',encoding='utf-8-sig') as stream:
    w=csv.writer(stream,lineterminator='\n')
    w.writerow(['id','feature','line','scenario','eligibility','J10','J11','SQLSTATE','J11_error'])
    for i,t in enumerate(catalog['tests']):
        a=before.get(i,{})
        b=now.get(i,{})
        status=b.get('status','not run')
        counts[status]+=1
        w.writerow([i,t['path'],t['line'],spreadsheet(t['name']),t['category'],
                    a.get('status','not run'),status,b.get('code',''),spreadsheet(b.get('message',''))])
print('Scenario instances',dict(counts))
assert len(catalog['tests'])==3897 and counts['pass']>=1042 and counts['not run']==1805
assert counts['different']==counts['client']==0
