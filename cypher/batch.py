"""Factor fixed path prefixes into batches over distinct source VIDs.

The joined rows still carry source VID and EID. Only the immutable lookup
work is shared, never the matching rows, grouping, ordering or optionality.
"""

from collections import defaultdict


class BatchRules:
    def schedule(self, seed, paths, initial_label):
        layers = defaultdict(list)
        for path in paths:
            label = initial_label
            parent = None
            for (edge, d), dest in zip(path[1::2], path[2::2]):
                if edge[3]:
                    break
                target = self.label(dest)
                kind = self.rel(edge, d, label, target)
                projected, cols = self.projection(dest[0], "_")
                if not projected:
                    break
                need = bool(self.needs.get(edge[0]) or edge[2])
                layers[(parent, d, cols)].append((edge, kind["id"], need))
                parent = (parent, d, cols)
                label = target
        # Insertion order is topological: a parent is registered first.
        previous = {}
        for group, requests in layers.items():
            parent, d, cols = group
            source = seed if parent is None else previous[parent]
            types = sorted({k for e, k, p in requests})
            if len(types) > 256 or source is None:
                previous[group] = None
                continue
            name = self.fresh()
            view = ",".join(map(str, types))
            want = any(p for e, k, p in requests)
            self.ctes.append(f"""{name} as materialized (
                select * from pgadj.expand_project({self.graph},array({source}),'{d}',
                    array[{view}],{want},{cols},'auto'))""")
            for edge, k, _ in requests:
                self.batches[id(edge)] = (name, d, k)
            previous[group] = f"select distinct neighbor from {name}"
            self.op("BatchExpand", types=types, direction=d, shared=len(requests), source=name)

    def top_branches(self, tail, root, label):
        paths = []
        for clause in tail:
            if clause[0] == "RETURN":
                break
            if clause[0] == "WITH":
                if (("v", root), root) not in clause[1]:
                    break
                continue
            for name, fn, path in clause[1]:
                if (
                    not name
                    and not fn
                    and path[0][0] == root
                    and len(path) > 1
                    and all(not elem[2] for elem in path[::2])
                    and all(not edge[0][3] for edge in path[1::2])
                ):
                    paths.append(path)
        if paths:
            self.schedule("select distinct vid from h_targets", paths, label)

    def intersection(self, chain, history):
        # Endpoint variables are already bound. Probe both adjacency lists
        # once, joining on the middle VID and excluding reuse of the same EID.
        if len(chain) != 5:
            return False
        a, (edge1, d1), mid, (edge2, d2), b = chain
        if not (a[0] in self.env and b[0] in self.env and mid[0] not in self.env):
            return False
        if any(a[1:]) or any(b[1:]) or edge1[3] or edge2[3] or edge2[0] or edge2[2]:
            return False
        left = self.var(a[0], "node")
        right = self.var(b[0], "node")
        via = self.step(left, edge1, d1, mid, history)
        k = self.rel(edge2, d2, via.label, right.label)["id"]
        reverse = {"OUT": "IN", "IN": "OUT", "BOTH": "BOTH"}[d2]
        alias = self.fresh()
        self.parts.append(f"lateral pgadj.walk({self.graph},{right.sql},'{reverse}',{k}) {alias}")
        self.filters.append(f"{alias}.neighbor={via.sql}")
        for old in history:
            self.filters.append(f"{alias}.eid<>" + old)
        history.append(alias + ".eid")
        self.op("Intersect", type=k, direction=reverse)
        return True

    def push_targets(self, chain, original):
        # A mandatory match following a distinct reachability projection is
        # a semijoin on its input. A superset of possible VIDs is sufficient:
        # all label, property, multiplicity and EID checks still run afterwards.
        if not self.reach_info or len(self.parts) != 1 or self.filters:
            return
        start, depth, d, k, name = self.reach_info
        if chain[-1][0] != name or not name:
            return
        task = self.batches.get(id(chain[-2][0]))
        if not task or not original.sql.endswith("." + ident(name)):
            return
        batch, _, kind = task
        pred = []
        self.predicate(Slot("seed.vid", "node", row="seed"), start, pred)
        lookup = f"select seed.vid from {self.heap} seed where " + " and ".join(pred)
        source = self.fresh()
        self.ctes.append(f"{source} as materialized ({lookup})")
        a = self.fresh()
        targets = (
            f"select distinct neighbor from {batch} where type_id={kind} and exists(select from {source})"
        )
        call = f"""pgadj.bfs_candidates({self.graph},coalesce((select vid from {source}),1::bigint),
              {depth},'{d}',{k},array({targets}),2147483647)"""
        self.parts = [call + " " + a]
        original.sql = a + ".neighbor"
        self.op("CandidateSemiJoin", depth=depth, type=k, target_type=kind)
        self.reach_info = None
