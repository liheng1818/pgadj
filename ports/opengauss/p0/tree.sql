-- Dense data below one stable shard address. -5 is a tree head, -6 a
-- data leaf and -7 an internal page. Other than the head, tree records
-- are protected by the shard lock. Page references are Ustore RowPtrs.
CREATE FUNCTION pgadj_p0.shard_words(bigint,bigint,boolean DEFAULT false) RETURNS bigint[]
AS '$libdir/pgadj_p0','p2_shard_scan' LANGUAGE C STABLE STRICT NOT FENCED;
-- Purpose 1 returns the GROUP, 2 probes whether a split needs an X lock.
CREATE FUNCTION pgadj_p0.route_probe(bigint,integer,bigint,integer) RETURNS bigint
AS '$libdir/pgadj_p0','p2_route' LANGUAGE C STABLE STRICT NOT FENCED;

CREATE FUNCTION pgadj_p0.subwords(bigint[],integer,integer) RETURNS bigint[]
AS 'SELECT $1[$2 : $3]' LANGUAGE SQL IMMUTABLE STRICT;

-- Sort by direction (OUT, LOOP, IN), physical peer and absolute EID.
CREATE FUNCTION pgadj_p0.order_key(bigint,bigint,bigint) RETURNS bigint
AS 'SELECT (CASE WHEN pgadj_p0.peer_ref($2)=$1 THEN 1::bigint
                 WHEN $3>0 THEN 0::bigint ELSE 2::bigint END << 48)
           | ($2 & 281474976710655)' LANGUAGE SQL IMMUTABLE STRICT;

