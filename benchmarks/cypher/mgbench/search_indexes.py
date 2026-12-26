"""Vendor-specific index creation. Indexed runs never silently fall back to exact vector search."""
TEXT="coalesce(pgadj_props->>'title','') || ' ' || coalesce(pgadj_props->>'content','')"
CATEGORY="coalesce(pgadj_props->>'category','')"
VECTOR="((pgadj_props->>'vector')::vector(128))"


def create_indexes(cur,s,case,graph,cfg):
    edge='edge_index' in case.suite
    target='()-[n:Edge]-()' if edge else '(n:Node)'
    table=('e_' if edge else 'v_')+graph
    if case.suite.startswith('text_search'):
        cur.execute("CREATE EXTENSION IF NOT EXISTS pg_trgm")
        cur.execute(f"CREATE INDEX ON {table} USING gin (({TEXT}) gin_trgm_ops)")
        for expr in (TEXT,CATEGORY):
            cur.execute(f"CREATE INDEX ON {table} USING gin (to_tsvector('simple',{expr}))")
        s.run(f"""CREATE FULLTEXT INDEX mg_text FOR {target} ON EACH [n.title,n.content,n.category]
                  OPTIONS {{indexConfig: {{`fulltext.analyzer`:'standard-no-stop-words'}}}}""").consume()
    if case.suite.startswith('vector_search') and cfg['vector_index']:
        cur.execute('CREATE EXTENSION IF NOT EXISTS vector')
        cur.execute(f'CREATE INDEX ON {table} USING hnsw ({VECTOR} vector_l2_ops)')
        s.run(f"""CREATE VECTOR INDEX mg_vector FOR {target} ON n.vector OPTIONS {{indexConfig:
                  {{`vector.dimensions`:128,`vector.similarity_function`:'euclidean'}}}}""").consume()


def indexed_text(engine,case,term,table,ident,edge):
    kind='Relationships' if edge else 'Nodes'
    var='relationship' if edge else 'node'
    expr=TEXT
    if case.query.startswith('regex'):
        lucene='/'+term+'/'
        predicate=f'({TEXT}) ~ %s'
    else:
        if not case.query.startswith('search_all'):
            term=term.split(':')[-1]
            expr=CATEGORY
            lucene='category:'+term
        else:
            lucene=term
        predicate=f"to_tsvector('simple',{expr}) @@ plainto_tsquery('simple',%s)"
    if engine.vendor=='pgadj':
        engine.cur.execute(f'SELECT {ident} FROM {table} WHERE '+predicate,(term,))
        return engine.cur
    return engine.cypher(f"CALL db.index.fulltext.query{kind}('mg_text',$q) YIELD {var} RETURN {var}.id",{'q':lucene})


def indexed_vector(engine,term,table,ident,edge):
    # Compare business IDs, never Neo4j internal IDs or incompatible scores.
    if engine.vendor=='pgadj':
        engine.cur.execute(f'SELECT {ident} FROM {table} ORDER BY {VECTOR} <-> %s::vector LIMIT 10',(str(term),))
        return engine.cur
    kind='Relationships' if edge else 'Nodes'
    var='relationship' if edge else 'node'
    return engine.cypher(f"CALL db.index.vector.query{kind}('mg_vector',10,$q) YIELD {var} RETURN {var}.id",{'q':term})
