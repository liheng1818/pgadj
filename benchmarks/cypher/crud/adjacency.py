"""Compare complete outgoing and incoming adjacency sets against the PostgreSQL edge heap."""
import os
import sys
import time
import psycopg2

def compare(engine):
    t0 = time.monotonic()
    with psycopg2.connect(host="127.0.0.1", port=55510 if engine=="old" else 55511,
                          user="bench",dbname="lb") as c, c.cursor() as q:
        q.execute("LOAD 'pgadj'")
        q.execute("SET statement_timeout='30s'")
        q.execute("SET work_mem='96MB'")
        q.execute("SET enable_mergejoin=off")
        q.execute("SELECT count(*) FROM e")
        total=q.fetchone()[0]
        # All edges are between preloaded vertices 1..40000. Other vertices are isolated.
        for direct,owner,other in [('OUT','src','dst'),('IN','dst','src')]:
            q.execute(f"""
              SELECT count(*), count(*) FILTER (WHERE a.eid IS NULL OR e.eid IS NULL OR
                   a.owner IS DISTINCT FROM e.{owner} OR a.neighbor IS DISTINCT FROM e.{other} OR
                   a.type_id IS DISTINCT FROM e.type_id OR a.visible_tid IS DISTINCT FROM e.ctid)
              FROM (SELECT i AS owner,x.eid,x.neighbor,x.type_id,x.visible_tid
                    FROM generate_series(1,40000) i
                    CROSS JOIN LATERAL pgadj.expand('lb',i::bigint,'{direct}') x) a
              FULL JOIN e ON e.eid=a.eid""")
            size, bad=q.fetchone()
            if (size,bad)!=(total,0):
                raise ValueError(f"{engine} {direct} expected={total} got={size} bad={bad}")
            print(f'ADJ {engine} {direct} edges={size} PASS',flush=True)
    print(f"{engine} duration {time.monotonic()-t0:.3f} s",flush=True)

if __name__=='__main__':
    for engine in sys.argv[1:]:
        compare(engine)
