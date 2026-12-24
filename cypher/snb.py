"""SNB read rules ported from E10 compilerM.sourceM (mask 127).
Shares the checked H parser. All writes and legacy runtime hooks are excluded."""

from collections import namedtuple

MASK = 127
V = namedtuple("V", "s t agg", defaults=["scalar", False])
types = {
    "Person": "p",
    "Comment": "comment64",
    "Post": "post",
    "Message": "snb.msg",
    "Tag": "tag",
    "TagClass": "tc",
    "Forum": "forum",
    "City": "place",
    "Country": "place",
    "Place": "place",
    "Company": "org",
    "University": "org",
    "Organisation": "org",
}
schema = {
    "KNOWS": (1, "Person", "Person"),
    "HAS_CREATOR": (2, "Message", "Person"),
    "REPLY_OF": (3, "Comment", "Message"),
    "IS_LOCATED_IN": (4, "PlaceOwner", "Place"),
    "CONTAINER_OF": (5, "Forum", "Post"),
    "HAS_MODERATOR": (6, "Forum", "Person"),
    "HAS_MEMBER": (7, "Forum", "Person"),
    "LIKES": (8, "Person", "Message"),
    "HAS_TAG": (9, "Tagged", "Tag"),
    "HAS_INTEREST": (10, "Person", "Tag"),
    "STUDY_AT": (11, "Person", "University"),
    "WORK_AT": (12, "Person", "Company"),
    "IS_PART_OF": (13, "Place", "Place"),
    "HAS_TYPE": (15, "Tag", "TagClass"),
    "IS_SUBCLASS_OF": (16, "TagClass", "TagClass"),
}
attrs = dict(
    id="id",
    firstName="fn",
    lastName="ln",
    birthday="birthday",
    gender="gender",
    locationIP="ip",
    browserUsed="browser",
    creationDate="ts",
    speaks="speaks",
    email="email",
    content="content",
    imageFile="image",
    length="length",
    language="lang",
    name="name",
    title="title",
    url="url",
)


def quote(s):
    return "'" + s.replace("'", "''") + "'"


def lit(v):
    if v is None:
        return "NULL"
    if isinstance(v, str):
        return quote(v)
    if type(v) in (int, float, bool):
        return str(v)
    raise ValueError("literal")


def kind(label, a):
    k = schema[label][0]
    return 14 if k == 4 and a in ("Company", "University", "Organisation") else k


def op_is_single(p):
    return getattr(p, "single_person", False)


