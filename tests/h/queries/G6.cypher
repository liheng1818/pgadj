MATCH (u:Person {id:$u})<-[:KNOWS]-(x) RETURN x.id
