# Independent supply-network model. ID labels and relation codes differ from SF1.
nodes=[(i,'asset'+str(i),i*10) for i in range(1,41)]
# Two delivery routes for each depot, plus a parallel edge. 21 is the target component.
edges=[(i,11+(i-1)%6,23,100+i) for i in range(1,10)]
edges+=[(i,11+i%6,23,110+i) for i in range(1,10)]
edges+=[(1,11,23,107)]
edges+=[(i,21 if i%2 else 22,37,40+i) for i in range(11,17)]
edges+=[(13,21,37,70),(16,23,37,82)]
kinds={23:'ROUTES',37:'USES'}
origin='MATCH (s:Asset) WHERE s.code < 10 WITH s '
ord0=origin+'MATCH (s)-[:ROUTES]->(m:Asset) WHERE m.tick <= 150 RETURN m.tick AS clock,m.code AS mid,s.code AS depot ORDER BY clock DESC,mid,depot LIMIT 4'
pivot=origin+'MATCH (s)-[:ROUTES]->(m), (m)-[:USES]->(d:Asset {code:21}) RETURN count(*) AS n'
pair='MATCH (a:Asset {code:21}),(b:Asset {code:22}),(s:Asset) WHERE s.code < 10 WITH s,a,b MATCH (s)-[:ROUTES]->(m), (m)-[:USES]->(d) WHERE d IN [a,b] RETURN count(*) AS n'
edge=origin+'MATCH (s)-[r:ROUTES]->(m) WHERE r.cost>108 RETURN count(m) AS n'
count='MATCH (s:Asset),(goal:Asset {code:21}) WHERE s.code < 10 WITH s,collect(goal) AS allowed OPTIONAL MATCH (s)-[:ROUTES]->(m)-[:USES]->(d) WHERE d IN allowed WITH s,count(m) AS n RETURN s.code AS depot,n ORDER BY depot'
bound='MATCH (end1:Asset {code:21}) WITH end1 MATCH (mid:Asset)-[:USES]->(d) WHERE d IN [end1] RETURN mid.code AS k ORDER BY k'
seed="MATCH (d:Asset {title:'asset12'}) RETURN d.code AS k"
cases=[
 ('order',ord0,ord0.replace('ORDER BY clock','ORDER BY m.tick'),'clock bigint,mid bigint,depot bigint'),
 ('order_and',ord0,ord0.replace('<= 150','<= 150 AND true'),'clock bigint,mid bigint,depot bigint'),
 ('pivot',pivot,pivot.replace('->(m), (m)-','->(m)-'),'n bigint'),
 ('in',pair,pair.replace('d IN [a,b]','(d=a OR d=b)'),'n bigint'),
 ('range',edge,edge.replace('r.cost>108','108<r.cost'),'n bigint'),
 ('range_and',edge,edge.replace('r.cost>108','r.cost>108 AND true'),'n bigint'),
 ('fold',count,count.replace('d IN allowed','d IN allowed AND true'),'depot bigint,n bigint'),
 ('fold_copy',count,count.replace('count(m) AS n','count(m) AS n,count(m) AS copyN'),'depot bigint,n bigint'),
 ('bound',bound,bound.replace('d IN [end1]','d=end1'),'k bigint'),
 ('seed',seed,seed.replace(" {title:'asset12'})",") WHERE d.title='asset12'"),'k bigint'),
 ('limit',ord0,ord0.replace('LIMIT 4','LIMIT $k'),'clock bigint,mid bigint,depot bigint'),
]


semantics=[
 ("map_keys","RETURN {sku:1} = {price:1} AS equalMaps","v boolean"),
 ("map_order","RETURN {sku:1,price:2} = {price:2,sku:1} AS equalMaps","v boolean"),
 ("map_distinct","UNWIND [{sku:1},{price:1}] AS m RETURN count(DISTINCT m) AS n","n bigint"),
 ("agg_max","MATCH (a:Asset) RETURN max(a.code) AS maxKey","n bigint"),
 ("skip","MATCH (a:Asset) RETURN a.code AS c ORDER BY c SKIP 1 LIMIT 2","n bigint"),
 ("path","MATCH (a:Asset {code:1})-[:ROUTES|USES*1..3]->(t) RETURN count(*) AS n","n bigint"),
 ("binding","MATCH (a:Asset {code:1}) WITH a AS b RETURN b.title AS t","t text"),
 ("optional","MATCH (a:Asset {code:40}) OPTIONAL MATCH (a)-[:USES]->(c) RETURN count(c) AS n","n bigint")
]