class Plan:
    def __init__(self, native, params):
        self.native = native
        self.distinct_end = False
        self.par = params
        self.projections = {}
        self.hints = []
        self.seq = 0
        self.ctes = []
        self.vars = {}
        self.frm = []
        self.pred = []
        self.rels = []
        self.edges = []
        self.edge = "pgadj.expand_many('sfadj'," if native else "bt.expand("
        self.has = "snb.has_edge('sfadj'," if native else "bt.edge_exists("

    def fresh(self):
        self.seq += 1
        return "x" + str(self.seq)

    def prop(self, v, k):
        if (v.s, k) in self.projections:
            return self.projections[v.s, k]
        if isinstance(v.t, dict):
            t = v.t[k]
            return V(
                "("
                + v.s
                + "->>"
                + quote(k)
                + ")::"
                + ("bigint" if t in types or t == "number" else "text"),
                t,
                v.agg,
            )
        if v.t == "date" and k in ("month", "day", "year"):
            return V("extract(" + k + " from " + v.s + ")::int", "number")
        if (
            v.t == "rel"
            and v.s.endswith((".et1", ".et2"))
            and k in ("creationDate", "joinDate", "classYear", "workFrom")
        ):
            return V(v.s[:-4] + (".ts1" if v.s.endswith(".et1") else ".stamp"), "number")
        if v.s == "j79.company" and k == "name" and "jobs_f" in self.frm[1]:
            return V("jorg.name", "text")
        if v.s == "j79.et" and k == "workFrom" and "jobs_f" in self.frm[1]:
            return V("jwork.ts", "number")
        if v.s == "j79.person" and k in ("id", "firstName", "lastName") and "jobs_f" in self.frm[1]:
            return V("jperson." + attrs[k], "number" if k == "id" else "text")
        if v.t == "rel" and k in ("creationDate", "joinDate", "classYear", "workFrom"):
            return V("(select ts from e where ctid=" + v.s + ")", "number")
        col = attrs[k]
        if v.t == "Comment" and col == "image":
            return V("NULL::text", "text")
        if v.t == "Message" and col in ("ts", "id") and v.s.endswith(".dst"):
            existing = next(
                (
                    a
                    for a in self.frm
                    if a.startswith(
                        (
                            "lateral (select ts,id from snb.msg where v=" + v.s + " offset 0) ",
                            "lateral (select ts,id from (values(1)) dummy(n) left join snb.msg on v="
                            + v.s
                            + " offset 0) ",
                        )
                    )
                ),
                None,
            )
            if not existing:
                existing = next(
                    (
                        a
                        for a in self.frm
                        if a.startswith(
                            "lateral (select z.ts,z.id from (values(1)) dummy(n) left join lateral (select ts,id from public.vertex where ctid="
                            + v.s
                            + " and "
                        )
                    ),
                    None,
                )
            if existing:
                return V(existing.split()[-1] + "." + col, "number")
        expr = "(select " + col + " from " + types[v.t] + " where v=" + v.s + ")"
        if v.t == "Person" and v.s.endswith(".v") and "p " + v.s[:-2] in self.frm:
            expr = v.s[:-2] + "." + col
        if v.t == "Person" and v.s in getattr(self, "person_m", {}):
            expr = self.person_m[v.s] + "." + col
        if col in ("speaks", "email"):
            return V("string_to_array(" + expr + ",';')", ("array", "text"))
        return V(expr, "number" if col in ("id", "ts", "birthday", "length") else "text", v.agg)

    def scope(self):
        state = (self.frm, self.pred, self.vars, self.edges)
        self.vars = dict(self.vars)
        self.frm = []
        self.pred = []
        self.edges = []
        return state

    def pop(self, state):
        self.frm, self.pred, self.vars, self.edges = state

    def tail(self):
        return (" FROM " + ", ".join(self.frm) if self.frm else "") + (
            " WHERE " + " AND ".join("(" + x + ")" for x in self.pred) if self.pred else ""
        )

    def expr(self, e):
        op = e[0]
        E = self.expr
        if op == "v":
            return self.vars[e[1]]
        if op == "star":
            return V("*")
        if op == "lit":
            return V(lit(e[1]), "text" if isinstance(e[1], str) else "number")
        if op == "param":
            k = e[1]
            v = self.par[k]
            if isinstance(v, list):
                return V("($1->" + quote(k) + ")", "json")
            t = (
                "boolean"
                if type(v) == bool
                else "bigint"
                if type(v) == int
                else "float8"
                if type(v) == float
                else "text"
            )
            return V("(($1->>" + quote(k) + ")::" + t + ")", "text" if t == "text" else "number")
        if op == "prop":
            return self.prop(E(e[1]), e[2])
        if op == "op":
            # Person.id is NOT NULL UNIQUE on the heap. Compare identity instead
            # of fetching two attributes for every row of a path comprehension.
            if e[1] in ("=", "<>") and all(x[0] == "prop" and x[2] == "id" for x in e[2:4]):
                x, y = [E(a[1]) for a in e[2:4]]
                if x.t == y.t == "Person":
                    return V("(" + x.s + e[1] + y.s + ")", "bool")
            a, b = E(e[2]), E(e[3])
            fn = e[1]
            if fn == "XOR":
                fn = "<>"
            if fn == "IN" and b.s == "jsonb_build_array()":
                return V("false", "bool")
            if fn == "IN":
                return V("(" + a.s + "=ANY(" + b.s + "))", "bool", a.agg or b.agg)
            if fn == "+" and a.t == b.t == "text":
                fn = "||"
            return V(
                "(" + a.s + " " + fn + " " + b.s + ")",
                a.t if fn in ("+", "-", "*", "/", "%", "||") else "bool",
                a.agg or b.agg,
            )
        if op == "not":
            return V("(NOT " + E(e[1]).s + ")", "bool")
        if op == "isnull":
            return V("(" + E(e[1]).s + " IS " + ("NOT " if e[2] else "") + "NULL)", "bool")
        if op == "case":
            parts = ["CASE", E(e[1]).s if e[1] else ""]
            for c, r in e[2]:
                v = E(r)
                parts += ["WHEN", E(c).s, "THEN", v.s]
            el = E(e[3])
            return V("(" + " ".join(parts + ["ELSE", el.s, "END"]) + ")", el.t)
        if op == "map":
            q = {k: E(v) for k, v in e[1].items()}
            return V(
                "jsonb_build_object(" + ",".join(quote(k) + "," + v.s for k, v in q.items()) + ")",
                {k: v.t for k, v in q.items()},
            )
        if op == "list":
            vs = [E(x) for x in e[1]]
            vals = ",".join(x.s for x in vs)
            if vs and all(x.s == "NULL" for x in vs):
                return V("ARRAY[" + vals + "]::boolean[]", ("array", "bool"))
            if not vs or any(x.t != vs[0].t for x in vs):
                return V("jsonb_build_array(" + vals + ")", "json")
            return V("ARRAY[" + vals + "]", ("array", vs[0].t))
        if op == "idx":
            a = E(e[1])
            i = E(e[2])
            return V(
                "("
                + a.s
                + ")[case when "
                + i.s
                + "<0 then cardinality("
                + a.s
                + ")+1+"
                + i.s
                + " else 1+"
                + i.s
                + " end]",
                a.t[1],
            )
        if op in ("exists", "lcomp", "pcomp"):
            state = self.scope()
            if op == "lcomp":
                src = E(e[2])
                al = self.fresh()
                self.frm.append("unnest(" + src.s + ") " + al + "(n)")
                self.vars[e[1]] = V(al + ".n", src.t[1])
                cond = e[3]
                res = e[4]
            else:
                cond = e[2] if op == "pcomp" else None
                res = e[3] if op == "pcomp" else None
                if cond and cond[0] == "op" and cond[1] == "OR":
                    # Restrict a pattern-comprehension seed if both arms bind its id.
                    arms = [a[2] if a[:2] == ("op", "AND") else a for a in cond[2:]]
                    var = e[1][2][0][0]
                    if var and all(
                        a[:2] == ("op", "=")
                        and a[2] == ("prop", ("v", var), "id")
                        and a[3][0] == "prop"
                        and a[3][2] == "id"
                        and a[3][1][0] == "fn"
                        and a[3][1][1] in ("startnode", "endnode")
                        for a in arms
                    ):
                        vals = [E(a[3][1]) for a in arms]
                        al = self.fresh()
                        self.frm.append(
                            "(select distinct unnest(ARRAY["
                            + ",".join(x.s for x in vals)
                            + "]) as n) "
                            + al
                        )
                        self.vars[var] = V(al + ".n", vals[0].t)
                path = e[1][2]
                if (
                    op == "exists"
                    and len(path) == 3
                    and path[0][0] in self.vars
                    and path[2][0] in self.vars
                    and not any(x[2] or x[1] for x in [path[0], path[2]])
                    and len(path[1][0][1]) == 1
                    and not any(path[1][0][2:])
                ):
                    a, b = self.vars[path[0][0]], self.vars[path[2][0]]
                    result = V(
                        self.has
                        + a.s
                        + ","
                        + str(kind(path[1][0][1][0], a.t))
                        + ","
                        + quote(path[1][1])
                        + ","
                        + b.s
                        + ")",
                        "bool",
                    )
                    self.pop(state)
                    return result
                if (
                    op == "exists"
                    and len(path) == 5
                    and path[0][0] in self.vars
                    and path[4][0] in self.vars
                    and path[2] == (None, [], {}, None)
                    and bare(path[0])
                    and bare(path[4])
                    and simple(path[1], "HAS_TAG", "OUT")
                    and simple(path[3], "HAS_INTEREST", "IN")
                ):
                    x, y = self.vars[path[0][0]], self.vars[path[4][0]]
                    q = (
                        "exists(select 1 from "
                        + self.edge
                        + "array["
                        + x.s
                        + "],9,'OUT') z where z.dst=any(array(select dst from "
                        + self.edge
                        + "array["
                        + y.s
                        + "],10,'OUT'))))"
                    )
                    self.pop(state)
                    return V(q, "bool")
                self.matchpath(e[1])
            if cond:
                self.pred.append(E(cond).s)
            item = E(res) if res else V("1")
            q = ("EXISTS" if op == "exists" else "ARRAY") + "(SELECT " + item.s + self.tail() + ")"
            self.pop(state)
            return V(q, "bool" if op == "exists" else ("array", item.t))
        if op == "predicate":
            _, f, name, src, where = e
            arr = E(src)
            if arr.s == "NULL":
                return V("NULL::boolean", "bool")
            al = self.fresh()
            state = self.scope()
            self.vars[name] = V(al + ".it", arr.t[1] if isinstance(arr.t, tuple) else "json")
            q = E(where).s
            self.pop(state)
            if arr.t == "json" and arr.s == "jsonb_build_array()":
                return V(str(f in ("all", "none")), "bool")
            t = "count(*) filter(where pred)"
            n = "count(*) filter(where pred is null)"
            test = {
                "all": "when count(*) filter(where not pred)>0 then false",
                "any": "when " + t + ">0 then true",
                "none": "when " + t + ">0 then false",
                "single": "when " + t + ">1 then false",
            }[f]
            default = "(" + t + "=1)" if f == "single" else str(f in ("all", "none"))
            return V(
                "(select case "
                + test
                + " when "
                + n
                + ">0 then null else "
                + default
                + " end from (select ("
                + q
                + ")::boolean pred from unnest("
                + arr.s
                + ") "
                + al
                + "(it)) preds)",
                "bool",
            )
        if op == "reduce":
            if e[5] != ("op", "+", ("v", e[1]), ("v", e[3])):
                raise ValueError("unsupported reduction")
            return V(
                "(" + E(e[2]).s + "+coalesce((select sum(elem) from unnest(" + E(e[4]).s + ") u(elem)),0))",
                "number",
            )
        if op == "fn":
            _, f, d, args = e
            vs = [E(a) for a in args]
            v = vs[0] if vs else V("")
            arg = ",".join(x.s for x in vs)
            agg = any(x.agg for x in vs)
            if f in ("count", "min", "max", "avg", "sum", "collect"):
                base = ("DISTINCT " if d else "") + arg
                if f == "collect" and v.t == "path":
                    return V("jsonb_agg(" + arg + ") filter(where " + arg + " is not null)", "paths", True)
                if f == "collect":
                    return V(
                        "array_agg("
                        + base
                        + (" ORDER BY " + self.ord if self.ord and not d else "")
                        + ") filter(where "
                        + arg
                        + " is not null)",
                        ("array", v.t),
                        True,
                    )
                return V(f + "(" + base + ")", "number", True)
            if f == "head":
                return V("(" + arg + ")[1]", v.t[1], agg)
            if f == "datetime" and (not isinstance(v.t, dict) or "epochMillis" not in v.t):
                raise ValueError("datetime requires epochMillis")
            if f == "range" and len(vs) in [2, 3]:
                return V("array(select generate_series(" + arg + "))", ("array", "number"))
            if f == "tostring":
                return V("(" + arg + ")::text", "text", agg)
            if f == "last":
                return V("(" + arg + ")[cardinality(" + arg + ")]", v.t[1], agg)
            if f == "tail":
                return V("(" + arg + ")[2:]", v.t, agg)
            if f == "datetime":
                return V("to_timestamp((" + arg + "->>'epochMillis')::float8/1000)", "date")
            if f == "length" and v.t == "path":
                return V("(cardinality(" + arg + ")-1)", "number")
            if f == "length" and v.t == "distance":
                return V(arg, "number")
            if f == "nodes":
                return V(arg, ("array", "Person"))
            if f == "relationships":
                return V(
                    "array(select jsonb_build_array(("
                    + arg
                    + ")[i],("
                    + arg
                    + ")[i+1]) from generate_series(1,cardinality("
                    + arg
                    + ")-1)i)",
                    ("array", "pair"),
                )
            if f in ("startnode", "endnode") and v.t == "pair":
                return V("(" + arg + "->>" + str(int(f == "endnode")) + ")::bigint", "Person")
            if f == "size":
                if v.t == "text":
                    return V("length(" + arg + ")", "number", agg)
                if v.t == "json":
                    return V("jsonb_array_length(" + arg + ")", "number", agg)
                return V("coalesce(cardinality(" + arg + "),0)", "number", agg)
            if f == "tointeger":
                return V("trunc((" + arg + ")::numeric)::bigint", "number", agg)
            if f == "tofloat":
                return V("(" + arg + ")::float8", "number", agg)
            if f in (
                "coalesce",
                "abs",
                "floor",
                "ceil",
                "sqrt",
                "round",
                "sign",
                "sin",
                "cos",
                "exp",
                "lower",
                "upper",
                "reverse",
                "trim",
                "length",
                "replace",
                "left",
                "right",
                "pi",
                "tolower",
                "toupper",
            ):
                return V({"tolower": "lower", "toupper": "upper"}.get(f, f) + "(" + arg + ")", v.t, agg)
            raise ValueError("unsupported function " + f)
        raise ValueError(op)

    def bind(self, node, infer=None, src=None):
        n, labels, props, _ = node
        existing = self.vars.get(n)
        label = labels[0] if labels else existing.t if existing else infer
        if not label:
            raise ValueError("untyped seed")
        if not src and not existing:
            alias = self.fresh()
            self.frm.append(types[label] + " " + alias)
            src = alias + ".v"
        if existing and src:
            self.pred.append(existing.s + "=" + src)
        v = existing or V(src, label)
        if src and infer and labels and label != infer:
            self.pred.append("exists(select from " + types[label] + " where v=" + src + ")")
        if n:
            self.vars[n] = v
        if label in ("City", "Country", "Company", "University"):
            self.pred.append(
                "(select labels from " + types[label] + " where v=" + v.s + ")=" + quote(label.lower())
            )
        for k, e in props.items():
            if src and not infer and not existing and k in attrs:
                l = alias + "." + attrs[k]
            else:
                l = self.prop(v, k).s
            self.pred.append(l + "=" + self.expr(e).s)
        return v

    def matchpath(self, path):
        var, fn, chain = path
        if len(chain) > 1 and not fn:
            # Prefer a bound or selective endpoint. Preserve orientation of each edge.
            def priority(node):
                return 3 if node[0] in self.vars else 2 if "id" in node[2] else 1 if node[2] else 0

            if priority(chain[-1]) > priority(chain[0]):
                chain = chain[::-1]
                for i in range(1, len(chain), 2):
                    r, d = chain[i]
                    chain[i] = (r, dict(OUT="IN", IN="OUT", BOTH="BOTH")[d])
        a = self.bind(chain[0])
        for i in range(1, len(chain), 2):
            (rel, rels, pr, rng), d = chain[i]
            node = chain[i + 1]
            if not rels or pr:
                raise ValueError("expected typed traversal")
            key = rels[0]
            k = kind(key, a.t)
            target = schema[key][1 if d == "IN" else 2]
            if rels == ["HAS_TYPE", "IS_SUBCLASS_OF"]:
                target = "TagClass"
            if fn:
                if k != 1 or d != "BOTH" or len(chain) != 3:
                    raise ValueError("shortest path type")
                b = self.bind(node)
                al = self.fresh()
                lo, hi = rng or (1, None)
                if fn == "allshortestpaths":
                    self.frm.append(
                        ("lateral snb.allpaths2(" if self.native and MASK & 2 else "lateral snb.allpaths(")
                        + a.s
                        + ","
                        + b.s
                        + ") "
                        + al
                        + "(route)"
                    )
                    value = V(al + ".route", "path")
                    dist = "(cardinality(" + value.s + ")-1)"
                else:
                    expr = (
                        "snb.distance('sfadj'," + a.s + "," + b.s + ")"
                        if self.native
                        else "snb.distance(" + a.s + "," + b.s + ")"
                    )
                    self.frm.append("lateral (select " + expr + " d offset 0) " + al)
                    dist = al + ".d"
                    value = V(dist, "distance")
                self.pred.append(dist + ">=" + str(lo))
                if hi is not None:
                    self.pred.append(dist + "<=" + str(hi))
                self.vars[var] = value
                continue
            al = self.fresh()

            def expand(seed, key=k):
                access = (
                    "snb.links('sfadj',"
                    if self.native and MASK & 4 and getattr(self, "distinct_end", False) and not rel
                    else self.edge
                )
                return access + "array[" + seed + "]::bigint[]," + str(key) + "," + quote(d) + ")"

            if rng:
                if rel:
                    raise ValueError("named variable relationship")
                lo, hi = rng
                if hi is not None and hi < lo:
                    raise ValueError("bounds")
                if key == "KNOWS" and lo == 1 and hi and hi <= 8 and self.distinct_end:
                    prefix = "snb.reach(" if self.native else "bt.reach("
                    if self.native and 1 <= hi <= 3 and a.t == "Person":
                        prefix = "pgadj.reach('sfadj',"
                    call = (
                        prefix
                        + "array["
                        + a.s
                        + "]::bigint[],1,"
                        + str(["OUT", "IN", "BOTH"].index(d))
                        + ","
                        + str(hi)
                        + (
                            "," + ",".join(map(str, self.hints))
                            if self.hints and prefix.startswith("pgadj.")
                            else ""
                        )
                        + ")"
                    )
                    if (
                        len(chain) == 5
                        and i == 1
                        and simple(chain[3], "IS_LOCATED_IN", "OUT")
                        and bare(chain[4])
                        and bare(chain[2])
                    ):
                        self.frm.append(
                            "lateral snb.links('sfadj',array(select * from " + call + "),4,'OUT') " + al
                        )
                        self.bind(node, target, al + ".src")
                        self.bind(chain[4], "Place", al + ".dst")
                        return
                    self.frm.append("lateral " + call + " " + al + "(dst)")
                elif key == "REPLY_OF" and rng == (0, None) and d == "OUT" and node[1] == ["Post"]:
                    root = "snb.root('sfadj'," if self.native else "bt.root("
                    self.frm.append("lateral (select " + root + a.s + ") dst offset 0) " + al)
                else:
                    cond = "" if hi is None else " AND depth<" + str(hi)
                    unions = " union all ".join(
                        "select dst,eid from " + expand("walk.node", kind(t, a.t)) for t in rels
                    )
                    self.frm.append(
                        "lateral (with recursive walk(node,used,depth) as (select "
                        + a.s
                        + ",array[]::bigint[],0 union all select x.dst,walk.used||x.eid,depth+1 from walk cross join lateral ("
                        + unions
                        + ") x where not (x.eid=any(walk.used))"
                        + cond
                        + ") select node dst from walk where depth>="
                        + str(lo)
                        + ") "
                        + al
                    )
                    if lo == 0:
                        target = "any"
            else:
                if len(rels) > 1:
                    raise ValueError("multiple types")
                # Preserve alias identity, the edge id and optional edge property.
                if (
                    self.native
                    and key == "KNOWS"
                    and a.t == "Person"
                    and not self.distinct_end
                    and rel
                    and op_is_single(self)
                ):
                    self.frm.append(
                        "lateral pgadj.expand_project('sfadj',array["
                        + a.s
                        + "],"
                        + quote(d)
                        + ",array[1],"
                        + str(bool(rel))
                        + ",'id','fn','ln') "
                        + al
                        + "(src,dst,eid,k,et,external_id,first_name,last_name)"
                    )
                    for prop, col, typ in [
                        ("id", "external_id", "number"),
                        ("firstName", "first_name", "text"),
                        ("lastName", "last_name", "text"),
                    ]:
                        self.projections[al + ".dst", prop] = V(al + "." + col, typ)
                    if rel:
                        self.projections[al + ".et", "creationDate"] = V(al + ".et", "number")
                else:
                    self.frm.append("lateral " + expand(a.s) + " " + al)
                for other, old in self.edges:
                    if k == other:
                        self.pred.append(al + ".eid<>" + old + ".eid")
                self.edges.append((k, al))
                if rel:
                    self.vars[rel] = V(al + ".et", "rel")
            a = self.bind(node, target, al + ".dst")

    def matching(self, op, paths, where):
        if op == "OPTIONAL":
            st = self.scope()
        self.edges = []
        for p in paths:
            self.matchpath(p)
        if where:

            def filters(t):
                if t[:2] == ("op", "AND"):
                    yield from filters(t[2])
                    yield from filters(t[3])
                elif t[0] == "op" and t[1] in ("<", ">", "<=", ">=", "="):
                    for arg in t[2:]:
                        if arg[0] == "prop" and arg[2] == "creationDate" and arg[1][0] == "v":
                            yield arg[1][1]

            for n in sorted(set(filters(where))):
                v = self.vars[n]
                if v.t == "Message" and v.s.endswith(".dst"):
                    self.frm.append(
                        "lateral (select ts,id from snb.msg where v=" + v.s + " offset 0) " + self.fresh()
                    )
            self.pred.append(self.expr(where).s)
        if op == "OPTIONAL":
            new = {n: v for n, v in self.vars.items() if n not in st[2]}
            a = self.fresh()
            sel = []
            added = {}
            for n, v in new.items():
                col = self.fresh()
                sel.append(v.s + " " + col)
                added[n] = V(a + "." + col, v.t)
            q = "(select " + (",".join(sel) or "1") + self.tail() + " offset 0)"
            self.pop(st)
            # One lateral source preserves the optional null row for an empty match.
            self.frm.append(
                "lateral (select o.* from (select 1) dummy left join lateral " + q + " o on true) " + a
            )
            self.vars.update(added)

    def build(self, clauses):
        self.single_person = (
            len(clauses) == 2
            and clauses[0][0] == "MATCH"
            and len(clauses[0][1]) == 1
            and len(clauses[0][1][0][2]) == 3
            and clauses[1][0] == "RETURN"
        )
        if self.native:
            narrow = point_f(self, clauses)
            if narrow:
                return narrow
        skipto = 0
        self.ord = ""
        if self.native:
            fused = factor_m(self, clauses) or count3(self, clauses)
            if fused:
                return fused
            skipto = (
                3
                if MASK & 1 and latest2(self, clauses)
                else start79(self, clauses) or batch_prefix(self, clauses)
            )
        for pos, item in enumerate(clauses):
            if pos < skipto:
                continue
            prev = clauses[pos - 1] if pos else None
            if taxonomy_rule(self, clauses[pos:]):
                skipto = pos + 2
                continue
            if group_rule(self, prev, clauses[pos:]):
                skipto = pos + 4
                continue
            if top_rule(self, clauses[pos:]):
                continue
            if fan_i(self, prev, clauses[pos:]) or seed_rule(self, prev, clauses[pos:]):
                skipto = pos + 2
                continue
            if anchored_g(self, item):
                continue
            if country_rule(self, prev, item):
                continue
            op = item[0]
            self.distinct_end = False
            if op in ("MATCH", "OPTIONAL"):
                # A 1..2 walk can use unique reachability only when path multiplicity
                # and the starting node are explicitly removed by the query.
                if pos + 1 < len(clauses) and item[2]:
                    nex = clauses[pos + 1]
                    if nex[0] in ("WITH", "RETURN") and (
                        nex[2] or any(x[0] == "fn" and x[1] == "collect" and x[2] for x, _ in nex[1])
                    ):
                        for _, _, path in item[1]:
                            if len(path) < 3:
                                continue
                            s, t = path[0][0], path[2][0]
                            if not s or not t:
                                continue
                            p = item[2]
                            test = p[2] if p[:2] == ("op", "AND") else p
                            if any(
                                test
                                in [
                                    ("not", ("op", "=", ("v", x), ("v", y))),
                                    ("op", "<>", ("v", x), ("v", y)),
                                ]
                                for x, y in [(s, t), (t, s)]
                            ):
                                self.distinct_end = (
                                    len(path) == 3
                                    and len(item[1]) == 1
                                    and not path[1][0][0]
                                    or (self.native and safe_tail79(item, nex, path))
                                )
                if not chain_k(self, op, item[1], item[2]):
                    self.matching(*item)
            elif op == "UNWIND":
                src = self.expr(item[1])
                a = self.fresh()
                if src.t == "paths":
                    self.frm.append("jsonb_array_elements(" + src.s + ") " + a + "(val)")
                    self.vars[item[2]] = V(
                        "ARRAY(select jsonb_array_elements_text(" + a + ".val)::bigint)", "path"
                    )
                elif src.t == "json":
                    self.frm.append("jsonb_array_elements(" + src.s + ") " + a + "(val)")
                    self.vars[item[2]] = V(a + ".val", "json")
                else:
                    self.frm.append("unnest(" + src.s + ") " + a + "(val)")
                    self.vars[item[2]] = V(a + ".val", src.t[1])
            elif op in ("WITH", "RETURN"):
                _, items, distinct, order, skip, lim, cond = item
                project_k(self, items, op, order, lim)
                self.person_m = {}
                person_m(self, items, op)
                cols = factor_columns(self, items)
                group = (
                    [str(i + 1) for i, (v, n) in enumerate(cols) if not v.agg]
                    if any(v.agg for v, n in cols)
                    else []
                )
                prev = self.vars
                self.vars = {**prev, **{n: v for v, n in cols if n}}
                sort = [self.expr(x).s + " " + d for x, d in order]
                q = (
                    "SELECT "
                    + ("DISTINCT " if distinct else "")
                    + ",".join(v.s + " AS c" + str(i) for i, (v, n) in enumerate(cols))
                    + self.tail()
                )
                if group:
                    q += " GROUP BY " + ",".join(group)
                if sort:
                    q += " ORDER BY " + ",".join(sort)
                if lim:
                    q += " LIMIT " + self.expr(lim).s
                if skip:
                    q += " OFFSET " + self.expr(skip).s
                if op == "RETURN":
                    q = ("WITH " + ",".join(self.ctes) + " " if self.ctes else "") + q
                    if pos + 1 < len(clauses):
                        u = clauses[pos + 1]
                        if u[0] != "UNION":
                            raise ValueError("extra clause after RETURN")
                        q = (
                            "("
                            + q
                            + ") UNION "
                            + ("ALL " if u[1] else "")
                            + "("
                            + Plan(self.native, self.par).build(u[2])
                            + ")"
                        )
                    return q
                al = self.fresh()
                self.ord = ""
                if sort:
                    q = "select projected.*,row_number() over () as input_pos from (" + q + ") projected"
                    self.ord = al + ".input_pos"
                self.ctes.append(al + " AS MATERIALIZED (" + q + ")")
                self.frm = [al]
                self.pred = []
                self.vars = {n: V(al + ".c" + str(i), v.t) for i, (v, n) in enumerate(cols) if n}
                if cond:
                    self.pred.append(self.expr(cond).s)
            else:
                raise ValueError("unsupported clause " + op)
        raise ValueError("RETURN required")


