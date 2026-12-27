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


def run(db):
    db.query('CREATE SCHEMA pgadj_p12')
    try:
        db.query('REVOKE ALL ON SCHEMA pgadj_p12 FROM PUBLIC')
        db.query("""CREATE TABLE pgadj_p12.vertex(
            kid bigint PRIMARY KEY, score bigint NOT NULL CHECK (score >= 0),
            payload text, labels text[]) WITH (storage_type=ustore,fillfactor=100)""")
        check(db)
    finally:
        db.query('DROP SCHEMA pgadj_p12 CASCADE')


if __name__ == '__main__':
    with DB() as session:
        run(session)
