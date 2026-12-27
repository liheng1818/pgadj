// EdgeRef native properties. Build SQL only from fixed fragments, bound values
// and identifiers returned by quote_ident in the database catalog.
#include "lib/stringinfo.h"
extern text *cstring_to_text(const char *);
extern TransactionId GetTopTransactionId(void);
extern CommandId GetCurrentCommandId(bool);
extern Datum datumCopy(Datum, bool, int);

namespace {
struct Statement : Query {
    StringInfoData buf;
    int n;
    Oid types[128];
    Datum args[128];
    char nulls[129];
    Statement() : n(0) { initStringInfo(&buf); }
    void add(const char *s) { appendStringInfoString(&buf,s); }
    void bind(Oid oid, Datum d, bool missing=false) {
        if (n>=128) elog(ERROR,"pgadj: too many query parameters");
        types[n]=oid;
        args[n]=d;
        nulls[n++]=missing ? 'n' : ' ';
        appendStringInfo(&buf,"$%d",n);
    }
    void num(int64 k) { bind(INT8_TYPE,Int64GetDatum(k)); }
    void str(const char *s) { bind(25,s ? PointerGetDatum(cstring_to_text(s)) : 0,!s); }
    void execute(bool read=false) {
        nulls[n]=0;
        run(buf.data,read,n,types,args,nulls);
    }
};

struct Native {
    GraphPlan &p;
    TupleDesc desc;
    Result &out;
    const char *names[EXTRA+MAX_PROPS], *casts[EXTRA+MAX_PROPS];
    Owner owners[EXTRA+MAX_PROPS];
    Oid oids[EXTRA+MAX_PROPS];
    bool arrays[EXTRA+MAX_PROPS];
    static const char *prefix(Owner o) { return o==REL ? "e." : o==DST ? "b." : "a."; }

