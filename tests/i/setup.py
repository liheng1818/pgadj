from load import connect
from pathlib import Path

db, c = connect()
c.execute("set pgadj.enable_vm=on;select pgadj.address(1,'C32')")
c.execute(Path("../../cypher/snb.sql").read_text())
c.execute("select binding from pgadj.cypher_schema")
print(c.fetchall())
