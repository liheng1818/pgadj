"""Lower a typed, bounded read subset to parameterized PostgreSQL plans.
No client-supplied SQL, query numbers, or template matching."""

from dataclasses import dataclass, field


@dataclass
class Slot:
    sql: str
    kind: str = "scalar"
    label: int = 0
    row: str = ""
    projected: dict = field(default_factory=dict)


def nodes(x):
    if isinstance(x, (tuple, list)):
        yield x
        for part in x:
            yield from nodes(part)
    if isinstance(x, dict):
        for part in x.values():
            yield from nodes(part)


def excludes_self(expr, a, b):
    if expr and expr[0] == "not" and expr[1][:2] == ("op", "="):
        expr = ("op", "<>", *expr[1][2:])
    return bool(
        a
        and b
        and a != b
        and expr
        and expr[:2] == ("op", "<>")
        and expr[2:] in ((("v", a), ("v", b)), (("v", b), ("v", a)))
    )


def param_type(value):
    if value is None:
        return "unknown"
    if type(value) == bool:
        return "boolean"
    if type(value) == int and -(2**63) <= value < 2**63:
        return "bigint"
    if type(value) == str and chr(0) not in value:
        return "text"
    if type(value) == list:
        require(all(type(x) == int and -(2**63) <= x < 2**63 for x in value), "expected int64 list")
        return "bigint[]"
    raise ValueError("only string, int64, int64 list, boolean and null parameters are supported")


