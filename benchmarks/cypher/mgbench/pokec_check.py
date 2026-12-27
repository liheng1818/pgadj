"""Compare result bags and validate unordered LIMIT against the imported graph."""
from collections import Counter, defaultdict
import json

from pokec_load import data


def bag(rows):
    return Counter(json.dumps(row, sort_keys=True, allow_nan=False) for row in rows)


class Oracle:
    def __init__(self, path):
        self.nodes, edges = data(path)
        self.out = defaultdict(list)
        self.forward, self.reverse = defaultdict(list), defaultdict(list)
        for i, edge in enumerate(edges):
            self.forward[edge['s']].append((i, edge['d']))
            self.reverse[edge['d']].append((i, edge['s']))
            self.out[edge['s']].append(edge['d'])

    def user(self, key):
        return dict(kind='vertex', labels=['User'], properties=self.nodes[key])

    def long_witness(self, seed, target):
        # Pattern long has three outgoing hops and one incoming hop.
        # Even the final incoming arc must be a different relationship.
        for i, a in self.forward[seed]:
            for j, b in self.forward[a]:
                if i == j:
                    continue
                for k, c in self.forward[b]:
                    if k in (i, j):
                        continue
                    for last, d in self.reverse[c]:
                        if last not in (i, j, k) and (target is None or d == target):
                            return True
        return False

    def multi(self, case, pg, neo):
        kind, seed = case['kind'], case['params']['id']
        normalized = []
        for row in pg:
            if kind == 'data':
                key, obj = row
                v = obj.copy()
                if v.pop('key') != key or v != self.user(key):
                    raise ValueError('Inconsistent projected ID or node')
                normalized.append([key, v])
            else:
                e1, m, e2 = (v.copy() for v in row)
                key = m.pop('key')
                if (e1.pop('start'), e1.pop('end'), e2.pop('start'), e2.pop('end')) != (seed, key, key, seed):
                    raise ValueError('Wrong cycle orientation or endpoints')
                normalized.append([e1, m, e2])
        if bag(normalized) != bag(neo):
            raise ValueError(f"Different multi-column results for {case['path']} {seed}")
        if kind == 'cycle':
            rel = dict(kind='edge', type='Friend', properties={})
            expected = [[rel, self.user(a), rel] for i, a in self.forward[seed]
                        for j, b in self.forward[a] if b == seed and i != j]
            if bag(normalized) != bag(expected):
                raise ValueError('Incorrect cycle multiplicity')
        elif len({row[0] for row in normalized}) != len(normalized):
            raise ValueError('Duplicate destination in distinct node projection')

    def check(self, case, pg, neo):
        kind, args = case['kind'], case['params']
        if kind in ('data', 'cycle'):
            self.multi(case, pg, neo)
            return
        pg = [obj.copy() if isinstance(obj, dict) else obj for obj in pg]
        for obj in pg:
            if isinstance(obj, dict) and obj.get('kind') == 'vertex':
                key = obj.pop('key')
                if kind == 'user_temp':
                    if key >= 0:
                        raise ValueError('Missing generated vertex key')
                elif key != obj['properties']['id']:
                    raise ValueError('Wrong imported vertex key')
            elif isinstance(obj, dict) and obj.get('kind') == 'edge':
                if (obj.pop('start'), obj.pop('end')) != (args['from'], args['to']):
                    raise ValueError('Wrong relationship direction')
        if kind == 'long':
            seed = args['id']
            for rows in (pg, neo):
                if len(rows) != int(self.long_witness(seed, None)):
                    raise ValueError('Wrong long pattern LIMIT cardinality')
                if rows:
                    key = rows[0]['properties']['id']
                    if rows[0] != self.user(key) or not self.long_witness(seed, key):
                        raise ValueError('Missing trail for unordered long LIMIT')
            return
        if kind == 'limit':
            # ORDER BY is absent. Check membership independently on each side.
            ids = self.out[args['id']]
            for rows in (pg, neo):
                if len(rows) != int(bool(ids)) or (ids and rows[0] not in [self.user(i) for i in ids]):
                    raise ValueError(f"Illegal LIMIT result for {case['path']} {args}")
            return
        if bag(pg) != bag(neo):
            raise ValueError(f"Different results for {case['path']} {args}")
        if kind == 'reach':
            if len(pg) != len(set(pg)) or not set(pg).issubset(self.nodes):
                raise ValueError('Invalid distinct destination IDs')
            return
        if kind == 'node':
            expected = [self.user(args['id'])]
        elif kind in ('neighbors', 'filtered'):
            expected = [i for i in self.out[args['id']] if kind == 'neighbors' or self.nodes[i]['age'] >= 18]
        elif kind == 'user_temp':
            expected = [dict(kind='vertex', labels=['UserTemp'], properties={'id': args['id']})]
        elif kind == 'temp':
            expected = [dict(kind='edge', type='Temp', properties={})]
        else:
            expected = []
        if bag(pg) != bag(expected):
            raise ValueError(f"Unexpected result for {case['path']} {args}")
