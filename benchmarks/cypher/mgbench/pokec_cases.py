"""Select native upstream Pokec queries. No query text or parameter generation here."""
import argparse
import json
from pathlib import Path
import sys

CASES = {
    # P0-0
    "pokec/small/arango/expansion_1": "neighbors",
    "pokec/small/arango/expansion_1_with_filter": "filtered",
    "pokec/small/create/edge": "edge",
    "pokec/small/update/vertex_on_property": "update",
    "pokec/small/basic/single_vertex_property_update_update": "update",
    "pokec/small/basic/expansion_1_analytical": "neighbors",
    "pokec/small/basic/expansion_1_with_filter_analytical": "filtered",
    "pokec_traversals/small/traversals/expansion_1_analytical": "neighbors",
    "pokec_traversals/small/traversals/expansion_1_with_filter_analytical": "filtered",
    # P0-1
    "pokec/small/arango/single_vertex_read": "node",
    "pokec/small/match/pattern_short": "limit",
    "pokec/small/match/vertex_on_label_property": "node",
    "pokec/small/match/vertex_on_label_property_index": "node",
    "pokec/small/match/vertex_on_property": "node",
    "pokec/small/basic/single_vertex_read_read": "node",
    "pokec/small/basic/pattern_short_analytical": "limit",
    "pokec_traversals/small/traversals/pattern_short_analytical": "limit",
    # P0-2
    "pokec/small/arango/unwind_range_vertex_write": "batch",
    "pokec/small/arango/single_vertex_write": "user_temp",
    "pokec/small/arango/single_edge_write": "temp",
    "pokec/small/create/pattern": "pair",
    "pokec/small/create/vertex": "empty",
    "pokec/small/create/vertex_big": "large",
    "pokec/small/basic/single_vertex_write_write": "user_temp",
    "pokec/small/basic/single_edge_write_write": "temp",
}

READS = {'neighbors', 'filtered', 'node', 'limit'}
OBJECTS = {'node', 'limit', 'user_temp', 'temp'}


def samples(source, count=4):
    sys.path.insert(0, str(Path(source).resolve() / 'tests/mgbench'))
    import benchmark
    import helpers
    from benchmark_context import BenchmarkContext

    available = helpers.get_available_workloads()
    context = BenchmarkContext(vendor_name='neo4j')
    for path, kind in CASES.items():
        workload, size, group, key = path.split('/')
        cls, groups = available[workload]
        func = getattr(cls(size, context), dict(groups[group])[key])
        queries = benchmark.get_queries(func, count if kind in READS else 1)
        for q, p in queries:
            yield dict(path=path, kind=kind, query=q, params=p,
                       types='jsonb' if kind in OBJECTS else 'bigint')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='Memgraph source root')
    args = parser.parse_args()
    for case in samples(args.source):
        print(json.dumps(case, ensure_ascii=False))
