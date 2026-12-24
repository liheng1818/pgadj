-- Optional read-only SNB mapping for the two public heaps in tests/i/load.py.
-- Run as the owner in an isolated, trusted laboratory database.
BEGIN;
CREATE SCHEMA IF NOT EXISTS snb;
REVOKE ALL ON SCHEMA snb FROM PUBLIC;
CREATE OR REPLACE VIEW snb.msg AS SELECT * FROM public.m;
CREATE TABLE IF NOT EXISTS snb.bounds(lo bigint,hi bigint);
TRUNCATE snb.bounds;
INSERT INTO snb.bounds SELECT min(v),max(v) FROM public.post HAVING count(*)=max(v)-min(v)+1;
CREATE OR REPLACE FUNCTION snb.links(g text,ids bigint[],k int,d text)
RETURNS TABLE(src bigint,dst bigint,eid bigint) LANGUAGE SQL STABLE ROWS 40 AS $$
 SELECT b.src,b.dst,b.eid FROM pgadj.expand_many(g,ids,k,d,false) b
$$;
CREATE OR REPLACE FUNCTION snb.neighbors(g text,s bigint,k int,d text)
RETURNS SETOF bigint LANGUAGE SQL STABLE AS $$
 SELECT dst FROM snb.links(g,array[s],k,d)
$$;
CREATE OR REPLACE FUNCTION snb.has_edge(g text,s bigint,k int,d text,t bigint)
RETURNS boolean LANGUAGE SQL STABLE STRICT AS $$ SELECT pgadj.has_edge(g,s,t,d,k) $$;
CREATE OR REPLACE FUNCTION snb.edge_h(a bigint,b bigint)
RETURNS TABLE(present boolean) LANGUAGE SQL STABLE ROWS 1 AS $$
 SELECT pgadj.has_edge('sfadj',x.v,y.v,'BOTH',1) FROM public.p x,public.p y WHERE x.id=a AND y.id=b
$$;
CREATE OR REPLACE FUNCTION snb.distance(g text,a bigint,b bigint)
RETURNS integer LANGUAGE SQL STABLE STRICT AS $$ SELECT pgadj.shortest_distance(g,a,b,'BOTH',1) $$;
CREATE OR REPLACE FUNCTION snb.allpaths2(a bigint,b bigint)
RETURNS SETOF bigint[] LANGUAGE SQL STABLE ROWS 16 AS $$ SELECT * FROM pgadj.all_shortest('sfadj',a,b,1) $$;
CREATE OR REPLACE FUNCTION snb.intersect_d(a bigint,b bigint)
RETURNS SETOF bigint LANGUAGE SQL STABLE ROWS 20 AS $$
 SELECT DISTINCT x.dst FROM snb.links('sfadj',array[a],1,'BOTH') x
 JOIN snb.links('sfadj',array[b],1,'BOTH') y ON x.dst=y.dst AND x.eid<>y.eid
$$;
CREATE OR REPLACE FUNCTION snb.root(g text,seed bigint)
RETURNS bigint LANGUAGE SQL STABLE STRICT AS $$
 WITH RECURSIVE chain(v) AS (SELECT seed UNION
 SELECT dst FROM chain c CROSS JOIN LATERAL snb.links(g,array[c.v],3,'OUT'))
 SELECT chain.v FROM chain JOIN snb.bounds b ON chain.v BETWEEN b.lo AND b.hi
$$;
CREATE OR REPLACE FUNCTION snb.reach(ids bigint[],k int,d int,h int)
RETURNS SETOF bigint LANGUAGE SQL STABLE AS $$ SELECT * FROM pgadj.reach('sfadj',ids,k,d,h) $$;
CREATE OR REPLACE FUNCTION snb.count3(g text,ids bigint[],k int,d int,h int)
RETURNS bigint LANGUAGE SQL STABLE AS $$ SELECT count(*) FROM pgadj.reach(g,ids,k,d,h) $$;
CREATE OR REPLACE FUNCTION snb.search_f(g text,seed bigint,ids bigint[],h int)
RETURNS TABLE(v bigint,d int) LANGUAGE SQL STABLE ROWS 20 AS $$
 SELECT neighbor,distance FROM pgadj.bfs_candidates(g,seed,h,'BOTH',1,ids,greatest(cardinality(ids),1))
