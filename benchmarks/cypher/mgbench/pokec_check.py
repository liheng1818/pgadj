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
        for edge in edges:
            self.out[edge['s']].append(edge['d'])

    def user(self, key):
        return dict(kind='vertex', labels=['User'], properties=self.nodes[key])

    def check(self, case, pg, neo):
        kind, args = case['kind'], case['params']
        for obj in pg:
            if isinstance(obj, dict) and obj.get('kind') == 'vertex':
                if obj.pop('key') != obj['properties']['id']:
                    raise ValueError('Wrong imported vertex key')
        if kind == 'limit':
            # ORDER BY is absent. Check membership independently on each side.
            ids = self.out[args['id']]
            for rows in (pg, neo):
                if len(rows) != int(bool(ids)) or (ids and rows[0] not in [self.user(i) for i in ids]):
                    raise ValueError(f"Illegal LIMIT result for {case['path']} {args}")
            return
        if bag(pg) != bag(neo):
            raise ValueError(f"Different results for {case['path']} {args}")
        if kind == 'node':
            expected = [self.user(args['id'])]
        elif kind in ('neighbors', 'filtered'):
            expected = [i for i in self.out[args['id']] if kind == 'neighbors' or self.nodes[i]['age'] >= 18]
        else:
            expected = []
        if bag(pg) != bag(expected):
            raise ValueError(f"Unexpected result for {case['path']} {args}")
