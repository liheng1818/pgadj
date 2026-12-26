"""Repeatable, paginated Dense maintenance for the mutable test graph."""
import argparse
import json
import time

from lifecycle import DB, call, require


def sweep(db, batch_size):
    result = dict(scanned=0, candidates=0, deferred=0, changes=0)
    last = None
    while True:
        after = '' if last is None else f'WHERE kid>{last}'
        rows = db.query(f'SELECT kid,pgadj_p0.word(x1ref,0),pgadj_p0.word(x1ref,5) '
                        f'FROM pgadj_p0.person {after} ORDER BY kid LIMIT {batch_size}')
        if not rows:
            return result
        for key, flags, root in rows:
            last = int(key)
            result['scanned'] += 1
            if flags != '0' or root == '0':
                continue
            result['candidates'] += 1
            # Each invocation re-resolves the business key and commits
            # separately. Concurrent churn can defer work to the next pass.
            n = int(call(db, f'maintain_dense({last})'))
            if n < 0:
                result['deferred'] += 1
            else:
                result['changes'] += n


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--passes', type=int, default=1)
    parser.add_argument('--batch-size', type=int, default=128)
    parser.add_argument('--interval', type=float, default=5)
    args = parser.parse_args()
    require(args.passes > 0 and args.batch_size > 0 and args.interval >= 0, 'invalid schedule')
    with DB('pgadj_p2_maintenance') as db:
        for i in range(args.passes):
            if i:
                time.sleep(args.interval)
            print(json.dumps(sweep(db, args.batch_size)), flush=True)
