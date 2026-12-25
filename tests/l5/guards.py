"""The common reader/writer validator must recheck every statement."""
from fixture import *
assert __debug__
sqls=["select pgadj.mutate('sfadj','vset','{1}','ts','23')",
      """select * from pgadj.cypher_write('sfadj','MATCH (p:Person {id:101}) SET p.creationDate=23','{}')"""]
for sql in sqls:
    for column,value in [('signature',"'stale'"),('file_ids[1]','0'),('ei','vi')]:
        c.execute('begin')
        c.execute("update pgadj.registry set "+column+"="+value+" where name='sfadj'")
        try:c.execute(sql)
        except psycopg2.Error as e:
            assert e.pgcode in ('55000','40001'),(e.pgcode,str(e))
        else:raise AssertionError(column)
        finally:c.execute('rollback')
        c.execute('select ts from vertex where vid=1')
        assert c.fetchone()==(10,)
    c.execute("begin")
    c.execute(sql)
    c.execute("select ts from vertex where vid=1")
    assert c.fetchone()==(23,)
    c.execute("rollback")
print("PASS fail-closed signature, file and binding checks, both write interfaces")
