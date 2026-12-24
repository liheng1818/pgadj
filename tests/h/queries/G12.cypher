MATCH (u:Person {id:$u})-[r:KNOWS]-(x) WHERE r.creationDate>$t RETURN x.id
