#pragma once

// Copy projected Datums out of the slot's context before closing a write
// target. DELETE returns the old image and SET the actual updated image.
struct Mutation {
    Native bind;
    Endpoint vertices[2];
    Relation person,edges;
    const Mapping *mapping;
    Items<Row> results;
    int type;
    int64 s,d;

    void emit(UHeapTuple edge=nullptr) {
        auto &p=bind.p;
        if (!p.ncols) return;
        MemoryContext saved=MemoryContextSwitchTo(bind.out.context);
        Row row={};
        Reader reader;
        reader.snapshot=p.create_pair ? SnapshotSelf : GetLatestSnapshot();
        Projection node={},link={};
        node.init(person,false,mapping->vertex);
        Projection::Link current={type,p.types[0],nullptr};
        if (edge) {
            link.init(edges,true,mapping->vertex);
            link.types=&current;
        }
        for (int i=0;i<p.ncols;i++) {
            auto f=p.out[i];
            auto which=bind.owners[f];
            if (f==PEER_LABELS) f=SOURCE_LABELS;
            if (f==PEER_OBJECT) f=SOURCE_OBJECT;
            bool rel=which==REL;
            auto &project=rel ? link : node;
            auto record=rel ? edge : vertices[which].row;
            if (!record) elog(ERROR,"pgadj: missing projected binding");
            int att=0;
            Oid oid;
            if (f==SOURCE_OBJECT || f==REL_OBJECT) oid=JSONBOID;
            else if (f==TYPE_NAME) oid=TEXTOID;
            else if (f==SOURCE_LABELS) oid=TEXTARRAYOID;
            else {
                att=propertyAtt(project.rel,p,f);
                oid=TupleDescAttr(project.rel->rd_att,att-1)->atttypid;
            }
            auto attr=TupleDescAttr(bind.desc,i);
            if (attr->attisdropped || attr->atttypid!=oid || (att && attr->atttypmod>=0 &&
                attr->atttypmod!=TupleDescAttr(project.rel->rd_att,att-1)->atttypmod))
                elog(ERROR,"pgadj: RETURN type mismatch at column %d",i+1);
            row.data[i]=project.field(reader,record,f,att,&row.missing[i]);
        }
        results.add(row);
        reader.close();
        MemoryContextSwitchTo(saved);
    }

    void vertex() {
        auto &p=bind.p;
        auto &v=vertices[SRC];
        if (p.action==DROP_NODE) {
            emit();
            removeVertex(v,p.detach);
            return;
        }
        if (p.action!=CHANGE_NODE) elog(ERROR,"pgadj: invalid vertex operation");
        Change w={};
        w.open("person",v.row->ctid,false,GetLatestSnapshot());
        if (DatumGetInt64(required(w.rel,w.before(),graphAtt(w.rel,"x1ref",INT8OID)))!=v.x)
            changedBinding();
        assignProperties(w,p);
        v.row=w.apply(false);
        emit();
        w.finish();
    }

    void insert() {
        InsertRow edge={};
        edge.open("edge");
        edge.set("src",INT8OID,Int64GetDatum(s));
        edge.set("dst",INT8OID,Int64GetDatum(d));
        edge.set("rel_type",INT4OID,Int32GetDatum(type));
        for (int i=0;i<bind.p.nwrites;i++) edge.property(bind.p,bind.p.writes[i]);
        edge.insert();
        emit((UHeapTuple)edge.row->tts_tuple);
        auto tid=edge.target.finish(edge.row);
        Topology changes={};
        changes.edge(s,d,type,0,edgeHandle(tid));
        changes.publish(false,bind.p.create_pair);
    }