$$;
CREATE OR REPLACE FUNCTION snb.pairs(ids bigint[])
RETURNS TABLE(u bigint,v bigint,posts bigint,replies bigint) LANGUAGE SQL STABLE ROWS 80 AS $$
 WITH authors AS MATERIALIZED (
  SELECT src who,dst msg,eid FROM snb.links('sfadj',array(select distinct unnest(ids)),2,'IN')),
 replies2 AS MATERIALIZED (
  SELECT src,dst FROM snb.links('sfadj',array(select distinct msg from authors),3,'OUT'))
 SELECT least(x.who,y.who),greatest(x.who,y.who),
 count(*) filter(where z.v is not null),count(*) filter(where z.v is null)
 FROM replies2 r JOIN authors x ON r.src=x.msg JOIN authors y ON r.dst=y.msg AND x.eid<>y.eid
 LEFT JOIN LATERAL (SELECT v FROM public.post WHERE v=r.dst OFFSET 0) z ON true GROUP BY 1,2
$$;
CREATE OR REPLACE FUNCTION snb.recent(g text,ids bigint[],cutoff bigint,inclusive boolean,take_n int)
RETURNS TABLE(dst bigint,who bigint) LANGUAGE plpgsql STABLE STRICT ROWS 20 AS $$
DECLARE chosen text:=coalesce(nullif(current_setting('pgadj.recent_mode',true),''),'auto');
 prefix bigint[]; matches bigint[]; whoids bigint[]; chunk int:=128;
BEGIN
 IF take_n NOT BETWEEN 1 AND 4096 OR chosen NOT IN ('auto','property','graph') THEN RAISE EXCEPTION 'invalid recent policy'; END IF;
 IF cardinality(ids)=0 THEN RETURN; END IF;
 IF chosen<>'graph' THEN
   LOOP
     IF inclusive THEN
       prefix:=array(select v from public.m where ts<=cutoff order by ts desc,id asc limit chunk);
     ELSE
       prefix:=array(select v from public.m where ts<cutoff order by ts desc,id asc limit chunk);
     END IF;
     WITH matched AS MATERIALIZED (
      SELECT b.src,b.dst FROM snb.links(g,prefix,2,'OUT') b
      JOIN (select distinct unnest(ids) AS v) a ON b.dst=a.v
     ), ordered AS (
      SELECT m.src,m.dst FROM matched m JOIN unnest(prefix) WITH ORDINALITY t(v,i) ON t.v=m.src
      ORDER BY t.i LIMIT take_n)
     SELECT array_agg(o.src),array_agg(o.dst) INTO matches,whoids FROM ordered o;
     IF cardinality(matches)>=take_n OR cardinality(prefix)<chunk THEN
       RETURN QUERY SELECT * FROM unnest(matches,whoids);RETURN;
     END IF;
     EXIT WHEN chunk>=16384;
     chunk:=chunk*4;
   END LOOP;
 END IF;
 -- A partial prefix never establishes global completeness. Restart from all authors.
 RETURN QUERY SELECT m.v,w.src FROM snb.links(g,array(select distinct unnest(ids)),2,'IN') w
    CROSS JOIN LATERAL (SELECT v,ts,id FROM public.m WHERE v=w.dst OFFSET 0) m
    WHERE m.ts<=cutoff AND (inclusive OR m.ts<cutoff)
    ORDER BY m.ts DESC,m.id LIMIT take_n;
