MATCH (u:Person {id:$u}), (v:Person {id:$v}) MATCH (u)-[:KNOWS]-(x)-[:KNOWS]-(v) RETURN DISTINCT x.id
