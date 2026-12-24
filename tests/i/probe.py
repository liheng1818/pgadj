"""Reconstruct the grouping threshold separately from timed executions."""

from check import session, cases, Path, json

db, c = session()
data = []
for i, z in enumerate(cases["IC5"]):
    c.execute(
        """with seeds as materialized (
            select x from pgadj.reach('sfadj',array[(select v from public.p where id=%s)],1,2,2) x)
         select (select count(*) from seeds),count(*) from
         (select 1 from public.e e join seeds s on s.x=e.dst where type_id=7 and ts>%s limit 65537) a""",
        (z["personIdQ5"], z["minDate"]),
    )
    degree, n = c.fetchone()
    data.append(dict(case=i, seeds=degree, bounded_memberships=n))
print(data)
Path("results/probe.json").write_text(json.dumps(data, indent=1) + "\n")