END $$;
CREATE OR REPLACE FUNCTION snb.grouped(seeds bigint[],cutoff bigint)
RETURNS TABLE(grp bigint,n bigint) LANGUAGE SQL STABLE ROWS 2000 AS $$
 WITH member AS MATERIALIZED (
  SELECT DISTINCT a.src person,a.dst forum FROM pgadj.expand_many('sfadj',seeds,7,'IN') a
  JOIN public.e e ON e.ctid=a.et WHERE e.ts>cutoff),
 made AS MATERIALIZED (
  SELECT a.src forum,a.dst msg FROM snb.links('sfadj',array(select distinct forum from member),5,'OUT') a),
 by_author AS MATERIALIZED (
  SELECT a.dst person,m.forum,count(*) n FROM snb.links('sfadj',array(select distinct msg from made),2,'OUT') a
  JOIN made m ON a.src=m.msg GROUP BY 1,2)
 SELECT f.forum,coalesce(sum(b.n),0)::bigint FROM member f LEFT JOIN by_author b USING(person,forum) GROUP BY 1
$$;
CREATE OR REPLACE FUNCTION snb.rank_e(seeds bigint[],cutoff bigint,k int)
RETURNS TABLE(grp bigint,n bigint) LANGUAGE plpgsql STABLE STRICT ROWS 20 AS $$
DECLARE lo bigint;hi bigint;members bigint[];forums bigint[]; policy text:=coalesce(nullif(current_setting('pgadj.group_mode',true),''),'auto');
BEGIN
 IF policy NOT IN ('auto','forum','member','sql','recent') OR k NOT BETWEEN 1 AND 1000 THEN RAISE EXCEPTION 'invalid grouping policy';END IF;
 IF policy='recent' OR (policy='auto' AND cardinality(seeds)>64) THEN
  -- Bounded property probe. Restart through the full graph if truncated.
  SELECT array_agg(t.person),array_agg(t.f) INTO members,forums FROM (
    SELECT e.src AS f,e.dst AS person FROM public.e e
    JOIN (SELECT DISTINCT unnest(seeds) AS v) s ON s.v=e.dst
    WHERE e.type_id=7 AND e.ts>cutoff LIMIT 65537) t;
  IF members IS NULL THEN RETURN; END IF;
  IF cardinality(members)<=65536 THEN
   SELECT min(v),max(v) INTO lo,hi FROM public.forum;
   BEGIN
    RETURN QUERY SELECT z.* FROM pgadj.group_selected('sfadj',members,cutoff,lo,hi,0,forums) z
     CROSS JOIN LATERAL (select id from public.forum where v=z.grp offset 0) f ORDER BY z.n DESC,f.id LIMIT k;
    RETURN;
   EXCEPTION WHEN program_limit_exceeded THEN
    IF SQLERRM<>'group state exceeds work_mem' THEN RAISE;END IF;
   END;
  END IF;
 END IF;
 IF policy<>'sql' THEN
  SELECT min(v),max(v) INTO lo,hi FROM public.forum;
  IF lo IS NOT NULL THEN
   BEGIN
    RETURN QUERY SELECT z.* FROM pgadj.group_posts('sfadj',seeds,cutoff,lo,hi,case policy when 'member' then 2 when 'forum' then 1 else 0 end) z
      CROSS JOIN LATERAL (select id from public.forum where v=z.grp offset 0) f ORDER BY z.n DESC,f.id LIMIT k;
    RETURN;
   EXCEPTION WHEN program_limit_exceeded THEN
    IF SQLERRM<>'group state exceeds work_mem' THEN RAISE; END IF;
   END;
  END IF;
 END IF;
 RETURN QUERY SELECT z.* FROM snb.grouped(seeds,cutoff) z JOIN public.forum f ON z.grp=f.v ORDER BY z.n DESC,f.id LIMIT k;
