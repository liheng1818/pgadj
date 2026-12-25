"""Bind the one physical member timestamp according to the tested dataset."""
import sys
from load import connect

assert __debug__
db,c=connect()
phase=sys.argv[1]
assert phase in ('read','write')
# SF1 initial CSV header: joinDate. Interactive v2 update-5: creationDate.
# The two suites are independent. Never mix the two meanings in one query.
key='joinDate' if phase=='read' else 'creationDate'
with db:
    # Models are immutable. Replace the binding atomically between runs.
    c.execute("""WITH prior AS (
      DELETE FROM pgadj.edge_model WHERE graph_name='sfadj' AND label='HAS_MEMBER'
        AND type_id=7 AND column_name='ts' RETURNING *)
      INSERT INTO pgadj.edge_model(graph_name,label,type_id,source_label,target_label,
                                   property_name,column_name,logical_type)
      SELECT graph_name,label,type_id,source_label,target_label,%s,column_name,logical_type
      FROM prior RETURNING property_name""",(key,))
    assert c.fetchall()==[(key,)]
print(phase,"HAS_MEMBER.ts ->",key)
db.close()