-- Return a parent entry (inclusive high pair and this page's address).
CREATE FUNCTION pgadj_p0.tree_page(x bigint, typ integer, slot_no integer, tag integer,
                                   items bigint[], old_page bigint DEFAULT 0)
RETURNS bigint[] AS $page$
DECLARE
    width_n integer := CASE WHEN tag=-6 THEN 2 ELSE 3 END;
    n integer := coalesce(array_length(items,1),0);
    img bigint[];
    addr bigint;
BEGIN
    IF tag NOT IN (-6,-7) OR n=0 OR n>120 OR n%width_n<>0 THEN
        RAISE EXCEPTION 'invalid tree page';
    END IF;
    img := ARRAY[tag::bigint,x,typ,(n/width_n)::integer,slot_no,0,0,0] || items
           || array_fill(0::bigint,ARRAY[120-n]);
    addr := pgadj_p0.put_block(img,old_page);
    RETURN ARRAY[items[n-width_n+1],items[n-width_n+2],addr];
END;
$page$ LANGUAGE plpgsql VOLATILE STRICT;

-- Bottom-up packing is used only for a new or redistributed shard.
CREATE FUNCTION pgadj_p0.pack_tree(x bigint, typ integer, slot_no integer, pairs bigint[])
RETURNS bigint AS $pack$
DECLARE
    items bigint[] := ARRAY[]::bigint[];
    parents bigint[];
    tag integer := -6;
    n integer;
    j integer;
BEGIN
    FOR j IN SELECT k FROM generate_series(1,array_length(pairs,1)/2) k
             ORDER BY pgadj_p0.order_key(x,pairs[2*k-1],pairs[2*k]),abs(pairs[2*k]) LOOP
        items := items || ARRAY[pairs[2*j-1],pairs[2*j]];
    END LOOP;
    LOOP
        parents := ARRAY[]::bigint[];
        n := array_length(items,1);
        j := 1;
        WHILE j<=n LOOP
            parents := parents || pgadj_p0.tree_page(x,typ,slot_no,tag,
                pgadj_p0.subwords(items,j,least(j+119,n)));
            j := j+120;
        END LOOP;
        IF array_length(parents,1)=3 THEN RETURN parents[3]; END IF;
        tag := -7;
        items := parents;
    END LOOP;
END;
$pack$ LANGUAGE plpgsql VOLATILE STRICT;

-- Merge a depleted child with one adjacent sibling. All children below
-- this stable shard are covered by the same exclusive shard lock.
CREATE FUNCTION pgadj_p0.merge_children(x bigint, typ integer, slot_no integer,
                                        items bigint[], changed integer)
RETURNS bigint[] AS $merge$
DECLARE
    n integer := coalesce(array_length(items,1),0);
    a bigint[];
    b bigint[];
    width_n integer;
    combined bigint[];
    entry bigint[];
    pos_n integer;
BEGIN
    IF n<6 THEN RETURN items; END IF;
    FOR j IN 0..1 LOOP
        pos_n := changed-3*j;
        IF pos_n<1 OR pos_n+5>n THEN CONTINUE; END IF;
        a := pgadj_p0.dense_record(items[pos_n+2],x);
        b := pgadj_p0.dense_record(items[pos_n+5],x);
        IF a[1]<>b[1] OR a[1] NOT IN (-6,-7) OR a[3]<>typ OR b[3]<>typ OR
           a[5]<>slot_no OR b[5]<>slot_no THEN RAISE EXCEPTION 'invalid siblings'; END IF;
        width_n := CASE WHEN a[1]=-6 THEN 2 ELSE 3 END;
        IF width_n*(a[4]+b[4])>80 THEN CONTINUE; END IF;
        combined := pgadj_p0.subwords(a,9,8+width_n*a[4]::integer)
                 || pgadj_p0.subwords(b,9,8+width_n*b[4]::integer);
        entry := pgadj_p0.tree_page(x,typ,slot_no,a[1]::integer,combined,items[pos_n+2]);
        PERFORM pgadj_p0.drop_blocks(x,ARRAY[items[pos_n+5]]);
        RETURN pgadj_p0.subwords(items,1,pos_n-1) || entry || pgadj_p0.subwords(items,pos_n+6,n);
    END LOOP;
    RETURN items;
END;
$merge$ LANGUAGE plpgsql VOLATILE STRICT;

-- Descend a single path. Each step returns zero, one or two high-key
-- triples. Unchanged separators do not force a parent write.
CREATE FUNCTION pgadj_p0.tree_edit(x bigint, typ integer, slot_no integer, addr bigint,
                                    packed bigint, signed_id bigint, removing boolean, depth_n integer)
RETURNS bigint[] AS $tree$
DECLARE
    img bigint[] := pgadj_p0.dense_record(addr,x);
    tag integer := img[1];
    n integer := img[4];
    stride integer := CASE WHEN tag=-6 THEN 2 ELSE 3 END;
    limit_n integer := 8+n*stride;
    key_n bigint := pgadj_p0.order_key(x,packed,signed_id);
    sep bigint;
    pos_n integer := 9;
    skip_n integer := stride;
    replacement bigint[];
    items bigint[];
BEGIN
    IF tag NOT IN (-6,-7) OR img[3]<>typ OR img[5]<>slot_no OR depth_n>=12 THEN
        RAISE EXCEPTION 'invalid tree path';
    END IF;
    WHILE pos_n<=limit_n LOOP
        sep := pgadj_p0.order_key(x,img[pos_n],img[pos_n+1]);
        EXIT WHEN sep>key_n OR (sep=key_n AND abs(img[pos_n+1])>=abs(signed_id));
        pos_n := pos_n+stride;
    END LOOP;
    IF tag=-6 THEN
        IF removing THEN
            IF pos_n>limit_n OR img[pos_n]<>packed OR img[pos_n+1]<>signed_id THEN
                RAISE EXCEPTION 'missing Dense tree adjacency';
            END IF;
            replacement := ARRAY[]::bigint[];
        ELSE
            skip_n := 0;
            replacement := ARRAY[packed,signed_id];
        END IF;
    ELSE
        pos_n := least(pos_n,limit_n-2);
        replacement := pgadj_p0.tree_edit(x,typ,slot_no,img[pos_n+2],packed,signed_id,removing,depth_n+1);
        IF NOT removing AND replacement=pgadj_p0.subwords(img,pos_n,pos_n+2) THEN
            RETURN ARRAY[img[limit_n-2],img[limit_n-1],addr];
        END IF;
    END IF;
    items := pgadj_p0.subwords(img,9,pos_n-1) || replacement
             || pgadj_p0.subwords(img,pos_n+skip_n,limit_n);
    IF tag=-7 AND removing THEN
        items := pgadj_p0.merge_children(x,typ,slot_no,items,pos_n-8);
        IF items=pgadj_p0.subwords(img,9,limit_n) THEN
            RETURN ARRAY[img[limit_n-2],img[limit_n-1],addr];
        END IF;
    END IF;
    n := coalesce(array_length(items,1),0);
    IF n=0 THEN
        PERFORM pgadj_p0.drop_blocks(x,ARRAY[addr]);
        RETURN ARRAY[]::bigint[];
    ELSIF n<=120 THEN
        RETURN pgadj_p0.tree_page(x,typ,slot_no,tag,items,addr);
    END IF;
    RETURN pgadj_p0.tree_page(x,typ,slot_no,tag,pgadj_p0.subwords(items,1,60),addr)
        || pgadj_p0.tree_page(x,typ,slot_no,tag,pgadj_p0.subwords(items,61,n));
END;
$tree$ LANGUAGE plpgsql VOLATILE STRICT;

CREATE FUNCTION pgadj_p0.make_shard(x bigint, typ integer, slot_no integer, pairs bigint[],
                                     old_head bigint DEFAULT 0)
RETURNS bigint AS $make$
DECLARE
    n integer := coalesce(array_length(pairs,1),0)/2;
    img bigint[] := pgadj_p0.block_image(-3,x,typ);
    counter integer;
BEGIN
    img[4] := n;
    img[5] := slot_no;
    FOR i IN 1..n LOOP
        counter := CASE WHEN pgadj_p0.peer_ref(pairs[2*i-1])=x THEN 8
                       WHEN pairs[2*i]>0 THEN 6 ELSE 7 END;
        img[counter] := img[counter]+1;
    END LOOP;
    IF n>60 THEN
        img[1] := -5;
        img[9] := pgadj_p0.pack_tree(x,typ,slot_no,pairs);
    ELSE
        FOR i IN 1..2*n LOOP img[8+i] := pairs[i]; END LOOP;
    END IF;
    RETURN pgadj_p0.put_block(img,old_head);
END;
$make$ LANGUAGE plpgsql VOLATILE STRICT;

-- Split just the matching prefix of the 64-entry directory. Keep the
-- original physical head on the low side. A fully skewed bucket gets a
-- local tree even if the other 63 buckets are empty.
CREATE FUNCTION pgadj_p0.split_shard(x bigint, typ integer, dest bigint, grp_ref bigint,
                                     packed bigint, signed_id bigint)
RETURNS void AS $split$
DECLARE
    grp bigint[] := pgadj_p0.dense_record(grp_ref,x);
    pairs bigint[] := pgadj_p0.shard_words(x,dest) || ARRAY[packed,signed_id];
    retired bigint[] := pgadj_p0.shard_words(x,dest,true);
    left_pairs bigint[];
    right_pairs bigint[];
    base_n integer := -1;
    stride integer := 64;
    old_head bigint := dest;
    loc bigint;
BEGIN
    FOR j IN 0..63 LOOP
        IF grp[9+j]=dest THEN
            IF base_n>=0 THEN stride := j-base_n; EXIT; END IF;
            base_n := j;
        END IF;
    END LOOP;
    IF base_n<0 OR grp[1]<>-2 OR grp[3]<>typ THEN RAISE EXCEPTION 'bad split target'; END IF;
    WHILE stride<64 AND coalesce(array_length(pairs,1),0)>120 LOOP
        left_pairs := ARRAY[]::bigint[];
        right_pairs := ARRAY[]::bigint[];
        FOR i IN 1..array_length(pairs,1)/2 LOOP
            IF (pgadj_p0.bucket(abs(pairs[2*i])) & stride)=0 THEN
                left_pairs := left_pairs || ARRAY[pairs[2*i-1],pairs[2*i]];
            ELSE
                right_pairs := right_pairs || ARRAY[pairs[2*i-1],pairs[2*i]];
            END IF;
        END LOOP;
        -- Only the side that still overflows needs another split.
        IF coalesce(array_length(left_pairs,1),0)>120 THEN
            loc := pgadj_p0.make_shard(x,typ,base_n+stride,right_pairs);
            FOR j IN base_n+stride..63 BY stride*2 LOOP grp[9+j] := loc; END LOOP;
            pairs := left_pairs;
        ELSE
            loc := pgadj_p0.make_shard(x,typ,base_n,left_pairs,old_head);
            FOR j IN base_n..63 BY stride*2 LOOP grp[9+j] := loc; END LOOP;
            pairs := right_pairs;
            base_n := base_n+stride;
            old_head := 0;
        END IF;
        grp[4] := grp[4]+1;
        stride := stride*2;
    END LOOP;
    loc := pgadj_p0.make_shard(x,typ,base_n,pairs,old_head);
    FOR j IN base_n..63 BY stride LOOP grp[9+j] := loc; END LOOP;
    PERFORM pgadj_p0.put_block(grp,grp_ref);
    PERFORM pgadj_p0.drop_blocks(x,pgadj_p0.subwords(retired,2,array_length(retired,1)));
END;
$split$ LANGUAGE plpgsql VOLATILE STRICT;

-- If a concurrent writer filled the last slot after a shared preflight,
-- grow a local tree without upgrading. The next exclusive probe can split.
CREATE FUNCTION pgadj_p0.write_shard(x bigint, typ integer, dest bigint, packed bigint,
                                     signed_id bigint, removing boolean, structural boolean)
RETURNS void AS $mutate$
DECLARE
    img bigint[] := pgadj_p0.dense_record(dest,x);
    result_words bigint[];
    root_img bigint[];
    retired bigint[];
    counter integer;
    delta integer := CASE WHEN removing THEN -1 ELSE 1 END;
BEGIN
    IF img[3]<>typ OR img[1] NOT IN (-3,-5) THEN RAISE EXCEPTION 'invalid shard'; END IF;
    IF structural AND NOT removing AND img[4]>=60 AND pgadj_p0.route_probe(x,typ,abs(signed_id),2)=0 THEN
        PERFORM pgadj_p0.split_shard(x,typ,dest,pgadj_p0.route_probe(x,typ,abs(signed_id),1),
                                     packed,signed_id);
        RETURN;
    END IF;
    IF img[1]=-3 THEN
        IF NOT removing AND img[4]=60 THEN
            PERFORM pgadj_p0.make_shard(x,typ,img[5]::integer,
                pgadj_p0.subwords(img,9,128) || ARRAY[packed,signed_id],dest);
            RETURN;
        END IF;
        img := pgadj_p0.edit_shard(img,packed,signed_id,removing);
    ELSE
        result_words := pgadj_p0.tree_edit(x,typ,img[5]::integer,img[9],packed,signed_id,removing,0);
        counter := CASE WHEN pgadj_p0.peer_ref(packed)=x THEN 8
                        WHEN signed_id>0 THEN 6 ELSE 7 END;
        img[counter] := img[counter]+delta;
        img[4] := img[4]+delta;
        IF img[4]=0 THEN
            img[1] := -3;
            img[9] := 0;
        ELSIF array_length(result_words,1)=6 THEN
            result_words := pgadj_p0.tree_page(x,typ,img[5]::integer,-7,result_words);
            img[9] := result_words[3];
        ELSIF coalesce(array_length(result_words,1),0)<>3 THEN
            RAISE EXCEPTION 'invalid root update';
        END IF;
        IF removing AND img[4]>0 THEN
            LOOP
                root_img := pgadj_p0.dense_record(img[9],x);
                EXIT WHEN root_img[1]<>-7 OR root_img[4]<>1;
                PERFORM pgadj_p0.drop_blocks(x,ARRAY[img[9]]);
                img[9] := root_img[11];
            END LOOP;
            IF img[4]<=40 THEN
                -- The old head still points at the original root. Walk
                -- from the replacement instead after collapsing levels.
                PERFORM pgadj_p0.put_block(img,dest);
                result_words := pgadj_p0.shard_words(x,dest);
                retired := pgadj_p0.shard_words(x,dest,true);
                PERFORM pgadj_p0.make_shard(x,typ,img[5]::integer,result_words,dest);
                PERFORM pgadj_p0.drop_blocks(x,pgadj_p0.subwords(retired,2,array_length(retired,1)));
                RETURN;
            END IF;
        END IF;
    END IF;
    PERFORM pgadj_p0.put_block(img,dest);
END;
$mutate$ LANGUAGE plpgsql VOLATILE STRICT;