END $$;
CREATE OR REPLACE FUNCTION snb.score78(seeds bigint[],interests bigint[])
RETURNS TABLE(src bigint,posts bigint,matched bigint) LANGUAGE SQL STABLE AS $$
 WITH people(v) AS (SELECT DISTINCT unnest(seeds)),
 made AS MATERIALIZED (SELECT a.src,a.dst FROM snb.links('sfadj',seeds,2,'IN') a JOIN snb.bounds b ON a.dst BETWEEN b.lo AND b.hi),
 hits AS (SELECT DISTINCT t.src FROM snb.links('sfadj',ARRAY(SELECT DISTINCT m.dst FROM made m),9,'OUT') t
          WHERE t.dst=ANY(interests))
 SELECT u.v,count(m.dst),count(h.src) FROM people u LEFT JOIN made m ON u.v=m.src LEFT JOIN hits h ON m.dst=h.src GROUP BY u.v
$$;
create or replace function snb.creator_f(mid bigint)
returns table(pid bigint,fn text,ln text) language plpgsql stable strict rows 1
set search_path=pg_catalog,public,pg_temp set plan_cache_mode=force_generic_plan as $$
begin
 return query select t.id,t.fn::text,t.ln::text from snb.msg msg
 cross join lateral snb.links('sfadj',array[msg.v],2,'OUT') a
 left join (select r.ctid as visible,r.vid as v,r.id,r.fn,r.ln from public.vertex r where r.label_id=1) t
 on t.visible=pgadj.vertex_tid('sfadj',a.dst) where msg.id=mid;
end $$;
create or replace function snb.edge_f(a bigint,b bigint)
returns table(present boolean) language plpgsql stable strict rows 1
set search_path=pg_catalog,public,pg_temp set plan_cache_mode=force_generic_plan as $$
begin
 return query select snb.has_edge('sfadj',l.v,1,'BOTH',r.v)
 from public.p l,public.p r where l.id=a and r.id=b;
end $$;
create or replace function snb.jobs_path_f(seed bigint,h int,n int) returns text
language plpgsql stable strict as $$
declare forced text:=coalesce(nullif(current_setting('pgadj.jobs_mode',true),''),'auto');
 cnt float8; vol float8; expand_cost float8; filter_cost float8;
begin
 if forced in ('friends','company','filtered') then return forced;end if;
 if forced<>'auto' then raise exception 'invalid jobs strategy';end if;
 if h<>2 then return 'company';end if;
 -- A small qualification side can be materialized without probing the catalog.
 -- The final graph direction still depends on the actual qualifying workers.
 if n<=32 then return 'filtered';end if;
 select estimated,degree+volume into cnt,vol from snb.est_e
 where vid=seed;
 if cnt is null then return 'company';end if;
 -- Cost in relative expansion units. Fan-out of the qualification side
 -- determines whether an extra candidate set is worth constructing.
 expand_cost:=vol*0.025+cnt*5;
 filter_cost:=36+n*12;
 if expand_cost<filter_cost then return 'friends';end if;
 if cnt<80 or n>cnt*0.2 then return 'company';end if;
 return 'filtered';
end $$;
create or replace function snb.jobs_f(seed bigint,ctry text,h int,yr bigint)
returns table(person bigint,company bigint,et tid) language plpgsql strict stable rows 30 set plan_cache_mode=force_generic_plan as $$
declare companies bigint[]; policy text;
begin
 select array_agg(x.dst) into companies from public.place p cross join lateral
 pgadj.expand_many('sfadj',array[p.v],14,'IN') x join public.org o on o.v=x.dst
 where p.name=ctry and p.labels='country' and o.labels='company';
 if companies is null then return;end if;
 policy:=snb.jobs_path_f(seed,h,cardinality(companies));
 if policy='friends' then
  return query select f.u,w.dst,w.et from pgadj.reach('sfadj',array[seed],1,2,h) f(u)
   cross join lateral pgadj.expand_many('sfadj',array[f.u],12,'OUT') w join unnest(companies) a(v) on w.dst=a.v;
 elsif policy='company' then
  return query select w.dst,w.src,w.et from pgadj.expand_many('sfadj',companies,12,'IN') w
   join pgadj.reach('sfadj',array[seed],1,2,h) f(u) on w.dst=f.u;
 else
  -- The candidate side retains every employment edge, including parallel
  -- relationships. The traversal returns one row per qualifying person.
  return query with filtered as materialized (
    select w.dst,w.src,w.et from pgadj.expand_many('sfadj',companies,12,'IN') w
    join public.e t on t.ctid=w.et where t.ts<yr)
  select w.dst,w.src,w.et from filtered w join
  snb.search_f('sfadj',seed,array(select z.dst from filtered z),h) f on f.v=w.dst;
 end if;
