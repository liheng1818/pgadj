-- Replace one sorted leaf entry. Return its new inclusive upper bound.
-- NULL means the new key needs a different leaf. No page has been changed
-- when returning NULL, so normal tree surgery can handle that case.
CREATE FUNCTION pgadj_p0.rekey_tree(x bigint, typ integer, slot_no integer, addr bigint,
    packed bigint, prev bigint, nxt bigint, depth_n integer)
RETURNS bigint[] AS $rekey$
DECLARE
    img bigint[] := pgadj_p0.dense_record(addr,x);
    stride integer := CASE WHEN img[1]=-6 THEN 2 ELSE 3 END;
    last_i integer := 9+(img[4]::integer-1)*stride;
    i integer := 9;
    rank_n bigint := pgadj_p0.order_key(x,packed,prev);
    sep bigint;
    high_pair bigint[];
BEGIN
    IF depth_n>=12 OR img[1] NOT IN (-6,-7) OR img[3]<>typ OR img[5]<>slot_no THEN
        RAISE EXCEPTION 'invalid EdgeRef tree path';
    END IF;
    WHILE i<=last_i LOOP
        sep := pgadj_p0.order_key(x,img[i],img[i+1]);
        EXIT WHEN sep>rank_n OR (sep=rank_n AND abs(img[i+1])>=abs(prev));
        i := i+stride;
    END LOOP;
    IF i>last_i THEN RAISE EXCEPTION 'missing EdgeRef tree key'; END IF;
    IF stride=3 THEN
        -- Only a parallel edge can cross a fence. Test both bounds before
        -- descending. A changed maximum must also propagate to ancestors.
        IF (i>9 AND pgadj_p0.order_key(x,img[i-3],img[i-2])=rank_n AND abs(nxt)<=abs(img[i-2]))
           OR (i<last_i AND sep=rank_n AND abs(nxt)>abs(img[i+1])) THEN
            RETURN NULL;
        END IF;
        high_pair := pgadj_p0.rekey_tree(x,typ,slot_no,img[i+2],packed,prev,nxt,depth_n+1);
        IF high_pair IS NULL THEN RETURN NULL; END IF;
        IF img[i]=high_pair[1] AND img[i+1]=high_pair[2] THEN
            RETURN ARRAY[img[last_i],img[last_i+1]];
        END IF;
        img[i] := high_pair[1];
        img[i+1] := high_pair[2];
    ELSE
        IF img[i]<>packed OR img[i+1]<>prev THEN RAISE EXCEPTION 'stale EdgeRef leaf'; END IF;
        -- Shift only the tied run, never change the degree or leaf size.
        WHILE i>9 AND pgadj_p0.order_key(x,img[i-2],img[i-1])=rank_n
              AND abs(img[i-1])>abs(nxt) LOOP
            img[i+1] := img[i-1];
            i := i-2;
        END LOOP;
        WHILE i<last_i AND pgadj_p0.order_key(x,img[i+2],img[i+3])=rank_n
              AND abs(img[i+3])<abs(nxt) LOOP
            img[i+1] := img[i+3];
            i := i+2;
        END LOOP;
        img[i+1] := nxt;
    END IF;
    PERFORM pgadj_p0.put_block(img,addr);
    RETURN ARRAY[img[last_i],img[last_i+1]];
END;
$rekey$ LANGUAGE plpgsql VOLATILE STRICT;

-- Caller holds exclusive owner or shared owner + exclusive physical shard.
CREATE FUNCTION pgadj_p0.replace_side(x bigint, other_x bigint, typ integer,
                                       prev bigint, nxt bigint)
RETURNS void AS $side$
DECLARE
    packed bigint := pgadj_p0.pack_peer(other_x,typ);
    dest bigint := pgadj_p0.dense_route(x,typ,abs(prev));
    img bigint[];
    original bigint[];
    i integer;
    pos_n integer;
BEGIN
    IF dest=0 THEN
        img := pgadj_p0.frame(x);
        FOR i IN 1..img[4]::integer LOOP
            pos_n := 4+2*i;
            IF img[pos_n-1]=packed AND img[pos_n]=prev THEN
                original := img;
                img[pos_n] := nxt;
                PERFORM pgadj_p0.write_sparse(x,original,img);
                RETURN;
            END IF;
        END LOOP;
        RAISE EXCEPTION 'missing sparse EdgeRef';
    ELSIF dest<0 THEN
        -- Compact types occupy one directory leaf. The owner is exclusive.
        dest := pgadj_p0.word(x,5);
        FOR i IN 1..8 LOOP
            img := pgadj_p0.dense_record(dest,x);
            EXIT WHEN img[1]=-1;
            IF img[1]<>-4 THEN RAISE EXCEPTION 'invalid compact directory'; END IF;
            pos_n := 9;
            WHILE pos_n<=8+2*img[4] AND img[pos_n]<typ LOOP pos_n := pos_n+2; END LOOP;
            IF pos_n>8+2*img[4] THEN RAISE EXCEPTION 'missing compact type'; END IF;
            dest := img[pos_n+1];
        END LOOP;
        IF img[1]<>-1 THEN RAISE EXCEPTION 'missing compact leaf'; END IF;
    ELSE
        IF pgadj_p0.dense_route(x,typ,abs(nxt))<>dest THEN
            PERFORM pgadj_p0.edit_side(x,other_x,prev,typ,true,true);
            PERFORM pgadj_p0.edit_side(x,other_x,nxt,typ,false,true);
            RETURN;
        END IF;
        img := pgadj_p0.dense_record(dest,x);
        IF img[3]<>typ OR img[1] NOT IN (-3,-5) THEN RAISE EXCEPTION 'invalid shard'; END IF;
        IF img[1]=-5 THEN
            IF pgadj_p0.rekey_tree(x,typ,img[5]::integer,img[9],packed,prev,nxt,0) IS NULL THEN
                -- The two keys span leaves, but stay in the same locked shard.
                PERFORM pgadj_p0.write_shard(x,typ,dest,packed,prev,true,false);
                PERFORM pgadj_p0.write_shard(x,typ,dest,packed,nxt,false,false);
            END IF;
            RETURN;
        END IF;
    END IF;
    FOR i IN 1..img[4]::integer LOOP
        pos_n := 8+2*i;
        IF img[pos_n-1]=packed AND img[pos_n]=prev THEN
            img[pos_n] := nxt;
            PERFORM pgadj_p0.put_block(img,dest);
            RETURN;
        END IF;
    END LOOP;
    RAISE EXCEPTION 'missing Dense EdgeRef';
END;
$side$ LANGUAGE plpgsql VOLATILE STRICT;
