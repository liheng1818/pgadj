MATCH (u:Person {id:$u})-[:KNOWS*1..3]-(x) WHERE x<>u WITH DISTINCT x RETURN count(*)