"""Local algebra rules for the typed SNB graph. Checked AST input only."""


def simple(edge, label, direction):
    (n, l, props, r), d = edge
    return not n and l == [label] and not props and not r and d == direction


def bare(v):
    return not any(v[1:])


def resolve(expr, items):
    if expr[0] == "v":
        return next((x for x, n in items if n == expr[1]), expr)
    if expr[0] == "fn" and expr[1] == "tointeger":
        return resolve(expr[3][0], items)
    return expr


def top_rule(plan, rest):
    # Fuse ORDER BY timestamp DESC, id ASC + LIMIT into an attribute access path
    # if only the author and message survive. Caller provides the root relation.
    if len(rest) != 2 or rest[0][0] != "MATCH" or rest[1][0] != "RETURN":
        return False
    (_, paths, test), (_, items, distinct, order, skip, lim, where) = rest
    if (
        distinct
        or skip
        or where
        or not lim
        or lim[0] != "lit"
        or type(lim[1]) != int
        or not 1 <= lim[1] <= 1000
    ):
        return False
    if (
        len(paths) != 1
        or not test
        or test[0] != "op"
        or test[1] not in ("<", "<=")
        or test[3][0] not in ("param", "lit")
    ):
        return False
    var, fn, path = paths[0]
    if var or fn or len(path) < 3 or not simple(path[-2], "HAS_CREATOR", "IN"):
        return False
    who = path[-3][0]
    msg = path[-1][0]
    if not who or not msg or msg in plan.vars or path[-1][1:] != (["Message"], {}, None):
        return False
    stamp = ("prop", ("v", msg), "creationDate")
    mid = ("prop", ("v", msg), "id")
    if test[2] != stamp or [(resolve(e, items), d) for e, d in order] != [(stamp, "DESC"), (mid, "ASC")]:
        return False
    if any(x[0] not in ("prop", "fn") or x[0] == "fn" and x[1] != "coalesce" for x, _ in items):
        return False
    plan.matchpath((None, None, path[:-2]))
    seeds = "array(select " + plan.vars[who].s + plan.tail() + ")"
    cap = plan.expr(lim).s
    bound = plan.expr(test[3]).s
    if plan.native:
        q = (
            "select dst v,who from snb.recent('sfadj',"
            + seeds
            + ","
            + bound
            + ","
            + str(test[1] == "<=")
            + ","
            + cap
            + ")"
        )
    else:
        q = (
            "select v,(select d from e where k=2 and s=z.v) who from m z where z.ts"
            + test[1]
            + bound
            + " and (select d from e where k=2 and s=z.v)=any("
            + seeds
            + ") order by z.ts desc,z.id limit "
            + cap
        )
    a = plan.fresh()
    plan.ctes.append(a + " as materialized (" + q + ")")
    plan.frm = [a]
    plan.pred = []
    plan.vars = {who: V(a + ".who", "Person"), msg: V(a + ".v", "Message")}
    return True


def seed_rule(plan, prev, rest):
    if not prev or prev[0] != "WITH" or rest[0][0] != "UNWIND" or len(rest) < 2 or rest[1][0] != "MATCH":
        return False
    _, expr, bound = rest[0]
    _, paths, where = rest[1]
    if expr[0] != "v" or not any(n == expr[1] and x[:3] == ("fn", "collect", True) for x, n in prev[1]):
        return False
    # A unique UNWIND can become a semi-join. Start from the indexed
    # endpoint of a different arm instead of expanding the entire collection.
    if len(paths) < 2 or any(v or fn or len(p) != 3 for v, fn, p in paths[:2]):
        return False
    first, second = [p for v, fn, p in paths[:2]]
    if (
        first[0][0] != bound
        or not bare(first[0])
        or not first[2][0]
        or first[2][0] != second[0][0]
        or not bare(second[0])
    ):
        return False
    if (
        not simple(first[1], "HAS_CREATOR", "IN")
        or not simple(second[1], "HAS_TAG", "OUT")
        or second[2][1] != ["Tag"]
        or "id" not in second[2][2]
    ):
        return False
    src = plan.expr(expr).s
    plan.edges = []
    plan.matchpath((None, None, [first[2], second[1], second[2]]))
    plan.matchpath((None, None, [second[0], (first[1][0], "OUT"), first[0]]))
    plan.pred.append(plan.vars[bound].s + "=ANY(" + src + ")")
    for path in paths[2:]:
        plan.matchpath(path)
    if where:
        plan.pred.append(plan.expr(where).s)
    return True


