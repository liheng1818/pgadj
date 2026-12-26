"""Execute typed pgadj.cypher projections and normalize graph values across drivers."""
from collections import deque
import hashlib
import json
import re
import random
import time
from contextlib import closing
from datetime import datetime, timedelta, timezone

import psycopg2
from psycopg2.extras import Json,register_composite
from neo4j import Query
from neo4j.graph import Node, Relationship

from datasets import safe
from search_indexes import indexed_text,indexed_vector


def columns(text):
    """pgadj returns SETOF record. Infer arity only for the pinned query corpus."""
    parts=re.split(r'\bRETURN\s+',text,flags=re.I)
    if len(parts)==1:
        return ['jsonb']
    tail=re.split(r'\s+(?:ORDER BY|LIMIT |SKIP )',parts[-1],flags=re.I)[0]
    tail=re.sub(r'^DISTINCT\s+','',tail,flags=re.I)
    cols=[]
    depth=0
    start=0
    quote=''
    for i,c in enumerate(tail+','):
        if quote:
            if c==quote and tail[i-1]!='\\':
                quote=''
        elif c in "'\"":
            quote=c
        elif c in '([{':
            depth+=1
        elif c in ')]}':
            depth-=1
        elif c==',' and depth==0:
            field=tail[start:i].strip()
            cols.append('pgadj.vertex' if field in ('n','m','n5','n1','n2') else
                        'pgadj.relationship' if field in ('e','e1','e2') else 'jsonb')
            start=i+1
    if not cols or depth or quote:
        raise ValueError('Unknown result shape')
    return cols


def normalize(value):
    if isinstance(value,Node):
        return [sorted(value.labels),normalize(dict(value))]
    if isinstance(value,Relationship):
        return [value.type,normalize(dict(value))]
    if hasattr(value,'properties') and hasattr(value,'labels'):
        return [sorted(value.labels),normalize(value.properties)]
    if hasattr(value,'properties') and hasattr(value,'eid'):
        return [value.type,normalize(value.properties)]
    if isinstance(value,(list,tuple)):
        return [normalize(x) for x in value]
    if isinstance(value,dict):
        return {k:normalize(v) for k,v in value.items() if v is not None}
    if isinstance(value,float):
        value=round(value,7)
        return int(value) if value.is_integer() else value
    if hasattr(value,'iso_format'):
        return value.iso_format()
    return value


def signature(rows,case,unordered=False):
    # No dependence on driver order for queries without ORDER BY. Preserve
    # multiplicity. Tied single shortest paths need only agree on distance.
    ordered=not unordered and (case.suite.startswith('ldbc') or case.query=='indexed_order_by')
    total=n=0
    h=hashlib.sha256()
    for row in rows:
        value=normalize(tuple(row))
        if not unordered and case.query in ('shortest_path','shortest_path_with_filter'):
            path=value[0]
            value=[path[0],path[-1],len(path)] if path else None
        blob=json.dumps(value,sort_keys=True,separators=(',',':')).encode()
        n+=1
        if ordered:
            h.update(blob+b'\n')
        else:
            total+=int.from_bytes(hashlib.sha256(blob).digest(),'big')
    return n,h.hexdigest() if ordered else format(total,'x')


def iso_date(value):
    date=datetime.fromisoformat(value.replace('Z','+00:00'))
    if date.tzinfo:
        date=date.astimezone(timezone.utc).replace(tzinfo=None)
    return date


def temporal(query,params):
    """Shared ISO-8601 UTC data representation, with date arithmetic bound once."""
    params=params.copy()
    def plus(m):
        key,days=m.groups()
        n=int(params[days[1:]] if days.startswith('$') else days)
        name='until_'+key+'_'+str(n)
        params[name]=(iso_date(params[key])+timedelta(days=n)).isoformat()
        return '$'+name
    query=re.sub(r'(?:local)?datetime\(\$(\w+)\)\s*\+\s*duration\(\{days?:\s*(\$?\w+)\}\)',plus,query,flags=re.I)
    def bind(m):
        key,field=m.groups()
        date=iso_date(params[key])
        if field:
            params[key+'_'+field]=getattr(date,field)
            return '$'+key+'_'+field
        params[key]=date.isoformat()
        return '$'+key
    query=re.sub(r'(?:local)?datetime\(\$(\w+)\)(?:\.(year|month))?',bind,query,flags=re.I)
    query=re.sub(r'(\w+\.creationDate)\.(year|month)',
                 lambda m:'toInteger(substring('+m[1]+(',0,4))' if m[2]=='year' else ',5,2))'),query)
    query=re.sub(r'(\$\w+) > (\w+\.creationDate) >= (\$\w+)',r'(\1 > \2 AND \2 >= \3)',query)
    query=query.replace('like.creationDate AS likeTime, person',
                        'like.creationDate AS likeTime, like.mgEpoch AS likeEpoch, person')
    query=query.replace('{msg: message, likeTime: likeTime}', '{msg: message, likeTime: likeTime, likeEpoch: likeEpoch}')
    query=query.replace('duration.between(latestLike.likeTime, latestLike.msg.creationDate).minutes',
                        'toInteger((latestLike.msg.mgEpoch-latestLike.likeEpoch)/60000)')
    query=query.replace('message:Comment AS isComment',"'Comment' IN labels(message) AS isComment")
    query=re.sub(r'\bcount(?=\s+DESC|\s+ORDER BY)', 'nComments',query)
    query=re.sub(r'MATCH \(message:Message\)\s+WHERE', "MATCH (message) WHERE 'Message' IN labels(message) AND",query)
    return query,params


