/* Semi-filter the penultimate binding of a fixed chain. A key may map
 * to multiple VIDs. A hit still executes the original path, its EID
 * exclusions and its WHERE, with the original output order. */
static void
gi_guard(GQuery *q,GStage *s,GOutput *input)
{
    GMatch *m;
    GPath *last,*prev;
    GRel *r;
    GVertex *u,*v;
    GExpr *w,*x,*bag;
    GField *f;
    GV list=gnull();
    HASHCTL ctl={.keysize=sizeof(int64),.entrysize=sizeof(int64),.hcxt=q->batch};
    HTAB *allowed;
    int cap=Min(work_mem/2,8192),visits=0,starts=0;
    if(q->writing || work_mem<512 || input->n!=1 || s->nm!=1) return;
    m=s->m[0];w=m->where;
    if(m->optional || m->n<2 || !w || w->op!=X_OP || !gxstr(w->name,"IN")) return;
    x=w->a[0];bag=w->a[1];
    if(x->op!=X_PROP || x->a[0]->op!=X_VAR || bag->op!=X_VAR) return;
    last=m->p+m->n-1;prev=last-1;
    if(!gf_step(last) || !gf_step(prev)) return;
    u=prev->v+1;v=last->v+1;r=last->r;f=gfield(q,x->name);
    if(!u->fresh || last->v->fresh || last->v->slot!=u->slot ||
       !v->fresh || !v->label || v->label->n!=1 || v->slot!=x->a[0]->slot ||
       !f || f->att!=v->label->key || f->type!=INT8OID || r->n!=1) return;
    for(int j=0;j<input->stage->n;j++)
        if(input->stage->cols[j].slot==bag->slot) list=input->rows[0]->v[j];
    if(list.tag!=GLIST || list.l->n>256) return;
    allowed=hash_create("pgadj endpoint predecessors",256,&ctl,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
    for(int i=0;i<list.l->n;i++){
        GV key=list.l->v[i];
        int n;
        int64 *ids;
        if(!key.tag) continue;
        if(key.tag!=GINT) return;
        ids=gx_index_seeds(q->db,f->att,key.i,v->label->ids[0],&n);
        if(!ids || (starts+=n)>256) return;
        for(int j=0;j<n;j++){
            GEdge e;
            GArcCursor *cur=gx_cursor_open(q->db,ids[j],r->types[0]->kind,r->dir==2?2:1-r->dir,0,0);
            while(gx_cursor_next(cur,&e)){
                int64 id=other_end(&e,ids[j]);
                if(++visits>cap){
                    gx_cursor_close(cur);
                    q->info->restarts++;
                    gop(q,"EndpointGuardFallback");
                    return;
                }
                hash_search(allowed,&id,HASH_ENTER,NULL);
            }
            gx_cursor_close(cur);
        }
        pfree(ids);
    }
    u->eligible=allowed;
    gop(q,"EndpointGuard");
    q->info->guard_edges+=visits;
}