def country_rule(plan, prev, item):
    if not prev or prev[0] != "WITH" or not prev[2] or item[0] != "MATCH" or len(item[1]) != 2:
        return False
    (_, f, p), (_, g, q) = item[1]
    cond = item[2]
    if f or g or len(p) != 3 or len(q) != 3 or not all(bare(x) for x in [p[0], p[2], q[0], q[2]]):
        return False
    if (
        not simple(p[1], "HAS_CREATOR", "IN")
        or not simple(q[1], "IS_LOCATED_IN", "OUT")
        or p[2][0] != q[0][0]
    ):
        return False
    if (
        not cond
        or cond[:2] != ("op", "AND")
        or cond[3][:2] != ("op", "IN")
        or cond[3][2] != ("v", q[2][0])
        or cond[3][3][0] != "list"
    ):
        return False
    a, b, c = p[0][0], p[2][0], q[2][0]
    keys = [z[1] for z in cond[3][3][1] if z[0] == "v"]
    if (
        len(keys) != 2
        or set(plan.vars) != {a, *keys}
        or len(set(keys)) != 2
        or not all(plan.vars[x].t == "Country" for x in keys)
    ):
        return False
    # Group many candidate people by the permitted location pair. Reverse
    # expand each location once, then hash-join to the unique input.
    l, r = keys
    left, right = plan.vars[l].s, plan.vars[r].s
    old = plan.frm[0]
    group = plan.fresh()
    plan.ctes.append(
        group + " as materialized (select distinct " + left + " a," + right + " b from " + old + ")"
    )
    fast2 = plan.native and MASK & 4
    access2 = "snb.links('sfadj'," if fast2 else plan.edge
    hits = plan.fresh()
    exp = access2 + "array(select distinct unnest(array[g.a,g.b])),4,'IN')"
    reports = (
        "select g.a,g.b,x.src loc,x.dst msg,y.dst person from "
        + group
        + " g cross join lateral "
        + exp
        + " x join m on m.v=x.dst cross join lateral "
        + plan.edge
        + "array[x.dst],2,'OUT') y"
    )
    plan.vars[b] = V("x.dst", "Message")
    plan.vars[c] = V("x.src", "Country")

    def checks(t):
        if t[:2] == ("op", "AND"):
            return checks(t[2]) + checks(t[3])
        if (
            t[0] == "op"
            and t[1] in ("<", ">", ">=", "<=")
            and ("prop", ("v", b), "creationDate") in t[2:]
            and any(x[0] == "param" for x in t[2:])
        ):
            return [plan.expr(t).s.replace("(select ts from snb.msg where v=x.dst)", "m.ts")]
        return []

    tests = checks(cond[2])
    if fast2 and tests:
        selected = plan.fresh()
        # Read the bound message timestamp from NODE when certified by the VM.
        projected = "pgadj.expand_project('sfadj',array(select distinct unnest(array[g.a,g.b])),'IN',array[4],false,'ts')"
        filtered = (
            "select g.a,g.b,m.source_vid loc,m.neighbor msg,m.vertex_value stamp2 from "
            + group
            + " g cross join lateral "
            + projected
            + " m where "
            + " and ".join(t.replace("m.ts", "m.vertex_value") for t in tests)
        )
        plan.ctes.append(selected + " as materialized (" + filtered + ")")
        reports = (
            "select r.*,y.dst person from "
            + selected
            + " r join snb.links('sfadj',array(select distinct msg from "
            + selected
            + "),2,'OUT') y on r.msg=y.src"
        )
        tests = []
    elif fast2:
        reports = reports.replace(plan.edge, access2)
    plan.ctes.append(
        hits + " as materialized (" + reports + (" where " + " and ".join(tests) if tests else "") + ")"
    )
    plan.frm.append(hits)
    plan.pred.extend(
        [left + "=" + hits + ".a", right + "=" + hits + ".b", plan.vars[a].s + "=" + hits + ".person"]
    )
    plan.vars[b] = V(hits + ".msg", "Message")
    plan.vars[c] = V(hits + ".loc", "Country")
    predicate = plan.expr(cond).s
    if fast2 and "selected" in locals():
        predicate = predicate.replace("(select ts from snb.msg where v=" + hits + ".msg)", hits + ".stamp2")
    plan.pred.append(predicate)
    return True


def group_rule(p, prev, rest):
    if len(rest) < 4 or not prev or prev[0] != "WITH" or not prev[2] or len(p.vars) != 1 or prev[6]:
        return False
    a, b, c, d = rest[:4]
    if (
        [x[0] for x in (a, b, c, d)] != ["MATCH", "WITH", "OPTIONAL", "WITH"]
        or len(a[1]) != 1
        or len(c[1]) != 1
    ):
        return False
    path = a[1][0][2]
    opt = c[1][0][2]
    if len(path) != 3 or len(opt) != 5 or not all(bare(v) for v in (path[0], path[2], *opt[::2])):
        return False
    r = path[1][0][0]
    who = path[0][0]
    grp = path[2][0]
    post = opt[2][0]
    if path[1] != ((r, ["HAS_MEMBER"], {}, None), "IN") or not who in p.vars or not r:
        return False
    if not a[2] or a[2][:3] != ("op", ">", ("prop", ("v", r), "joinDate")) or a[2][3][0] != "param":
        return False
    if len(b[1]) != 2 or len(d[1]) != 2 or any(b[2:]) or any(d[2:]):
        return False
    members = b[1][1][1]
    cnt = d[1][1][1]
    if b[1] != [(("v", grp), grp), (("fn", "collect", False, [("v", who)]), members)]:
        return False
    if (
        not simple(opt[1], "HAS_CREATOR", "IN")
        or not simple(opt[3], "CONTAINER_OF", "IN")
        or opt[4][0] != grp
    ):
        return False
    if c[2] != ("op", "IN", ("v", opt[0][0]), ("v", members)) or d[1] != [
        (("v", grp), grp),
        (("fn", "count", False, [("v", post)]), cnt),
    ]:
        return False
    cutoff = p.expr(a[2][3]).s
    seeds = "select " + p.vars[who].s + p.tail()
    if p.native:
        sql = "select * from snb.grouped(array(" + seeds + ")," + cutoff + ")"
    else:
        sql = (
            """with members as materialized (
 select distinct s grp,d who from e where k=7 and member_ts>"""
            + cutoff
            + " and d in ("
            + seeds
            + """)),
 active as materialized (select distinct grp from members),
 authors as (select g.grp,a.d who,count(*) n from active g
 join e t on t.s=g.grp and t.k=5 join e a on a.s=t.d and a.k=2 group by g.grp,a.d)
 select m.grp,coalesce(sum(a.n),0)::bigint n from members m
 left join authors a using(grp,who) group by m.grp"""
        )
    if p.native and MASK & 8:
        sql = ranked2(sql, rest, grp, cnt)
    x = p.fresh()
    p.ctes.append(x + " as materialized (" + sql + ")")
    p.frm = [x]
    p.vars = {grp: V(x + ".grp", "Forum"), cnt: V(x + ".n", "number")}
    p.pred = []
    p.edges = []
    return True


def taxonomy_rule(p, rest):
    if p.frm or len(rest) < 3 or rest[0][0] != "MATCH" or rest[1][0] != "WITH" or len(rest[0][1]) != 1:
        return False
    a, b, c = rest[:3]
    u, f, path = a[1][0]
    if (
        u
        or f
        or len(path) != 3
        or path[1] != ((None, ["HAS_TYPE", "IS_SUBCLASS_OF"], {}, (0, None)), "OUT")
    ):
        return False
    t = path[0][0]
    cl = path[2][0]
    if (
        path[0][1:] != (["Tag"], {}, None)
        or path[2][1:] != (["TagClass"], {}, None)
        or not a[2]
        or a[2][:2] != ("op", "OR")
    ):
        return False
    val = a[2][2][3] if a[2][2][0] == "op" else None
    if (
        not val
        or val[0] != "param"
        or a[2][2:] != tuple(("op", "=", ("prop", ("v", n), "name"), val) for n in [t, cl])
    ):
        return False
    if len(b[1]) != 1 or b[1][0][0] != ("fn", "collect", False, [("prop", ("v", t), "id")]) or any(b[2:]):
        return False
    # The successor tests set membership only. The tag hierarchy is acyclic.
    col = b[1][0][1]
    if c[0] != "MATCH" or not c[2] or c[2][:2] != ("op", "IN") or c[2][3] != ("v", col):
        return False
    arg = p.expr(val).s
    name = p.fresh()
    sql = (
        """with recursive ancestors(v) as (select v from tc where name="""
        + arg
        + """
 union select dst from ancestors a cross join lateral """
        + p.edge
        + """array[a.v],16,'IN')),
 chosen as (select dst from """
        + p.edge
        + """array(select v from ancestors),15,'IN'))
 select array(select id from tag where v in (select dst from chosen) or name="""
        + arg
        + """) as ids"""
    )
    p.ctes.append(name + " as materialized (" + sql + ")")
    p.frm = [name]
    p.vars = {col: V(name + ".ids", ("array", "number"))}
    return True


# AST-driven write interpreter. Everything runs inside the caller's transaction.
def pairwise(expr):
    if expr[0] != "lcomp" or expr[2][0] != "v" or expr[3] != None:
        return None
    _, edge, seq, _, red = expr
    if (
        red[0] != "reduce"
        or red[2] != ("lit", 0)
        or red[4][0] != "pcomp"
        or red[5] != ("op", "+", ("v", red[1]), ("v", red[3]))
    ):
        return None
    _, (var, fn, path), test, val = red[4]
    if var or fn or len(path) != 7 or val[0] != "lit" or type(val[1]) not in (int, float):
        return None
    if not all(
        simple(x, t, d)
        for x, t, d in zip(path[1::2], ["HAS_CREATOR", "REPLY_OF", "HAS_CREATOR"], ["IN", "OUT", "OUT"])
    ):
        return None
    lhs = path[0][0]
    rhs = path[-1][0]
    if (
        not lhs
        or not rhs
        or lhs == rhs
        or not all(x[1:] == (["Person"], {}, None) for x in [path[0], path[-1]])
    ):
        return None
    if path[2] != (None, ["Comment"], {}, None) or path[4] not in [
        (None, ["Post"], {}, None),
        (None, ["Comment"], {}, None),
    ]:
        return None

    def equal(v, start):
        return (
            "op",
            "=",
            ("prop", ("v", v), "id"),
            ("prop", ("fn", "startnode" if start else "endnode", False, [("v", edge)]), "id"),
        )

    if test != (
        "op",
        "OR",
        ("op", "AND", equal(lhs, True), equal(rhs, False)),
        ("op", "AND", equal(lhs, False), equal(rhs, True)),
    ):
        return None
    return seq[1], path[4][1][0], lit(val[1])


