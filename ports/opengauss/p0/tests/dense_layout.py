"""Physical directory fixtures. Nothing is committed."""
from lifecycle import DB, call, graph, require, words


def exercise(db):
    db.query('BEGIN')
    try:
        call(db, "create_person(1,'owner')")
        call(db, "create_person(2,'peer')")
        x, y = (int(r[0]) for r in db.query('SELECT x1ref FROM pgadj_p0.person ORDER BY kid'))
        pack = int(call(db, f'pack_peer({y},65535)'))
        loop = int(call(db, f'pack_peer({x},0)'))
        shard = int(call(db, f'put_block(ARRAY[-3::bigint,{x},65535,1,0,0,1,0,'
                             f'{pack},-9]||array_fill(0::bigint,ARRAY[118]))'))
        group = int(call(db, f'put_block(ARRAY[-2::bigint,{x},65535,1,0,0,0,0]||'
                             f'array_fill({shard}::bigint,ARRAY[64])||array_fill(0::bigint,ARRAY[56]))'))
        marker = (group & ((1 << 48)-1)) - (1 << 48)
        items = [marker, 0, loop, 1]
        for t in range(1, 111):
            items.extend([(t << 48) | (y & ((1 << 48)-1)), t+10])
        for n in (2, 4, len(items)):
            root = call(db, f'build_directory({x},ARRAY{items[:n]}::bigint[])')
            db.query(f'UPDATE pgadj_p0.x1 SET dense_root={root} WHERE ctid=pgadj_p0.pos({x})')
            require(call(db, f'dense_route({x},65535,9)') == str(shard), 'wrong route')
            require(call(db, f'dense_route({x},111,1)') == '0', 'missing type')
            require(words(call(db, f'arcs({x},65535,-1)')) == [pack, -9], 'missing incoming')
            require(call(db, f'arcs({x},65535,1)') == '{}', 'direction filter')
            require(len(words(call(db, f'arcs({x})'))) == n, 'wrong cursor size')
            if n == 2:
                require(int(root) == group and int(call(db, f'walk({x},1)')) == y, 'direct root')
            else:
                require(int(call(db, f'dense_route({x},0,1)')) == -1, 'compact route')
                require(words(call(db, f'arcs({x},0,-1)')) == [loop, 1], 'loop direction')
        require(len(words(call(db, f'dense_refs({x})'))) == 6, 'directory levels')
        require(int(call(db, f'word({root},0)')) == -4, 'expected branch')
        require(call(db, f'bucket(1)') == '37', 'bucket mapping changed')
        print('Dense direct, compact, multi-level directory, walk and filters PASS')
    finally:
        db.query('ROLLBACK')


if __name__ == '__main__':
    with DB() as db:
        require(not graph(db)[0], 'use a fresh P0 database')
        exercise(db)
