# Derived from pgadj 0.7 cy77.Parser. Grammar acceptance does not grant execution.
"""A bounded Cypher -> PostgreSQL compiler. No operation IDs or text fingerprints.
Only the catalog, checked tokens and generated aliases can become identifiers."""

import re, ast

TOKEN = re.compile(
    r"""\s+|//[^\n]*|/\*[\s\S]*?\*/|\$[A-Za-z_]\w*|[A-Za-z_]\w*|\d+\.\d+|\d+|'(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*"|\.{2}|<>|<=|>=|->|<-|[(){}\[\],=+:*%<>.\-|/^;]"""
)


class Parser:
    def __init__(self, s):
        self.t = []
        i = 0
        while i < len(s):
            m = TOKEN.match(s, i)
            if not m:
                raise ValueError("invalid character at " + str(i))
            a = m[0]
            i = m.end()
            if not a.isspace() and not a.startswith(("//", "/*")):
                self.t.append(a)
        self.i = 0
        self.t += [""] * 6

    def peek(self, n=0):
        return self.t[self.i + n].upper()

    def take(self, x=None):
        a = self.t[self.i]
        if x and a.upper() != x:
            raise ValueError("expected " + x + " near " + " ".join(self.t[self.i : self.i + 5]))
        if not a:
            raise ValueError("unexpected end")
        self.i += 1
        return a

    def maybe(self, x):
        if self.peek() == x:
            self.i += 1
            return True
        return False

    def name(self):
        a = self.take()
        if not re.fullmatch("[a-zA-Z_]\\w*", a):
            raise ValueError("identifier required")
        return a

    def seq(self, func):
        r = [func()]
        while self.maybe(","):
            r.append(func())
        return r

    def mapping(self):
        self.take("{")
        m = {}
        if not self.maybe("}"):
            while True:
                key = self.name()
                self.take(":")
                if key in m:
                    raise ValueError("duplicate map key")
                m[key] = self.expr()
                if self.maybe("}"):
                    break
                self.take(",")
        return m

    def element(self, node):
        self.take("(" if node else "[")
        name = self.name() if self.peek() and re.match("[A-Z_]", self.peek()) else None
        labels = []
        if self.maybe(":"):
            labels.append(self.name())
            while self.maybe("|") or self.maybe(":"):
                labels.append(self.name())
        rng = None
        if self.maybe("*"):
            lo = int(self.take()) if self.peek().isdigit() else 1
            hi = lo if self.t[self.i - 1] != "*" else None
            if self.maybe(".."):
                hi = int(self.take()) if self.peek().isdigit() else None
            rng = (lo, hi)
        props = self.mapping() if self.peek() == "{" else {}
        self.take(")" if node else "]")
        return name, labels, props, rng

    def path(self):
        var = None
        fn = None
        if self.peek(1) == "=":
            var = self.name()
            self.take("=")
        if self.peek() in ("SHORTESTPATH", "ALLSHORTESTPATHS"):
            fn = self.take().lower()
            self.take("(")
        chain = [self.element(True)]
        while self.peek() in ("-", "<-") and self.peek(1) in ("[", "-", "->"):
            d = self.take()
            r = self.element(False) if self.peek() == "[" else (None, [], {}, None)
            z = self.take()
            if z not in ("->", "-") or (d == "<-" and z == "->"):
                raise ValueError("direction")
            chain.extend([(r, "IN" if d == "<-" else "OUT" if z == "->" else "BOTH"), self.element(True)])
        if fn:
            self.take(")")
        return var, fn, chain

    def pat(self):
        return (
            (self.peek() == "(" and self.peek(2) == ":" and self.peek(4) == ")")
            or self.peek() == "("
            and self.peek(2) == ")"
            and self.peek(3) in ("-", "<-")
            and self.peek(4) == "["
        )

    def expr(self, minp=0):
        if self.peek() == "EXISTS" and self.peek(1) == "{":
            self.take()
            self.take()
            self.take("MATCH")
            e = ("exists", self.path())
            self.take("}")
        elif self.pat():
            e = ("exists", self.path())
        elif self.maybe("("):
            e = self.expr()
            self.take(")")
        elif self.peek() == "{":
            e = ("map", self.mapping())
        elif self.maybe("["):
            if self.pat():
                p = self.path()
                cond = self.expr() if self.maybe("WHERE") else None
                self.take("|")
                e = ("pcomp", p, cond, self.expr())
            elif self.peek(1) == "IN":
                v = self.name()
                self.take("IN")
                src = self.expr()
                cond = self.expr() if self.maybe("WHERE") else None
                e = ("lcomp", v, src, cond, self.expr() if self.maybe("|") else ("v", v))
            else:
                e = ("list", [] if self.peek() == "]" else self.seq(self.expr))
            self.take("]")
        elif self.maybe("CASE"):
            base = None if self.peek() == "WHEN" else self.expr()
            pairs = []
            while self.maybe("WHEN"):
                a = self.expr()
                self.take("THEN")
                pairs.append((a, self.expr()))
            el = self.expr() if self.maybe("ELSE") else ("lit", None)
            self.take("END")
            e = ("case", base, pairs, el)
        elif self.maybe("NOT"):
            e = ("not", self.expr(4))
        elif self.maybe("-"):
            e = ("op", "-", ("lit", 0), self.expr(7))
        elif self.peek() in ("NULL", "TRUE", "FALSE"):
            e = ("lit", {"NULL": None, "TRUE": True, "FALSE": False}[self.take().upper()])
        elif self.peek().startswith("$"):
            e = ("param", self.take()[1:])
        elif self.maybe("*"):
            e = ("star",)
        elif self.peek()[0:1] in ("'", '"') or self.peek()[:1].isdigit():
            e = ("lit", ast.literal_eval(self.take()))
        else:
            v = self.name()
            if self.maybe("("):
                if v.lower() in ("all", "none", "single", "any") and self.peek(1) == "IN":
                    name = self.name()
                    self.take("IN")
                    src = self.expr()
                    self.take("WHERE")
                    e = ("predicate", v.lower(), name, src, self.expr())
                elif v.lower() == "reduce":
                    a = self.name()
                    self.take("=")
                    init = self.expr()
                    self.take(",")
                    b = self.name()
                    self.take("IN")
                    src = self.expr()
                    self.take("|")
                    e = ("reduce", a, init, b, src, self.expr())
                else:
                    distinct = self.maybe("DISTINCT")
                    e = ("fn", v.lower(), distinct, [] if self.peek() == ")" else self.seq(self.expr))
                self.take(")")
            else:
                e = ("v", v)
        while True:
            if self.maybe("."):
                e = ("prop", e, self.name())
                continue
            if self.maybe("["):
                e = ("idx", e, self.expr())
                self.take("]")
                continue
            op = self.peek()
            pr = {
                "OR": 1,
                "XOR": 2,
                "AND": 3,
                "IS": 4,
                "=": 4,
                "<>": 4,
                ">": 4,
                ">=": 4,
                "<": 4,
                "<=": 4,
                "IN": 4,
                "+": 5,
                "-": 5,
                "*": 6,
                "/": 6,
                "%": 6,
                "^": 7,
            }.get(op, -1)
            if pr < minp:
                break
            self.take()
            if op == "IS":
                inv = self.maybe("NOT")
                self.take("NULL")
                e = ("isnull", e, inv)
                continue
            r = self.expr(pr + 1)
            if op in ("<", ">", "<=", ">=") and self.peek() in ("<", ">", "<=", ">="):
                e = ("op", "AND", ("op", op, e, r), ("op", self.take(), r, self.expr(pr + 1)))
            else:
                e = ("op", op, e, r)
        return e

    def item(self):
        a = self.expr()
        return a, self.name() if self.maybe("AS") else a[1] if a[0] == "v" else None

    def order(self):
        e = self.expr()
        d = self.take().upper() if self.peek() in ("ASC", "DESC") else "ASC"
        return e, d

    def query(self, unit=False):
        clauses = []
        while self.peek() and not (unit and self.peek() == "}") and not self.maybe(";"):
            op = self.take().upper()
            if op == "OPTIONAL":
                self.take("MATCH")
            if op in ("MATCH", "OPTIONAL", "CREATE"):
                clauses.append((op, self.seq(self.path), self.expr() if self.maybe("WHERE") else None))
            elif op == "UNWIND":
                e = self.expr()
                self.take("AS")
                clauses.append((op, e, self.name()))
            elif op in ("WITH", "RETURN"):
                distinct = self.maybe("DISTINCT")
                items = self.seq(self.item)
                sort = []
                if self.maybe("ORDER"):
                    self.take("BY")
                    sort = self.seq(self.order)
                skip = self.expr() if self.maybe("SKIP") else None
                lim = self.expr() if self.maybe("LIMIT") else None
                clauses.append(
                    (op, items, distinct, sort, skip, lim, self.expr() if self.maybe("WHERE") else None)
                )
            elif op == "CALL":
                self.take("(")
                names = self.seq(self.name)
                self.take(")")
                self.take("{")
                body = self.query(True)
                self.take("}")
                if any(x[0] not in ("UNWIND", "MATCH", "CREATE", "WITH") for x in body):
                    raise ValueError("write unit only")
                clauses.append((op, names, body))
            elif op == "UNION":
                clauses.append((op, self.maybe("ALL"), self.query()))
            else:
                raise ValueError("unsupported clause " + op)
        if (self.peek() and not (unit and self.peek() == "}")) or not clauses:
            raise ValueError("expected one statement")
        return clauses
