"""Multi-session snapshot regression on an empty fixed-ring database."""
from test_db import DB, require


def check_snapshots(writer, refs):
    # Restore each route before taking the next snapshot.
    x, xd, dest = refs['x1'], refs['xd'], refs['hot32']
    with DB() as reader:
        for r, route in [(x[0], -1), (xd[0], 0), (dest[-1], 32)]:
            walk = f'SELECT pgadj_p0.walk({x[0]},1,{route})'
            change = f'SELECT pgadj_p0.replace_arc({r},{x[2]},17)'
            reader.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
            require(reader.one(walk) == str(x[1]), 'bad seed')
            writer.query('BEGIN')
            writer.one(change)
            require(writer.one(walk) == str(x[2]), 'own write missing')
            require(reader.one(walk) == str(x[1]), 'dirty adjacency')
            writer.query('ROLLBACK')
            require(writer.one(walk) == str(x[1]), 'rollback failed')
            writer.one(change)
            require(reader.one(walk) == str(x[1]), 'repeatable-read snapshot changed')
            reader.query('COMMIT')
            require(reader.one(walk) == str(x[2]), 'new snapshot failed')
            writer.one(f'SELECT pgadj_p0.replace_arc({r},{x[1]},18)')
            require(reader.one(walk) == str(x[1]), 'restore failed')


def state(db, case):
    if case == 'xd':
        rows = db.query('SELECT pgadj_p0.ref(2,ctid),payload[2],payload[3],payload[4] '
                        'FROM pgadj_p0.xd WHERE payload[1]=1')
    else:
        kind, table, where = (1, 'x1', 'flags=1') if case == 'x1' else (3, 'dense', 'shard>0')
        rows = db.query(f'SELECT pgadj_p0.ref({kind},ctid),writes,peer,eid '
                        f'FROM pgadj_p0.{table} WHERE {where}')
    return {int(r): (int(w), int(peer), int(eid)) for r, w, peer, eid in rows}


def references(db, n):
    rows = db.query('SELECT x1ref,pgadj_p0.word(x1ref,4) FROM pgadj_p0.person ORDER BY kid')
    require(len(rows) == n, 'unexpected node count')
    x, xd = zip(*[(int(a), int(b)) for a, b in rows])
    leaves = tuple(int(r[0]) for r in db.query(
        f'SELECT pgadj_p0.word(pgadj_p0.word({x[0]},5),i) FROM generate_series(1,32) i ORDER BY i'))
    require(len(set(leaves)) == 32, 'dense directory aliases')
    refs = {'x1': x, 'xd': xd, 'hot32': leaves}
    for case in ['x1', 'xd', 'hot32']:
        require(len(set(refs[case])) == len(refs[case]) and set(state(db, case)) == set(refs[case]),
                case + ' row identity mismatch')
    return refs


if __name__ == '__main__':
    with DB() as writer:
        require(writer.one('SELECT pgadj_p0.seed(256)') == '256', 'seed failed')
        check_snapshots(writer, references(writer, 256))
        print('PASS')
