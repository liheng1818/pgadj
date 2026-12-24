from load import connect

db, c = connect()
c.execute("create index if not exists msg_by_time on public.vertex(ts desc,id) where label_id in (2,3)")
c.execute("select pg_relation_size('msg_by_time')")
print(c.fetchone())