def factor_columns(p, items):
    mapped = [pairwise(x) for x, n in items]
    if len(p.frm) != 1 or p.pred or not any(mapped):
        return [(p.expr(x), n) for x, n in items]
    names = set(x[0] for x in mapped if x)
    if len(names) != 1:
        return [(p.expr(x), n) for x, n in items]
    key = next(iter(names))
    src = p.vars[key]
    assert src.t == ("array", "pair")
    a, b, h = [p.fresh() for _ in range(3)]
    participants = (
        "array(select distinct unnest(array[(j->>0)::bigint,(j->>1)::bigint]) from "
        + p.frm[0]
        + ",unnest("
        + src.s
        + ") as f(j))"
    )
    if p.native and MASK & 2:
        p.ctes.append(h + " as materialized (select * from snb.pairs(" + participants + "))")
    else:
        p.ctes.append(
            a + " as materialized (select src who,dst msg,eid from " + p.edge + participants + ",2,'IN'))"
        )
        p.ctes.append(
            b
            + " as materialized (select src,dst from "
            + p.edge
            + "array(select distinct msg from "
            + a
            + "),3,'OUT'))"
        )
        # SNB schema: REPLY_OF originates in Comment, terminates in Post or Comment.
        p.ctes.append(
            h
            + f""" as materialized (
  select least(x.who,y.who) u,greatest(x.who,y.who) v,
  count(*) filter(where z.v is not null) posts,count(*) filter(where z.v is null) replies
  from {b} r join {a} x on r.src=x.msg join {a} y on r.dst=y.msg and x.eid<>y.eid
  left join public.post z on z.v=r.dst group by 1,2)"""
        )
    result = []
    for (e, n), info in zip(items, mapped):
        if not info:
            result.append((p.expr(e), n))
            continue
        _, typ, value = info
        col = "posts" if typ == "Post" else "replies"
        sql = f"""array(select coalesce(w.{col},0)*({value})::numeric from unnest({src.s}) with ordinality f(j,i)
   left join {h} w on w.u=least((j->>0)::bigint,(j->>1)::bigint)
    and w.v=greatest((j->>0)::bigint,(j->>1)::bigint) order by f.i)"""
        result.append((V(sql, ("array", "number")), n))
    return result


"""Native-only pipeline fusion on the typed SNB catalog.
Consume proven prefixes only. Plan.build still compiles later projections, order,
offset and limit. SQL identifiers are internal. Parameters go through Plan.expr.
"""


def batch_prefix(p, clauses):
    if len(clauses) < 3 or clauses[0][0] != "MATCH":
        return 0
    if STAGE78 >= 1 and reverse_replies(p, clauses):
        return 3
    if STAGE78 >= 2 and score_neighborhood(p, clauses):
        return 6
    if STAGE78 >= 3 and new_topics(p, clauses):
        return 4
    return 0


def unbound_path(item, n):
    name, fn, path = item
    if name or fn or len(path) != n:
        return None
    return path


def by_id(p, node):
    if node[1] != ["Person"] or node[3] or list(node[2]) != ["id"]:
        return None
    x = node[2]["id"]
    if x[0] not in ("param", "lit"):
        return None
    if type(p.par[x[1]] if x[0] == "param" else x[1]) != int:
        return None
    return p.expr(x).s


def unique_names(*names):
    return all(names) and len(set(names)) == len(names)


def reverse_replies(p, q):
    # membership in a collected taxonomy -> reverse tagged posts, replies and creators
    if len(q) < 4 or q[1][0] != "WITH" or q[2][0] != "MATCH" or len(q[2][1]) != 1:
        return False
    a = unbound_path(q[2][1][0], 9)
    if not a or not all(
        simple(e, k, d)
        for e, k, d in zip(
            a[1::2], ["KNOWS", "HAS_CREATOR", "REPLY_OF", "HAS_TAG"], ["BOTH", "IN", "OUT", "OUT"]
        )
    ):
        return False
    root = by_id(p, a[0])
    if not root or a[0][0] or a[6] != (None, ["Post"], {}, None):
        return False
    who, comment, tag = a[2][0], a[4][0], a[8][0]
    if len(q[1][1]) != 1:
        return False
    col = q[1][1][0][1]
    if not unique_names(who, comment, tag, col):
        return False
    if any(
        node[1:] != ([label], {}, None)
        for node, label in zip((a[2], a[4], a[8]), ("Person", "Comment", "Tag"))
    ):
        return False
    if q[2][2] != ("op", "IN", ("prop", ("v", tag), "id"), ("v", col)):
        return False
    if not taxonomy_rule(p, q):
        return False
    ids = p.vars[col].s
    # A single expansion per distinct seed, then join back to restore multiplicity.
    # REPLY_OF starts at Comment. The contiguous Post range is invalidated by DML.
    sql = f"""with tagged78 as materialized (
 select e.src tag_v,e.dst post_v
 from snb.links('sfadj',array(select v from public.tag where id=any({ids})),9,'IN') e
 left join snb.bounds b on true
 where case when b.lo is null then exists(select from public.post z where z.v=e.dst)
       else e.dst between b.lo and b.hi end),
 responses as materialized (
 select src post_v,dst reply_v from snb.links('sfadj',array(select distinct post_v from tagged78),3,'IN')),
 creators as materialized (
 select src reply_v,dst who from snb.links('sfadj',array(select distinct reply_v from responses),2,'OUT')),
 friends as (select dst who from snb.links('sfadj',array(select v from public.p where id={root}),1,'BOTH'))
 select who,reply_v,tag_v from friends join creators using(who)
 join responses using(reply_v) join tagged78 using(post_v)"""
    x = p.fresh()
    p.frm.append("lateral (" + sql + ") " + x)
    p.vars.update(
        {who: V(x + ".who", "Person"), comment: V(x + ".reply_v", "Comment"), tag: V(x + ".tag_v", "Tag")}
    )
    return True


def project78(clause, fields, distinct=False, where=None):
    return clause == ("WITH", fields, distinct, [], None, None, where)


def named78(x):
    return (("v", x), x)


def calendar_test(e, var):
    if not e:
        return False
    if e[0] == "op":
        return e[1] in ("OR", "AND", "=", "<", "<=", ">=", ">", "+", "%", "-") and all(
            calendar_test(a, var) for a in e[2:]
        )
    if e[0] == "prop":
        return e[1] == ("v", var) and e[2] in ("day", "month", "year")
    return e[0] in ("param", "lit")


def score_neighborhood(p, q):
    # Exactly two undirected hops, with self and one-hop shortcuts excluded.
    # Only the DISTINCT endpoint survives. No path variable may escape.
    if (
        len(q) < 7
        or len(q[0][1]) != 2
        or [x[0] for x in q[1:6]] != ["WITH", "WITH", "OPTIONAL", "WITH", "WITH"]
    ):
        return False
    a, b = map(lambda x: unbound_path(x, 3), q[0][1])
    if not a or not b or a[1] != ((None, ["KNOWS"], {}, (2, 2)), "BOTH"):
        return False
    root = by_id(p, a[0])
    u, f, city = a[0][0], a[2][0], b[2][0]
    if (
        not root
        or not unique_names(u, f, city)
        or not bare(a[2])
        or b[0] != a[2]
        or not simple(b[1], "IS_LOCATED_IN", "OUT")
        or b[2][1:] != (["City"], {}, None)
    ):
        return False
    anti = (None, None, [a[2], ((None, ["KNOWS"], {}, None), "BOTH"), (u, [], {}, None)])
    if q[0][2] != ("op", "AND", ("not", ("op", "=", ("v", f), ("v", u))), ("not", ("exists", anti))):
        return False
    if len(q[1][1]) != 4 or len(q[4][1]) != 4 or len(q[5][1]) != 4:
        return False
    birthday = q[1][1][3][1]
    date = ("fn", "datetime", False, [("map", {"epochMillis": ("prop", ("v", f), "birthday")})])
    filt = q[1][6]
    if not calendar_test(filt, birthday) or not project78(
        q[1], [named78(u), named78(city), named78(f), (date, birthday)], where=filt
    ):
        return False
    pair = [named78(f), named78(city)]
    if not project78(q[2], pair + [named78(u)], True):
        return False
    if len(q[3][1]) != 1 or q[3][2]:
        return False
    path = unbound_path(q[3][1][0], 3)
    if (
        not path
        or path[0] != a[2]
        or not simple(path[1], "HAS_CREATOR", "IN")
        or path[2][1:] != (["Post"], {}, None)
    ):
        return False
    post, items = path[2][0], q[4][1][2][1]
    if not project78(q[4], pair + [(("fn", "collect", False, [("v", post)]), items), named78(u)]):
        return False
    total = q[5][1][2][1]
    matched = q[5][1][3][1]
    expr = q[5][1][3][0]
    if expr[:3] != ("fn", "size", False) or len(expr[3]) != 1 or expr[3][0][0] != "lcomp":
        return False
    it = expr[3][0][1]
    if not unique_names(u, f, city, birthday, post, items, total, matched, it):
        return False
    sharing = (
        None,
        None,
        [
            (it, [], {}, None),
            ((None, ["HAS_TAG"], {}, None), "OUT"),
            (None, [], {}, None),
            ((None, ["HAS_INTEREST"], {}, None), "IN"),
            (u, [], {}, None),
        ],
    )

    def size(x):
        return ("fn", "size", False, [x])

    common = ("lcomp", it, ("v", items), ("exists", sharing), ("v", it))
    if not project78(q[5], pair + [(size(("v", items)), total), (size(common), matched)]):
        return False
    p.vars[birthday] = V("to_timestamp(h.birthday::float8/1000)", "date")
    predicate = p.expr(filt).s
    sql = f"""with origin as materialized (select v from public.p where id={root}),
 eligible78 as materialized (
 select h.v from public.p h where {predicate} and h.v in (
 select z from pgadj.reach('sfadj',array(select v from origin),1,2,2{("," + ",".join(map(str, p.hints))) if p.hints else ""}) r(z)
 except select dst from snb.links('sfadj',array(select v from origin),1,'BOTH')
 except select v from origin)),
 scored as materialized (
 select * from snb.score78(array(select v from eligible78),
 array(select dst from snb.links('sfadj',array(select v from origin),10,'OUT')))),
 cities as (select distinct src,dst from snb.links('sfadj',array(select v from eligible78),4,'OUT')
 join public.place l on l.v=dst where l.labels='city')
 select s.src,s.posts,s.matched,c.dst from scored s join cities c using(src)"""
    x = p.fresh()
    p.ctes.append(x + " as materialized (" + sql + ")")
    p.frm = [x]
    p.vars = {
        f: V(x + ".src", "Person"),
        city: V(x + ".dst", "City"),
        total: V(x + ".posts", "number"),
        matched: V(x + ".matched", "number"),
    }
    return True