end $$;

CREATE OR REPLACE FUNCTION snb.employment(seed bigint,ctry text,h int)
RETURNS TABLE(person bigint,company bigint,et tid) LANGUAGE SQL STABLE AS $$
 SELECT w.dst,w.src,w.et FROM public.place p CROSS JOIN LATERAL
 snb.links('sfadj',array[p.v],14,'IN') x JOIN public.org o ON o.v=x.dst
 CROSS JOIN LATERAL pgadj.expand_many('sfadj',array[x.dst],12,'IN') w
 JOIN pgadj.reach('sfadj',array[seed],1,2,h) r(v) ON w.dst=r.v
 WHERE p.name=ctry AND p.labels='country' AND o.labels='company'
$$;
DO $$
BEGIN
 IF NOT EXISTS (SELECT FROM pgadj.registry WHERE name='sfadj' AND v='public.vertex'::regclass AND e='public.e'::regclass) THEN
   RAISE EXCEPTION 'expected frozen SNB graph';
 END IF;
END $$;
CREATE TABLE IF NOT EXISTS snb.est_e(vid bigint PRIMARY KEY,degree int,volume bigint,estimated int);
TRUNCATE snb.est_e;
WITH links AS MATERIALIZED
 (SELECT src,dst FROM snb.links('sfadj',ARRAY(SELECT v FROM public.p),1,'BOTH')),
 ds AS (SELECT src,count(*) d FROM links GROUP BY src),
 t AS (SELECT l.src,count(*) d,sum(ds.d) z FROM links l JOIN ds ON l.dst=ds.src GROUP BY l.src),
 pop AS (SELECT count(*)::float8 n FROM public.p)
