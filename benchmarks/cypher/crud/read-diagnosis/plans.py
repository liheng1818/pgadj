import psycopg2, json, pathlib, sys, hashlib, os
phase=sys.argv[1]
cases=dict(x.split('\t') for x in pathlib.Path('cases.tsv').read_text().splitlines())
for ix,tag in enumerate('ab'):
    db=psycopg2.connect(user='bench',host='127.0.0.1',port=55610+ix,dbname='lb')
    db.autocommit=True
    with db.cursor() as cur:
        cur.execute("LOAD 'pgadj'")
        cur.execute("SELECT setting FROM pg_config WHERE name='PKGLIBDIR'")
        lib=pathlib.Path(cur.fetchone()[0])/'pgadj.so'
        print(phase,tag,lib,hashlib.sha256(lib.read_bytes()).hexdigest(),flush=True)
        cur.execute("select count(*) from pg_class c join pg_namespace n on n.oid=c.relnamespace where n.nspname='pgadj' and c.relname like 'eid_%%' and c.relkind='S'")
        print('eid_seq',cur.fetchone()[0])
        cur.execute("SET default_transaction_read_only=on")
        for op in ['ER','RL']:
            q=cases[op]
            result='x bigint' if op=='ER' else 'x bigint,y bigint'
            args={'s':4001,'t':4101} if op=='ER' else {'s':4001}
            cur.execute(f"PREPARE p(text,text,jsonb) AS SELECT * FROM pgadj.cypher($1,$2,$3) AS t({result})")
            for _ in range(8):
                cur.execute('EXECUTE p(%s,%s,%s)', ('lb',q,json.dumps(args)))
                rows=cur.fetchall()
                assert rows==([(25,)] if op=='ER' else [(4001+j*4,j) for j in range(25,5,-1)]),rows
            cur.execute('EXPLAIN (ANALYZE, BUFFERS, TIMING OFF, FORMAT JSON) EXECUTE p(%s,%s,%s)', ('lb',q,json.dumps(args)))
            plan=cur.fetchone()[0][0]
            pathlib.Path(f'{phase}-{tag}-{op}.json').write_text(json.dumps(plan,indent=2))
            cur.execute("SELECT generic_plans,custom_plans FROM pg_prepared_statements WHERE name='p'")
            print(op,cur.fetchone(),plan['Plan']['Node Type'],plan['Plan'].get('Custom Plan Provider','-'),flush=True)
            cur.execute('DEALLOCATE p')
    db.close()