def new_topics(p, q):
    # Fold two SUM(CASE ...) expressions after a DISTINCT tag,post projection.
    # A surviving tag must have a post before end and no post before start.
    if len(q) < 5 or len(q[0][1]) != 2 or q[0][2] or any(x[0] != "WITH" for x in q[1:4]):
        return False
    a = unbound_path(q[0][1][0], 3)
    b = unbound_path(q[0][1][1], 5)
    if (
        not a
        or not b
        or not simple(a[1], "KNOWS", "BOTH")
        or not simple(b[1], "HAS_CREATOR", "IN")
        or not simple(b[3], "HAS_TAG", "OUT")
    ):
        return False
    root = by_id(p, a[0])
    person, who, post, tag = a[0][0], a[2][0], b[2][0], b[4][0]
    if (
        not root
        or a[2][1:] != (["Person"], {}, None)
        or b[0] != (who, [], {}, None)
        or b[2][1:] != (["Post"], {}, None)
        or not bare(b[4])
    ):
        return False
    if not project78(q[1], [named78(tag), named78(post)], True) or len(q[2][1]) != 3 or len(q[3][1]) != 3:
        return False
    (_, valid), (prev, invalid) = q[2][1][1:]
    (_, count), (_, before) = q[3][1][1:]
    if not unique_names(person, who, post, tag, valid, invalid, count, before):
        return False

    # Match both boundaries and the exact counters, preserving changed LIMIT/RETURN.
    def binary(op, a, b):
        return ("op", op, a, b)

    def indicator(cond):
        return ("case", None, [(cond, ("lit", 1))], ("lit", 0))

    ts = ("prop", ("v", post), "creationDate")
    if prev[0] != "case" or not prev[2]:
        return False
    earlier = prev[2][0][0]
    if earlier[:3] != ("op", "<", ts):
        return False
    start = earlier[3]
    window = q[2][1][1][0]
    if window[0] != "case" or not window[2]:
        return False
    within = window[2][0][0]
    if within[:2] != ("op", "AND") or within[3][:3] != ("op", "<", ts):
        return False
    end = within[3][3]
    if any(x[0] != "param" or type(p.par[x[1]]) != int for x in (start, end)):
        return False
    wanted = binary("AND", binary("<=", start, ts), binary("<", ts, end))
    if not project78(q[2], [named78(tag), (indicator(wanted), valid), (indicator(earlier), invalid)]):
        return False

    def summed(name):
        return ("fn", "sum", False, [("v", name)])

    ok = binary("AND", binary(">", ("v", count), ("lit", 0)), binary("=", ("v", before), ("lit", 0)))
    if not project78(q[3], [named78(tag), (summed(valid), count), (summed(invalid), before)], where=ok):
        return False
    lo, hi = p.expr(start).s, p.expr(end).s
    sql = f"""with authors as materialized (
 select distinct dst from pgadj.expand_many('sfadj',array(select v from public.p where id={root}),1,'BOTH')),
 dated78 as materialized (
 select distinct z.v,z.ts from pgadj.expand_many('sfadj',array(select dst from authors),2,'IN') a
 left join snb.bounds b on true
 cross join lateral (select v,ts from public.post where v=a.dst and ts<{hi} offset 0) z
 where b.lo is null or a.dst between b.lo and b.hi)
 select t.dst,count(distinct t.src) n from pgadj.expand_many('sfadj',array(select v from dated78),9,'OUT') t
 join dated78 z on z.v=t.src group by t.dst having min(z.ts)>={lo}"""
    x = p.fresh()
    p.ctes.append(x + " as materialized (" + sql + ")")
    p.frm = [x]
    p.vars = {tag: V(x + ".dst", "Tag"), count: V(x + ".n", "number"), before: V("0::bigint", "number")}
    return True


STAGE78 = 3
"""Native rules over typed Cypher patterns. Only consume proven AST prefixes."""


def start79(p, q):
    if len(q) < 2 or q[0][0] != "MATCH":
        return 0
    items = q[0][1]
    if len(items) == 2 and len(q) >= 3:
        a, b = [unbound_path(i, 1) for i in items]
        if not a or not b:
            return 0
        root = by_id(p, a[0])
        u, v = a[0][0], b[0][0]
        if not root or not unique_names(u, v):
            return 0
        # Set intersection. Equal endpoints need two distinct relationship IDs.
        if (
            MASK & 64
            and not q[0][2]
            and by_id(p, b[0])
            and q[1][0] == "MATCH"
            and len(q[1][1]) == 1
            and not q[1][2]
        ):
            path = unbound_path(q[1][1][0], 5)
            if not path or not all(simple(e, "KNOWS", "BOTH") for e in path[1::2]):
                return 0
            x = path[2][0]
            if (
                not unique_names(u, v, x)
                or not all(bare(n) for n in path[::2])
                or [path[0][0], path[4][0]] != [u, v]
            ):
                return 0
            if (
                q[2][0] != "RETURN"
                or not q[2][2]
                or not all(e == ("prop", ("v", x), "id") for e, n in q[2][1])
            ):
                return 0
            p.frm = ["p l79", "p r79", "lateral snb.intersect_d(l79.v,r79.v) i79(z)"]
            p.pred = ["l79.id=" + root, "r79.id=" + by_id(p, b[0])]
            p.vars = {u: V("l79.v", "Person"), v: V("r79.v", "Person"), x: V("i79.z", "Person")}
            return 2
        # Multi-target shortest distances from one root to a filtered vertex set.
        if not MASK & 16 or b[0][1] != ["Person"] or b[0][3] or list(b[0][2]) != ["firstName"]:
            return 0
        if q[0][2] != ("not", ("op", "=", ("v", u), ("v", v))):
            return 0
        if q[1] != ("WITH", [(("v", u), u), (("v", v), v)], False, [], None, None, None):
            return 0
        if q[2][0] != "MATCH" or len(q[2][1]) != 1 or q[2][2]:
            return 0
        name, fn, path = q[2][1][0]
        if fn != "shortestpath" or not unique_names(u, v, name) or len(path) != 3:
            return 0
        if path[0] != (u, [], {}, None) or path[2] != (v, [], {}, None):
            return 0
        bounds = path[1][0][3]
        if (
            not bounds
            or bounds[0] != 1
            or not bounds[1]
            or not 1 <= bounds[1] <= 8
            or path[1] != ((None, ["KNOWS"], {}, bounds), "BOTH")
        ):
            return 0
        f = b[0][2]["firstName"]
        if f[0] not in ("param", "lit"):
            return 0
        p.frm = [
            "p l79",
            "lateral snb.search_f('sfadj',l79.v,array(select v from p where fn="
            + p.expr(f).s
            + " and v<>l79.v),"
            + str(bounds[1])
            + ") z79",
        ]
        p.pred = ["l79.id=" + root]
        p.vars = {u: V("l79.v", "Person"), v: V("z79.v", "Person"), name: V("z79.d", "distance")}
        return 3
    if len(items) != 1:
        return 0
    a = unbound_path(items[0], 3)
    if not a:
        return 0
    root = by_id(p, a[0])
    u, v = a[0][0], a[2][0]
    if not root or not unique_names(u, v):
        return 0
    # Read only the neighbor ID. No TID or edge properties may escape.
    if (
        len(q) == 2
        and not q[0][2]
        and bare(a[2])
        and simple(a[1], "KNOWS", a[1][1])
        and q[1] == ("RETURN", [(("prop", ("v", v), "id"), None)], False, [], None, None, None)
    ):
        p.frm = ["p l79", "lateral snb.neighbors('sfadj',l79.v,1," + quote(a[1][1]) + ") z79(dst)"]
        p.pred = ["l79.id=" + root]
        p.vars = {v: V("z79.dst", "Person")}
        return 1
    if not MASK & 32 or len(q) < 4 or q[0][2] != ("not", ("op", "=", ("v", u), ("v", v))):
        return 0
    bounds = a[1][0][3]
    if not bounds or bounds[0] != 1 or not bounds[1] or not 1 <= bounds[1] <= 8:
        return 0
    if a[1] != ((None, ["KNOWS"], {}, bounds), "BOTH") or a[2][1:] != (["Person"], {}, None):
        return 0
    if (
        q[1] != ("WITH", [(("v", v), v)], True, [], None, None, None)
        or q[2][0] != "MATCH"
        or len(q[2][1]) != 1
    ):
        return 0
    path = unbound_path(q[2][1][0], 5)
    if not path or path[0] != (v, [], {}, None) or path[2][1:] != (["Company"], {}, None):
        return 0
    rel = path[1][0][0]
    co = path[2][0]
    if (
        not unique_names(v, co, rel)
        or path[1] != ((rel, ["WORK_AT"], {}, None), "OUT")
        or not simple(path[3], "IS_LOCATED_IN", "OUT")
    ):
        return 0
    dest = path[4]
    if (
        dest[0]
        or dest[1] != ["Country"]
        or dest[3]
        or list(dest[2]) != ["name"]
        or dest[2]["name"][0] not in ("param", "lit")
    ):
        return 0
    p.frm = [
        "p l79",
        "lateral snb.employment(l79.v," + p.expr(dest[2]["name"]).s + "," + str(bounds[1]) + ") j79",
    ]
    cond = q[2][2]
    if (
        cond
        and cond[0:2] == ("op", "<")
        and cond[2] == ("prop", ("v", rel), "workFrom")
        and cond[3][0] in ("lit", "param")
        and type(p.par.get(cond[3][1]) if cond[3][0] == "param" else cond[3][1]) == int
    ):
        p.frm[1] = (
            "lateral snb.jobs_f(l79.v,"
            + p.expr(dest[2]["name"]).s
            + ","
            + str(bounds[1])
            + ","
            + p.expr(cond[3]).s
            + ") j79"
        )

        p.frm.extend(
            [
                "lateral (select ts from e where ctid=j79.et offset 0) jwork",
                "lateral (select p.id,p.fn,p.ln from (values(1)) dummy(n) left join p on p.v=j79.person offset 0) jperson",
                "lateral (select o.name from (values(1)) dummy(n) left join org o on o.v=j79.company offset 0) jorg",
            ]
        )
    p.vars = {v: V("j79.person", "Person"), co: V("j79.company", "Company"), rel: V("j79.et", "rel")}
    p.pred = ["l79.id=" + root]
    if q[2][2]:
        p.pred.append(p.expr(q[2][2]).s)
    return 3


def safe_tail79(item, nex, path):
    # Allow a fixed, differently typed tail after a DISTINCT endpoint walk.
    if len(path) != 5 or len(item[1]) != 1 or item[1][0][:2] != (None, None):
        return False
    if path[1][0][0] or path[1][0][1] != ["KNOWS"] or not simple(path[3], "IS_LOCATED_IN", "OUT"):
        return False
    if not nex[2] or not all(x[0] == "v" for x, _ in nex[1]):
        return False
    return all(bare(n) for n in path[::2])


# C2 consumes typed algebra only. An unrecognized pattern retains its prior plan.
def latest2(p, q):
    if len(q) < 4 or [a[0] for a in q[:3]] != ["MATCH", "WITH", "WITH"] or len(q[0][1]) != 1 or q[0][2]:
        return False
    z = unbound_path(q[0][1][0], 5)
    if (
        not z
        or not simple(z[1], "HAS_CREATOR", "IN")
        or z[2][1:] != (["Message"], {}, None)
        or z[4][1:] != (["Person"], {}, None)
    ):
        return False
    who, m, other = [n[0] for n in z[::2]]
    edge = z[3][0][0]
    root = by_id(p, z[0])
    if not root or not unique_names(who, m, other, edge) or z[3] != ((edge, ["LIKES"], {}, None), "IN"):
        return False
    if len(q[1][1]) != 4 or len(q[2][1]) != 3:
        return False
    stamp = q[1][1][2][1]
    head = q[2][1][1][1]
    if not unique_names(stamp, head, who, m, other, edge):
        return False

    def v(x):
        return ("v", x)

    def col(x):
        return (v(x), x)

    fields = [col(other), col(m), (("prop", v(edge), "creationDate"), stamp), col(who)]
    order = [(v(stamp), "DESC"), (("fn", "tointeger", False, [("prop", v(m), "id")]), "ASC")]
    if q[1] != ("WITH", fields, False, order, None, None, None):
        return False
    gather = (
        "fn",
        "head",
        False,
        [("fn", "collect", False, [("map", {"msg": v(m), "likeTime": v(stamp)})])],
    )
    if q[2] != ("WITH", [col(other), (gather, head), col(who)], False, [], None, None, None):
        return False
    # Retain every timestamp tie before looking up the external message id.
    # This also preserves DESC NULLS FIRST and groups with null timestamps.
    a = p.fresh()
    sql = f"""with raw2 as materialized (
 select l.v author,s.mid msg,s.endpoint liker,s.stamp
 from p l cross join lateral pgadj.two_hop('sfadj',l.v,2,1,8,1,NULL::bigint[],5) s where l.id={root}),
 best2 as (select *,rank() over(partition by author,liker order by stamp desc) pos from raw2)
 select distinct on (author,liker) author,liker,stamp,jsonb_build_object('msg',msg,'likeTime',stamp) choice
 from best2 where pos=1 order by author,liker,case when count(*) over(partition by author,liker)>1 then (select id from snb.msg where v=msg) end"""
    if len(q) == 4 and q[3][0] == "RETURN":
        _, items, distinct, ordering, skip, lim, pred = q[3]

        # Downstream ties may use arbitrary additional columns. Preserve the
        # entire timestamp boundary and let the original projection break ties.
        def rowwise(e):
            if e[0] in ("v", "lit", "param", "exists", "pattern"):
                return True
            if e[0] == "prop":
                return rowwise(e[1])
            if e[0] == "fn":
                return e[1] in ("tointeger", "floor", "tofloat", "coalesce") and all(map(rowwise, e[3]))
            if e[0] == "op":
                return rowwise(e[2]) and rowwise(e[3])
            return e[0] == "not" and rowwise(e[1])

        if (
            not distinct
            and not skip
            and not pred
            and lim
            and lim[0] == "lit"
            and type(lim[1]) == int
            and 1 <= lim[1] <= 1000
            and ordering
            and ordering[0][1] == "DESC"
            and resolve(ordering[0][0], items) == ("prop", v(head), "likeTime")
            and all(rowwise(e) for e, n in items + ordering)
        ):
            sql = (
                "select * from ("
                + sql
                + ") chosen2 order by stamp desc fetch first "
                + str(lim[1])
                + " rows with ties"
            )
    p.ctes.append(a + " as materialized (" + sql + ")")
    p.frm = [a]
    p.vars = {
        who: V(a + ".author", "Person"),
        other: V(a + ".liker", "Person"),
        head: V(a + ".choice", {"msg": "Message", "likeTime": "number"}),
    }
    return True


