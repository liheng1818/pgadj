-- The pinned pgadj Cypher executor chooses a shortest path before WHERE.
-- For an ALL() predicate the admissible frontier must be filtered instead.
-- Keep one parent per vertex and return one witness of length at most 15.
CREATE FUNCTION mg_filtered_{graph}(src_key bigint,dst_key bigint)
RETURNS SETOF bigint[] LANGUAGE plpgsql VOLATILE AS $$
DECLARE
    src_vid bigint;
    dst_vid bigint;
    frontier bigint[];
    witness bigint[];
    current_vid bigint;
    user_label int;
BEGIN
    SELECT label_ids[1] INTO STRICT user_label FROM pgadj.vertex_model
      WHERE graph_name='{graph}' AND label='User';
    SELECT v.vid INTO src_vid FROM v_{graph} v
      WHERE v.id=src_key AND v.label_id=user_label AND v.age>=18;
    SELECT v.vid INTO dst_vid FROM v_{graph} v
      WHERE v.id=dst_key AND v.label_id=user_label AND v.age>=18;
    IF src_vid IS NULL OR dst_vid IS NULL THEN RETURN; END IF;
    INSERT INTO pg_temp.mg_seen VALUES(src_vid,NULL);
    frontier:=ARRAY[src_vid];
    FOR depth IN 1..15 LOOP
        WITH pending AS (
            INSERT INTO pg_temp.mg_seen(vid,parent)
            SELECT x.neighbor, f.vid
            FROM unnest(frontier) f(vid)
            CROSS JOIN LATERAL pgadj.expand('{graph}',f.vid,'OUT') x
            JOIN v_{graph} v ON v.vid=x.neighbor AND v.age>=18
            ON CONFLICT DO NOTHING RETURNING vid
        )
        SELECT array_agg(vid) INTO frontier FROM pending;
        IF frontier IS NULL THEN RETURN; END IF;
        IF dst_vid=ANY(frontier) THEN
            current_vid:=dst_vid;
            witness:=ARRAY[]::bigint[];
            WHILE current_vid IS NOT NULL LOOP
                SELECT array_prepend(v.id,witness),s.parent INTO STRICT witness,current_vid
                FROM pg_temp.mg_seen s JOIN v_{graph} v USING(vid) WHERE s.vid=current_vid;
            END LOOP;
            RETURN NEXT witness;
            RETURN;
        END IF;
    END LOOP;
END
$$;
