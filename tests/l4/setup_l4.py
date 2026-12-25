from load import connect
from pathlib import Path
db,c=connect()
c.execute(Path("mapping.sql").read_text())
c.execute("select count(*) from pgadj.vertex_model")
assert c.fetchone()==(13,)
c.execute("select count(*) from pgadj.edge_model")
assert c.fetchone()==(16,)
