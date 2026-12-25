/* Only an IN consumer may observe this set. For (source_predicate OR
 * end_predicate), walk backwards from matching ends. A matching source
 * which was not reached still needs its own endpoint witness. Nothing
 * is sent to the aggregate until the reverse work guard has passed. */
typedef struct GIKey {
    int64 id;
    int depth;
} GIKey;
static int64 *
gi_text_seeds(GQuery *q,GVertex *v,GExpr *test,int *n)
{
    int k=test->a[0]->op==X_PROP?0:1;
    GField *f=gfield(q,test->a[k]->name);
    GV value=test->a[1-k]->constant;
    if(!f || f->split || f->type!=TEXTOID || value.tag!=GSTR) return NULL;
    return gx_seeds(q->db,0,0,v->label->ids[0],n,f->att,value.s);
}

static bool
gi_invert(GReach *state,GOutput *out,GExpr *left)
{
    GQuery *q=state->q;
    GPath *p=state->p;
    GVertex *src=p->v,*dst=src+1;
    GRel *r=p->r;
    int ns=0,ne=0,n=0,arcs=0;
    int cap=Min(65536,work_mem);
    int64 *sources=NULL,*ends;
    HTAB *seen;
    GIKey **queue;
    HASHCTL ctl={.keysize=sizeof(int64),.entrysize=sizeof(GIKey),.hcxt=q->batch};
    if(!pgadj_reverse_membership || q->writing || !state->test ||
       (left && out->stage->m[0]->where->op!=X_OR) ||
       src->label->n!=1 || !dst->label || dst->label->n!=1 ||
       src->slot==dst->slot || dst->seek[0] || dst->anchors) return false;
    ends=gi_text_seeds(q,dst,state->test,&ne);
    if(!ends || ne>cap/8) return false;
    if(left){
        sources=gi_text_seeds(q,src,left,&ns);
        if(!sources || ns>cap/8) return false;
    }
    seen=hash_create("pgadj reverse set",256,&ctl,HASH_ELEM|HASH_BLOBS|HASH_CONTEXT);
    queue=gxnew(GIKey *,cap);
    for(int i=0;i<ne;i++){
        bool found;
        GIKey *key;
        if(!gvertex(q,dst,ends[i]) || !gfilter(q,state->test)) continue;
        key=hash_search(seen,ends+i,HASH_ENTER,&found);
        if(!found){key->depth=0;queue[n++]=key;}
    }
    for(int i=0;i<n;i++){
        GIKey *v=queue[i];
        for(int j=0;j<r->n;j++){
            GArcCursor *cursor=gx_cursor_open(q->db,v->id,r->types[j]->kind,
                                               r->dir==2?2:1-r->dir,0,0);
            GEdge edge;
            while(gx_cursor_next(cursor,&edge)){
                int64 id=other_end(&edge,v->id);
                bool found;
                GIKey *key=hash_search(seen,&id,HASH_ENTER,&found);
                if(++arcs>4*cap || (!found && (n>=cap || v->depth>=GX_DEPTH))){
                    gx_cursor_close(cursor);
                    q->info->restarts++;
                    gop(q,"MembershipBudgetFallback");
                    return false;
                }
                if(found) continue;
                key->depth=v->depth+1;
                queue[n++]=key;
            }
            gx_cursor_close(cursor);
        }
    }
    q->info->reverse_rows+=arcs;
    q->info->reach_visits+=n;
    gop(q,"ReverseMembership");
    for(int i=0;i<n;i++)
        if(gvertex(q,src,queue[i]->id)) gaccept(q,out);
    for(int i=0;i<ns;i++){
        if(hash_search(seen,sources+i,HASH_FIND,NULL) ||
           !gvertex(q,src,sources[i]) || !gfilter(q,left)) continue;
        if(gr_suffix(state,sources[i],0)&GR_END) gaccept(q,out);
    }
    return true;
}