def ranked2(sql, rest, grp, cnt):
    # Only push a proven grouping order. Retain zero count groups.
    if len(rest) != 5 or rest[4][0] != "RETURN":
        return sql
    _, items, distinct, order, skip, lim, where = rest[4]
    if (
        distinct
        or skip
        or where
        or not lim
        or lim[0] != "lit"
        or type(lim[1]) != int
        or not 1 <= lim[1] <= 1000
    ):
        return sql
    if order != [(("v", cnt), "DESC"), (("prop", ("v", grp), "id"), "ASC")]:
        return sql
    if any(e[0] != "prop" and e != ("v", cnt) for e, _ in items):
        return sql
    if any(n == cnt and e != ("v", cnt) or n == grp for e, n in items):
        return sql
    # Use one set join for tie-breaking. The outer projection still runs normally.
    return sql.replace("snb.grouped(", "snb.rank_e(")[:-1] + "," + str(lim[1]) + ")"


# A single unique source, bounded KNOWS traversal, explicit source exclusion,
# distinct endpoints and an unfiltered final COUNT(*). No path enumeration.
def count3(p, q):
    if len(q) != 3 or q[0][0] != "MATCH" or len(q[0][1]) != 1 or q[2][0] != "RETURN":
        return
    path = unbound_path(q[0][1][0], 3)
    if not path or not bare(path[2]):
        return
    a, b = path[0][0], path[2][0]
    if not unique_names(a, b) or q[0][2] not in [
        ("op", "<>", ("v", b), ("v", a)),
        ("op", "<>", ("v", a), ("v", b)),
    ]:
        return
    if q[1] != ("WITH", [(("v", b), b)], True, [], None, None, None):
        return
    if len(q[2][1]) != 1 or q[2][1][0][0] != ("fn", "count", False, [("star",)]) or any(q[2][2:]):
        return
    (v, labels, props, r), d = path[1]
    if v or labels != ["KNOWS"] or props or not r or r[0] != 1 or type(r[1]) != int or not 3 <= r[1] <= 32:
        return
    direction = {"OUT": 0, "IN": 1, "BOTH": 2}.get(d)
    root = by_id(p, path[0])
    if not root or direction is None:
        return
    hints = "," + ",".join(map(str, p.hints)) if p.hints and direction == 2 else ""
    return (
        "select count(*) as c0 from pgadj.reach('sfadj',array(select v from p where id="
        + root
        + "),1,"
        + str(direction)
        + ","
        + str(r[1])
        + hints
        + ")"
    )


# Guard small ID-anchored shapes, keep aliases and parameters independent.
def point_f(p, cs):
    if len(cs) != 2 or cs[0][0] != "MATCH" or cs[0][2] or cs[1][0] != "RETURN" or any(cs[1][2:]):
        return
    pats = cs[0][1]
    projections = [e for e, _ in cs[1][1]]

    def by(node, label):
        if not node[0] or node[1] != [label] or node[3] or list(node[2]) != ["id"]:
            return
        e = node[2]["id"]
        if e[0] not in ("param", "lit"):
            return
        v = p.par.get(e[1]) if e[0] == "param" else e[1]
        if type(v) == int:
            return p.expr(e).s

    if len(pats) == 1:
        path = unbound_path(pats[0], 3)
        if not path:
            return
        a, edge, b = path
        u = by(a, "Message")
        if (
            not u
            or not unique_names(a[0], b[0])
            or b[1:] != (["Person"], {}, None)
            or not simple(edge, "HAS_CREATOR", "OUT")
        ):
            return
        fields = {"id": "pid", "firstName": "fn", "lastName": "ln"}
        if not projections or not all(
            e[0] == "prop" and e[1] == ("v", b[0]) and e[2] in fields for e in projections
        ):
            return
        return (
            "select "
            + ",".join("s." + fields[e[2]] + " as c" + str(i) for i, e in enumerate(projections))
            + " from snb.creator_f("
            + u
            + ") s"
        )
    if len(pats) == 2 and len(projections) == 1 and projections[0][0] == "exists":
        a, b = [unbound_path(x, 1) for x in pats]
        z = unbound_path(projections[0][1], 3)
        if not a or not b or not z:
            return
        u = by(a[0], "Person")
        v = by(b[0], "Person")
        if not u or not v or not unique_names(a[0][0], b[0][0]):
            return
        if not bare(z[0]) or not bare(z[2]) or not simple(z[1], "KNOWS", "BOTH"):
            return
        if {z[0][0], z[2][0]} != {a[0][0], b[0][0]}:
            return
        return "select present as c0 from snb.edge_h(" + u + "," + v + ")"


# A mandatory typed one-hop match with a membership predicate on an already
# bound small set. Reverse the edge, preserving multiplicity of parallel edges.
def anchored_g(p, item):
    if not p.native or item[0] != "MATCH" or len(item[1]) != 1:
        return False
    pat = unbound_path(item[1][0], 3)
    if not pat:
        return False
    a, edge, b = pat
    if not unique_names(a[0], b[0]) or a[0] in p.vars or b[0] in p.vars:
        return False
    if (
        a[1:] != (["City"], {}, None)
        or b[1:] != (["Country"], {}, None)
        or not simple(edge, "IS_PART_OF", "OUT")
    ):
        return False
    w = item[2]
    if not w or w[:2] != ("op", "IN") or w[2] != ("v", b[0]) or w[3][0] != "list":
        return False
    keys = w[3][1]
    if not 1 <= len(keys) <= 8 or not all(
        x[0] == "v" and x[1] in p.vars and p.vars[x[1]].t == "Country" for x in keys
    ):
        return False
    ids = ",".join(p.vars[x[1]].s for x in keys)
    rev, city, country = p.fresh(), p.fresh(), p.fresh()
    # NULL contributes no matches in WHERE. The adjacency AM takes no NULL seeds.
    arr = (
        "array(select distinct gid from unnest(array[" + ids + "]::bigint[]) z(gid) where gid is not null)"
    )
    p.frm.append("lateral (select * from snb.links('sfadj'," + arr + ",13,'IN') offset 0) " + rev)
    p.frm.extend(
        [
            "lateral (select * from public.place where v=" + rev + ".dst offset 0) " + city,
            "lateral (select * from public.place where v=" + rev + ".src offset 0) " + country,
        ]
    )
    p.pred.extend(
        [
            city + ".v=" + rev + ".dst",
            city + ".labels='city'",
            country + ".v=" + rev + ".src",
            country + ".labels='country'",
        ]
    )
    p.vars[a[0]] = V(city + ".v", "City")
    p.vars[b[0]] = V(country + ".v", "Country")
    p.edges = []
    return True


# UNWIND of a distinct typed collection followed by a two-edge constrained
# expansion. Preserve separate copies of the two edge streams, including EIDs.
def fan_i(p, prev, rest):
    if (
        not p.native
        or not prev
        or prev[0] != "WITH"
        or len(rest) < 2
        or rest[0][0] != "UNWIND"
        or rest[1][0] != "MATCH"
    ):
        return False
    _, e, who = rest[0]
    _, paths, pred = rest[1]
    if e[0] != "v" or not any(n == e[1] and x[:3] == ("fn", "collect", True) for x, n in prev[1]):
        return False
    if len(paths) != 3:
        return False
    a, b, c = [unbound_path(z, 3) for z in paths]
    if not a or not b or not c:
        return False
    mid = a[2][0]
    seed = b[2][0]
    other = c[2][0]
    if not unique_names(who, mid, seed, other) or any(n in p.vars for n in (who, mid, seed, other)):
        return False
    if a[0][0] != who or mid != b[0][0] or mid != c[0][0] or not all(bare(z) for z in (a[0], b[0], c[0])):
        return False
    if a[2][1:] != (["Post"], {}, None) or c[2][1:] != (["Tag"], {}, None):
        return False
    if b[2][1] != ["Tag"] or b[2][3] or list(b[2][2]) != ["id"]:
        return False
    if (
        not simple(a[1], "HAS_CREATOR", "IN")
        or not simple(b[1], "HAS_TAG", "OUT")
        or not simple(c[1], "HAS_TAG", "OUT")
    ):
        return False
    if b[2][2]["id"][0] != "v" or b[2][2]["id"][1] not in p.vars:
        return False
    src = p.expr(e)
    if src.t != ("array", "Person"):
        return False
    tag = p.bind(b[2])
    alias = p.fresh()
    p.frm.append(
        "lateral (with f as materialized (select * from pgadj.two_hop('sfadj',"
        + tag.s
        + ",9,1,2,0,coalesce("
        + src.s
        + ",array[]::bigint[]),0) where mid between (select lo from snb.bounds) and (select hi from snb.bounds)) select f.*,x.dst tagvid,x.eid other_eid from f join snb.links('sfadj',array(select distinct mid from f),9,'OUT') x on f.mid=x.src and f.eid<>x.eid) "
        + alias
    )
    p.edges = [(9, alias)]
    p.vars[mid] = V(alias + ".mid", "Post")
    p.pred.append(alias + ".mid between (select lo from snb.bounds) and (select hi from snb.bounds)")
    p.vars[who] = V(alias + ".endpoint", "Person")
    p.vars[other] = V(alias + ".tagvid", "Tag")
    if pred:
        p.pred.append(p.expr(pred).s)
    return True


