"""Resolve identifiers once against a frozen graph and collect exact per-type statistics."""

import json
import re


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def ident(name):
    require(
        isinstance(name, str) and re.fullmatch(r"[a-zA-Z_]\w*", name) and len(name.encode()) <= 63,
        "invalid identifier",
    )
    return '"' + name + '"'


def string(s):
    return "'" + s.replace("'", "''") + "'"


def bind(db, graph, config):
    cfg = json.loads(config)
    require(
        isinstance(cfg, dict) and set(cfg) == {"labels", "properties", "relationships"},
        "expected labels, properties and relationships",
    )
    labels, props, rels = (cfg[k] for k in ("labels", "properties", "relationships"))
    for mapping in (labels, props, rels):
        require(isinstance(mapping, dict) and mapping, "expected nonempty mapping")
        for key in mapping:
            ident(key)
    require(
        all(type(v) == int and 0 < v <= 2147483647 for v in labels.values())
        and len(labels) == len(set(labels.values())),
        "invalid or duplicate label ID",
    )
    row = db.execute(
        db.prepare(
            """
        select r.graph_id,r.generation,r.v,r.cover,
               r.v::regclass::text as vertices,r.e::regclass::text as edges
        from pgadj.registry r where r.name=$1 and r.layout>0 for update
    """,
            ["text"],
        ),
        [graph],
    )
    require(len(row) == 1, "unknown or unbuilt graph")
    r = row[0]
    db.execute(db.prepare("select pgadj.graph_status($1)", ["text"]), [graph])
    heap = r["vertices"]
    columns = {
        c["attname"]: c["typ"]
        for c in db.execute(
            db.prepare(
                """
        select attname,atttypid::regtype::text as typ from pg_attribute
        where attrelid=$1 and attnum>0 and not attisdropped and attgenerated<>'v'
    """,
                ["oid"],
            ),
            [r["v"]],
        )
    }
    spec = {}
    for key, source in props.items():
        col = source[0] if isinstance(source, list) and source else source
        ident(col)
        typ = columns.get(col)
        require(
            typ in ("text", "character varying", "bigint", "integer", "boolean"),
            "unknown or unsupported column " + col,
        )
        if isinstance(source, list):
            require(
                len(source) == 2
                and typ in ("text", "character varying")
                and isinstance(source[1], str)
                and source[1],
                "invalid text list mapping",
            )
        spec[key] = [col, typ, source[1] if isinstance(source, list) else None]
    # Exact statistics only at registration time, never during result production.
    metrics = ", ".join(
        "count(distinct " + ident(v[0]) + ") as c" + str(i) for i, v in enumerate(spec.values())
    )
    stats = {}
    for z in db.execute(f"select label_id,count(*) as n,{metrics} from {heap} group by label_id"):
        stats[z["label_id"]] = {"n": z["n"], "ndv": {k: z["c" + str(i)] for i, k in enumerate(spec)}}
    require(set(stats) <= set(labels.values()), "unmapped vertex labels")
    kinds = {}
    for tag, items in rels.items():
        require(isinstance(items, list) and items, "relationship types must be nonempty arrays")
        for item in items:
            require(
                isinstance(item, dict) and "id" in item and set(item) <= {"id", "property"},
                "invalid relationship descriptor",
            )
            t = item["id"]
            require(type(t) == int and 0 < t <= 32767 and t not in kinds, "duplicate/invalid type ID")
            if "property" in item:
                ident(item["property"])
                require(r["cover"] != 0, "a bound edge column is required")
            item.update(pairs=[], rows=0)
            kinds[t] = item
    for z in db.execute(f"""select e.type_id as k,a.label_id as src,b.label_id as dst,
                        count(*) as n from {r["edges"]} e
                        join {heap} a on e.src=a.vid join {heap} b on e.dst=b.vid
                        group by 1,2,3"""):
        require(z["k"] in kinds, "unmapped edge type")
        k = kinds[z["k"]]
        k["pairs"].append([z["src"], z["dst"]])
        k["rows"] += z["n"]
    binding = dict(labels=labels, properties=spec, relationships=rels, stats=stats)
    db.execute(
        db.prepare(
            """insert into pgadj.cypher_schema(graph_id,generation,binding)
        values ($1,$2,$3) on conflict(graph_id) do update set
        revision=default,generation=excluded.generation,binding=excluded.binding""",
            ["bigint", "bigint", "jsonb"],
        ),
        [r["graph_id"], r["generation"], json.dumps(binding)],
    )
    return json.dumps(binding)
