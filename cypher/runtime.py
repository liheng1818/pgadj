"""Per-function, per-session SPI plans. Cache only compiled programs, never query results."""


def dispatch(db, state, g, query, payload, mode):
    require(len(query.encode()) <= 65536, "statement exceeds 64 KiB")
    params = json.loads(payload)
    require(type(params) == dict, "expected parameter object")
    signature = tuple(sorted((k, param_type(v)) for k, v in params.items()))
    if "lookup" not in state:
        db.execute("select pgadj.address(1,'C32')")
        state["lookup"] = db.prepare(
            """select r.graph_id,r.generation,s.revision,s.binding ? 'snb' AS snb,r.v::regclass::text as heap
           from pgadj.registry r join pgadj.cypher_schema s using(graph_id,generation)
           where r.name=$1""",
            ["text"],
        )
        state["bind"] = db.prepare(
            "select * from pgadj._bound_program($1,$2,$3,true)",
            ["text", "text", "jsonb"],
        )
        state["cache"] = {}
    found = db.execute(state["lookup"], [g])
    require(len(found) == 1, "register this graph generation with pgadj.bind_cypher first")
    meta = found[0]
    if meta["snb"]:
        require(g == "sfadj", "unexpected SNB binding")
        db.execute("set local search_path=pg_catalog,public,pg_temp")
    key = (g, meta["graph_id"], meta["generation"], meta["heap"], meta["revision"], query, signature)
    cache = state["cache"]
    hit = key in cache
    if not hit:
        # Only the C front end sees source text. Decode its tuple/list
        # representation without tokenizing or consulting the Python test oracle.
        try:
            data = db.execute(state["bind"], [g, query, payload])
        except db.SPIError as exc:
            if exc.sqlstate in ("42601", "42602", "42622", "0A000", "22023"):
                raise ValueError(str(exc)) from None
            raise
        require(len(data) == 1 and data[0]["revision"] == meta["revision"], "graph schema changed, retry")
        program = json.loads(data[0]["program"], object_hook=lambda x: tuple(x["#"]) if "#" in x else x)
        tree, bound = program["tree"], program["bound"]
        require((bound["graph_id"], bound["generation"], bound["revision"]) ==
                (meta["graph_id"], meta["generation"], meta["revision"]), "stale binding")
        cfg = json.loads(data[0]["binding"])
        if meta["snb"]:
            sql, cols, ops = compile_snb(tree, params, cfg["snb"], bound)
            keys, types = ["params"], ["jsonb"]
            if "seed" in ops[0]:
                keys += ["degree", "fanout"]
                types += ["integer", "integer"]
        else:
            planner = Compiler(g, meta["heap"], cfg, params, tree, bound)
            sql, cols = planner.build(tree)
            keys = planner.params_used
            types = [param_type(params[k]) if params[k] is not None else "text" for k in keys]
            ops = planner.ops
        wrapped = "select row_to_json(pgadj_row)::text as val from (" + sql + ") pgadj_row"
        plan = db.prepare(sql if mode == "typed" else wrapped, types)
        if len(cache) >= 128:
            cache.pop(next(iter(cache)))
        cache[key] = (plan, sql, cols, keys, types, ops, bound)
    plan, sql, cols, keys, types, ops, bound = cache[key]
    if meta["snb"]:
        generic = ops[0]["generic"]
        db.execute(
            "set local plan_cache_mode=" + ("force_generic_plan" if generic else "force_custom_plan")
        )
    values = [payload] if meta["snb"] else [params[k] for k in keys]
    if meta["snb"] and "seed" in ops[0]:
        if "hint" not in state:
            state["hint"] = db.prepare(
                """select degree, greatest(1,round(estimated::numeric/degree)::integer) as secondary
             from snb.est_e t join public.p p on p.v=t.vid where p.id=$1""",
                ["bigint"],
            )
        data = db.execute(state["hint"], [params[ops[0]["seed"]]])
        values += [data[0]["degree"], data[0]["secondary"]] if data else ops[0]["prior"]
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
            frontend="pgadj-age-c",
            binder=bound["binder"],
            bound=bound,
            bound_now=not hit,
            parsed_now=not hit,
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