def translate(case,query,config):
    """Make nonportable choices explicit in the recorded plans."""
    name=case.suite
    query=query.removeprefix('CYPHER runtime=parallel\n').strip()
    if name=='supernode' and config['fixture']=='sample':
        query=query.replace('range(1, 50000)','range(1, 32)')
    if case.query.startswith(('pattern_short','pattern_long')):
        key='n5' if 'long' in case.query else 'm'
        query=query.replace('LIMIT 1',f'ORDER BY {key}.id LIMIT 1')
    if case.group=='create':
        query=query.replace('()', '(:Empty)')
    if case.query=='or_filter':
        query='MATCH (u:User) WHERE u.id=1 OR u.id=2 RETURN count(*)'
    if case.query=='running_traversals':
        query=('MATCH (a:Node {id:$A_id})-[*1..4]->(b:Node {id:$B_id}) '
               'RETURN DISTINCT a.id,b.id')
    return query


class Engine:
    def __init__(self,vendor,graph,config,driver):
        self.vendor=vendor
        self.graph=safe(graph)
        self.cfg=config
        self.cache={}
        if vendor=='pgadj':
            self.conn=psycopg2.connect()
            self.conn.autocommit=True
            self.cur=self.conn.cursor()
            self.cur.execute("LOAD 'pgadj'")
            self.cur.execute('SET statement_timeout=%s',(config['timeout']*1000,))
            self.cur.execute('SET max_parallel_workers_per_gather=%s',(config['database_workers'],))
            for typ in ('vertex','relationship'):
                register_composite('pgadj.'+typ,self.conn)
        else:
            self.conn=driver.session(database='neo4j')

    def close(self):
        self.conn.close()

    def cypher(self,q,p):
        if self.vendor=='neo4j':
            result=self.conn.run(Query(q,timeout=self.cfg['timeout']),parameters=p)
            try:
                yield from result
            finally:
                result.consume()
        else:
            if q not in self.cache:
                types=','.join(f'c{i} {t}' for i,t in enumerate(columns(q)))
                key='query'+str(len(self.cache))
                self.cur.execute(f'PREPARE {key}(jsonb) AS SELECT * FROM pgadj.cypher(%s,%s,$1) AS t({types})',
                                 (self.graph,q))
                self.cache[q]=f'EXECUTE {key}(%s)'
            self.cur.execute(self.cache[q],(Json(p),))
            yield from self.cur

    def fetch(self,case,query,p):
        if case.suite=='load_parquet':
            return self.parquet()
        if query.startswith('CALL '):
            return self.search(case,p)
        q=translate(case,query,self.cfg)
        if self.vendor=='pgadj' and case.suite.startswith('pokec'):
            # One C32 label ID represents this exact seven-label combination.
            q=q.replace(':L1:L2:L3:L4:L5:L6:L7',':L1')
        if case.suite.startswith('ldbc'):
            q,p=temporal(q,p)
        if case.suite=='pokec_parallel_runtime' and self.vendor=='neo4j' and self.cfg['neo_parallel']:
            q='CYPHER runtime=parallel\n'+q
        if case.query=='bfs_expand_from_source':
            if self.vendor=='pgadj':
                self.cur.execute("SELECT count(*) FROM pgadj.bfs(%s,1,64,'BOTH')",(self.graph,))
                return self.cur
            q=('MATCH (n:User {id:1})-[*1..64]-(m:User) WHERE n<>m '
               'RETURN count(DISTINCT m)')
        return self.cypher(q,p)

    def execute(self,item,validate=True):
        case,q,p=item
        # Parquet commits per batch. Never replay a partially committed file.
        retries=0 if case.suite=='load_parquet' else self.cfg['max_retries']
        for tries in range(retries+1):
            try:
                rows=self.fetch(case,q,p)
                if validate:
                    return signature(rows,case),tries
                # Drain both drivers. Do not normalize graph objects, encode
                # JSON results or compute a digest during a measured request.
                deque(rows,maxlen=0)
                return None,tries
            except Exception as error:
                code=getattr(error,'pgcode',None) or getattr(error,'code',None)
                if code not in ('40001','40P01','Neo.TransientError.Transaction.DeadlockDetected') or tries==retries:
                    raise
                # Independent jitter avoids synchronizing clients on a hot key.
                # Do not consume the workload generator's seeded random stream.
                time.sleep(random.SystemRandom().uniform(.5,1)*min(.1,.004*2**min(tries,5)))

    def search(self,case,p):
        """Portable exact search with business IDs. No Memgraph procedures."""
        edge='edge_index' in case.suite
        table=('e_' if edge else 'v_')+self.graph
        props='pgadj_props'
        ident="(pgadj_props->>'id')::bigint" if edge else 'id'
        match='MATCH ()-[n:Edge]->() ' if edge else 'MATCH (n:Node) '
        term=p['query']
        vector=case.suite.startswith('vector')
        if not vector:
            return indexed_text(self,case,term,table,ident,edge)
        if self.cfg['vector_index']:
            return indexed_vector(self,term,table,ident,edge)
        if vector:
            if self.vendor=='pgadj':
                self.cur.execute(f"""SELECT {ident}, (SELECT sum((v::float8 - (%s::float8[])[i])^2)
                             FROM jsonb_array_elements_text({props}->'vector') WITH ORDINALITY AS d(v,i))
                             AS distance FROM {table} ORDER BY distance,1 LIMIT 10""",(term,))
                return self.cur
            return self.cypher(match+"""WITH n, reduce(s=0.0, i IN range(0,size($query)-1) |
                    s+(n.vector[i]-$query[i])^2) AS distance RETURN n.id,distance ORDER BY distance,n.id LIMIT 10""",p)
    def parquet(self):
        import duckdb
        with closing(duckdb.connect(config={'threads':1})) as con:
            result=con.execute('SELECT id,name,city,age FROM read_parquet(?)',[self.cfg['parquet']])
            n=0
            while batch:=result.fetchmany(1024):
                query=('UNWIND $rows AS x CREATE (p:Person {id:x.id,name:x.name,city:x.city,age:x.age}) '
                       'RETURN p.id')
                params={'rows':[dict(zip(('id','name','city','age'),r)) for r in batch]}
                n+=sum(1 for _ in self.cypher(query,params))
        return [(n,)]


