MATCH (u:Person {id:$u}), (v:Person {id:$v}) RETURN EXISTS { MATCH (u)-[:KNOWS]-(v) }
