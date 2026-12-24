"""Run outside timings. Check physical choices on the identical logical input."""

from check import session, diagnostic, sample, templates, params, Path, json
from collections import defaultdict
import random

db, c = session()


def sql(s, p=None):
    c.execute(s, p)
    return c.fetchall() if c.description else []


def val(s, p=None):
    return sql(s, p)[0][0]


results = {}
for k, idx, opt, options in [
    ("IC5", 1, "group_mode", ["auto", "recent", "member", "forum", "sql"]),
    ("IC2", 2, "recent_mode", ["graph", "property"]),
    ("IC11", 0, "jobs_mode", ["friends", "company", "filtered"]),
]:
    cols = diagnostic(c, k, idx, False)["columns"]
    tests = {}
    for o in options:
        sql("set pgadj." + opt + "=" + o)
        r = sample(c, k, idx, cols)
        tests[o] = [r[2] / 1e6, r[3]]
        print(k, o, r[2] / 1e6)
    sql("reset pgadj." + opt)
    results[k] = tests

# A rollback-only graph with duplicate relationships, holes and cycles.
sql("""begin;
create table trial_v(vid bigint primary key,label_id int not null,tag bigint);
create table trial_e(src bigint not null,dst bigint not null,eid bigint primary key,type_id int not null,stamp bigint);
insert into trial_v select i,1,i*2 from generate_series(1,9)i where i<>8;
insert into trial_e values(1,2,1,1,15),(1,2,2,1,20),(1,3,3,1,null),(2,4,4,1,17),
 (3,4,5,1,28),(4,5,6,1,33),(5,3,7,1,49),(3,3,8,1,40),(6,7,9,1,70),(2,7,10,2,60);
select pgadj.create_graph_index('mini','trial_v','trial_e','C32',1,'stamp','tag')""")
assert val("select pgadj.vertex_tid('mini',8) is null")
assert val("select tag from trial_v where ctid=pgadj.vertex_tid('mini',2)") == 4
assert sql("select * from pgadj.all_shortest('mini',1,4,1,'OUT') order by 1") == [
    ([1, 2, 4],),
    ([1, 2, 4],),
    ([1, 3, 4],),
]
assert not sql("select * from pgadj.all_shortest('mini',1,4,1,'OUT',1)")
assert not sql("select * from pgadj.all_shortest('mini',1,9,1)")
assert val("select count(*) from pgadj.all_shortest('mini',4,1,1,'IN')") == 3
assert sql(
    "select mid,endpoint,ts1,stamp from pgadj.two_hop('mini',1,1,0,1,0,array[4::bigint],1,4,18,1,20)"
) == [(2, 4, 20, 17)]
assert not sql("select * from pgadj.two_hop('mini',1,1,2,1,2,array[]::bigint[])")
assert val("select count(*) from pgadj.expand_many('mini',array[1,1]::bigint[],1,'OUT')") == 6
assert val("select count(*) from pgadj.two_hop('mini',1,1,2,1,2) where eid=eid2") == 0
for d in ("OUT", "IN", "BOTH"):
    a = sql(
        """select mid,eid,endpoint,eid2 from pgadj.two_hop('mini',1,1,%s,1,%s) order by 1,2,3,4""",
        (("OUT", "IN", "BOTH").index(d),) * 2,
    )
    b = sql(
        """select a.neighbor,a.eid,b.neighbor,b.eid from pgadj.walk('mini',1,%s,1) a cross join lateral
             pgadj.walk('mini',a.neighbor,%s,1) b where a.eid<>b.eid order by 1,2,3,4""",
        (d, d),
    )
    assert a == b
results["extra"] = [
    "heap TID",
    "missing VID",
    "all shortest diamond with parallel edges",
    "depth bound",
    "disconnected",
    "reverse",
    "two filters",
    "empty candidates",
    "duplicate seeds",
    "same EID guard",
    "three orientations",
]
edges = sql("select src,dst from trial_e where type_id=1")
n = 0
for direction in range(3):
    adjacency = defaultdict(set)
    for a, b in edges:
        if direction != 1:
            adjacency[a].add(b)
        if direction != 0:
            adjacency[b].add(a)
    for depth in (1, 2, 3, 5, 8):
        for seeds in ([1], [1, 1, 3], [3, 6], [8, 9], []):
            seen = set(seeds)
            layer = seen.copy()
            for _ in range(depth):
                layer = {y for x in layer for y in adjacency[x]} - seen
                seen.update(layer)
            expected = sorted(seen - set(seeds))
            for mode in (-1, 0, 1, 2, 3):
                sql("set local pgadj.enable_reach_path=" + ("on" if mode >= 0 else "off"))
                sql("set local pgadj.force_reach=" + str(max(0, mode)))
                rows = sql(
                    "select x from pgadj.reach('mini',%s::bigint[],1,%s,%s) x order by 1",
                    (seeds, direction, depth),
                )
                assert [t[0] for t in rows] == expected, (mode, direction, depth, seeds, rows)
                n += 1
sql("rollback")
results["reach_cases"] = n
print(n, "multi-source tests passed")
q = templates["IS3"]
vals = sql(
    "select * from pgadj.cypher_rows('sfadj',%s,%s) as t(id bigint,first text,last text,since bigint)",
    (q, params("IS3", 0)),
)
assert len(vals) == 56
results["typed_rows"] = len(vals)
for key in (
    "work_mem",
    "shared_buffers",
    "fsync",
    "jit",
    "max_parallel_workers_per_gather",
    "server_version",
):
    results[key] = val("show " + key)
results["sizes"] = sql("""select relname,pg_relation_size(oid) from pg_class
where oid in (select node from pgadj.registry union select rxd from pgadj.registry union select dense from pgadj.registry
 union select v from pgadj.registry union select e from pgadj.registry union select indexrelid from pg_index where indrelid in('vertex'::regclass,'e'::regclass))
order by 1""")
Path("results/extra.json").write_text(json.dumps(results, indent=1) + "\n")