class Compiler(BatchRules):
    def __init__(self, graph, heap, cfg, params, tree, bound):
        self.graph = string(graph)
        self.heap = heap
        # The C binder owns identity and physical columns. Keep the catalog's
        # statistics and row estimates for costing the remaining alternatives.
        events = bound["events"]
        labels = {e["label"]: e["label_id"] for e in events if "label_id" in e}
        props = {e["key"]: [e["column"], e["pg_type"], cfg["properties"][e["key"]][2]]
                 for e in events if e["op"] == "property" and e["relation"] == "vertex"}
        selected = {(e["tag"], e["type_id"]) for e in events if e["op"] == "expand"}
        rels = {k: [item for item in items if (k, item["id"]) in selected]
                for k, items in cfg["relationships"].items() if any((k,x["id"]) in selected for x in items)}
        self.cfg = dict(cfg, labels=labels, properties=props, relationships=rels)
        self.groups = {id(tree[e["clause"]-1]): e["keys"] for e in events if e["op"] == "project"}
        self.params = params
        self.params_used = []
        self.ops = []
        self.ctes = []
        self.batches = {}
        self.already_distinct = None
        self.reach_info = None
        self.seq = 0
        self.env = {}
        self.parts = []
        self.filters = []
        self.needs = {}
        for a in nodes(tree):
            if len(a) == 3 and a[0] == "prop" and a[1][0] == "v":
                self.needs.setdefault(a[1][1], set()).add(a[2])

    def op(self, op, **data):
        self.ops.append(dict(op=op, **data))

    def fresh(self):
        self.seq += 1
        return "g" + str(self.seq)

    def var(self, name, kind=None):
        require(name in self.env, "unbound variable " + str(name))
        v = self.env[name]
        require(not kind or v.kind == kind, "incorrect variable kind for " + name)
        return v

    def define(self, name, v):
        if name:
            require(name not in self.env, "duplicate variable " + name)
            self.env[name] = v
        return v

    def prop(self, v, key):
        if v.kind == "edge":
            require(key in v.projected, "property not mapped for this relationship: " + key)
            return v.projected[key]
        require(v.kind == "node" and key in self.cfg["properties"], "unbound property " + key)
        col, typ, delimiter = self.cfg["properties"][key]
        if col in v.projected:
            sql = v.projected[col]
        elif v.row:
            sql = v.row + "." + ident(col)
        else:
            sql = f"(select pv.{ident(col)} from {self.heap} pv where pv.vid={v.sql})"
        return f"string_to_array({sql},{string(delimiter)})" if delimiter else sql

    def expr(self, x):
        tag = x[0]
        if tag == "v":
            return self.var(x[1]).sql
        if tag == "param":
            name = x[1]
            require(name in self.params, "missing parameter $" + name)
            if name not in self.params_used:
                self.params_used.append(name)
            return "NULL" if self.params[name] is None else "$" + str(self.params_used.index(name) + 1)
        if tag == "lit":
            v = x[1]
            param_type(v)
            if v is None:
                return "NULL"
            if type(v) == str:
                return string(v) + "::text"
            return str(v)
        if tag == "prop":
            require(x[1][0] == "v", "expected bound property owner")
            return self.prop(self.var(x[1][1]), x[2])
        if tag == "not":
            return "(not " + self.expr(x[1]) + ")"
        if tag == "isnull":
            return "(" + self.expr(x[1]) + (" is not null)" if x[2] else " is null)")
        if tag == "op":
            op = x[1]
            require(
                op in ("=", "<>", "<", "<=", ">", ">=", "AND", "OR", "+", "-", "*", "%"),
                "unsupported operator " + op,
            )
            if x[2][0] == "v" and x[3][0] == "v":
                require(self.var(x[2][1]).kind == self.var(x[3][1]).kind, "incompatible operands")
            return "(" + self.expr(x[2]) + " " + op + " " + self.expr(x[3]) + ")"
        if tag == "list":
            return "jsonb_build_array(" + ",".join(map(self.expr, x[1])) + ")"
        if tag == "case":
            return (
                "(case "
                + (self.expr(x[1]) if x[1] else "")
                + "".join(" when " + self.expr(k) + " then " + self.expr(v) for k, v in x[2])
                + (" else " + self.expr(x[3]) if x[3] else "")
                + " end)"
            )
        if tag == "fn":
            _, name, distinct, args = x
            require(not distinct or name in ("count", "collect", "min", "max", "sum"), "bad DISTINCT")
            if name == "count" and args == [("star",)] and not distinct:
                return "count(*)"
            if name == "length":
                require(len(args) == 1 and args[0][0] == "v", "expected a path")
                return self.var(args[0][1], "distance").sql
            items = [self.expr(y) for y in args]
            if name == "coalesce" and items:
                return "coalesce(" + ",".join(items) + ")"
            require(len(items) == 1, "unsupported function arguments")
            a = items[0]
            if name == "tointeger":
                return "(" + a + ")::bigint"
            d = "distinct " if distinct else ""
            if name in ("count", "min", "max", "sum"):
                agg = name + "(" + d + a + ")"
                return "coalesce(" + agg + ",0)" if name == "sum" else agg
            if name == "collect":
                return f"coalesce(jsonb_agg({d}{a}) filter(where ({a}) is not null),'[]'::jsonb)"
        if tag == "exists":
            var, fn, c = x[1]
            require(
                not var and not fn and len(c) == 3 and all(n[0] and not any(n[1:]) for n in c[::2]),
                "EXISTS needs two bound endpoints",
            )
            left, right = [self.var(n[0], "node") for n in c[::2]]
            (r, direction) = c[1]
            require(not r[0] and not r[2] and not r[3], "unsupported EXISTS relationship")
            k = self.rel(r, direction, left.label, right.label)["id"]
            self.op("HasEdge", type=k)
            return f"pgadj.has_edge({self.graph},{left.sql},{right.sql},'{direction}',{k})"
        raise ValueError("unsupported expression " + str(x[:2])[:120])

    def label(self, node):
        _, labels, _, rng = node
        require(not rng and len(labels) <= 1, "expected at most one vertex label")
        if not labels:
            return 0
        require(labels[0] in self.cfg["labels"], "unknown vertex label " + labels[0])
        return self.cfg["labels"][labels[0]]

    def rel(self, edge, direction, left, right):
        tags = edge[1]
        require(
            len(tags) == 1 and tags[0] in self.cfg["relationships"], "unknown or missing relationship type"
        )
        choices = self.cfg["relationships"][tags[0]]
        if len(choices) == 1:
            return choices[0]
        hits = [
            k for k in choices if any(self.compatible(a, b, direction, left, right) for a, b in k["pairs"])
        ]
        require(len(hits) == 1, "relationship requires unambiguous endpoint labels")
        return hits[0]

    @staticmethod
    def compatible(a, b, d, left, right):
        return (d != "IN" and (not left or a == left) and (not right or b == right)) or (
            d != "OUT" and (not left or b == left) and (not right or a == right)
        )

    def predicate(self, v, node, out):
        label = self.label(node)
        if label and label != v.label:
            if v.row:
                out.append(f"{v.row}.label_id={label}")
            else:
                out.append(
                    f"exists(select from {self.heap} pn where pn.vid={v.sql} and pn.label_id={label})"
                )
        for key, x in node[2].items():
            out.append(self.prop(v, key) + "=" + self.expr(x))

    def estimate(self, node):
        label = self.label(node)
        stats = self.cfg["stats"]
        if not label:
            return sum(s["n"] for s in stats.values())
        cell = stats.get(str(label), {"n": 0, "ndv": {}})
        n = cell["n"]
        for key in node[2]:
            n /= max(1, cell["ndv"].get(key, 1))
        return max(1, n)

    def unique(self, node):
        cell = self.cfg["stats"].get(str(self.label(node)))
        return bool(cell and any(cell["ndv"].get(k) == cell["n"] for k in node[2]))

    def start(self, node):
        if node[0] in self.env:
            v = self.var(node[0], "node")
            self.predicate(v, node, self.filters)
            return v
        a = self.fresh()
        self.parts.append(self.heap + " " + a)
        v = Slot(a + ".vid", "node", row=a)
        self.predicate(v, node, self.filters)
        v.label = self.label(node)
        self.op("NodeScan", label=v.label, estimated_rows=round(self.estimate(node), 2))
        return self.define(node[0], v)

    def projection(self, name, alias):
        numeric = []
        text = []
        for prop in sorted(self.needs.get(name, ())):
            if prop not in self.cfg["properties"]:
                continue
            col, typ, _ = self.cfg["properties"][prop]
            if typ == "bigint" and col != "vid":
                numeric.append(col)
            if typ in ("text", "character varying"):
                text.append(col)
        cols = (numeric[:1] + [None])[:1] + (text + [None, None])[:2]
        projected = {k: alias + "." + v for k, v in zip(cols, ["vertex_value", "value1", "value2"]) if k}
        return projected, ",".join(string(c) if c else "NULL" for c in cols)

    def step(self, left, edge, d, node, history):
        require(not edge[3], "path multiplicity requires a trail operator")
        right = self.env.get(node[0])
        if right:
            require(right.kind == "node", "endpoint must be a node")
        label = self.label(node) or (right.label if right else 0)
        relation = self.rel(edge, d, left.label, label)
        k = relation["id"]
        alias = self.fresh()
        wants = self.needs.get(edge[0], set()) | set(edge[2])
        require(not wants or wants == {relation.get("property")}, "unbound edge property")
        projected, cols = self.projection(node[0], alias)
        batch = self.batches.get(id(edge))
        if batch and not right and batch[1:] == (d, k) and projected:
            self.parts.append(batch[0] + " " + alias)
            self.filters.extend([f"{alias}.source_vid={left.sql}", f"{alias}.type_id={k}"])
            call = None
        elif projected and not right:
            call = f"pgadj.expand_project({self.graph},array[{left.sql}],'{d}',array[{k}],{bool(wants)},{cols},'auto')"
            self.op("ExpandProject", type=k, direction=d, columns=list(projected), access="auto")
        else:
            fn = "walk" + ("_property" if wants else "") + ("_into" if right else "")
            endpoints = left.sql + ("," + right.sql if right else "")
            call = f"pgadj.{fn}({self.graph},{endpoints},'{d}',{k})"
            self.op("ExpandInto" if right else "Expand", type=k, direction=d)
        if call:
            self.parts.append("lateral " + call + " " + alias)
        eid = alias + ".eid"
        for prev in history:
            self.filters.append(eid + "<>" + prev)
        history.append(eid)
        e = self.define(edge[0], Slot(eid, "edge", projected={p: alias + ".edge_value" for p in wants}))
        for prop, x in edge[2].items():
            self.filters.append(self.prop(e, prop) + "=" + self.expr(x))
        if not right:
            right = self.define(node[0], Slot(alias + ".neighbor", "node", projected=projected))
            # Only omit a label check when the complete frozen domain proves it.
            if (
                label
                and all(self.compatible(a, b, d, 0, label) for a, b in relation["pairs"])
                and d != "BOTH"
            ):
                right.label = label
        self.predicate(right, node, self.filters)
        return right

    def match(self, clause, next_clause):
        _, patterns, where = clause
        history = []
        for name, fn, chain in patterns:
            if fn:
                require(not history, "shortestPath cannot share a MATCH with fixed edges")
                self.shortest(name, fn, chain)
                continue
            require(not name, "named fixed paths not supported")
            if len(chain) == 3 and chain[1][0][3]:
                self.reach(chain, where, next_clause, len(patterns))
                continue
            if self.intersection(chain, history):
                continue
            original = None
            if len(chain) > 1:
                first, end = chain[0], chain[-1]
                # A selective terminal lookup can drive an independent reversed
                # expansion, with equality to the incoming VID restored by PG.
                if (
                    end[2]
                    and end[0] not in self.env
                    and all(x[0] in ("param", "lit") for x in end[2].values())
                    and all(not any(v[0] in ("v", "exists") for v in nodes(n[2])) for n in chain[::2])
                    and all(not e[0][2] and not e[0][3] for e in chain[1::2])
                ):
                    bound = first[0] in self.env
                    before = self.estimate(first) if not bound else getattr(self, "frontier", 1)
                    after = self.estimate(end)
                    if (
                        after < before
                        and not any(v[0] in self.env for v in chain[2::2])
                        and (not bound or not any(first[1:]))
                    ):
                        self.op("ReverseExpand", forward_rows=before, reverse_rows=after)
                        if bound:
                            original = self.env.pop(first[0])
                        chain = list(reversed(chain))
                        for i in range(1, len(chain), 2):
                            e, d = chain[i]
                            chain[i] = (e, {"IN": "OUT", "OUT": "IN", "BOTH": "BOTH"}[d])
                        if len(chain) > 3 and after <= 1024:
                            pred = []
                            self.predicate(Slot("z.vid", "node", row="z"), chain[0], pred)
                            seed = "select z.vid from " + self.heap + " z where " + " and ".join(pred)
                            self.schedule(seed, [chain], self.label(chain[0]))
                            if bound and clause[0] == "MATCH" and len(patterns) == 1:
                                self.push_targets(chain, original)
            left = self.start(chain[0])
            for (e, d), node in zip(chain[1::2], chain[2::2]):
                left = self.step(left, e, d, node, history)
            if original:
                self.filters.append(left.sql + "=" + original.sql)
        if where:
            self.filters.append(self.expr(where))

    def reach(self, c, where, following, n):
        start, (edge, d), end = c
        a, b = start[0], end[0]
        lo, hi = edge[3]
        require(
            n == 1
            and not edge[0]
            and not edge[2]
            and b not in self.env
            and lo == 1
            and hi
            and hi <= 64
            and excludes_self(where, a, b)
            and following
            and following[0] == "WITH"
            and following[2]
            and len(following[1]) == 1
            and following[1][0][0] == ("v", b),
            "bounded BFS requires excluded seed and WITH DISTINCT endpoint",
        )
        if (
            not self.parts
            and self.unique(start)
            and all(v[0] in ("param", "lit") for v in start[2].values())
        ):
            self.already_distinct = following
        left = self.start(start)
        relation = self.rel(edge, d, left.label, self.label(end))
        k = relation["id"]
        alias = self.fresh()
        population = max(1, self.cfg["stats"].get(str(left.label), {}).get("n", 1))
        degree = max(1, round(relation["rows"] * (2 if d == "BOTH" else 1) / population))
        direct = ("OUT", "IN", "BOTH").index(d)
        call = f"pgadj.reach({self.graph},array[{left.sql}]::bigint[],{k},{direct},{hi},{population},{degree},{degree})"
        self.parts.append("lateral " + call + " " + alias + "(neighbor)")
        right = self.define(b, Slot(alias + ".neighbor", "node"))
        label = self.label(end)
        if label and all(a == b == label for a, b in relation["pairs"]):
            right.label = label
        self.predicate(right, end, self.filters)
        if (
            following is self.already_distinct
            and following[3:] == ([], None, None, None)
            and not end[2]
            and (not label or right.label == label)
            and all(x[0] in ("param", "lit") for x in start[2].values())
        ):
            self.reach_info = (start, hi, d, k, following[1][0][1])
        size = max(1, self.cfg["stats"].get(str(left.label), {}).get("n", 1))
        fanout = max(1, relation["rows"] * (2 if d == "BOTH" else 1) / size)
        estimate = 1
        for _ in range(hi):
            estimate = min(size, estimate * fanout)
        self.frontier = round(estimate, 2)
        self.op("DistinctBFS", direction=d, type=k, depth=hi, estimated_rows=self.frontier)

    def shortest(self, name, fn, c):
        require(fn == "shortestpath" and name and len(c) == 3, "expected one shortestPath")
        a, (edge, d), b = c
        require(
            edge[3] and edge[3][0] in (0, 1) and not edge[0] and not edge[2],
            "unsupported shortestPath bounds or predicates",
        )
        left, right = self.start(a), self.start(b)
        k = self.rel(edge, d, left.label, right.label)["id"]
        limit = edge[3][1]
        require(limit is None or edge[3][0] <= limit <= 2147483647, "invalid depth")
        if edge[3][0]:
            self.filters.append(left.sql + "<>" + right.sql)
        alias = self.fresh()
        self.parts.append(
            f"lateral pgadj.shortest_distance({self.graph},{left.sql},{right.sql},'{d}',{k},{-1 if limit is None else limit}) {alias}(len)"
        )
        self.filters.append(alias + ".len is not null")
        self.define(name, Slot(alias + ".len", "distance"))
        self.op("BidirectionalDistance", type=k, direction=d, depth=limit)

    def nearest(self, q):
        # One uniquely bound root, filtered targets, distance-first TopK.
        # Finish the entire cutoff layer before applying secondary order keys.
        if [z[0] for z in q[:4]] != ["MATCH", "WITH", "MATCH", "WITH"]:
            return False
        first, carry, paths, top = q[:4]
        if len(first[1]) != 2 or len(paths[1]) != 1 or paths[2]:
            return False
        if not all(not nm and not fn and len(c) == 1 for nm, fn, c in first[1]):
            return False
        seed, target = [p[2][0] for p in first[1]]
        a, b = seed[0], target[0]
        if not excludes_self(first[2], a, b) or not self.unique(seed):
            return False
        if not all(v[0] in ("lit", "param") for n in (seed, target) for v in n[2].values()):
            return False
        if carry != ("WITH", [(("v", a), a), (("v", b), b)], False, [], None, None, None):
            return False
        nm, fn, c = paths[1][0]
        if (
            not nm
            or fn != "shortestpath"
            or len(c) != 3
            or c[0] != (a, [], {}, None)
            or c[2] != (b, [], {}, None)
        ):
            return False
        edge, d = c[1]
        if edge[0] or edge[2] or not edge[3] or edge[3][0] != 1 or not edge[3][1] or edge[3][1] > 64:
            return False
        dist = ("fn", "min", False, [("fn", "length", False, [("v", nm)])])
        if len(top[1]) != 2 or top[1][0][0] != dist or top[1][1] != (("v", b), b):
            return False
        alias = top[1][0][1]
        if not alias or not top[3] or top[3][0] != (("v", alias), "ASC") or top[2] or top[4] or top[6]:
            return False
        if not top[5] or top[5][0] != "lit" or type(top[5][1]) != int or not 0 < top[5][1] <= 2147483647:
            return False
        if alias == b:
            return False
        k = self.rel(edge, d, self.label(seed), self.label(target))["id"]
        predicates = []
        for node in [seed, target]:
            pred = []
            self.predicate(Slot("s.vid", "node", row="s"), node, pred)
            predicates.append(" and ".join(pred) or "true")
        lookup = f"select s.vid from {self.heap} s where {predicates[0]}"
        candidates = f"select s.* from {self.heap} s where {predicates[1]}"
        limit = top[5][1]
        # A missing root produces no eligible targets. The positive sentinel
        # prevents passing NULL to the native SRF and never produces a row.
        prefix = f"""with seed as materialized ({lookup}), eligible as materialized ({candidates})
           select t.vid, hit.distance from pgadj.bfs_candidates(
           {self.graph},coalesce((select vid from seed),1::bigint),{edge[3][1]},'{d}',{k},
           array(select vid from eligible where exists(select from seed)),{limit}) hit
           join eligible t on t.vid=hit.neighbor"""
        self.define(b, Slot("t.vid", "node", self.label(target), row="t"))
        self.define(alias, Slot("hit.distance"))
        prefix += self.order(top[3]) + f" limit {limit}"
        self.ctes.append("h_targets as materialized (" + prefix + ")")
        self.parts = ["h_targets nearest"]
        self.top_branches(q[4:], b, self.label(target))
        self.env = {b: Slot("nearest.vid", "node", self.label(target)), alias: Slot("nearest.distance")}
        self.op("CandidateTopK", type=k, k=limit, depth=edge[3][1], ties="full layer")
        return True

    def optional(self, clause):
        prev, parts, filters = self.env, self.parts, self.filters
        self.env, self.parts, self.filters = dict(prev), [], []
        self.match(clause, None)
        added = [(name, v) for name, v in self.env.items() if name not in prev]
        alias = self.fresh()
        cols = []
        for name, v in added:
            key = self.fresh()
            cols.append(v.sql + " as " + key)
            projection = {}
            for prop, item in v.projected.items():
                ref = self.fresh()
                cols.append(item + " as " + ref)
                projection[prop] = alias + "." + ref
            prev[name] = Slot(alias + "." + key, v.kind, v.label, projected=projection)
        inner = "select " + (",".join(cols) if cols else "1") + self.source()
        self.env, self.parts, self.filters = prev, parts, filters
        require(parts, "OPTIONAL MATCH needs an input")
        parts.append("left join lateral (" + inner + ") " + alias + " on true")
        self.op("OptionalMatch")

    def source(self):
        src = ""
        for i, part in enumerate(self.parts):
            src += (" from " if i == 0 else " " if part.startswith("left join ") else " cross join ") + part
        if self.filters:
            src += " where " + " and ".join("(" + x + ")" for x in self.filters)
        return src

    def order(self, keys):
        return " order by " + ",".join(self.expr(e) + " " + d for e, d in keys) if keys else ""

    def project(self, clause):
        op, items, distinct, order, skip, limit, where = clause
        require(op == "WITH" or not where, "unexpected WHERE after RETURN")
        if clause is self.already_distinct:
            distinct = False
            self.op("ElideDistinct", proof="unique root and BFS visited set")
        if op == "RETURN":
            # Resolve several late properties with one Heap tuple lookup.
            # The scalar-subquery fallback also covers NULL optional bindings.
            for key, v in self.env.items():
                if v.kind != "node" or v.row or len(self.needs.get(key, ())) <= 1:
                    continue
                if not any(
                    n[0] == "prop"
                    and n[1] == ("v", key)
                    and n[2] in self.cfg["properties"]
                    and self.cfg["properties"][n[2]][0] not in v.projected
                    for n in nodes(items)
                    if n
                ):
                    continue
                a = self.fresh()
                self.parts.append(f"left join {self.heap} {a} on {a}.vid={v.sql}")
                v.row = a
                self.op("LateProjection", variable=key)
        out = {}
        group = []
        cols = []
        aliases = {}
        t = self.fresh()
        for i, (x, alias) in enumerate(items):
            if alias is None:
                require(op == "RETURN", "WITH requires aliases")
                alias = x[2] if x[0] == "prop" else "c" + str(i)
            require(alias not in out, "duplicate result name " + alias)
            expr = self.expr(x)
            if i + 1 in self.groups[id(clause)]:
                group.append(str(i + 1))
            v = self.var(x[1]) if x[0] == "v" else Slot(expr)
            require(
                v.kind == "scalar" or (op == "WITH" and v.kind == "node"),
                "project node properties or length(path) explicitly",
            )
            aliases[alias] = v
            out[alias] = Slot(t + "." + ident(alias), v.kind, v.label)
            cols.append(expr + " as " + ident(alias))
        sql = "select " + ("distinct " if distinct else "") + ",".join(cols) + self.source()
        if len(group) < len(cols):
            self.op("Aggregate")
            if group:
                sql += " group by " + ",".join(group)
        if distinct:
            self.op("Distinct")
        self.env.update(aliases)
        sql += self.order(order)
        if limit or skip:
            for x in [limit, skip]:
                if x:
                    require(x[0] in ("lit", "param"), "invalid LIMIT or SKIP expression")
                    count = x[1] if x[0] == "lit" else self.params.get(x[1])
                    require(type(count) == int and count >= 0, "expected non-negative integer")
            if limit:
                sql += " limit " + self.expr(limit)
            if skip:
                sql += " offset " + self.expr(skip)
            self.op("TopK" if order and limit else "Slice")
        self.env = out
        if clause is not self.already_distinct:
            self.reach_info = None
        self.parts = ["(" + sql + ") " + t]
        self.filters = [self.expr(where)] if where else []
        return sql, list(out)

    def unwind(self, clause):
        _, x, name = clause
        require(
            x[0] == "param" and type(self.params.get(x[1])) == list,
            "UNWIND requires an int64 array parameter",
        )
        a = self.fresh()
        self.parts.append("unnest(" + self.expr(x) + ") " + a + "(value)")
        self.define(name, Slot(a + ".value"))
        self.op("Unwind", parameter=x[1])

    def build(self, tree):
        require(
            tree[-1][0] == "RETURN"
            and all(x[0] in ("MATCH", "OPTIONAL", "WITH", "UNWIND") for x in tree[:-1]),
            "only read-only MATCH, OPTIONAL MATCH, WITH, UNWIND and RETURN are enabled",
        )
        start = 4 if self.nearest(tree) else 0
        for i in range(start, len(tree)):
            clause = tree[i]
            if clause[0] == "UNWIND":
                self.unwind(clause)
            elif clause[0] == "MATCH":
                self.match(clause, tree[i + 1])
            elif clause[0] == "OPTIONAL":
                self.optional(clause)
            else:
                sql, columns = self.project(clause)
        if self.ctes:
            sql = "with " + ", ".join(self.ctes) + " " + sql
        return sql, columns
