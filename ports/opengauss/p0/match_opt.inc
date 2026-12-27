/* Greedy connected order. Reverse a segment by flipping only the expansion
 * direction. The output slots still denote the original pattern variables. */
static int anchor_rank(const MatchSlot *s) {
    GraphPlan *g=s->fields;
    int rank=g->nlabels[0] ? 1 : 0;
    for (int i=0;i<g->ntests;i++) {
        Binding *b=g->tests+i;
        int r=b->compare==2 ? (b->field==SOURCE_KEY ? 4 : 3) : 2;
        if (r>rank) rank=r;
    }
    return rank;
}
static void optimize_match(MatchProgram *p) {
    for (int i=0;i<p->nslots;i++)
        if (p->slots[i].kind==GM_VERTEX &&
            anchor_rank(p->slots+i)>anchor_rank(p->slots+p->anchor)) p->anchor=i;

    bool bound[GM_SLOTS]={false};
    bound[p->anchor]=true;
    for (int i=0;i<p->nsteps;i++) {
        int best=-1,score=-1;
        for (int j=i;j<p->nsteps;j++) {
            MatchStep *s=p->steps+j;
            if (!bound[s->from] && !bound[s->to]) continue;
            int cost=bound[s->from] && bound[s->to] ? 8 :
                     (s->search==GM_FIXED ? 2 : 0)+(p->slots[s->edge].fields->ntypes>0);
            if (cost>score) { score=cost; best=j; }
        }
        need(best>=0,"disconnected graph patterns require separate MATCH regions");
        MatchStep tmp=p->steps[best];
        p->steps[best]=p->steps[i];
        MatchStep *s=p->steps+i;
        *s=tmp;
        if (!bound[s->from]) {
            s->reversed=1;
            s->from=tmp.to;
            s->to=tmp.from;
            s->direction=-tmp.direction;
        }
        s->into=bound[s->to];
        bound[s->to]=true;
    }
    for (int i=0;i<p->nslots;i++)
        need(p->slots[i].kind!=GM_VERTEX || bound[i],"disconnected vertex");

    // Only a single directed, endpoint-only DISTINCT segment admits a
    // shortest-prefix proof. Later arms could observe the consumed edges.
    if (p->nsteps!=1 || !p->distinct || p->aggregate) return;
    MatchStep *s=p->steps;
    if (s->search!=GM_DFS || !s->direction || s->into || s->lo>1 || s->hi==INT_MAX) return;
    for (int i=0;i<p->ncols;i++)
        if (p->cols[i].slot!=s->to && p->cols[i].slot!=s->from) return;
    s->search=GM_BFS;
}