    void metadata() {
        names[SOURCE_KEY]=names[PEER_KEY]="kid";
        names[SOURCE_TS]=names[REL_TS]="ts";
        owners[SOURCE_KEY]=owners[SOURCE_TS]=SRC;
        owners[PEER_KEY]=DST;
        owners[REL_TS]=owners[REL_OBJECT]=owners[TYPE_NAME]=REL;
        owners[SOURCE_OBJECT]=owners[SOURCE_LABELS]=SRC;
        owners[PEER_OBJECT]=owners[PEER_LABELS]=DST;
        for (int f=0;f<EXTRA;f++) casts[f]="int8";
        if (!p.nprops) return;
        Query q;
        q.run("SELECT (a.attrelid='pgadj_p0.edge'::regclass)::int8,a.attname,"
              "quote_ident(a.attname),quote_ident(t.typname),t.oid::int8,(t.typcategory='A')::int8 "
              "FROM pg_catalog.pg_attribute a JOIN pg_catalog.pg_type t ON t.oid=a.atttypid "
              "WHERE a.attrelid IN ('pgadj_p0.person'::regclass,'pgadj_p0.edge'::regclass) "
              "AND a.attnum>0 AND NOT a.attisdropped AND t.typnamespace=11 AND t.typtype='b' "
              "AND t.typcategory IN ('N','B','S','D','T','A','I','V','U','C')",true);
        for (int i=0;i<p.nprops;i++) {
            Property prop=p.props[i];
            int f=EXTRA+i;
            owners[f]=prop.owner;
            for (uint32 j=0;j<q.count;j++) {
                if ((prop.owner==REL)==bool(q.field(1,j).number) && !strcmp(q.string(2,j),prop.name)) {
                    names[f]=pstrdup(q.string(3,j));
                    casts[f]=pstrdup(q.string(4,j));
                    oids[f]=q.field(5,j).number;
                    arrays[f]=q.field(6,j).number;
                    break;
                }
            }
            if (!names[f]) elog(ERROR,"pgadj: unmapped property %s",prop.name);
        }
        q.clear();
    }
    // Graph objects use the declared native columns. Never include a physical
    // reference or a SQL NULL in the Cypher property map.
    void object(Statement &q,Owner owner,bool standalone=false) {
        if (owner==REL) {
            q.add("json_build_object('kind','edge','type',");
            field(q,TYPE_NAME);
            if (standalone) q.add(",'start',pgadj_p0.word(e.src,2),'end',pgadj_p0.word(e.dst,2)");
            else q.add(p.reverse ? ",'start',b.kid,'end',a.kid" : ",'start',a.kid,'end',b.kid");
        } else {
            q.add("json_build_object('kind','vertex','key',");
            q.add(owner==SRC ? "a.kid,'labels',a.labels" : "b.kid,'labels',b.labels");
        }
        q.add(",'properties',(SELECT coalesce(json_object_agg(j.key,j.value),'{}'::json)"
              " FROM json_each(");
        if (standalone && owner==REL) q.add("e.pgadj_payload");
        else q.add(owner==REL ? "row_to_json(e)" : owner==SRC ? "row_to_json(a)" : "row_to_json(b)");
        q.add(") j WHERE j.value::text<>'null' AND j.key NOT IN ");
        q.add(owner==REL ? "('src','dst','rel_type')" : "('kid','labels','x1ref')");
        q.add("))::jsonb");
    }
    void field(Statement &q,Field f) {
        if (f==SOURCE_OBJECT || f==PEER_OBJECT || f==REL_OBJECT) {
            object(q,owners[f]);
            return;
        }
        if (f==TYPE_NAME) {
            q.add("(SELECT type_name FROM pgadj_p0.relationship_types WHERE type_id=e.rel_type)");
            return;
        }
        if (f==SOURCE_LABELS || f==PEER_LABELS) {
            q.add("array_prepend((SELECT vertex_label FROM pgadj_p0.graph_mapping),");
            q.add(f==SOURCE_LABELS ? "a.labels)" : "b.labels)");
            return;
        }
        if (f==DEGREE) { q.add("count(*)"); return; }
        q.add(prefix(owners[f]));
        q.add(names[f]);
    }
    void input(Statement &q,const Binding &b) {
        const Input &v=b.input;
        if (v.null_value) q.str(nullptr);
        else if (v.json && arrays[b.field] && v.json[0]=='[') {
            q.add("ARRAY(SELECT jsonb_array_elements_text(");
            q.str(v.json);
            q.add("::jsonb))");
        } else if (v.json && (oids[b.field]==3802 || oids[b.field]==114)) q.str(v.json);
        else if (v.text) q.str(v.text);
        else q.num(v.literal);
        q.add("::pg_catalog.");
        q.add(casts[b.field]);
    }
    void constraints(Statement &q,Owner owner) {
        if (owner!=REL)
            for (auto label:p.labels[owner]) if (label) {
                q.add(" AND ");
                q.str(label);
                q.add("=ANY("); q.add(prefix(owner)); q.add("labels)");
            }
        const char *ops[]={"","<","=","<=",">","<>",">="};
        for (int i=0;i<p.ntests;i++) {
            const Binding &b=p.tests[i];
            if (owners[b.field]!=owner) continue;
            q.add(" AND "); field(q,b.field);
            if (b.compare>=7) q.add(b.compare==7 ? " IS NULL" : " IS NOT NULL");
            else { q.add(ops[b.compare]); input(q,b); }
        }
    }
    void assignments(Statement &q,bool insert) {
        int first=insert ? 0 : p.merge_keys;
        for (int i=first;i<p.nwrites;i++) {
            if (i>first || insert) q.add(",");
            q.add(names[p.writes[i].field]);
            if (!insert) { q.add("="); input(q,p.writes[i]); }
        }
    }
    void values(Statement &q) {
        for (int i=0;i<p.nwrites;i++) { q.add(","); input(q,p.writes[i]); }
    }
    void projection(Statement &q) {
        q.add("SELECT ");
        for (int i=0;i<p.ncols;i++) {
            if (i) q.add(",");
            field(q,p.out[i]);
        }
    }
    void capture(Statement &q,bool read) {
        q.execute(read);
        if (!q.table) elog(ERROR,"pgadj: missing projection");
        TupleDesc actual=q.table->tupdesc;
        for (int col=0;col<p.ncols;col++) {
            auto a=TupleDescAttr(actual,col), b=TupleDescAttr(desc,col);
            if (a->atttypid!=b->atttypid || b->attisdropped ||
                (b->atttypmod>=0 && a->atttypmod!=b->atttypmod))
                elog(ERROR,"pgadj: RETURN type mismatch at column %d",col+1);
        }
        if (q.count>0x3fffffffU/sizeof(Row)) elog(ERROR,"pgadj: use a smaller LIMIT");
        out.size=q.count;
        if (q.count) out.rows=static_cast<Row*>(MemoryContextAllocZero(out.context,q.count*sizeof(Row)));
        // By-reference values must outlive SPI and the Ustore snapshot.
        MemoryContext old=MemoryContextSwitchTo(out.context);
        for (uint32 i=0;i<q.count;i++) {
            Row &r=out.rows[i];
            for (int col=0;col<p.ncols;col++) {
                auto a=TupleDescAttr(actual,col);
                Datum d=SPI_getbinval(q.table->vals[i],actual,col+1,&r.missing[col]);
                if (r.missing[col]) continue;
                if (a->attlen==-1) d=PointerGetDatum(PG_DETOAST_DATUM(d));
                r.data[col]=datumCopy(d,a->attbyval,a->attlen);
            }
        }
        MemoryContextSwitchTo(old);
        q.clear();
    }
    void ordering(Statement &q) {
        for (int i=0;i<p.nsort;i++)
            appendStringInfo(&q.buf,"%s%d%s",i ? "," : " ORDER BY ",abs(p.order[i]),
                             p.order[i]<0 ? " DESC NULLS FIRST" : " ASC NULLS LAST");
        if (p.limit.set) { q.add(" LIMIT "); q.num(p.limit.literal); }
    }
    void read() {
        // A single match on an indexed business property can anchor the
        // adjacency scan just like a kid. Use the original read snapshot.
        // A non-unique match must keep all sources and parallel edges.
        if (p.expand && !p.key.set) {
            for (int i=0;i<p.ntests;i++) {
                const Binding &test=p.tests[i];
                if (owners[test.field]!=SRC || test.compare!=2) continue;
                Statement seek;
                seek.add("SELECT a.kid FROM pgadj_p0.person a WHERE true");
                constraints(seek,SRC);
                seek.add(" LIMIT 2");
                seek.execute(true);
                if (seek.count==1) {
                    p.key.literal=seek.field(1).number;
                    p.key.set=1;
                }
                seek.clear();
                break;
            }
        }
        Statement q;
        projection(q);
        if (!p.expand) q.add(" FROM pgadj_p0.person a WHERE true");
        else {
            // Anchored traversal starts at X1. Unanchored predicates can start
            // at an edge UBTree. Both use the original statement snapshot.
            bool fetch=!p.key.set;
            for (int i=0;i<p.ntests;i++) fetch |= owners[p.tests[i].field]==REL;
            for (int i=0;i<p.ncols;i++) fetch |= owners[p.out[i]]==REL;
            q.add(" FROM ");
            if (p.key.set) {
                q.add("pgadj_p0.neighbors((SELECT x1ref FROM pgadj_p0.person WHERE kid=");
                q.num(p.key.literal);
                q.add("),");
                if (p.ntypes==1) {
                    q.add("coalesce((SELECT type_id FROM pgadj_p0.relationship_types WHERE type_name=");
                    q.str(p.types[0]); q.add("),-1)");
                } else q.add("-1");
                q.add(p.reverse ? ",-1) " : ",1) ");
                if (fetch) q.add("n JOIN pgadj_p0.edge e ON e.ctid=pgadj_p0.edge_tid(n.eid) ");
            } else q.add("pgadj_p0.edge e ");
            if (fetch) {
                q.add("JOIN pgadj_p0.person a ON a.kid=pgadj_p0.word(");
                q.add(p.reverse ? "e.dst" : "e.src");
                q.add(",2) JOIN pgadj_p0.person b ON b.kid=pgadj_p0.word(");
                q.add(p.reverse ? "e.src" : "e.dst");
                q.add(",2) WHERE ");
                q.add(p.reverse ? "e.dst=a.x1ref AND e.src=b.x1ref" : "e.src=a.x1ref AND e.dst=b.x1ref");
            } else {
                // The arc already has both the type and peer X1Ref.
                q.add("e JOIN pgadj_p0.person b ON b.kid=pgadj_p0.word(e.neighbor,2) "
                      "CROSS JOIN pgadj_p0.person a WHERE e.neighbor=b.x1ref");
            }
            if (p.ntypes) {
                q.add(" AND e.rel_type IN (SELECT type_id FROM pgadj_p0.relationship_types WHERE type_name IN (");
                for (int i=0;i<p.ntypes;i++) { if (i) q.add(","); q.str(p.types[i]); }
                q.add("))");
            }
            if (p.peer.set) { q.add(" AND b.kid="); q.num(p.peer.literal); }
            constraints(q,DST);
            constraints(q,REL);
        }
        if (p.key.set) { q.add(" AND a.kid="); q.num(p.key.literal); }
        constraints(q,SRC);
        ordering(q);
        capture(q,true);
    }
    void returned(Scalar *handles=nullptr,uint32 n=0) {
        if (!p.ncols) return;
        Statement q;
        projection(q);
        q.add(" FROM pgadj_p0.person a");
        if (p.expand) q.add(",pgadj_p0.person b,pgadj_p0.edge e");
        q.add(" WHERE a.kid="); q.num(p.key.literal);
        if (p.expand) {
            q.add(" AND b.kid="); q.num(p.peer.literal);
            q.add(p.reverse ? " AND e.dst=a.x1ref AND e.src=b.x1ref" :
                              " AND e.src=a.x1ref AND e.dst=b.x1ref");
            auto ptr=static_cast<ItemPointerData*>(palloc(n*sizeof(ItemPointerData)));
            auto ids=static_cast<Datum*>(palloc(n*sizeof(Datum)));
            for (uint32 i=0;i<n;i++) {
                ptr[i]=edgePosition(handles[i].number);
                ids[i]=PointerGetDatum(ptr+i);
            }
            q.add(" AND e.ctid=ANY(");
            q.bind(1010,PointerGetDatum(construct_array(ids,n,27,sizeof(ItemPointerData),false,'s')));
            q.add(")");
        }
        ordering(q);
        capture(q,false);
    }
    // kid is the existing lifecycle lock key, not a physical reference.
    // Derive a candidate from the transaction and command, then check it
    // under the same lock used by explicit keys. Never assume uniqueness
    // across wraparound, restores, or caller-supplied negative keys.
    Scalar allocate_key() {
        uint64 seed=uint64(GetTopTransactionId())*UINT64_C(0x9e3779b97f4a7c15)
                    +GetCurrentCommandId(false);
        Dml sql;
        for (int i=0;i<64;i++,seed+=UINT64_C(0x9e3779b97f4a7c15)) {
            Scalar k=val(-1-int64(seed & INT64_MAX));
            sql.exec("SELECT pg_try_advisory_xact_lock($1)::int8",{k});
            bool locked=sql.field(1).number!=0;
            sql.clear();
            if (!locked) continue;
            sql.exec("SELECT kid FROM pgadj_p0.person WHERE kid=$1",{k});
            bool exists=sql.count!=0;
            sql.clear();
            if (!exists) return k;
        }
        elog(ERROR,"pgadj: cannot allocate a free vertex key");
        return val(0);
    }
    void create_vertex(Input &target,bool empty=false) {
        Dml sql;
        Scalar key;
        if (target.set) {
            key=val(target.literal);
            sql.perform("SELECT pg_advisory_xact_lock($1)",{key});
        } else {
            key=allocate_key();
            target.literal=key.number;
            target.set=1;
        }
        Statement q;
        sql.exec("INSERT INTO pgadj_p0.x1(flags,reserved_word,kid) VALUES(0,1,$1) "
                 "RETURNING pgadj_p0.ref(1,ctid)",{key});
        Scalar x=sql.field(1);
        sql.clear();
        q.add("INSERT INTO pgadj_p0.person(kid,x1ref,labels");
        if (!empty) assignments(q,true);
        q.add(") VALUES("); q.num(key.number); q.add(","); q.num(x.number);
        q.add(",ARRAY[");
        bool first=true;
        for (auto label:p.labels[SRC]) if (label) {
            if (!first) q.add(",");
            q.str(label);
            first=false;
        }
        q.add("]::text[]");
        if (!empty) values(q);
        q.add(")");
        q.execute();
        q.clear();
    }
    void vertex() {
        Scalar key=val(p.key.literal);
        Dml sql;
        sql.perform(p.action==CHANGE_NODE ? "SELECT pg_advisory_xact_lock_shared($1)" :
                    "SELECT pg_advisory_xact_lock($1)",{key});
        Statement q;
        if (p.action==CHANGE_NODE) {
            q.add("UPDATE pgadj_p0.person a SET ");
            if (p.edit_count) {
                if (p.remove_labels)
                    q.add("labels=ARRAY(SELECT v FROM unnest(a.labels) v WHERE v<>ALL(ARRAY[");
                else
                    q.add("labels=ARRAY(SELECT DISTINCT v FROM unnest(a.labels || ARRAY[");
                for (int i=0;i<p.edit_count;i++) { if (i) q.add(","); q.str(p.edited[i]); }
                q.add(p.remove_labels ? "]::text[]) ORDER BY v)" : "]::text[]) v ORDER BY v)");
            } else assignments(q,false);
        } else q.add("SELECT a.x1ref FROM pgadj_p0.person a");
        q.add(" WHERE a.kid="); q.num(key.number);
        constraints(q,SRC);
        q.execute();
        q.clear();
        if (!q.count) return;
        returned();
        if (p.action==DROP_NODE)
            sql.perform("SELECT pgadj_p0.delete_person($1,$2=1)",{key,val(p.detach)});
    }
    void relationship() {
        Scalar a=val(p.key.literal),b=val(p.peer.literal);
        lock_pair(p.reverse?b:a,p.reverse?a:b,p.action==NEW_EDGE);
        Statement ends;
        ends.add("SELECT a.x1ref,b.x1ref FROM pgadj_p0.person a,pgadj_p0.person b WHERE a.kid=");
        ends.num(a.number); ends.add(" AND b.kid="); ends.num(b.number);
        constraints(ends,SRC);
        constraints(ends,DST);
        ends.execute();
        if (!ends.count) { ends.clear(); return; }
        Scalar s=ends.field(p.reverse?2:1),d=ends.field(p.reverse?1:2);
        ends.clear();
        Statement lookup;
        lookup.add("SELECT pgadj_p0.resolve_type("); lookup.str(p.types[0]);
        lookup.add(p.action==NEW_EDGE || p.action==MERGE_EDGE ? ",true)::int8" : ",false)::int8");
        lookup.execute();
        Scalar type=lookup.field(1);
        lookup.clear();
        if (type.missing) return;
        Statement matches;
        for (int i=0;i<p.merge_keys;i++)
            if (p.writes[i].input.null_value) elog(ERROR,"pgadj: MERGE key cannot be null");
        if (p.action!=NEW_EDGE) {
            matches.add("SELECT n.eid FROM pgadj_p0.neighbors(");
            matches.num(s.number); matches.add(","); matches.num(type.number); matches.add("::int,1,");
            matches.num(d.number); matches.add(") n");
            if (p.ntests) {
                matches.add(" JOIN pgadj_p0.edge e ON e.ctid=pgadj_p0.edge_tid(n.eid) WHERE true");
                constraints(matches,REL);
            }
            matches.execute();
            if (matches.count) {
                edit(matches,s,d,type);
                matches.clear();
                return;
            }
            matches.clear();
            if (p.action!=MERGE_EDGE) return;
        }
        Statement insert;
        insert.add("INSERT INTO pgadj_p0.edge(src,dst,rel_type");
        assignments(insert,true);
        insert.add(") VALUES(");
        insert.num(s.number); insert.add(","); insert.num(d.number);
        insert.add(","); insert.num(type.number); insert.add("::int");
        values(insert);
        insert.add(") RETURNING pgadj_p0.edge_ref(ctid)");
        insert.execute();
        Scalar handle=insert.field(1);
        insert.clear();
        change_adjacency(s,d,handle,type,val(0),false,true);
        returned(&handle,1);
    }
    void edit(Statement &matches,Scalar s,Scalar d,Scalar type) {
        auto handles=static_cast<Scalar*>(palloc(matches.count*sizeof(Scalar)));
        for (uint32 i=0;i<matches.count;i++) handles[i]=matches.field(1,i);
        bool deleting=p.action==DROP_EDGE;
        if (deleting) returned(handles,matches.count);
        bool locked=false;
        auto guard=[&] {
            if (!locked && matches.count>1) lock_parallel(s,d,type.number,matches);
            locked=true;
        };
        if (deleting) guard();
        for (uint32 i=0;i<matches.count;i++) {
            Scalar old=handles[i];
            if (deleting) {
                change_adjacency(s,d,old,type,val(0),true,true);
            } else if (p.nwrites>p.merge_keys) {
                Statement q;
                q.add("UPDATE pgadj_p0.edge SET ");
                assignments(q,false);
                q.add(" WHERE ctid=pgadj_p0.edge_tid("); q.num(old.number);
                q.add(") AND src="); q.num(s.number); q.add(" AND dst="); q.num(d.number);
                q.add(" AND rel_type="); q.num(type.number);
                q.add(" RETURNING pgadj_p0.edge_ref(ctid,"); q.num(old.number); q.add(")");
                q.execute();
                if (q.count!=1)
                    ereport(ERROR,(errcode(ERRCODE_T_R_SERIALIZATION_FAILURE),
                                   errmsg("pgadj: edge moved, retry transaction")));
                handles[i]=q.field(1);
                q.clear();
                if (old.number!=handles[i].number) {
                    guard();
                    Dml sql;
                    sql.perform("SELECT pgadj_p0.retarget($1,$2,$3::int,$4,$5)",
                                {s,d,type,old,handles[i]});
                }
            }
        }
        if (!deleting) returned(handles,matches.count);
    }
    // A property seek may bind a write endpoint. Resolve it without storing
    // that key in an edge. The mutation rechecks labels and property predicates
    // after acquiring lifetime / pair locks. Never pick an arbitrary match.
    bool endpoint(Input &key,Owner owner) {
        if (key.set) return true;
        bool predicate=false;
        for (int i=0;i<p.ntests;i++) predicate |= owners[p.tests[i].field]==owner;
        if (!predicate) elog(ERROR,"pgadj: write needs a kid or unique endpoint predicate");
        Statement q;
        q.add(owner==SRC ? "SELECT a.kid FROM pgadj_p0.person a WHERE true" :
                           "SELECT b.kid FROM pgadj_p0.person b WHERE true");
        constraints(q,owner);
        q.add(" LIMIT 2");
        q.execute();
        if (q.count>1) elog(ERROR,"pgadj: ambiguous write endpoint");
        if (q.count) { key.literal=q.field(1).number; key.set=1; }
        q.clear();
        return key.set;
    }
    void execute() {
        metadata();
        if (p.action==READ_GRAPH) { read(); return; }
        Dml sql;
        sql.perform("SELECT pgadj_p0.check_writer()");
        if (p.action==NEW_NODE) {
            Input requested=p.key;
            for (int i=0;i<p.repeat;i++) {
                p.key=requested;
                create_vertex(p.key);
                returned();
            }
            return;
        }
        if (p.create_pair) {
            create_vertex(p.key,true);
            create_vertex(p.peer,true);
        }
        if (!endpoint(p.key,SRC) || (p.expand && !endpoint(p.peer,DST))) return;
        if (p.expand) relationship();
        else vertex();
    }
};
}
