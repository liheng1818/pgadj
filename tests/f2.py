"""F2: verify selective RXD access with both on-disk widths."""
import json,random
import accept as t
from accept import rows,val,note,reject,objects
from rxd import setup,load,oracle
from node import build,node,drop,expand
from dense import stats
from vm import enable

def typed(layout):
    # Shift EIDs into the high half of a valid C32 key, or above 2^32.
    start=2**31 if layout=='C32' else 2**40
    triples=[]
    for k in [1,2,4,9,255,1024,32767]:
        triples.extend([(1,2,k),(1,2,k),(3,1,k),(1,1,k),(1,4,k)])
    triples.extend([(5,1,11)]*3+[(1,6,12)]*3)
    fixture=[(start+j,u,v,k) for j,(u,v,k) in enumerate(triples)]
    random.Random(381).shuffle(fixture)
    load(fixture)
    rows('vacuum (freeze, analyze) vertex')
    rows('vacuum (freeze, analyze) edge')
    build(layout)
    a=node(1)
    assert a['groups']==16 and a['rxd'][0] and not a['dense'][0],a
    n=0
    for d in ['OUT','IN','BOTH']:
        for k in [1,11,12,2,3,4,7,9,255,1024,32766,32767,None]:
            exp=oracle(1,d,k)
            assert expand(1,d,k)==exp
            for vm in [False,True]:
                enable(vm)
                args=(d,k)
                got=rows("select * from pgadj.walk('social',1,%s,%s)",args)
                assert got==[e[:4] for e in exp]
                st=stats()
                assert st['edge_vm']==len(exp)*vm and st['edge_heap']==len(exp)*(not vm)
                assert not st['leaves'] and not st['directories']
                assert val("select pgadj.degree('social',1,%s,%s)",args)==len(got)
                assert rows("select * from pgadj.walk_into('social',1,2,%s,%s)",args)==[e for e in got if e[0]==2]
                n+=1
    note('F2-01',layout=layout,groups=a['groups'],typed_cases=n,exact_tid=True)
    drop()

def lengths(layout):
    # A one-direction run can fit exactly an integer number of entries.
    cap=(2048-24)//(16 if layout=='C32' else 24)
    seen=[]
    for n in [4,cap,cap+1]:
        load([(i,1,2,32767) for i in range(1,n+1)])
        build(layout)
        a=node(1)
        assert (bool(a['rxd'][0]),bool(a['dense'][0]))==(n<=cap,n>cap)
        assert expand(1,'OUT',32767)==oracle(1,'OUT',32767)
        assert not expand(1,'IN',32767) and not expand(1,'OUT',1)
        assert expand(2,'IN',32767)==oracle(2,'IN',32767)
        seen.append([n,a['slot_bytes']]);drop()
    note('F2-02',layout=layout,boundaries=seen)

def faults(layout):
    load([(i,1,i+1,1 if i<=4 else 3) for i in range(1,9)])
    bad=[]
    # A missing filter still validates all descriptors and the zero tail.
    # The selected run validates identifiers, TID, strict order and tag.
    for f in [1,2,3,4,5,6,7,8,9,10,11,12,13,14,16,18,19,20,21,22]:
        rows('begin')
        build(layout)
        rows("select pgadj.xd_fault(rxd,%s) from pgadj.registry",(f,))
        kind=2 if f<18 else 1
        reject('F2-03',f"select * from pgadj.walk('social',1,'OUT',{kind})",{'55000'})
        rows('rollback')
        assert not objects()
        bad.append(f)
    build(layout)
    assert expand(1,'OUT',1)==oracle(1,'OUT',1)
    drop()
    note('F2-03',layout=layout,rolled_back=bad,post_error_read=True)

def mixed(layout):
    data=[(i,1,2+i%8,1) for i in range(1,1101)]
    data.extend((1101+i,1,20+i,2) for i in range(8))
    data.extend((1110+i,30+i,1,4) for i in range(7))
    load(data)
    build(layout)
    a=node(1)
    assert a['dense'][0] and a['rxd'][0]
    for d in ['OUT','IN','BOTH']:
        for k in [1,2,3,4,None]:
            assert expand(1,d,k)==oracle(1,d,k)
            s=stats()
            if k in (2,3,4) or d=='IN':assert s['leaves']==0
    note('F2-04',layout=layout,mixed_cases=15,typed_dense_skips=True)
    drop()

if __name__=='__main__':
    setup()
    for layout in ['C32','W64']:
        typed(layout);lengths(layout);faults(layout);mixed(layout)
    (t.root/'build/f2.json').write_text(json.dumps(t.events,indent=2))
    t.db.close()
