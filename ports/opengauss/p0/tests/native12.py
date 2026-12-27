"""P1-2 isolated backend API checks. Run on a disposable database as admin."""
from test_db import DB, require


def register(db, name, args, returns, mode='STABLE'):
    db.query(f"""CREATE FUNCTION pgadj_p12.{name}({args}) RETURNS {returns}
             AS '$libdir/pgadj_p12','p12_{name}' LANGUAGE C {mode} STRICT NOT FENCED""")
    db.query(f"REVOKE EXECUTE ON FUNCTION pgadj_p12.{name}({args}) FROM PUBLIC")


def expect_error(db, sql, reason):
    try:
        db.query(sql)
    except Exception as exc:
        require(reason in str(exc).lower(), str(exc))
    else:
        raise RuntimeError('unexpected success: ' + sql)


def check(db):
    register(db, 'abi', '', 'oid')
    require(db.one("SELECT pgadj_p12.abi() = 'pgadj_p12.vertex'::regclass") == 't', 'target ABI')
    print('P1-2-1 PASS header ABI, Ustore relation, tuple descriptor and snapshot')

    db.query("""CREATE TABLE pgadj_p12.kinds(a bigint,b integer,c boolean,d numeric(7,2),
              e text,f varchar(8),g date,h jsonb,i integer[],j integer) WITH (storage_type=ustore)""")
    register(db, 'params', 'jsonb', 'text')
    db.query("SET datestyle='ISO, YMD'")
    row = db.one("""SELECT pgadj_p12.params('{"a":9007199254740993,"b":-7,"c":true,
                "d":123.45,"e":"张三","f":"short","g":"2026-12-27","h":{"x":1},
                "i":[3,null,-2],"j":null}'::jsonb)""")
    require(sorted(row.strip(';').split(';')) == [
        'a=9007199254740993','b=-7','c=t','d=123.45','e=张三','f=short',
        'g=2026-12-27','h={"x": 1}','i={3,NULL,-2}','j=NULL'], row)
    print('P1-2-2 PASS catalog, JSONB and typed values')

    db.query("CREATE INDEX by_score ON pgadj_p12.vertex USING ubtree(score)")
    db.query("""INSERT INTO pgadj_p12.vertex VALUES (1,7,'one','{V,User}'),
          (2,7,NULL,'{V}'),(3,10,'three','{User}'),(4,1,'four',NULL)""")
    register(db,'seek','integer,bigint,text','text')
    register(db,'payload','tid,bigint','text')
    for mode, key, label, condition in [
        (0,0,'','true'),(0,0,'User',"'User'=ANY(labels)"),(1,2,'','kid=2'),
        (1,99,'','kid=99'),(2,7,'','score=7'),(2,7,'User',"score=7 AND 'User'=ANY(labels)"),
        (3,7,'','score>=7')]:
        got = db.one(f"SELECT pgadj_p12.seek({mode},{key},'{label}')")
        ref = db.query("SELECT kid FROM pgadj_p12.vertex WHERE " + condition)
        require(sorted(got.split(',') if got else []) == sorted(k for k, in ref), (mode,got,ref))
    require(db.one("""SELECT count(*) FROM pgadj_p12.vertex WHERE
        pgadj_p12.payload(ctid,kid) IS NOT DISTINCT FROM payload AND
        pgadj_p12.payload(ctid,kid+100) IS NULL""") == '4','TID and owner verification')
    print('P1-2-3 PASS Ustore, UBTree unique/nonunique/range, labels and TID')

    register(db,'add','bigint,bigint,text,text[]','tid','VOLATILE')
    tid = db.one("SELECT pgadj_p12.add(12,31,'new','{V,Book}')")
    require(db.query("SELECT ctid, payload FROM pgadj_p12.vertex WHERE kid=12") == [(tid,'new')],tid)
    require(db.one("SELECT pgadj_p12.seek(2,31,'Book')") == '12','insert secondary key')
    require(db.one("SELECT pgadj_p12.seek(1,12,'')") == '12','insert primary key')
    expect_error(db, "SELECT pgadj_p12.add(13,-1,'bad','{V}')", 'check constraint')
    expect_error(db, "SELECT pgadj_p12.add(12,32,'duplicate','{V}')", 'duplicate key')
    require(db.one("SELECT pgadj_p12.seek(2,32,'')") == '', 'rejected index entry')
    require(db.one("SELECT count(*) FROM pgadj_p12.vertex") == '5','rejected rows')
    print('P1-2-4 PASS native insert, TID, both indexes, check and unique constraints')

    register(db,'change','tid,bigint,bigint,text','tid','VOLATILE')
    register(db,'remove','tid,bigint','boolean','VOLATILE')
    expect_error(db, f"SELECT pgadj_p12.remove('{tid}',11)",'stale owner')
    same = db.one(f"SELECT pgadj_p12.change('{tid}',12,31,'abc')")
    require(same == tid and db.one(f"SELECT pgadj_p12.payload('{same}',12)") == 'abc','in-place')
    indexed = db.one(f"SELECT pgadj_p12.change('{same}',12,32,'abc')")
    require(db.one("SELECT pgadj_p12.seek(2,31,'')") == '', 'stale secondary key')
    require(db.one("SELECT pgadj_p12.seek(2,32,'Book')") == '12','new secondary key')
    db.query("""INSERT INTO pgadj_p12.vertex SELECT 1000+g,1000,repeat('a',160),NULL
                FROM generate_series(1,150) g""")
    moved = db.one(f"SELECT pgadj_p12.change('{indexed}',12,32,repeat('b',1800))")
    require(indexed.split(',')[0] != moved.split(',')[0], (indexed,moved))
    require(db.one(f"SELECT pgadj_p12.payload('{indexed}',12) IS NULL") == 't','old location')
    require(db.query("SELECT ctid,length(payload) FROM pgadj_p12.vertex WHERE kid=12")
            == [(moved,'1800')], 'returned TID after move')
    require(db.one("SELECT pgadj_p12.seek(2,32,'Book')") == '12','moved secondary key')
    require(db.one(f"SELECT pgadj_p12.remove('{moved}',12)") == 't','delete')
    require(db.one("SELECT pgadj_p12.seek(1,12,'')") == '' and
            db.one("SELECT pgadj_p12.seek(2,32,'')") == '' and
            db.one(f"SELECT pgadj_p12.payload('{moved}',12) IS NULL") == 't','deleted tuple')
    print('P1-2-5 PASS TID owner, in-place, indexed change, cross-page move and delete')

    # The test client controls all transaction boundaries.
    db.query("BEGIN")
    try:
        pending = db.one("SELECT pgadj_p12.add(20,41,'pending','{User}')")
        require(db.one(f"SELECT pgadj_p12.payload('{pending}',20)") == 'pending','own insert')
        require(db.one("SELECT pgadj_p12.seek(2,41,'')") == '20','own index')
    finally:
        db.query("ROLLBACK")
    require(db.one("SELECT pgadj_p12.seek(1,20,'')") == '' and
            db.one("SELECT pgadj_p12.seek(2,41,'')") == '','insert rollback')
    db.query("BEGIN")
    try:
        before = db.one("SELECT ctid FROM pgadj_p12.vertex WHERE kid=1")
        db.query("DECLARE prior NO SCROLL CURSOR FOR SELECT pgadj_p12.seek(2,7,'User')")
        new = db.one(f"SELECT pgadj_p12.change('{before}',1,42,'changed')")
        require(db.one("FETCH NEXT FROM prior") == '1','old cursor snapshot')
        require(db.one("SELECT pgadj_p12.seek(2,42,'')") == '1','own indexed update')
        require(db.one(f"SELECT pgadj_p12.payload('{new}',1)") == 'changed','own row update')
    finally:
        db.query("ROLLBACK")
    require(db.one("SELECT pgadj_p12.seek(2,42,'')") == '' and
            db.one(f"SELECT pgadj_p12.payload('{before}',1)") == 'one','update rollback')
    db.query("BEGIN")
    try:
        db.query(f"SELECT pgadj_p12.remove('{before}',1)")
        require(db.one("SELECT pgadj_p12.seek(1,1,'')") == '', 'own delete')
    finally:
        db.query("ROLLBACK")
    require(db.one("SELECT pgadj_p12.seek(2,7,'User')") == '1','delete rollback')
    db.query("BEGIN READ ONLY")
    try:
        expect_error(db,"SELECT pgadj_p12.add(23,53,'deny','{V}')", 'read-only')
    finally:
        db.query("ROLLBACK")
    print('P1-2-6 PASS caller transactions, prior snapshot, write visibility and rollback')


    register(db,'guard','bigint,bigint,boolean,boolean,boolean','boolean','VOLATILE')
    x1, dense = (1 << 48) + 19, (3 << 48) + 19
    locks = """SELECT classid,objid,objsubid,mode FROM pg_locks WHERE locktype='advisory'
               AND pid=pg_backend_pid() AND granted"""
    baseline = sorted(db.query(locks))
    for end in ['COMMIT','ROLLBACK']:
        db.query('BEGIN')
        try:
            require(db.one("SELECT pgadj_p12.guard(42,42,false,true,false)") == 't','key')
            require(db.one(f"SELECT pgadj_p12.guard({dense},{x1},true,false,true)") == 't','pair')
            expected = [('0','42','1','ShareLock'),(str(1<<24),'19','2','ExclusiveLock'),
                        (str(3<<24),'19','2','ExclusiveLock')]
            actual = sorted(db.query(locks))
            require(actual == sorted(baseline + expected), (actual,expected))
        except Exception:
            db.query("ROLLBACK")
            raise
        db.query(end)
        require(sorted(db.query(locks)) == baseline, 'leaked transaction lock')
    expect_error(db,"SELECT pgadj_p12.guard(42,42,true,false,true)",'invalid lock target')
    print('P1-2-7 PASS lock modes, X1/Dense separation and transaction release')

    register(db,'groups','integer,integer','text')
    for rows, kb, storage in ((0,1024,'memory'), (300,1024,'memory'), (120000,256,'disk')):
        result = db.one(f"SELECT pgadj_p12.groups({rows},{kb})").split(';')
        require(result[0] == storage and int(result[1]) > 0, result[:2])
        ref = db.query(f"""SELECT g%17, count(*), sum(g) FROM generate_series(1,{rows}) g
                        WHERE g%11<>0 GROUP BY 1 ORDER BY 1""")
        require(result[2:-1] == [','.join(row) for row in ref] and int(result[-1]) == rows//11,
                (result,ref))
        print('P1-2-8 PASS expression, groups, NULLs, sort', rows, result[:2])


