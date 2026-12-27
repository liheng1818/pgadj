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