def verify_graph(meta,driver,case,delta=False):
    """Compare the final property graph as two multisets, outside the timer."""
    graph=safe(meta['graph'])
    v,e='v_'+graph,'e_'+graph
    def node(row):
        label,key,age,gender,props=row
        return [meta['labels'][str(label)],dict(props or {},id=key,age=age,gender=gender)]
    vertex_filter=" WHERE label_id<>1 OR pgadj_props->>'property' IS NOT NULL" if delta else ''
    edge_filter=' WHERE r.type_id<>1' if delta else ''
    def pg_rows(cur,edges):
        if edges:
            cur.execute(f"""SELECT a.label_id,a.id,a.age,a.gender,a.pgadj_props,
                            r.type_id,r.pgadj_props,b.label_id,b.id,b.age,b.gender,b.pgadj_props
                            FROM {e} r JOIN {v} a ON r.src=a.vid JOIN {v} b ON r.dst=b.vid{edge_filter}""")
            for row in cur:
                yield node(row[:5]),[meta['types'][str(row[5])],row[6] or {}],node(row[7:])
        else:
            cur.execute(f'SELECT label_id,id,age,gender,pgadj_props FROM {v}{vertex_filter}')
            for row in cur:
                yield node(row),
    summary={}
    with psycopg2.connect() as db, db.cursor() as cur, driver.session(database='neo4j') as s:
        cur.execute("LOAD 'pgadj'")
        for kind,query in [('nodes','MATCH (n) RETURN n'),('edges','MATCH (a)-[r]->(b) RETURN a,r,b')]:
            with db.cursor(name=kind) as stream:
                pg=signature(pg_rows(stream,kind=='edges'),case,unordered=True)
            if delta:
                query=('MATCH (n) WHERE NOT n:User OR n.property IS NOT NULL RETURN n' if kind=='nodes'
                       else 'MATCH (a)-[r:Temp|TempEdge]->(b) RETURN a,r,b')
            neo=signature(s.run(query),case,unordered=True)
            if pg!=neo:
                raise ValueError(f'Final {kind} mismatch pgadj={pg}, neo4j={neo}')
            summary[kind]=pg
        if delta:
            summary['scope']='pokec-changes'
            return summary
        for direction,owner,other in [('OUT','src','dst'),('IN','dst','src')]:
            cur.execute(f"""SELECT count(*), count(*) FILTER (WHERE a.eid IS NULL OR e.eid IS NULL OR
                     a.owner IS DISTINCT FROM e.{owner} OR a.neighbor IS DISTINCT FROM e.{other} OR
                     a.type_id IS DISTINCT FROM e.type_id OR a.visible_tid IS DISTINCT FROM e.ctid)
                FROM (SELECT i AS owner,x.eid,x.neighbor,x.type_id,x.visible_tid
                      FROM generate_series(1::bigint,(SELECT max(vid) FROM {v})) i
                      CROSS JOIN LATERAL pgadj.expand(%s,i,'{direction}') x) a
                FULL JOIN {e} e ON e.eid=a.eid""",(graph,))
            check=cur.fetchone()
            if check!=(summary['edges'][0],0):
                raise ValueError(f'{direction} adjacency mismatch {check}')
            summary[direction]=check[0]
    return summary
