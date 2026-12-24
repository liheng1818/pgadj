"""Compile the pinned openCypher TCK, including every example in outlines.
Requires gherkin-official==43.1.2 and a local checkout at OC_ROOT."""
from gherkin.parser import Parser
from gherkin.pickles.compiler import Compiler
from pathlib import Path
import os,subprocess,json,gzip,re,collections,ast,math,hashlib
root=Path(os.environ['OC_ROOT'])
pin='007895aff5f33097d67b2e48a0a2babd6bd18590'
assert subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()==pin
assert not subprocess.check_output(['git','status','--porcelain','--','tck/features'],cwd=root)
def scalar(s):
    if s in ('null','true','false'):return json.loads(s)
    if s.startswith("'") and s.endswith("'"):return ast.literal_eval(s)
    if re.fullmatch(r'-?[0-9]+',s):return int(s)
    if re.fullmatch(r'-?[0-9.]+([eE][+-]?[0-9]+)?',s):return float(s)
    if s.startswith('[') and s.endswith(']'):
        v=[scalar(ast.get_source_segment(s,node)) for node in ast.parse(s,mode="eval").body.elts]
        if not isinstance(v,list) or any(isinstance(x,(list,tuple,dict)) for x in v):raise ValueError()
        return v
    raise ValueError()
def dtype(values):
    types={type(x) for x in values if x is not None}
    if not types:return 'bigint'
    if types=={list}:return dtype([y for x in values if x for y in x])+'[]'
    if types=={int}:
        if not all(x is None or -2**63<=x<2**63 for x in values):raise ValueError()
        return 'bigint'
    if types<={int,float}:return 'float8'
    if types=={str}:return 'text'
    if types=={bool}:return 'boolean'
    raise ValueError()
def prepare(test,info):
    steps=test['steps']
    if not steps or steps[0]['text'] not in ('any graph','an empty graph'):return 'named fixture'
    if len(steps)<3 or steps[1]['text']!='executing query:':return 'setup, parameters or another action'
    cy=steps[1].get('argument',{}).get('docString',{}).get('content','').strip()
    if not re.match(r'^(RETURN|UNWIND|WITH)\b',cy,re.I) or re.search(r'\b(MATCH|CREATE|MERGE|DELETE|CALL|REMOVE|SET|LOAD)\b',cy,re.I):return 'requires graph or another clause'
    if len(steps)!=4 or steps[3]['text']!='no side effects':return 'diagnostic or effects'
    if steps[2]['text'] not in ('the result should be, in any order:','the result should be, in order:'):return 'other result assertion'
    rows=steps[2]['argument']['dataTable']['rows']
    if len(rows)<2:return 'no typed rows'
    try:
        vals=[[scalar(col['value']) for col in row['cells']] for row in rows[1:]]
        types=[dtype(col) for col in zip(*vals)]
        if not types or len(types)>64 or '\0' in cy or any('\0' in s for row in vals for s in row if isinstance(s,str)):return 'unsupported output format'
    except (AttributeError,TypeError,ValueError,SyntaxError):return 'unsupported output format'
    info.update(query=cy,types=types,rows=vals,ordered='in order' in steps[2]['text'])
    return 'execute'
tests=[];sources={}
for path in sorted((root/'tck/features').rglob('*.feature')):
    key=str(path.relative_to(root))
    sources[key]=hashlib.sha256(path.read_bytes()).hexdigest()
    doc=Parser().parse(path.read_text())
    doc['uri']=key
    for test in Compiler().compile(doc):
        info=dict(path=key,line=test['location']['line'],name=test['name'])
        info['category']=prepare(test,info)
        tests.append(info)
summary=collections.Counter(t['category'] for t in tests)
print(len(sources),len(tests),summary)
with gzip.open('inventory.json.gz','wt') as f:json.dump(dict(pin=pin,sources=sources,counts=summary,tests=tests),f,ensure_ascii=False)