# Only fuse a standalone fixed pattern. Edge identities are scoped to a
# MATCH, so multiple patterns retain their original cross-pattern guards.
def chain_j(p, op, paths):
    if op != "MATCH" or len(paths) != 1 or not p.native:
        return False
    z = unbound_path(paths[0], 5)
    if not z:
        return False
    a, r, b, t, c = z
    if a[0] not in p.vars and not a[1]:
        return False
    if any(node[3] for node in (a, b, c)) or not bare(b) or not bare(c):
        return False
    if any(n and n in p.vars for n in (b[0], c[0])):
        return False
    named = [x[0] for x in (a, b, c) if x[0]]
    if len(named) != len(set(named)):
        return False
    for e in [r, t]:
        if len(e[0][1]) != 1 or not simple(e, e[0][1][0], e[1]) or e[0][1][0] not in schema:
            return False
    seed = p.bind(a)
    k, h = r[0][1][0], t[0][1][0]
    dirs = ["OUT", "IN", "BOTH"]
    mid = schema[k][1 if r[1] == "IN" else 2]
    end = schema[h][1 if t[1] == "IN" else 2]
    al = p.fresh()
    args = ",".join(str(i) for i in (kind(k, seed.t), dirs.index(r[1]), kind(h, mid), dirs.index(t[1])))
    p.frm.append("lateral pgadj.two_hop('sfadj'," + seed.s + "," + args + ",NULL::bigint[],0) " + al)
    p.edges = []
    p.bind(b, mid, al + ".mid")
    p.bind(c, end, al + ".endpoint")
    return True


def project_j(p, items, op, order, lim):
    if not p.native or op != "WITH" or not order or not lim:
        return
    for name, v in list(p.vars.items()):
        if v.t != "Message" or not v.s.endswith(".dst"):
            continue
        cols = {x[2] for x, _ in items if x[0] == "prop" and x[1] == ("v", name)}
        if {"creationDate", "id"} <= cols:
            base = "lateral (select ts,id from snb.msg where v=" + v.s + " offset 0) "
            if not any(x.startswith(base) for x in p.frm):
                # Fetch both columns once under the message-key constraint.
                p.frm.append(
                    "lateral (select ts,id from (values(1)) dummy(n) left join snb.msg on v="
                    + v.s
                    + " offset 0) "
                    + p.fresh()
                )


def compare_k(p, pred, name):
    if not name or not pred:
        return (0, "0")
    if pred[:2] == ("op", "AND"):
        a = compare_k(p, pred[2], name)
        return a if a[0] else compare_k(p, pred[3], name)
    ops = {"<": 1, "<=": 2, "=": 3, ">=": 4, ">": 5}
    if pred[0] != "op" or pred[1] not in ops:
        return (0, "0")
    a, b = pred[2:4]
    if (
        a[0] != "prop"
        or a[1] != ("v", name)
        or a[2] not in ("creationDate", "joinDate", "workFrom", "classYear")
    ):
        return (0, "0")
    if b[0] not in ("lit", "param"):
        return (0, "0")
    val = p.par.get(b[1]) if b[0] == "param" else b[1]
    if type(val) != int or not -(1 << 63) <= val < 1 << 63:
        return (0, "0")
    return ops[pred[1]], p.expr(b).s


def chain_k(p, op, paths, pred):
    if not p.native or op != "MATCH" or len(paths) != 1:
        return False
    name, fn, z = paths[0]
    if name or fn or len(z) not in (5, 9, 13, 17):
        return False
    a = z[0]
    if (a[0] not in p.vars and not a[1]) or a[3]:
        return False
    if not all(bare(t) for t in z[2::2]):
        return False
    names = [x[0] for x in z[::2] if x[0]]
    for (rel, types, props, rng), direction in z[1::2]:
        if len(types) != 1 or types[0] not in schema or props or rng:
            return False
        if rel:
            names.append(rel)
    if len(set(names)) != len(names) or any(x in p.vars for x in names if x != a[0]):
        return False
    if len(z) == 5 and not pred and not any(t[0][0] for t in z[1::2]):
        return chain_j(p, op, paths)
    seed = p.bind(a)
    used = []
    p.edges = []
    for i in range(0, len(z) - 1, 4):
        r, b, t, c = z[i + 1 : i + 5]
        k, h = r[0][1][0], t[0][1][0]
        dirs = ["OUT", "IN", "BOTH"]
        mid = schema[k][1 if r[1] == "IN" else 2]
        end = schema[h][1 if t[1] == "IN" else 2]
        al = p.fresh()
        first, second = kind(k, seed.t), kind(h, mid)
        args = ",".join(map(str, [first, dirs.index(r[1]), second, dirs.index(t[1])]))
        parts = [compare_k(p, pred, edge[0][0]) for edge in (r, t)]
        extended = bool(r[0][0] or t[0][0])
        func = "two_hop"
        tail = (
            "5," + ",".join(str(test) + ",(" + value + ")::bigint" for test, value in parts)
            if extended
            else "0"
        )
        p.frm.append(
            "lateral pgadj."
            + func
            + "('sfadj',"
            + seed.s
            + ","
            + args
            + ",NULL::bigint[],"
            + tail
            + ") "
            + al
        )
        for n, (edge, typ, col) in enumerate([(r, first, ".eid"), (t, second, ".eid2")], 1):
            for tag, prev in used:
                if tag == typ:
                    p.pred.append(prev + "<>" + al + col)
            if edge[0][0]:
                p.vars[edge[0][0]] = V(al + ".et" + str(n), "rel")
        used.extend([(first, al + ".eid"), (second, al + ".eid2")])
        p.bind(b, mid, al + ".mid")
        seed = p.bind(c, end, al + ".endpoint")
    if pred:
        p.pred.append(p.expr(pred).s)
    return True


def project_k(p, items, op, order, lim):
    before = len(p.frm)
    project_j(p, items, op, order, lim)
    if len(p.frm) != before + 1:
        return
    suffix = p.frm[-1]
    marker = "lateral (select ts,id from (values(1)) dummy(n) left join snb.msg on v="
    if not suffix.startswith(marker):
        return
    src = suffix[len(marker) :].split(" offset 0) ")[0]
    if not src.endswith(".dst"):
        return
    # The unified message view already covers both physical subtypes.
    alias = suffix.split()[-1]

    if not any(v.t == "rel" and v.s == src[:-4] + ".et" for v in p.vars.values()):
        for i, item in enumerate(p.frm):
            if item.startswith("lateral pgadj.expand_many('sfadj',array[") and item.endswith(
                ",2,'IN') " + src[:-4]
            ):
                p.frm[i] = item.replace("pgadj.expand_many(", "snb.links(")


# Fold a four-edge count only when no edge label can occur in both
# halves. Under the lab's unique EID invariant the suffix is independent
# of the prefix history. Preserve multiplicity by weighting each suffix.
def factor_l(p, q):
    if len(q) != 2 or q[0][0] != "MATCH" or q[1][0] != "RETURN" or q[0][2] or len(q[0][1]) != 1:
        return
    if len(q[1][1]) != 1 or q[1][1][0][0] != ("fn", "count", False, [("star",)]) or any(q[1][2:]):
        return
    name, fn, z = q[0][1][0]
    if name or fn or len(z) != 9 or any(not bare(v) for v in z[2::2]):
        return
    ids = [v[0] for v in z[::2] if v[0]]
    if len(set(ids)) != len(ids):
        return
    root = by_id(p, z[0])
    if not root:
        return
    typ = "Person"
    tags = []
    parts = []
    for (n, labels, props, rng), d in z[1::2]:
        if n or len(labels) != 1 or labels[0] not in schema or props or rng:
            return
        tag = labels[0]
        a, b = schema[tag][1:]
        if d == "BOTH" and a != b:
            return
        if d == "IN":
            a, b = b, a
        if typ != a and not (typ == "Message" and a in ("Tagged", "PlaceOwner")):
            return
        edge = kind(tag, typ)
        tags.append(edge)
        parts.extend((str(edge), str(["OUT", "IN", "BOTH"].index(d))))
        typ = b
    if set(tags[:2]) & set(tags[2:]):
        return
    return f"""with groups_l as materialized (
 select u.endpoint pivot,count(*) weight from p l
 cross join lateral pgadj.two_hop('sfadj',l.v,{",".join(parts[:4])},NULL::bigint[],0) u
 where l.id={root} group by u.endpoint)
 select coalesce(sum(g.weight::numeric*r.n),0)::bigint as c0 from groups_l g
 cross join lateral (select count(*) n from pgadj.two_hop('sfadj',g.pivot,{",".join(parts[4:])},NULL::bigint[],0)) r"""


# Reuse a single person row for multiple scalar projections under the
# lab's Person VID uniqueness invariant. Keep a NULL row on lookup miss.
def person_m(p, items, op):
    if (
        op != "RETURN"
        or not p.native
        or any(x[0] == "fn" and x[1] in ("count", "sum", "collect") for x, _ in items)
    ):
        return
    for name, v in list(p.vars.items()):
        if v.t != "Person" or v.s == "j79.person" or v.s.endswith(".v"):
            continue
        props = {e[2] for e, _ in items if e[0] == "prop" and e[1] == ("v", name)}
        if len(props) < 3:
            continue
        al = p.fresh()
        p.frm.append(
            "lateral (select mp.* from (values(1)) d(n) left join public.p mp on mp.v="
            + v.s
            + " offset 0) "
            + al
        )
        p.person_m = {v.s: al}
        return


def factor_m(p, q):
    base = factor_l(p, q)
    if not base:
        return
    # Group the suffix only where duplicate pivots amortize grouping.
    # The prefix is evaluated once. Both alternatives preserve path weights.
    prefix = base.split("select u.endpoint pivot,count(*) weight", 1)[1].split(" group by u.endpoint)", 1)[
        0
    ]
    suffix = base.split("cross join lateral (select count(*) n from ", 1)[1].split(") r", 1)[0]
    return f"""with prefix_m as materialized (select u.endpoint pivot{prefix}),
 sample_m as (select pivot from prefix_m limit 256)
 select case when (select count(*)>=64 and 32*count(distinct pivot)<=31*count(*) from sample_m)
 then (select coalesce(sum(g.weight::numeric*r.n),0)::bigint
 from (select pivot,count(*) weight from prefix_m group by pivot) g
 cross join lateral (select count(*) n from {suffix}) r)
 else (select count(*) from prefix_m g cross join lateral {suffix} r) end as c0"""


def compile_snb(tree, params, stats):
    require(
        tree
        and tree[-1][0] == "RETURN"
        and all(c[0] in ("MATCH", "OPTIONAL", "WITH", "UNWIND", "RETURN") for c in tree),
        "expected a read-only SNB projection",
    )
    p = Plan(True, params)
    seed = None
    for clause in tree:
        if seed or clause[0] != "MATCH":
            continue
        for _, _, chain in clause[1]:
            vertex = chain[0]
            if vertex[1] == ["Person"] and set(vertex[2]) == {"id"} and vertex[2]["id"][0] == "param":
                seed = vertex[2]["id"][1]
                break
    p.hints = [stats[0], "$2", "$3"] if seed else stats
    sql = p.build(tree)
    require(bool(sql), "empty SNB plan")
    if (
        "pgadj.two_hop(" in sql
        and "count(" in sql
        and ".et" not in sql
        and ".tid" not in sql
        and ".ctid" not in sql
        and ".mid]::bigint[],9," in sql
    ):
        sql = sql.replace("lateral pgadj.expand_many('sfadj',array[", "lateral snb.links('sfadj',array[")
    point = any(x in sql for x in ("snb.edge_h(", "snb.creator_f(", "snb.jobs_f(", "snb.neighbors("))
    generic = point or (" GROUP BY " not in sql and ".birthday AS " in sql and ".browser AS " in sql)
    ops = [dict(op="SNB", generic=generic)]
    if seed and "pgadj.reach(" in sql and ",$2,$3)" in sql:
        ops[0].update(seed=seed, prior=stats[1:])
    for op in re.findall(r"\b(?:pgadj|snb)\.([a-zA-Z0-9_]+)\(", sql):
        ops.append(dict(op=op))
    cols = [alias or "c" + str(i) for i, (_, alias) in enumerate(tree[-1][1])]
    require(len(set(cols)) == len(cols), "duplicate SNB output column")
    projection = ",".join("s.c" + str(i) + " as " + ident(x) for i, x in enumerate(cols))
    return "select " + projection + " from (" + sql + ") s", cols, ops
