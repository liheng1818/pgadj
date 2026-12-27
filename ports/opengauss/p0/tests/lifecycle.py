"""Decode X1, XD, Dense and both adjacency directions independently."""
from collections import Counter
from test_db import DB, require


def unpack(packed):
    # Independent of the C++ codec, including signed bigint values.
    if not packed:
        return 0, None
    return (1 << 48) | (packed & ((1 << 48)-1)), (packed >> 48) & 65535


def words(value):
    if value == "{}":
        return []
    return list(map(int, value.strip('{}').split(',')))


def dense_pairs(blocks, owner, root):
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
                for peer, edge_ref in zip(data[::2], data[1::2]):
                    other, actual = unpack(peer)
                    slot = (abs(edge_ref) >> 48) & 63
                    require(t == actual and heads[slot] == leaf, 'bad routing')
                    if a[0] == -5:
                        key = (1 if other == owner else (2 if edge_ref < 0 else 0), other, abs(edge_ref))
                        require(last is None or last < key, 'unsorted leaf')
                        last = key
                    counts[2 if other == owner else int(edge_ref < 0)] += 1
                    pairs.extend((peer, edge_ref))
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
    for e, s, d, t in db.query(f'SELECT ctid,src,dst,rel_type FROM pgadj_p0.edge'):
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
    rows = db.query('SELECT pgadj_p0.ref(1,ctid),xdref,dense_root,peer,edge_ref,r2,e2,r3,e3,r4,e4,r5,e5,'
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
        dense, types = dense_pairs(blocks, r, root)
        end = 2*frame[3]
        require(not any(pairs[end:]), 'nonempty spare slot')
        pairs = pairs[:end]
        require(not any(unpack(v)[1] in types for v in pairs[::2]), 'sparse/Dense overlap')
        pairs.extend(dense)
        require((words(row[-2]) if row[-2] != '{}' else []) == pairs, 'wrong native scan')
        require(r in live and first == (unpack(pairs[0])[0] if pairs else 0), 'wrong first hop')
        seen.add(r)
        for peer, edge_ref in zip(pairs[::2], pairs[1::2]):
            peer, rel_type = unpack(peer)
            require(peer in live and edge_ref, 'broken or noncompact arc')
            handle = abs(edge_ref)
            require(handle >> 54 == 5, 'unexpected EdgeRef format')
            tid = handle & ((1 << 48)-1)
            require(routes.setdefault(tid, handle)==handle, 'route differs at two ends')
            edge_ref = tid if edge_ref > 0 else -tid
            actual[r, peer, edge_ref, rel_type] += 1
    require(not blocks, 'orphan Dense rows')
    require(not xd, 'orphan XD rows')
    require(seen == live and edges == actual, 'missing or unexpected directional arc')
    return people, actual
