from driver import *
assert __debug__
run("set work_mem='32MB'")
query="""MATCH (s:Asset),(goal:Asset {code:10002}) WHERE s.code < 3 WITH s,collect(goal) AS allowed
 OPTIONAL MATCH (s)-[:USES]->(m)-[:ROUTES]->(d) WHERE d IN allowed
 WITH s,count(m) AS n RETURN s.code AS depot,n ORDER BY depot"""
sql="select * from pgadj.cypher_native('supply',%s,'{}'::text[],'{}'::bigint[],'{}'::text[],'{}'::text[]) as x(k bigint,n bigint)"
for vm in ['on','off']:
    for mode in ['off','on']:
        run('set pgadj.enable_vm='+vm+';set pgadj.enable_sorted_routes='+mode)
        assert run(sql,(query,))==[(1,20000),(2,0)]
        p=run('explain (analyze,format json) '+sql,(query,))[0][0][0]['Plan']
        keys,blocks=p['Route keys'],p['Route blocks']
        print('routes',vm,mode,keys,blocks,p['Operators'])
        if mode=='on':assert keys>=10000 and 0<blocks<keys//5
        else:assert keys==blocks==0
print('PASS 20000 parallel trails, direct dense routes and visibility checks')
