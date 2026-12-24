"""Generate an isolated, instrumented copy. Abort on F3 source drift."""
from pathlib import Path
def replace(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)
root=Path('../..')
header=(root/'include/rxd.h').read_text()
header=replace(header,'} HeapGate;', '''    struct G1Probe *g1;
} HeapGate;
extern void g1_vertex(HeapGate *,ItemPointerData,uint64,uint16);''')
Path('build/rxd.h').write_text(header)
node=(root/'src/storage/node.c').read_text()
node=replace(node,'if(!graph_vm_hit(gate,&rec.root))','''if(gate->g1)
        g1_vertex(gate,rec.root,vid,rec.label);
    else if(!graph_vm_hit(gate,&rec.root))''')
node=replace(node,'if(!graph_vm_hit(gate,&keys[j].root)){','''if(gate->g1)
                    g1_vertex(gate,keys[j].root,keys[j].id,keys[j].label);
                else if(!graph_vm_hit(gate,&keys[j].root)){''')
Path('build/node.c').write_text(node)
s=(root/'src/storage/scan.c').read_text()
edge=s[s.index('static void\nedge_fetch('):s.index('static bool\nadvance(')]
edge=replace(edge,'edge_fetch(Iter *it,const Adj *a)','g1_edge(Iter *it,const Adj *a,G1Probe *g)')
edge=replace(edge,'    ExecClearTuple(r->slot);','''    if(g->project_e) g->esum+=DatumGetInt64(g1_get(r->slot,g->edge_stamp));
    r->edges.fetches++;
    ExecClearTuple(r->slot);''')
a=s[s.index('PG_FUNCTION_INFO_V1(pgadj_bfs);'):s.index('PG_FUNCTION_INFO_V1(pgadj_last_scan);')].replace('pgadj_bfs','g1_bfs')
a=replace(a,'    Iter *it;', '''    Iter *it;
    G1Probe g={0};
    uint64 tick,elapsed,expanded=0,ends[9]={0};
    int64 reads;
    char *arm=text_to_cstring(PG_GETARG_TEXT_PP(5));
    bool check=PG_GETARG_BOOL(6);
    admin_only();
    g.project_v=!strcmp(arm,"V")||!strcmp(arm,"VE");
    g.project_e=!strcmp(arm,"E")||!strcmp(arm,"VE");
    g.project_name=!strcmp(arm,"N");
    g.fetch_v=g.project_v||g.project_name||!strcmp(arm,"VF");
    g.fetch_e=g.project_e||!strcmp(arm,"EF");
    if(!g.fetch_v && !g.fetch_e && strcmp(arm,"T")) GUARD_ERROR("unknown G1 arm");''')
a=a.replace('limit<0 || limit>64','limit<1 || limit>8').replace('0..64','1..8')
a=replace(a,'    for(depth=0;', '''    g.vid=g1_attr(r.vertex,"vid",INT8OID);
    g.label=g1_attr(r.vertex,"label_id",INT4OID);
    g.stamp=g1_attr(r.vertex,"creationdate",INT8OID);
    g.name=g1_attr(r.vertex,"firstname",TEXTOID);
    g.edge_stamp=g1_attr(r.edge,"creationdate",INT8OID);
    g.scan=table_index_fetch_begin(r.vertex);
    g.slot=table_slot_create(r.vertex,NULL);
    reads=pgBufferUsage.shared_blks_read;
    tick=clock_ns();
    for(depth=0;''')
a=replace(a,'        bool batched=depth==limit', '''        bool batched;
        ends[depth]=end;
        if(depth && g.fetch_v) r.vertices.g1=&g;
        batched=depth==limit''')
a=a[:a.index('            if(depth){')]+'''            if(depth) r.stats.rows++;
            if(depth==limit) continue;
            expanded++;
'''+a[a.index('            it->vid=vid;'):]
a=replace(a,'if(!edge_visible(&r.edges,&map,&a->root)) edge_fetch(it,a);','''if(g.fetch_e) g1_edge(it,a,&g);
                    else if(!edge_visible(&r.edges,&map,&a->root)) edge_fetch(it,a);''')
a=replace(a,'    pfree(it);','''    elapsed=clock_ns()-tick;
    reads=pgBufferUsage.shared_blks_read-reads;
    if(check){
        uint64 idx=1;
        for(int k=1;k<=limit;k++){
            for(;idx<ends[k];idx++){
                Datum d[]={Int64GetDatum(queue[idx]),Int64GetDatum(k)};
                bool null[]={false,false};
                tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
            }
        }
    }else{
        uint64 v[]={elapsed,r.stats.rows,expanded,r.edges.hits+r.edges.fetches,reads,
                    r.vertices.fetches,r.edges.fetches,g.vsum,g.esum,r.vertices.hits,r.edges.hits,
                    r.stats.terminal_rows,r.stats.leaves};
        for(int k=0;k<lengthof(v);k++){
            Datum d[]={Int64GetDatum(k),Int64GetDatum(v[k])};
            bool null[]={false,false};
            tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
        }
    }
    ExecDropSingleTupleTableSlot(g.slot);
    table_index_fetch_end(g.scan);
    pfree(it);''')
Path('build/scan.c').write_text(s+Path('probe.inc').read_text()+edge+a)
