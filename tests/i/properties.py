from load import connect

db, c = connect()
for i in (1, 4, 5, 6, 7, 8):
    c.execute(f"create index if not exists label_{i} on public.vertex(vid) where label_id={i}")
c.execute("analyze vertex")
# Property access only. No source or destination index on the edge heap.
c.execute("create index if not exists member_date on public.e(ts) where type_id=7")
