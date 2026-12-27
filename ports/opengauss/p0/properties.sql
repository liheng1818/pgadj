-- Metadata for the EdgeRef graph. Properties are ordinary user columns.
-- V is the graph's universal vertex label, independent of these extra labels.
ALTER TABLE pgadj_p0.person ADD COLUMN labels text[] NOT NULL DEFAULT '{}'::text[];
ALTER TABLE pgadj_p0.person ALTER COLUMN name DROP NOT NULL;
CREATE TABLE pgadj_p0.relationship_types(
    type_name text PRIMARY KEY,
    type_id integer NOT NULL UNIQUE CHECK(type_id BETWEEN 0 AND 65535)
) WITH (storage_type=ustore);
INSERT INTO pgadj_p0.relationship_types SELECT edge_label,rel_type FROM pgadj_p0.graph_mapping;

-- Serialize first use only. Committed type ids remain valid for the graph lifetime.
CREATE FUNCTION pgadj_p0.resolve_type(label_name text, allocating boolean)
RETURNS integer AS $type$
DECLARE
    t integer;
BEGIN
    SELECT max(type_id) INTO t FROM pgadj_p0.relationship_types WHERE type_name=label_name;
    IF t IS NOT NULL OR NOT allocating THEN RETURN t; END IF;
    LOCK TABLE pgadj_p0.relationship_types IN SHARE ROW EXCLUSIVE MODE;
    SELECT max(type_id) INTO t FROM pgadj_p0.relationship_types WHERE type_name=label_name;
    IF t IS NULL THEN
        SELECT max(type_id)+1 INTO t FROM pgadj_p0.relationship_types;
        INSERT INTO pgadj_p0.relationship_types VALUES(label_name,t);
    END IF;
    RETURN t;
END;
$type$ LANGUAGE plpgsql VOLATILE STRICT;
