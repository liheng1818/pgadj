"""Two real connections. Use a fresh disposable database, as the fixture commits."""
from pathlib import Path

import psycopg2

reader = psycopg2.connect("")
writer = psycopg2.connect("")
try:
    rd, wr = reader.cursor(), writer.cursor()
    wr.execute((Path(__file__).parent / "fixture.sql").read_text())
    writer.commit()
    reader.set_session(isolation_level="REPEATABLE READ", readonly=True)
    rd.execute("LOAD 'pgadj'")
    match = "MATCH (a:Person {id:101})-[r:KNOWS]->(b) "
    projection = "RETURN a.name, a.city, r.since, r.vendor"
    query = "SELECT * FROM pgadj.cypher('demo',%s) AS t(n text,c text,s bigint,v text)"

    def check(cursor, expected, update=""):
        cursor.execute(query, (match + update + projection,))
        rows = cursor.fetchall()
        if rows != [expected]:
            raise AssertionError((rows, expected))

    old = ("Alice", None, 2020, None)
    new = ("Chen", "北京", 2025, "A")
    check(rd, old)
    check(wr, new, "SET a.name='Chen', a.city='北京', r.since=2025, r.vendor='A' ")
    check(rd, old)
    writer.commit()
    check(rd, old)
    reader.commit()
    check(rd, new)
    check(wr, ("Chen", None, 2025, None), "REMOVE a.city, r.vendor ")
    writer.rollback()
    reader.commit()
    check(rd, new)
    print("PASS E mapped and dynamic vertex/edge properties across snapshots, commit and rollback")
finally:
    reader.close()
    writer.close()
