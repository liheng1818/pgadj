"""Integration check using upstream Pokec and the C++ validation mode."""
import argparse
from collections import Counter
import os
from pathlib import Path
import shutil
import sys

from pokec_audit import verify_state
from pokec_cases import CASES, READS, samples
from pokec_check import Oracle


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='Prepared Memgraph source directory')
    parser.add_argument('client', type=Path, help='Built tests/mgbench/client')
    parser.add_argument('--fixture', type=Path, default=Path('pokec_small_import.cypher'))
    parser.add_argument('--address', default='127.0.0.1')
    parser.add_argument('--port', type=int, default=7687)
    parser.add_argument('--database', default='neo4j')
    parser.add_argument('--include-writes', action='store_true',
                        help='Commits writes to BOTH databases. Use disposable copies only.')
    args = parser.parse_args()
    up = args.source.resolve() / 'tests/mgbench'
    if not (up / 'pgadj.hpp').exists() or not args.client.is_file():
        parser.error('Prepare mgbench and build its C++ client first')
    sys.path.insert(0, str(up))
    from benchmark_context import BenchmarkContext
    from runners import BoltClient

    def client(vendor):
        return BoltClient(BenchmarkContext(
            vendor_name=vendor, client_binary=str(args.client.resolve()),
            client_bolt_address=args.address, databases=args.database, authorization=False,
            vendor_args={'preloaded': '1', 'bolt-port': str(args.port)},
        ))

    if args.include_writes and not all(shutil.which(tool) for tool in ('gsql', 'cypher-shell')):
        parser.error('Add gsql and cypher-shell to PATH for post-write verification')
    oracle = Oracle(args.fixture)
    pg, neo = client('pgadj'), client('neo4j')
    passed = Counter()
    rows = 0
    cases = sorted(samples(args.source), key=lambda c: c['kind'] not in READS)
    expected = Counter({path: 4 if kind in READS else 1 for path, kind in CASES.items()
                        if args.include_writes or kind in READS})
    selected = [case for case in cases if args.include_writes or case['kind'] in READS]
    if Counter(case['path'] for case in selected) != expected:
        raise SystemExit('Incomplete or duplicate upstream query samples')
    if args.include_writes:
        verify_state(args, [], oracle.nodes)
    for case in selected:
        os.environ['PGADJ_TYPES'] = case['types']
        os.environ['PGADJ_VALIDATE_OBJECTS'] = '1'
        query = (case['query'], case['params'])
        left, = pg.execute(queries=[query], validation=True)
        right, = neo.execute(queries=[query], validation=True)
        if left['input_sha256'] != right['input_sha256']:
            raise SystemExit(f"Different inputs for {case['path']}")
        oracle.check(case, left["objects"], right["objects"])
        rows += len(left['results'])
        passed[case['path']] += 1
    if passed != expected:
        raise SystemExit('Not all selected samples completed')
    if not rows:
        raise SystemExit('No result rows. Check both Pokec Small imports.')
    print(f'Matched inputs and results for {len(passed)} templates, {sum(passed.values())} inputs, {rows} rows.')
    if args.include_writes:
        verify_state(args, cases, oracle.nodes)
        print('Verified writes and both adjacency directions.')


if __name__ == '__main__':
    main()
