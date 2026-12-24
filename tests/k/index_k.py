from load import connect
import time, shutil, json
from pathlib import Path

db, c = connect()
start = time.monotonic()
c.execute("set pgadj.enable_vm=on;set pgadj.dense_layout='direct';set work_mem='256MB'")
c.execute("create unique index if not exists e_eid on e(eid)")
c.execute("checkpoint")
print("index built", shutil.disk_usage(".").free // 1048576)
c.execute("select pgadj._build('sfadj','vertex'::regclass,'e'::regclass,null,'C32',1,'ts','ts',array['id','fn','ln'],3220199)")
print(c.fetchone(), time.monotonic() - start)
c.execute(
    "select pg_relation_size(node),pg_relation_size(rxd),pg_relation_size(dense),pg_total_relation_size(v),pg_total_relation_size(e) from pgadj.registry where name='sfadj'"
)
sizes = dict(zip(["node", "rxd", "dense", "vertex", "edge"], c.fetchone()))
print(sizes)
Path("results/storage.json").write_text(json.dumps(sizes, indent=2) + "\n")
