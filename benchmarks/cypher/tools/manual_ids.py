"""IDs for rollback preflight only. The timed driver derives short reads itself."""

import duckdb
from csv_inputs import BOUNDARY

for label, key in [("Person", "personId"), ("Post", "messageId")]:
    duckdb.execute(f"""
 COPY (
 SELECT id AS {key} FROM 'work/projection/composite-merged-fk/dynamic/{label}/*.parquet'
 WHERE creationDate<{BOUNDARY} ORDER BY id LIMIT 100
 ) TO 'work/driver/parameters/interactive-{key}.parquet' (FORMAT PARQUET)
 """)
