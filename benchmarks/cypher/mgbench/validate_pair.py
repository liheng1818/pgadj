"""Read-only integration check using upstream Pokec and the C++ validation mode."""
import argparse
import os
from pathlib import Path
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='Prepared Memgraph source directory')
    parser.add_argument('client', type=Path, help='Built tests/mgbench/client')
    parser.add_argument('--address', default='127.0.0.1')
    parser.add_argument('--port', type=int, default=7687)
    parser.add_argument('--database', default='neo4j')
    args = parser.parse_args()
    up = args.source.resolve() / 'tests/mgbench'
    if not (up / 'pgadj.hpp').exists() or not args.client.is_file():
        parser.error('Prepare mgbench and build its C++ client first')
    sys.path.insert(0, str(up))
    import benchmark
    from benchmark_context import BenchmarkContext
    from runners import BoltClient
    from workloads.pokec import Pokec

    def client(vendor):
        return BoltClient(BenchmarkContext(
            vendor_name=vendor, client_binary=str(args.client.resolve()),
            client_bolt_address=args.address, databases=args.database, authorization=False,
            vendor_args={'preloaded': '1', 'bolt-port': str(args.port)},
        ))

    os.environ['PGADJ_TYPES'] = 'bigint'
    pg, neo = client('pgadj'), client('neo4j')
    workload = Pokec('small', BenchmarkContext(vendor_name='neo4j'))
    queries = benchmark.get_queries(workload.benchmark__arango__expansion_1, 8)
    total = 0
    for query in queries:
        left, = pg.execute(queries=[query], validation=True)
        right, = neo.execute(queries=[query], validation=True)
        # Cypher without ORDER BY has no ordering guarantee. Preserve duplicates.
        if (left['input_sha256'] != right['input_sha256']
                or sorted(left['results'].values()) != sorted(right['results'].values())):
            raise SystemExit(f'Pokec expansion_1 mismatch for {query[1]}')
        total += len(left['results'])
    if not total:
        raise SystemExit('All samples were empty. Check the preloaded Pokec Small data.')
    print(f'PASS: {len(queries)} identical inputs, {total} matching neighbors')


if __name__ == '__main__':
    main()
