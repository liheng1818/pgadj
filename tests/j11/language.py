from supply import *
import collections,math,gzip,sys
assert __debug__
data=json.load(gzip.open('inventory.json.gz'))
run("set statement_timeout='2s'; set client_min_messages=error")
def eq(a,b):
    if isinstance(a,(tuple,list)) and isinstance(b,(tuple,list)):
        return len(a)==len(b) and all(eq(u,v) for u,v in zip(a,b))
    if type(a) in (int,float) and type(b) in (int,float):
        return math.isclose(a,b,rel_tol=1e-10,abs_tol=1e-12) if float in (type(a),type(b)) else a==b
    return type(a)==type(b) and a==b
def matches(rows,expected,ordered):
    if ordered:return eq(rows,expected)
    if len(rows)!=len(expected):return False
    todo=list(expected)
    for row in rows:
        idx=next((i for i,r in enumerate(todo) if eq(row,r)),None)
        if idx is None:return False
        todo.pop(idx)
    return True
res=[]
for i,item in enumerate(data['tests']):
    if item['category']!='execute':continue
    q=item['query']
    cols=','.join('c'+str(j)+' '+t for j,t in enumerate(item['types']))
    sql="select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as result("+cols+")"
    detail=dict(id=i)
    try:
        a=run(sql,(q,))
        detail['status']='pass' if matches(a,item['rows'],item['ordered']) else 'different'
        if detail['status']!='pass':detail.update(actual=repr(a)[:600])
    except psycopg2.Error as e:
        if db.closed or e.pgcode in ('XX000','53200','57014'):print(i,q[:300],flush=True);raise
        detail.update(status='error',code=e.pgcode,message=e.diag.message_primary)
    except (ValueError,UnicodeError) as e:detail.update(status='client',message=str(e)[:250])
    res.append(detail)
    if len(res)%500==0:print(len(res),flush=True)
counts=collections.Counter(x['status'] for x in res)
print('TCK comparisons',counts)
if not os.environ.get('J11_SMALL_LIB'):
    assert counts['pass']>=1042 and counts['different']==counts['client']==0
assert len(res)==data['counts']['execute']
with gzip.open('results/language.json.gz','wt') as f:json.dump(dict(counts=counts,results=res),f,ensure_ascii=False)
