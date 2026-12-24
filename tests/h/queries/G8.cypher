MATCH (:Comment {id:$u})-[:HAS_CREATOR]->(x) RETURN x.id
