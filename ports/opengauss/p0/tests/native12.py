"""P1-2 isolated backend API checks. Run on a disposable database as admin."""
from test_db import DB, require


def register(db, name, args, returns, mode='STABLE'):
    db.query(f"""CREATE FUNCTION pgadj_p12.{name}({args}) RETURNS {returns}
             AS '$libdir/pgadj_p12','p12_{name}' LANGUAGE C {mode} STRICT NOT FENCED""")
    db.query(f"REVOKE EXECUTE ON FUNCTION pgadj_p12.{name}({args}) FROM PUBLIC")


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
