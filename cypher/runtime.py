"""Per-function, per-session SPI plans. Cache only compiled programs, never query results."""


def dispatch(db, state, g, query, payload, mode):
    require(len(query.encode()) <= 65536, "statement exceeds 64 KiB")
    params = json.loads(payload)
    require(type(params) == dict, "expected parameter object")
    signature = tuple(sorted((k, param_type(v)) for k, v in params.items()))
    if "lookup" not in state:
        db.execute("select pgadj.address(1,'C32')")
        state["lookup"] = db.prepare(
            """select r.graph_id,r.generation,s.revision,r.v::regclass::text as heap
           from pgadj.registry r join pgadj.cypher_schema s using(graph_id,generation)
           where r.name=$1""",
            ["text"],
        )
        state["read"] = db.prepare(
            "select binding from pgadj.cypher_schema where revision=$1 and graph_id=$2",
            ["bigint", "bigint"],
        )
        state["cache"] = {}
    found = db.execute(state["lookup"], [g])
    require(len(found) == 1, "register this graph generation with pgadj.bind_cypher first")
    meta = found[0]
    key = (g, meta["graph_id"], meta["generation"], meta["heap"], meta["revision"], query, signature)
    cache = state["cache"]
    hit = key in cache
    if not hit:
        tree = Parser(query).query()
        data = db.execute(state["read"], [meta["revision"], meta["graph_id"]])
        require(len(data) == 1, "graph schema changed, retry")
        planner = Compiler(g, meta["heap"], json.loads(data[0]["binding"]), params, tree)
        sql, cols = planner.build(tree)
        keys = planner.params_used
        types = [param_type(params[k]) if params[k] is not None else "text" for k in keys]
        wrapped = "select row_to_json(pgadj_row)::text as val from (" + sql + ") pgadj_row"
        plan = db.prepare(sql if mode == "typed" else wrapped, types)
        if len(cache) >= 128:
            cache.pop(next(iter(cache)))
        cache[key] = (plan, sql, cols, keys, types, planner.ops)
    plan, sql, cols, keys, types, ops = cache[key]
    values = [params[k] for k in keys]
    if mode in ("run", "typed"):
        return results(db, plan, values, cols if mode == "typed" else None)
    require(mode in ("plan", "analyze"), "invalid plan mode")
    opts = "analyze,buffers,timing off," if mode == "analyze" else ""
    expl = db.prepare(
        "explain ("
        + opts
        + "format json) select row_to_json(pgadj_row)::text as val from ("
        + sql
        + ") pgadj_row",
        types,
    )
    physical = json.loads(db.execute(expl, values)[0]["QUERY PLAN"])[0]
    return json.dumps(
        dict(
            sql=sql,
            columns=cols,
            parameters=keys,
            operators=ops,
            physical=physical,
            cache_hit=hit,
            generation=meta["generation"],
            revision=meta["revision"],
        )
    )


def results(db, plan, values, cols):
    cursor = db.cursor(plan, values)
    try:
        while True:
            batch = cursor.fetch(128)
            if not batch:
                break
            for row in batch:
                yield tuple(row[k] for k in cols) if cols else row["val"]
    finally:
        cursor.close()
