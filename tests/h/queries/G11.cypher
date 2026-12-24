MATCH (u:Person {id:$u}), (v:Person {id:$v}) OPTIONAL MATCH p=shortestPath((u)-[:KNOWS*]-(v)) RETURN coalesce(length(p),-1)
