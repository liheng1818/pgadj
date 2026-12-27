#!/usr/bin/env python3
"""Destructive only to its own fixtures. Requires an empty, private P0 database."""
import argparse
import json
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor

from test_db import DB, require


def call(db, expr):
    return db.one('SELECT pgadj_p0.' + expr)


def expect_error(db, expr, reason):
    try:
        call(db, expr)
    except RuntimeError as exc:
        require(reason in str(exc), str(exc))
    else:
        raise RuntimeError('expected rejection of ' + expr)


def unpack(packed):
    # Independent of the C++ codec, including signed bigint values.
    if not packed:
        return 0, None
    return (1 << 48) | (packed & ((1 << 48)-1)), (packed >> 48) & 65535


def words(value):
    if value == "{}":
        return []
    return list(map(int, value.strip('{}').split(',')))


def bucket(eid):
    mask = (1 << 64)-1
    z = abs(eid)
    z = ((z ^ (z >> 30)) * 0xbf58476d1ce4e5b9) & mask
    z = ((z ^ (z >> 27)) * 0x94d049bb133111eb) & mask
    return (z ^ (z >> 31)) & 63


def dense_pairs(blocks, owner, root, physical=False):
    """Decode the raw Ustore columns without the extension's C++ reader."""
    pairs = []
    groups = set()
    compact = Counter()

    def fetch(ref):
        require(ref in blocks, 'aliased or missing Dense block')
        b = blocks.pop(ref)
        require(b[1] == owner and len(b) == 128, 'foreign Dense block')
        return b

    def tree(addr, t, slot, depth=0):
        page = fetch(addr)
        tag, _, typ, n, ordinal = page[:5]
        require(depth < 12 and (typ, ordinal) == (t, slot), 'invalid tree path')
        if tag == -6:
            require(0 < n <= 60 and not any(page[8+2*n:]), 'bad leaf')
            return page[8:8+2*n], depth
        require(tag == -7 and 0 < n <= 40 and not any(page[8+3*n:]), 'bad internal')
        data, height = [], None
        for k in range(n):
            p, e, child = page[8+3*k:11+3*k]
            branch, child_height = tree(child, t, slot, depth+1)
            require(height in (None, child_height), 'unequal leaf depths')
            height = child_height
            require(branch[-2:] == [p, e], 'stale upper bound')
            data.extend(branch)
        return data, height

    def visit(ref, typ=None):
        b = fetch(ref)
        tag, _, t, n = b[:4]
        if tag == -2:
            require((typ is None or t == typ) and t not in groups and not compact[t],
                    'duplicate Dense type')
            groups.add(t)
            heads = b[8:72]
            require(1 <= n <= 64 and len(set(heads)) == n, 'invalid fanout')
            for leaf in dict.fromkeys(heads):
                j = heads.index(leaf)
                step = 64 // heads.count(leaf)
                require(step & (step-1) == 0 and j < step and
                        heads[j::step] == [leaf]*(64//step), 'bad virtual buckets')
                a = fetch(leaf)
                require(a[0] in (-3, -5) and a[2] == t and a[4] == j, 'bad shard')
                counts = [0, 0, 0]
                if a[0] == -5:
                    data, _ = tree(a[8], t, j)
                    require(len(data) == a[3]*2 and not any(a[9:]), 'bad tree size')
                else:
                    require(0 <= a[3] <= 60 and not any(a[8+2*a[3]:]), 'bad shard size')
                    data = a[8:8+2*a[3]]
                last = None
                for peer, eid in zip(data[::2], data[1::2]):
                    other, actual = unpack(peer)
                    slot = (abs(eid) >> 48) & 63 if physical else bucket(eid)
                    require(t == actual and heads[slot] == leaf, 'bad routing')
                    if a[0] == -5:
                        key = (1 if other == owner else (2 if eid < 0 else 0), other, abs(eid))
                        require(last is None or last < key, 'unsorted leaf')
                        last = key
                    counts[2 if other == owner else int(eid < 0)] += 1
                    pairs.extend((peer, eid))
                require(counts == a[5:8], 'wrong local degrees')
            return t
        require(typ is None and tag in (-1, -4) and 0 < n <= 60, 'bad directory')
        high = -1
        for i in range(n):
            a, e = b[8+2*i:10+2*i]
            if tag == -4:
                require(a > high and a == visit(e), 'invalid upper bound')
                high = a
            else:
                t = unpack(a)[1]
                require(t >= high, 'unsorted directory')
                high = t
                if e:
                    compact[t] += 1
                    require(t not in groups and compact[t] <= 8, 'split type')
                    pairs.extend((a, e))
                else:
                    visit((3 << 48) | (a & ((1 << 48)-1)), t)
        return high

    if root:
        visit(root)
    return pairs, groups | set(compact)


def graph(db):
    """Independently match every physical slot against the business tables."""
    people = {int(k): int(r) for k, r in db.query('SELECT kid,x1ref FROM pgadj_p0.person')}
    live = set(people.values())
    require(len(live) == len(people), 'aliased X1 in person')
    edges = Counter()
    physical = db.one("SELECT count(*) FROM pg_attribute WHERE attrelid='pgadj_p0.edge'::regclass "
                      "AND attname='eid' AND NOT attisdropped") == '0'
    key = 'ctid' if physical else 'eid'
    for e, s, d, t in db.query(f'SELECT {key},src,dst,rel_type FROM pgadj_p0.edge'):
        if physical:
            block, offset = map(int, e.strip('()').split(','))
            e = (block << 16) | offset
        s, d, e = int(s), int(d), int(e)
        require(s in live and d in live and e > 0, 'dangling endpoint')
        edges[s, d, e, int(t)] += 1
        if d != s:
            edges[d, s, -e, int(t)] += 1
    routes = {}
    actual = Counter()
    seen = set()
    xd = {int(r): words(payload) for r, payload in
          db.query('SELECT pgadj_p0.ref(2,ctid),payload FROM pgadj_p0.xd')}
    blocks = {int(r[0]): list(map(int, r[1:])) for r in
              db.query('SELECT pgadj_p0.ref(3,ctid),d.* FROM pgadj_p0.dense d')}
    rows = db.query('SELECT pgadj_p0.ref(1,ctid),xdref,dense_root,peer,eid,r2,e2,r3,e3,r4,e4,r5,e5,'
                    'coalesce(pgadj_p0.walk(pgadj_p0.ref(1,ctid),1),0),'
                    'pgadj_p0.arcs(pgadj_p0.ref(1,ctid)),pgadj_p0.frame(pgadj_p0.ref(1,ctid)) FROM pgadj_p0.x1')
    for row in rows:
        r, ref, root, *pairs, first = map(int, row[:-2])
        frame = words(row[-1])
        if ref:
            require(not any(pairs) and ref in xd, 'nonempty inline or missing XD')
            image = xd.pop(ref)
            require(image == frame and image[2] in (14, 30, 62, 94), 'wrong XD image')
            pairs = image[4:]
        else:
            require(frame[2] == 5 and frame[4:] == pairs, 'wrong X1 image')
        require(frame[:2] == [0, r] and len(pairs) == frame[2]*2, 'owner/capacity mismatch')
        dense, types = dense_pairs(blocks, r, root, physical)
        end = 2*frame[3]
        require(not any(pairs[end:]), 'nonempty spare slot')
        pairs = pairs[:end]
        require(not any(unpack(v)[1] in types for v in pairs[::2]), 'sparse/Dense overlap')
        pairs.extend(dense)
        require((words(row[-2]) if row[-2] != '{}' else []) == pairs, 'wrong native scan')
        require(r in live and first == (unpack(pairs[0])[0] if pairs else 0), 'wrong first hop')
        seen.add(r)
        for peer, eid in zip(pairs[::2], pairs[1::2]):
            peer, rel_type = unpack(peer)
            require(peer in live and eid, 'broken or noncompact arc')
            if physical:
                handle = abs(eid)
                require(handle >> 54 == 5, 'unexpected EdgeRef format')
                tid = handle & ((1 << 48)-1)
                require(routes.setdefault(tid, handle)==handle, 'route differs at two ends')
                eid = tid if eid > 0 else -tid
            actual[r, peer, eid, rel_type] += 1
    require(not blocks, 'orphan Dense rows')
    require(not xd, 'orphan XD rows')
    require(seen == live and edges == actual, 'missing or unexpected directional arc')
    return people, actual


def check_edits(db):
    db.query('BEGIN')
    try:
        for i in range(1, 9):
            call(db, f"create_person({i},'v')")
        for typ in (0, 1, 32767, 32768, 65535):
            x = db.one('SELECT x1ref FROM pgadj_p0.person WHERE kid=1')
            raw = call(db, f'pack_peer({x},{typ})')
            require(unpack(int(raw)) == (int(x), typ) and
                    call(db, f'peer_ref({raw})') == x and
                    int(call(db, f'arc_type({raw})')) == typ, 'type codec')
        for eid, (s, d) in enumerate([(1, 2), (2, 1), (1, 2), (1, 1), (3, 1)], 1):
            typ = [0, 65535, 1, 32768, 32767][eid-1]
            require(call(db, f'add_edge({s},{d},{eid},{typ})') == 't', 'insert failed')
        require(sum(graph(db)[1].values()) == 9, 'bad self loop or parallel edges')
        db.query('SAVEPOINT full_row')
        require(call(db, 'add_edge(4,1,99,65535)') == 't', 'promotion failed')
        require(sum(graph(db)[1].values()) == 11, 'promotion changed adjacency')
        db.query('ROLLBACK TO SAVEPOINT full_row')
        require(sum(graph(db)[1].values()) == 9, 'overflow left a half edge')
        require(call(db, 'delete_person(2,true)') == 't', 'detach failed')
        require(sum(graph(db)[1].values()) == 3, 'bad compacted adjacency')
    finally:
        db.query('ROLLBACK')
    require(graph(db) == ({}, Counter()), 'rollback changed graph')


def old_writer(reader, writer):
    # A transaction with an obsolete snapshot must not resurrect a relationship.
    for k in (90, 91):
        call(writer, f"create_person({k},'old')")
    reader.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    try:
        require(len(graph(reader)[0]) == 2, 'old snapshot setup')
        call(writer, 'delete_person(91)')
        try:
            result = call(reader, 'add_edge(90,91,81)')
        except RuntimeError as exc:
            require(any(t in str(exc).lower() for t in
                        ('serialize', 'concurrent', 'no rows', 'missing or immutable')), str(exc))
        else:
            require(result == 'f', 'stale writer accepted a deleted endpoint')
    finally:
        reader.query('ROLLBACK')
    require(graph(writer)[1] == Counter(), 'stale edge became visible')
    call(writer, 'delete_person(90)')


def contention(holder, waiter, observer, rounds):
    """Wait for a genuine lock wait in the server before resolving its blocker."""
    pid = int(waiter.one('SELECT pg_backend_pid()'))
    lock_sql = ("SELECT count(*) FROM pg_locks WHERE locktype='advisory' "
                f"AND NOT granted AND pid={pid}")
    with ThreadPoolExecutor(max_workers=1) as worker:
        for n in range(rounds):
            src, dst = 2*n+1, 2*n+2
            for kid in (src, dst):
                call(holder, f"create_person({kid},'race')")
            victim = src if n % 2 else dst
            add = f'add_edge({src},{dst},{n+1})'
            delete = f'delete_person({victim},true)'
            first, second = (delete, add) if (n//2) % 2 == 0 else (add, delete)
            rollback = (n//4) % 2 == 1
            holder.query('BEGIN')
            try:
                require(call(holder, first) == 't', 'first mutation failed')
                future = worker.submit(call, waiter, second)
                until = time.monotonic() + 5
                while observer.one(lock_sql) == '0':
                    if future.done():
                        raise RuntimeError(f'no wait for {second}: {future.result()}')
                    require(time.monotonic() < until, 'advisory wait not observed')
                    time.sleep(.01)
                holder.query('ROLLBACK' if rollback else 'COMMIT')
            except Exception:
                holder.query('ROLLBACK')
                raise
            expected = 'f' if first == delete and not rollback else 't'
            require(future.result(timeout=10) == expected, 'incorrect result after wait')
            people, arcs = graph(observer)
            survives = first == delete and rollback
            require((victim in people) == survives and len(arcs) == (2 if survives else 0),
                    'bad state after concurrent deletion')
            for kid in (src, dst):
                call(holder, f'delete_person({kid},true)')
            require(graph(observer) == ({}, Counter()), 'race cleanup failed')
    return rounds


def create_batch(db, start, n):
    count = db.one("SELECT count(pgadj_p0.create_person(i,'test-'||i)) "
                   f"FROM generate_series({start},{start+n-1}) i")
    require(int(count) == n, 'incomplete create batch')


def reuse(writer, reader, timeout):
    create_batch(writer, 1, 680)
    # Each deleted X1 had an incoming or outgoing edge to a retained node.
    writer.one('SELECT count(pgadj_p0.add_edge(i, i-150, i)) FROM generate_series(151,300) i')
    writer.one('SELECT count(pgadj_p0.add_edge(i-300, i, i)) FROM generate_series(301,450) i')
    expect_error(writer, 'delete_person(151)', 'person still has relationships')
    reader.query('BEGIN ISOLATION LEVEL REPEATABLE READ')
    before = graph(reader)
    require(len(before[0]) == 680 and len(before[1]) == 600, 'bad seed')
    retired = {r: k for k, r in before[0].items() if 151 <= k <= 450}
    require(len(retired) == 300, 'bad retirement set')
    pages = {r >> 16 for r in retired}
    writer.query('BEGIN')
    call(writer, 'delete_person(151,true)')
    require(graph(reader) == before, 'dirty delete')
    writer.query('ROLLBACK')
    require(graph(writer) == before, 'detach rollback')
    writer.one('SELECT count(pgadj_p0.delete_person(i,true)) FROM generate_series(151,450) i')
    now, arcs = graph(writer)
    require(len(now) == 380 and not arcs, 'detach leaked edges')
    writer.query('VACUUM pgadj_p0.x1')
    create_batch(writer, 1001, 140)
    require(graph(reader) == before, 'old snapshot lost vertices or adjacency')
    now, arcs = graph(writer)
    require(not arcs and retired.keys().isdisjoint(now.values()), 'premature reuse')
    same_pages = sum(k >= 1001 and r >> 16 in pages for k, r in now.items())
    reader.query('COMMIT')
    require(graph(reader) == (now, arcs), 'new snapshot differs')

    # Ustore decides when to prune and where to insert. A matching page alone
    # is not evidence. Require a new business key at the exact old RowPtr.
    until = time.monotonic() + timeout
    attempt = 0
    while time.monotonic() < until:
        # A recent delete can release payload bytes while retaining its
        # RowPtr. Cycle a bounded batch to put pressure on those same pages.
        # Only remove rows created by this test, never unrelated keys.
        if attempt:
            start = 1200+(attempt-1)*480
            writer.one('SELECT count(pgadj_p0.delete_person(i,true)) '
                       f'FROM generate_series({start},{start+479}) i')
        time.sleep(.4)
        writer.query('VACUUM pgadj_p0.x1')
        create_batch(writer, 1200+attempt*480, 480)
        attempt += 1
        now, arcs = graph(reader)
        require(not arcs and len(now) == 1000, 'stale adjacency or unexpected row count')
        matches = [(r, k) for k, r in now.items() if r in retired]
        if matches:
            r, fresh = matches[0]
            former = retired[r]
            require(fresh >= 1200 and call(writer, f'add_edge(1,{former},991)') == 'f',
                    'deleted key attached to replacement')
            require(call(writer, f'delete_person({former},true)') == 'f', 'stale deletion')
            require(call(writer, f'add_edge(1,{fresh},992)') == 't', 'new occupant not writable')
            after, arcs = graph(reader)
            require(after == now and arcs == Counter({(now[1], r, 992, 1): 1, (r, now[1], -992, 1): 1}),
                    'replacement edge mismatch')
            return dict(retired=len(retired), reused_while_reading=0, reused=len(matches),
                        same_page_inserts_while_reading=same_pages,
                        old_key=former, new_key=fresh, ctid=call(reader, f'pos({r})'),
                        batches=attempt)
    raise RuntimeError('no exact X1 reuse observed within timeout; check undo horizon and FSM')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--rounds', type=int, default=16)
    parser.add_argument('--timeout', type=int, default=60)
    args = parser.parse_args()
    require(args.rounds >= 8 and args.timeout >= 1, 'expected >=8 rounds and a positive timeout')
    with DB() as w, DB() as r, DB() as monitor:
        version = w.one('SELECT version()')
        require('opengauss' in version.lower() and '7.0.0' in version, version)
        require(len({db.one('SELECT pg_backend_pid()') for db in (w, r, monitor)}) == 3,
                'need three separate sessions')
        for table in ('person', 'edge', 'x1', 'xd', 'dense'):
            require(w.one(f'SELECT count(*) FROM pgadj_p0.{table}') == '0', 'use an empty test DB')
        check_edits(w)
        old_writer(r, w)
        races = contention(w, r, monitor, args.rounds)
        print(json.dumps(dict(blocked_races=races, result='PASS')), flush=True)
        print(json.dumps(dict(**reuse(w, r, args.timeout), result='PASS')), flush=True)


if __name__ == '__main__':
    main()
