-- A caller schedules short maintenance transactions using business keys.
-- No free list or durable queue of physical addresses is needed.
CREATE FUNCTION pgadj_p0.merge_shards(x bigint, grp_ref bigint)
RETURNS integer AS $merge_shards$
DECLARE
    grp bigint[] := pgadj_p0.dense_record(grp_ref,x);
    min_n integer := greatest(1,pgadj_p0.word(x,1)::integer);
    changed integer := 0;
    stride integer := 64;
    half_n integer;
    a bigint;
    b bigint;
    left_head bigint[];
    right_head bigint[];
    pairs bigint[];
BEGIN
    IF grp[1]<>-2 THEN RAISE EXCEPTION 'expected Dense group'; END IF;
    -- Buddy prefixes must have identical local depths. Never merge an
    -- alias at a different depth or go below the configured minimum.
    WHILE stride>min_n LOOP
        half_n := (stride >> 1);
        FOR j IN 0..half_n-1 LOOP
            a := grp[9+j];
            b := grp[9+j+half_n];
            IF a=b OR (stride<64 AND (grp[9+j+stride]<>a OR grp[9+j+half_n+stride]<>b))
                THEN CONTINUE; END IF;
            left_head := pgadj_p0.dense_record(a,x);
            right_head := pgadj_p0.dense_record(b,x);
            IF left_head[5]<>j OR right_head[5]<>j+half_n OR
               left_head[1]<>-3 OR right_head[1]<>-3 OR
               left_head[4]+right_head[4]>40 THEN CONTINUE; END IF;
            pairs := pgadj_p0.subwords(left_head,9,8+2*left_head[4]::integer) ||
                     pgadj_p0.subwords(right_head,9,8+2*right_head[4]::integer);
            PERFORM pgadj_p0.make_shard(x,grp[3]::integer,j,pairs,a);
            FOR k IN j..63 BY half_n LOOP grp[9+k] := a; END LOOP;
            PERFORM pgadj_p0.drop_blocks(x,ARRAY[b]);
            changed := changed+1;
            grp[4] := grp[4]-1;
        END LOOP;
        stride := half_n;
    END LOOP;
    IF changed>0 THEN PERFORM pgadj_p0.put_block(grp,grp_ref); END IF;
    RETURN changed;
END;
$merge_shards$ LANGUAGE plpgsql VOLATILE STRICT;

-- Re-read all live types AFTER taking the exclusive route lock. A type
-- moves as a whole and only if the resulting sparse side has ample room.
-- Empty groups can be removed regardless of the size of the sparse side.
CREATE FUNCTION pgadj_p0.maintain_dense(person_key bigint)
RETURNS integer AS $maintain$
DECLARE
    x bigint;
    f bigint[];
    sparse_pairs bigint[];
    entries bigint[];
    kept bigint[] := ARRAY[]::bigint[];
    retired bigint[] := ARRAY[]::bigint[];
    n integer;
    typ integer;
    i integer := 1;
    j integer;
    grp_ref bigint;
    cnt bigint[];
    amount bigint;
    changed integer := 0;
    moved integer := 0;
    cap integer;
    new_frame bigint[];
    new_root bigint;
BEGIN
    PERFORM pgadj_p0.check_writer();
    IF NOT pg_try_advisory_xact_lock_shared(person_key) THEN RETURN -1; END IF;
    x := (SELECT x1ref FROM pgadj_p0.person WHERE kid=person_key);
    IF x IS NULL THEN RETURN 0; END IF;
    IF NOT pg_try_advisory_xact_lock((x>>24)::integer,(x & 16777215)::integer) THEN RETURN -1; END IF;
    entries := pgadj_p0.scan_words(x,-1,0,3);
    n := coalesce(array_length(entries,1),0);
    IF n=0 THEN RETURN 0; END IF;
    f := pgadj_p0.frame(x);
    sparse_pairs := pgadj_p0.subwords(f,5,4+2*f[4]::integer);
    WHILE i<=n LOOP
        typ := pgadj_p0.arc_type(entries[i]);
        j := i+2;
        WHILE j<=n AND pgadj_p0.arc_type(entries[j])=typ LOOP j := j+2; END LOOP;
        grp_ref := 0;
        IF entries[i+1]=0 THEN
            grp_ref := (3::bigint<<48) | (entries[i] & 281474976710655);
            cnt := pgadj_p0.degree_counts(x,typ);
            amount := cnt[1]+cnt[2]+cnt[3];
        ELSE
            amount := (j-i)/2;
        END IF;
        IF amount=0 OR (amount<=24 AND amount+coalesce(array_length(sparse_pairs,1),0)/2<=62) THEN
            IF amount>0 THEN sparse_pairs := sparse_pairs || pgadj_p0.arcs(x,typ); END IF;
            IF grp_ref<>0 THEN
                retired := retired || pgadj_p0.scan_words(x,typ,0,6);
            END IF;
            moved := moved+1;
        ELSE
            IF grp_ref<>0 THEN changed := changed+pgadj_p0.merge_shards(x,grp_ref); END IF;
            kept := kept || pgadj_p0.subwords(entries,i,j-1);
        END IF;
        i := j;
    END LOOP;
    IF moved>0 THEN
        retired := retired || pgadj_p0.scan_words(x,-1,0,4);
        new_root := pgadj_p0.build_directory(x,kept);
        n := coalesce(array_length(sparse_pairs,1),0)/2;
        cap := CASE WHEN n<=5 THEN 5 WHEN n<=14 THEN 14 WHEN n<=30 THEN 30
                    WHEN n<=62 THEN 62 ELSE 94 END;
        new_frame := ARRAY[0::bigint,x,cap,n] || sparse_pairs || array_fill(0::bigint,ARRAY[2*(cap-n)]);
        PERFORM pgadj_p0.write_sparse(x,f,new_frame,new_root);
        PERFORM pgadj_p0.drop_blocks(x,retired);
    END IF;
    RETURN changed+moved;
END;
$maintain$ LANGUAGE plpgsql VOLATILE STRICT;