def service_check(db):
    # Run with a postmaster. The standalone harness cannot validate Ustore
    # subtransaction setup and cannot accept a second libpq connection.
    db.query("BEGIN")
    try:
        db.query("SELECT pgadj_p12.add(21,51,'keep','{User}')")
        db.query("SAVEPOINT secondary_write")
        db.query("SELECT pgadj_p12.add(22,52,'discard','{User}')")
        db.query("ROLLBACK TO SAVEPOINT secondary_write")
        require(db.one("SELECT pgadj_p12.seek(2,51,'')") == '21' and
                db.one("SELECT pgadj_p12.seek(2,52,'')") == '', 'savepoint rollback')
        db.query("COMMIT")
    except Exception:
        db.query("ROLLBACK")
        raise
    require(db.one("SELECT pgadj_p12.seek(1,21,'')") == '21', 'outer commit')

    with DB('pgadj_p12_writer') as writer:
        db.query("BEGIN ISOLATION LEVEL REPEATABLE READ")
        try:
            tid = db.one("SELECT ctid FROM pgadj_p12.vertex WHERE kid=21")
            writer.query("BEGIN")
            try:
                moved = writer.one(f"SELECT pgadj_p12.change('{tid}',21,54,'committed')")
                require(db.one("SELECT pgadj_p12.seek(2,54,'')") == '', 'dirty read')
                writer.query("COMMIT")
            except Exception:
                writer.query("ROLLBACK")
                raise
            require(db.one(f"SELECT pgadj_p12.payload('{tid}',21)") == 'keep' and
                    db.one("SELECT pgadj_p12.seek(2,51,'')") == '21','prior snapshot')
            try:
                db.query(f"SELECT pgadj_p12.change('{tid}',21,55,'stale')")
            except RuntimeError as exc:
                require(any(reason in str(exc).lower() for reason in
                            ('binding changed','could not serialize','concurrently updated')), str(exc))
            else:
                raise RuntimeError('stale writer accepted')
        finally:
            db.query("ROLLBACK")
        require(db.one(f"SELECT pgadj_p12.payload('{moved}',21)") == 'committed' and
                db.one("SELECT pgadj_p12.seek(2,54,'')") == '21' and
                db.one("SELECT pgadj_p12.seek(2,55,'')") == '', 'committed state')
    print('P1-2-6 service PASS savepoint, uncommitted/committed visibility and stale writer')


    dense = (3 << 48) + 19
    with DB('pgadj_p12_peer') as peer:
        for end in ('COMMIT', 'ROLLBACK'):
            db.query('BEGIN')
            try:
                db.query("SELECT pgadj_p12.guard(42,42,false,true,false)")
                db.query(f"SELECT pgadj_p12.guard({dense},{dense},true,false,false)")
                require(peer.one("SELECT pgadj_p12.guard(42,42,false,true,true)") == 't','shared')
                require(peer.one("SELECT pgadj_p12.guard(42,42,false,false,true)") == 'f','upgrade')
                require(peer.one(f"SELECT pgadj_p12.guard({dense},{dense},true,true,true)")
                        == 'f','same shard')
                require(peer.one(f"SELECT pgadj_p12.guard({dense+1},{dense+1},true,false,true)")
                        == 't','independent shard')
            except Exception:
                db.query("ROLLBACK")
                raise
            db.query(end)
            require(peer.one(f"SELECT pgadj_p12.guard({dense},{dense},true,false,true)")
                    == 't','shard released')
    print('P1-2-7 service PASS concurrent holders, shared/exclusive and independent shards')


def run(db, *, service=True):
    db.query('CREATE SCHEMA pgadj_p12')
    try:
        db.query('REVOKE ALL ON SCHEMA pgadj_p12 FROM PUBLIC')
        db.query("""CREATE TABLE pgadj_p12.vertex(
            kid bigint PRIMARY KEY, score bigint NOT NULL CHECK (score >= 0),
            payload text, labels text[]) WITH (storage_type=ustore,fillfactor=100)""")
        check(db)
        if service:
            service_check(db)
        else:
            print('SKIP service-only tests (standalone backend)')
    finally:
        db.query('DROP SCHEMA pgadj_p12 CASCADE')


if __name__ == '__main__':
    with DB() as session:
        run(session)
