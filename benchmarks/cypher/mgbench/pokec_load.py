"""Emit gsql input for a fresh P4 database from the pinned upstream import."""
import hashlib
import json
from pathlib import Path
import re
import sys

SHA = '3e64bffd118c18a23342233f30fc710b753f4ea173a2d166351a28b44976c308'


def data(path):
    contents = path.read_bytes()
    if hashlib.sha256(contents).hexdigest() != SHA:
        raise ValueError('Unexpected pokec_small_import.cypher checksum')
    nodes, edges = {}, []
    for line in contents.decode().splitlines():
        if line.startswith('CREATE'):
            key, completion, gender, age = re.fullmatch(
                r'CREATE \(:User \{id: (\d+), completion_percentage: (\d+), gender: "([^"]*)", age: (\d+)\}\);',
                line).groups()
            nodes[int(key)] = dict(id=int(key), age=int(age), gender=gender, completion_percentage=int(completion))
        elif line.startswith('MATCH'):
            start, end = map(int, re.findall(r'id: (\d+)', line))
            edges.append(dict(s=start, d=end))
        elif line.strip() not in ('', ';'):
            raise ValueError(line)
    if len(nodes) != 10000 or len(edges) != 121716 or any(e['s'] not in nodes or e['d'] not in nodes for e in edges):
        raise ValueError('Incomplete Pokec Small import')
    return nodes, edges


def emit(rows, statement):
    for pos in range(0, len(rows), 200):
        batch = json.dumps(rows[pos:pos + 200], separators=(',', ':'))
        print(f"""DO $load$
DECLARE v text;
BEGIN
    FOR v IN SELECT value FROM json_array_elements_text($batch${batch}$batch$::json)
    LOOP
        PERFORM * FROM pgadj.cypher('lb', $q${statement}$q$, v::jsonb) AS r(c bigint);
    END LOOP;
END;
$load$;""")


if __name__ == '__main__':
    users, friends = data(Path(sys.argv[1]))
    # Import only. Keep native id nonunique across labels.
    print("""ALTER TABLE pgadj_p0.person ADD COLUMN id bigint;
ALTER TABLE pgadj_p0.person ADD COLUMN age bigint;
ALTER TABLE pgadj_p0.person ADD COLUMN gender text;
ALTER TABLE pgadj_p0.person ADD COLUMN completion_percentage bigint;
ALTER TABLE pgadj_p0.person ADD COLUMN property bigint;
ALTER TABLE pgadj_p0.person ADD COLUMN p1 boolean;
ALTER TABLE pgadj_p0.person ADD COLUMN p2 bigint;
ALTER TABLE pgadj_p0.person ADD COLUMN p3 text;
ALTER TABLE pgadj_p0.person ADD COLUMN p4 text;
ALTER TABLE pgadj_p0.person ADD COLUMN p5 numeric;
ALTER TABLE pgadj_p0.person ADD COLUMN p6 numeric;
ALTER TABLE pgadj_p0.person ADD COLUMN p7 boolean;
CREATE INDEX user_id ON pgadj_p0.person USING ubtree(id);""")
    emit(list(users.values()), 'CREATE (n:User {kid:$id,id:$id,age:$age,gender:$gender,completion_percentage:$completion_percentage})')
    emit(friends, 'MATCH (a:User {kid:$s}),(b:User {kid:$d}) CREATE (a)-[:Friend]->(b)')
    print("""ANALYZE pgadj_p0.person;
ANALYZE pgadj_p0.edge;
DO $check$
BEGIN
    IF (SELECT count(*) FROM pgadj_p0.person) <> 10000 OR (SELECT count(*) FROM pgadj_p0.edge) <> 121716 THEN
        RAISE EXCEPTION 'Unexpected Pokec counts';
    END IF;
END;
$check$;""")