INSERT INTO snb.est_e SELECT src,d,z,round(n*(1-exp(-z/n))) FROM t,pop;
ANALYZE snb.est_e;
INSERT INTO pgadj.cypher_schema(graph_id,generation,binding)
 SELECT graph_id,generation,jsonb_build_object('snb',jsonb_build_array(
 (SELECT count(*) FROM public.p),(SELECT round(avg(degree))::int FROM snb.est_e),
 (SELECT round(sum(volume)/sum(degree))::int FROM snb.est_e)))
 || $model${
 "labels": {
  "Person": 1,
  "Post": 2,
  "Comment": 3,
  "Forum": 4,
  "Place": 5,
  "Organisation": 6,
  "Tag": 7,
  "TagClass": 8,
  "City": 5,
  "Country": 5,
  "Company": 6,
  "University": 6,
  "Message": [
   2,
   3
  ]
 },
 "properties": {
  "id": [
   "id",
   null,
   null
  ],
  "firstName": [
   "fn",
   null,
   null
  ],
  "lastName": [
   "ln",
   null,
   null
  ],
  "birthday": [
   "birthday",
   null,
   null
  ],
  "gender": [
   "gender",
   null,
   null
  ],
  "locationIP": [
   "ip",
   null,
   null
  ],
  "browserUsed": [
   "browser",
   null,
   null
  ],
  "creationDate": [
   "ts",
   null,
   null
  ],
  "speaks": [
   "speaks",
   null,
   ";"
  ],
  "email": [
   "email",
   null,
   ";"
  ],
  "content": [
   "content",
   null,
   null
  ],
  "imageFile": [
   "image",
   null,
   null
  ],
  "length": [
   "length",
   null,
   null
  ],
  "language": [
   "lang",
   null,
   null
  ],
  "name": [
   "name",
   null,
   null
  ],
  "title": [
   "title",
   null,
   null
  ],
  "url": [
   "url",
   null,
   null
  ]
 },
 "relationships": {
  "KNOWS": [
   {
    "id": 1,
    "src": "Person",
    "dst": "Person",
    "property": "creationDate"
   }
  ],
  "HAS_CREATOR": [
   {
    "id": 2,
    "src": "Message",
    "dst": "Person"
   }
  ],
  "REPLY_OF": [
   {
    "id": 3,
    "src": "Comment",
    "dst": "Message"
   }
  ],
  "IS_LOCATED_IN": [
   {
    "id": 4,
    "src": "PlaceOwner",
    "dst": "Place"
   },
   {
    "id": 14,
    "src": "Organisation",
    "dst": "Place"
   }
  ],
  "CONTAINER_OF": [
   {
    "id": 5,
    "src": "Forum",
    "dst": "Post"
   }
  ],
  "HAS_MODERATOR": [
   {
    "id": 6,
    "src": "Forum",
    "dst": "Person"
   }
  ],
  "HAS_MEMBER": [
   {
    "id": 7,
    "src": "Forum",
    "dst": "Person",
    "property": "joinDate"
   }
  ],
  "LIKES": [
   {
    "id": 8,
    "src": "Person",
    "dst": "Message",
    "property": "creationDate"
   }
  ],
  "HAS_TAG": [
   {
    "id": 9,
    "src": "Tagged",
    "dst": "Tag"
   }
  ],
  "HAS_INTEREST": [
   {
    "id": 10,
    "src": "Person",
    "dst": "Tag"
   }
  ],
  "STUDY_AT": [
   {
    "id": 11,
    "src": "Person",
    "dst": "University",
    "property": "classYear"
   }
  ],
  "WORK_AT": [
   {
    "id": 12,
    "src": "Person",
    "dst": "Company",
    "property": "workFrom"
   }
  ],
  "IS_PART_OF": [
   {
    "id": 13,
    "src": "Place",
    "dst": "Place"
   }
  ],
  "HAS_TYPE": [
   {
    "id": 15,
    "src": "Tag",
    "dst": "TagClass"
   }
  ],
  "IS_SUBCLASS_OF": [
   {
    "id": 16,
    "src": "TagClass",
    "dst": "TagClass"
   }
  ]
 },
 "columns": {
  "Person": [
   "id",
   "fn",
   "ln",
   "gender",
   "birthday",
   "ts",
   "ip",
   "browser",
   "speaks",
   "email"
  ],
  "Post": [
   "id",
   "image",
   "ts",
   "ip",
   "browser",
   "lang",
   "content",
   "length"
  ],
  "Comment": [
   "id",
   "ts",
   "ip",
   "browser",
   "content",
   "length"
  ],
  "Forum": [
   "id",
   "title",
   "ts"
  ],
  "Place": [
   "id",
   "name",
   "url",
   "labels"
  ],
  "Organisation": [
   "id",
   "labels",
   "name",
   "url"
  ],
  "Tag": [
   "id",
   "name",
   "url"
  ],
  "TagClass": [
   "id",
   "name",
   "url"
  ],
  "Company": [
   "id",
   "labels",
   "name",
   "url"
  ],
  "University": [
   "id",
   "labels",
   "name",
   "url"
  ],
  "City": [
   "id",
   "name",
   "url",
   "labels"
  ],
  "Country": [
   "id",
   "name",
   "url",
   "labels"
  ],
  "Message": [
   "browser",
   "content",
   "id",
   "image",
   "ip",
   "lang",
   "length",
   "ts"
  ]
 }
}$model$::jsonb
 FROM pgadj.registry WHERE name='sfadj'
 ON CONFLICT(graph_id) DO UPDATE SET generation=excluded.generation,binding=excluded.binding,revision=default;
REVOKE ALL ON ALL FUNCTIONS IN SCHEMA snb FROM PUBLIC;
COMMIT;