    void relationship() {
        auto &p=bind.p;
        s=vertices[p.reverse ? DST : SRC].x;
        d=vertices[p.reverse ? SRC : DST].x;
        for (int i=0;i<p.merge_keys;i++)
            if (p.writes[i].input.null_value) elog(ERROR,"pgadj: MERGE key cannot be null");
        type=relationshipType(p.types[0],p.action==NEW_EDGE || p.action==MERGE_EDGE,*mapping);
        if (type<0) return;
        if (p.action==NEW_EDGE) { insert(); return; }
        Reader r;
        r.snapshot=GetLatestSnapshot();
        Filter filter={};
        filter.bind(edges,p,bind.owners,REL);
        auto slot=MakeSingleTupleTableSlot(edges->rd_att,false,edges->rd_tam_ops);
        auto cursor=(NeighborCursor*)palloc0(sizeof(NeighborCursor));
        cursor->start(r,s,type,1,d,-1);
        int64 arc[4];
        Items<int64> handles={};
        while (cursor->next(r,arc)) {
            CHECK_FOR_INTERRUPTS();
            if (!graphDml::getTid(edges,edgePosition(arc[1]),slot,r.snapshot)) changedBinding();
            auto row=(UHeapTuple)slot->tts_tuple;
            verifyEdge(edges,row,s,d,type);
            if (filter.accepts(edges,row)) handles.add(arc[1]);
        }
        r.close();
        ExecDropSingleTupleTableSlot(slot);
        if (!handles.n && p.action==MERGE_EDGE) { insert(); return; }

        // Materialize matches first so that a moved row cannot match twice.
        // No adjacency locks for updates which retain their physical TID.
        Topology changes={};
        bool deleting=p.action==DROP_EDGE;
        for (int i=0;i<handles.n;i++) {
            CHECK_FOR_INTERRUPTS();
            int64 prev=handles.v[i],next=0;
            auto view=GetLatestSnapshot();
            if (!deleting && p.nwrites==p.merge_keys) {
                auto existing=MakeSingleTupleTableSlot(edges->rd_att,false,edges->rd_tam_ops);
                if (!graphDml::getTid(edges,edgePosition(prev),existing,view)) changedBinding();
                emit((UHeapTuple)existing->tts_tuple);
                ExecDropSingleTupleTableSlot(existing);
                continue;
            }
            Change w={};
            w.open("edge",edgePosition(prev),deleting,view);
            verifyEdge(w.rel,w.before(),s,d,type);
            if (deleting) {
                emit(w.before());
                w.erase();
            } else {
                assignProperties(w,p);
                auto after=w.apply(false);
                next=edgeHandle(tableam_tops_get_t_self(w.rel,w.row->tts_tuple),edgeBucket(prev));
                emit(after);
                w.finish();
            }
            changes.edge(s,d,type,prev,next);
        }
        changes.publish();
    }

    void apply() {
        auto &p=bind.p;
        if (p.create_pair) {
            VertexInsert create={};
            GraphPlan node={};
            for (int i=0;i<2;i++) {
                auto &v=vertices[i];
                v.key=create.reserve(node.key);
                v.x=create.create(node,v.key,nullptr,1);
            }
            relationship();
            return;
        }
        Filter tests[2]={};
        for (int i=0;i<=(p.expand ? 1 : 0);i++) {
            tests[i].bind(person,p,bind.owners,Owner(i));
            if (!resolveEndpoint(person,i ? p.peer : p.key,tests[i])) return;
        }
        if (p.expand) lockPair(p.reverse ? p.peer.literal : p.key.literal,
                               p.reverse ? p.key.literal : p.peer.literal,p.action==NEW_EDGE);
        else lockKey(p.key.literal,p.action==CHANGE_NODE);
        auto view=GetLatestSnapshot();
        if (!byKey(person,p.key.literal,vertices[SRC],view,&tests[SRC])) return;
        if (p.expand) {
            if (!byKey(person,p.peer.literal,vertices[DST],view,&tests[DST])) return;
            relationship();
        } else vertex();
    }

    void run(const Mapping &map) {
        checkGraphWriter();
        mapping=&map;
        bind.metadata();
        person=graphRelation("person");
        if (bind.p.expand) edges=graphRelation("edge");
        apply();
        if (edges) relation_close(edges,AccessShareLock);
        relation_close(person,AccessShareLock);
        auto &p=bind.p;
        if (p.nsort) results.sort([&](const Row &a,const Row &b) {
            for (int i=0;i<p.nsort;i++) {
                int k=p.order[i],j=abs(k)-1;
                if (a.missing[j]!=b.missing[j]) return a.missing[j]==(k<0);
                if (a.missing[j]) continue;
                auto attr=TupleDescAttr(bind.desc,j);
                auto c=lookup_type_cache(attr->atttypid,TYPECACHE_CMP_PROC_FINFO);
                if (!c->cmp_proc) elog(ERROR,"pgadj: unordered property type");
                int diff=DatumGetInt32(FunctionCall2Coll(&c->cmp_proc_finfo,attr->attcollation,a.data[j],b.data[j]));
                if (diff) return k<0 ? diff>0 : diff<0;
            }
            return false;
        });
        bind.out.rows=results.v;
        bind.out.size=p.limit.set ? Min(p.limit.literal,results.n) : results.n;
    }
};
