"""Recreate J4's two partial property indexes. No endpoint lookup index."""
import json,time
from pathlib import Path
from load import connect
db,c=connect()
meta={}
for name,sql in [
    ('msg_by_time','on public.vertex(ts desc,id) where label_id in (2,3)'),
    ('member_date','on public.e(ts) where type_id=7')]:
    t=time.monotonic()
    c.execute('create index '+name+' '+sql)
    c.execute('select pg_relation_size(%s),pg_get_indexdef(%s::regclass)',(name,name))
    b,ddl=c.fetchone()
    meta[name]=dict(bytes=b,ddl=ddl,seconds=round(time.monotonic()-t,3))
    print(name,meta[name],flush=True)
c.execute("checkpoint")
Path('results/properties.json').write_text(json.dumps(meta,indent=2)+'\n')
