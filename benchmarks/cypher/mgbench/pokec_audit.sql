SELECT row_to_json(changed) AS vertex_state FROM
 (SELECT a.*,pgadj_p0.word(a.x1ref,2) AS x1_key FROM pgadj_p0.person a
 WHERE kid<0 OR property IS NOT NULL) changed;
SELECT row_to_json(links) AS link_state FROM
 (SELECT a.kid AS src_key,b.kid AS dst_key,t.type_name,e.ts,
   (SELECT count(*) FROM pgadj_p0.neighbors(e.src,e.rel_type,1,e.dst) n
    WHERE n.neighbor=e.dst AND pgadj_p0.edge_tid(n.edge_ref)=e.ctid) AS outgoing,
   (SELECT count(*) FROM pgadj_p0.neighbors(e.dst,e.rel_type,-1,e.src) n
    WHERE n.neighbor=e.src AND pgadj_p0.edge_tid(n.edge_ref)=e.ctid) AS incoming
  FROM pgadj_p0.edge e JOIN pgadj_p0.relationship_types t ON t.type_id=e.rel_type
  JOIN pgadj_p0.person a ON a.kid=pgadj_p0.word(e.src,2) AND a.x1ref=e.src
  JOIN pgadj_p0.person b ON b.kid=pgadj_p0.word(e.dst,2) AND b.x1ref=e.dst
  WHERE t.type_name<>'Friend') links;
SELECT count(*) AS vertex_count FROM pgadj_p0.person;
SELECT count(*) AS edge_count FROM pgadj_p0.edge;
