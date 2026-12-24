"""Generate lab-only timing variants from the real traversal on each branch."""
import sys
from pathlib import Path
old=sys.argv[1]=='old'
root=Path('build/prior') if old else Path('../..')
out=Path('build')/sys.argv[1]
out.mkdir(exist_ok=True)
def change(s,a,b):
    assert s.count(a)==1,a
    return s.replace(a,b)
header=(root/'include/rxd.h').read_text()
header=change(header,'} HeapGate;', '''    struct G1Probe *g1;
} HeapGate;
extern void g1_vertex(HeapGate *,ItemPointerData,uint64,uint16);''')
(out/'rxd.h').write_text(header)
node=(root/'src/storage/node.c').read_text()
if old:
    node=change(node,'if(!graph_vm_hit(gate,&rec.root))','''if(gate->g1)
        g1_vertex(gate,rec.root,vid,rec.label);
    else if(!graph_vm_hit(gate,&rec.root))''')
    node=change(node,'if(!graph_vm_hit(gate,&keys[j].root)){','''if(gate->g1)
                    g1_vertex(gate,keys[j].root,keys[j].id,keys[j].label);
                else if(!graph_vm_hit(gate,&keys[j].root)){''')
else:
    # The one text projection still uses the identical G3 helper.
    node=change(node,'    if(gate->project_att && !gate->inline_prop){','''    if(gate->g1){
        g1_vertex(gate,root,id,label);
        return;
    }
    if(gate->project_att && !gate->inline_prop){''')
(out/'node.c').write_text(node)
s=(root/'src/storage/scan.c').read_text()
if old:s=change(s,'"pgadj.enable_vm"','"prior.enable_vm"')
a=s[s.index('PG_FUNCTION_INFO_V1(pgadj_bfs);'):s.index('PG_FUNCTION_INFO_V1(pgadj_last_scan);')].replace('pgadj_bfs','test_bfs')
a=change(a,'    Iter *it;', '''    Iter *it;
    G1Probe g={0};
    uint64 tick,elapsed,expanded=0,ends[9]={0};
    int64 reads;
    char *arm=text_to_cstring(PG_GETARG_TEXT_PP(5));
    bool check=PG_GETARG_BOOL(6);
    admin_only();
    g.project_v=!strcmp(arm,"V")||!strcmp(arm,"VE");
    g.project_e=!strcmp(arm,"E")||!strcmp(arm,"VE");
    g.project_name=!strcmp(arm,"N");
    g.fetch_v=g.project_v||g.project_name;
    if(!g.fetch_v && !g.project_e && strcmp(arm,"T") && strcmp(arm,"TV"))
        GUARD_ERROR("unknown benchmark mode");''')
a=a.replace('limit<0 || limit>64','limit<1 || limit>8').replace('0..64','1..8')
if not old:
    a=change(a,'bool projected=PG_NARGS()==7;', 'bool projected=false;')
    a=change(a,'bool filtered=PG_NARGS()==6 || (projected && !PG_ARGISNULL(6));','bool filtered=false;')
    a=change(a,'    if(projected)\n        output_att=vertex_column(&r,PG_ARGISNULL(5) ? NULL : PG_GETARG_TEXT_PP(5));',
             '''    projected=g.project_v;
    if(projected) output_att=vertex_column(&r,cstring_to_text("creationdate"));''')
a=change(a,'    for(depth=0;', '''    g.vid=g1_attr(r.vertex,"vid",INT8OID);
    g.label=g1_attr(r.vertex,"label_id",INT4OID);
    g.stamp=g1_attr(r.vertex,"creationdate",INT8OID);
    g.name=g1_attr(r.vertex,"firstname",TEXTOID);
    if(g.project_e) require_property(&r);
    if(!strcmp(arm,"TV")) r.vertices.enabled=false;
    g.scan=table_index_fetch_begin(r.vertex);
    g.slot=table_slot_create(r.vertex,NULL);
    reads=pgBufferUsage.shared_blks_read;
    tick=clock_ns();
    for(depth=0;''')
if old:
    a=change(a,'        bool batched=depth==limit', '''        bool batched;
        ends[depth]=end;
        if(depth && g.fetch_v) r.vertices.g1=&g;
        batched=depth==limit''')
    output='            if(depth) r.stats.rows++;'
else:
    a=change(a,'        bool batched;', '''        bool batched;
        ends[depth]=end;
        if(depth && g.project_name) r.vertices.g1=&g;''')
    output='''            if(depth){
                if(projected){
                    VertexValue *v=batched ? &r.vertices.layer_values[head-1-start_of_layer] : &r.vertices.current;
                    if(v->isnull) GUARD_ERROR("unexpected NULL vertex timestamp");
                    g.vsum+=v->value;
                }
                r.stats.rows++;
            }'''
a=a[:a.index('            if(depth){')]+output+'''
            if(depth==limit) continue;
            expanded++;
'''+a[a.index('            it->vid=vid;'):]
a=change(a,'if(!edge_visible(&r.edges,&map,&a->root)) edge_fetch(it,a);','''if(g.project_e){
                        edge_value(it,a,&map);
                        if(it->prop_null) GUARD_ERROR("unexpected NULL edge timestamp");
                        g.esum+=it->value;
                    }else if(!edge_visible(&r.edges,&map,&a->root)) edge_fetch(it,a);''')
a=change(a,'    pfree(it);','''    elapsed=clock_ns()-tick;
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
                    r.stats.terminal_rows,r.stats.leaves,'''+('0,0' if old else 'r.vertices.inline_hits,r.vertices.fetch_inits')+'''};
        for(int k=0;k<lengthof(v);k++){
            Datum d[]={Int64GetDatum(k),Int64GetDatum(v[k])};
            bool null[]={false,false};
            tuplestore_putvalues(rs->setResult,rs->setDesc,d,null);
        }
    }
    ExecDropSingleTupleTableSlot(g.slot);
    table_index_fetch_end(g.scan);
    pfree(it);''')
(out/'scan.c').write_text(s+Path('../g1/probe.inc').read_text()+a)
