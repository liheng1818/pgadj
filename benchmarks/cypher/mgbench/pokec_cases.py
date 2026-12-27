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
    # P1-1 fixed-length chains, cycle and mixed-direction pattern
    "pokec/small/arango/expansion_2": "reach",
    "pokec/small/arango/expansion_2_with_filter": "reach",
    "pokec/small/arango/expansion_3": "reach",
    "pokec/small/arango/expansion_3_with_filter": "reach",
    "pokec/small/arango/expansion_4": "reach",
    "pokec/small/arango/expansion_4_with_filter": "reach",
    "pokec/small/match/pattern_cycle": "cycle",
    "pokec/small/match/pattern_long": "long",
    "pokec/small/basic/expansion_2_analytical": "reach",
    "pokec/small/basic/expansion_2_with_filter_analytical": "reach",
    "pokec/small/basic/expansion_3_analytical": "reach",
    "pokec/small/basic/expansion_3_with_filter_analytical": "reach",
    "pokec/small/basic/expansion_4_analytical": "reach",
    "pokec/small/basic/expansion_4_with_filter_analytical": "reach",
    "pokec/small/basic/pattern_cycle_analytical": "cycle",
    "pokec/small/basic/pattern_long_analytical": "long",
    "pokec_traversals/small/traversals/expansion_2_analytical": "reach",
    "pokec_traversals/small/traversals/expansion_2_with_filter_analytical": "reach",
    "pokec_traversals/small/traversals/expansion_3_analytical": "reach",
    "pokec_traversals/small/traversals/expansion_3_with_filter_analytical": "reach",
    "pokec_traversals/small/traversals/expansion_4_analytical": "reach",
    "pokec_traversals/small/traversals/expansion_4_with_filter_analytical": "reach",
    "pokec_traversals/small/traversals/expansion_5_analytical": "reach",
    "pokec_traversals/small/traversals/expansion_5_with_filter_analytical": "reach",
    "pokec_traversals/small/traversals/pattern_cycle_analytical": "cycle",
    "pokec_traversals/small/traversals/pattern_long_analytical": "long",
    # P1-1 variable-length patterns
    "pokec/small/arango/neighbours_2": "reach",
    "pokec/small/arango/neighbours_2_with_filter": "reach",
    "pokec/small/arango/neighbours_2_with_data": "data",
    "pokec/small/arango/neighbours_2_with_data_and_filter": "data",
    "pokec/small/basic/neighbours_2_analytical": "reach",
    "pokec/small/basic/neighbours_2_with_filter_analytical": "reach",
    "pokec/small/basic/neighbours_2_with_data_analytical": "data",
    "pokec/small/basic/neighbours_2_with_data_and_filter_analytical": "data",
    "pokec/small/basic/neighbours_3_with_data_and_filter_analytical": "data",
    "pokec/small/basic/neighbours_4_with_data_and_filter_analytical": "data",
    "pokec_traversals/small/traversals/neighbours_2_analytical": "reach",
    "pokec_traversals/small/traversals/neighbours_2_with_filter_analytical": "reach",
    "pokec_traversals/small/traversals/neighbours_2_with_data_analytical": "data",
    "pokec_traversals/small/traversals/neighbours_2_with_data_and_filter_analytical": "data",
    "pokec_traversals/small/traversals/neighbours_3_with_data_and_filter_analytical": "data",
    "pokec_traversals/small/traversals/neighbours_4_with_data_and_filter_analytical": "data",
    "pokec_traversals/small/traversals/neighbours_5_with_data_and_filter_analytical": "data",
}

READS = {'neighbors', 'filtered', 'node', 'limit', 'long', 'cycle', 'reach', 'data'}
OBJECTS = {'node', 'limit', 'user_temp', 'temp', 'long'}
MULTI = {'cycle': 'jsonb,jsonb,jsonb', 'data': 'bigint,jsonb'}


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
                       types=MULTI.get(kind, 'jsonb' if kind in OBJECTS else 'bigint'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='Memgraph source root')
    args = parser.parse_args()
    for case in samples(args.source):
        print(json.dumps(case, ensure_ascii=False))
