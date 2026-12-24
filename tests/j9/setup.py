from load import connect
from pathlib import Path
db,c=connect()
c.execute(Path("models.sql").read_text())
c.execute("select count(*) from pgadj.vertex_model")
assert c.fetchone()==(11,)
c.execute("select count(*) from pgadj.edge_model")
assert c.fetchone()==(16,)
