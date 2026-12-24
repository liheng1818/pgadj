"""Paired, parser-only timings inside a fresh test backend. Run after frontend.py."""

from frontend import val, templates, save, Path, json

# Only in this private instance, with the original, trusted oracle source.
oracle = Path("../../cypher/parser.py").read_text()
body = (
    """import json,time
if 'plan' not in SD:
    mod={}
    exec(%r,mod)
    SD['oracle']=mod['Parser']
    SD['plan']=plpy.prepare("select pgadj._cypher_ir($1) as ir",["text"])
def old():
    return SD['oracle'](source).query()
def native():
    ir=plpy.execute(SD['plan'],[source])[0]['ir']
    return json.loads(ir,object_hook=lambda obj:tuple(obj["#"]) if "#" in obj else obj)
if old()!=native():
    plpy.error('AST mismatch')
pairs=[]
for j in range(18):
    pair=[]
    for fn in ((old,native) if j%%2==0 else (native,old)):
        start=time.perf_counter_ns()
        for k in range(8):
            fn()
        pair.append((time.perf_counter_ns()-start)/8)
    if j>=4:
        pairs.append(pair if j%%2==0 else pair[::-1])
return json.dumps(pairs)
"""
    % oracle
)
val("create function pg_temp.compare_parser(source text) returns jsonb language plpython3u as %s", (body,))
samples = {k: val("select pg_temp.compare_parser(%s)", (q,)) for k, q in templates.items()}
save("parse_cost", samples)
print("paired front-end samples", sum(len(p) for p in samples.values()))
