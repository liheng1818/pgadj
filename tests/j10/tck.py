"""Read the ordinary graph-independent boolean/null openCypher scenarios.
Use OC_ROOT to verify against an openCypher checkout. Results are portable."""
from pathlib import Path
import os,re,json,hashlib,subprocess
pin='007895aff5f33097d67b2e48a0a2babd6bd18590'
def extract(root):
    assert subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()==pin
    data=[]
    for key in ['boolean','null']:
        for f in sorted((root/'tck/features/expressions'/key).glob('*.feature')):
            for part in re.split(r'(?m)^  Scenario(?: Outline)?: ',f.read_text())[1:]:
                if 'Given any graph' not in part or 'And having executed' in part:continue
                m=re.search(r'When executing query:\s*"""(.*?)"""\s*Then the result should be, in any order:\s*((?:\|[^\n]+\|\s*)+)',part,re.S)
                if not m:continue
                cy=m[1].strip()
                if not cy.startswith(('RETURN','UNWIND','WITH')) or re.search('<[a-zA-Z]',cy):continue
                lines=[[v.strip() for v in row.strip()[1:-1].split('|')] for row in m[2].strip().splitlines()]
                if any(x not in ("true","false","null") for row in lines[1:] for x in row):continue
                data.append(dict(path=str(f.relative_to(root)),sha=hashlib.sha256(f.read_bytes()).hexdigest(),
                                 scenario=part.splitlines()[0],query=cy,cols=lines[0],
                                 rows=[[json.loads(x) for x in row] for row in lines[1:]]))
    return data
cases=Path('tck-cases.json')
if 'OC_ROOT' in os.environ:
    data=extract(Path(os.environ['OC_ROOT']))
    if cases.exists():assert data==json.loads(cases.read_text())
    else:cases.write_text(json.dumps(data,indent=1)+'\n')
data=json.loads(cases.read_text())
from supply import run
results=[]
for case in data:
    select="select * from pgadj.cypher_native('supply',$cy$"+case['query']+"$cy$,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as z("+','.join('v'+str(k)+' boolean' for k in range(len(case['cols'])))+")"
    try:
        actual=[list(x) for x in run(select)]
        ok=sorted(actual,key=repr)==sorted(case['rows'],key=repr)
    except Exception as exc:
        actual=str(exc);ok=False
    if not ok:print(case['scenario'],str(actual)[:180])
    results.append(dict(scenario=case['scenario'],source=case['path'],passed=ok,observed=actual))
Path('results/tck.json').write_text(json.dumps(dict(commit=pin,results=results),indent=1)+'\n')
assert len(data)>=25 and all(x['passed'] for x in results)
print('openCypher TCK subset PASS',len(results))
