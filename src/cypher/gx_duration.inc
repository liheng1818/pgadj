/* A calendar month is kept distinct from a day and a day from 24 hours.
 * Seconds use floor normalization, including negative fractions. */
struct GSpan { int64 months,days,sec; int nano; };

static GV gs_new(int64 m,int64 d,int64 s,int64 ns)
{
    GSpan *span=gxnew(GSpan,1);
    span->months=m;span->days=d;
    span->sec=s+ns/GT_SEC;
    span->nano=ns%GT_SEC;
    if(span->nano<0){span->nano+=GT_SEC;span->sec--;}
    return (GV){.tag=GSPAN,.span=span};
}
static char *gs_format(GSpan *s)
{
    int64 secs=s->sec;
    int nano=s->nano;
    StringInfoData b;
    initStringInfo(&b);
    appendStringInfoChar(&b,'P');
    if(s->months/12) appendStringInfo(&b,INT64_FORMAT "Y",s->months/12);
    if(s->months%12) appendStringInfo(&b,INT64_FORMAT "M",s->months%12);
    if(s->days) appendStringInfo(&b,INT64_FORMAT "D",s->days);
    if(!secs && !nano && b.len>1) return b.data;
    if(secs<0 && nano){secs++;nano=GT_SEC-nano;}
    appendStringInfoChar(&b,'T');
    if(secs/3600) appendStringInfo(&b,INT64_FORMAT "H",secs/3600);
    if(secs/60%60) appendStringInfo(&b,INT64_FORMAT "M",secs/60%60);
    if(secs%60 || nano || !secs){
        if(s->sec<0 && !(secs%60)) appendStringInfoChar(&b,'-');
        appendStringInfo(&b,INT64_FORMAT,secs%60);
        if(nano){
            appendStringInfo(&b,".%09d",nano);
            while(b.data[b.len-1]=='0') b.data[--b.len]=0;
        }
        appendStringInfoChar(&b,'S');
    }
    return b.data;
}

static GV gs_build(GV v)
{
    static const char *const names[]={"years","months","weeks","days","hours",
        "minutes","seconds","milliseconds","microseconds","nanoseconds"};
    long double a[10]={0},m,d,sec;
    if(!v.tag) return gnull();
    if(v.tag==GMAP){
        for(int i=0;i<v.l->n;i++){
            unsigned j;
            for(j=0;j<lengthof(names);j++) if(gxstr(names[j],v.l->names[i])) break;
            gxneed(j<lengthof(names),"unknown duration field");
            a[j]=gdbl(v.l->v[i]);
        }
    }else{
        bool clock=false;
        int last=-1;
        char *p;
        gxneed(v.tag==GSTR && v.s[0]=='P' && v.s[1],"invalid duration");
        p=v.s+1;
        if(strlen(p)>=19 && p[4]=='-' && p[7]=='-' && p[10]=='T' && p[13]==':' && p[16]==':'){
            char *end;
            a[0]=gt_digits(p,4);a[1]=gt_digits(p+5,2);a[3]=gt_digits(p+8,2);
            a[4]=gt_digits(p+11,2);a[5]=gt_digits(p+14,2);a[6]=strtold(p+17,&end);
            gxneed(end>p+17 && !*end,"bad duration clock");
            p=end;
        }
        while(*p){
            char *end;
            int j;
            long double n;
            if(*p=='T'){gxneed(!clock && p[1],"invalid duration");clock=true;p++;}
            n=strtold(p,&end);
            gxneed(end!=p && *end,"invalid duration number");
            j=clock?(*end=='H'?4:*end=='M'?5:*end=='S'?6:-1):
                    (*end=='Y'?0:*end=='M'?1:*end=='W'?2:*end=='D'?3:-1);
            gxneed(j>last,"unexpected duration unit");
            a[j]=n;last=j;p=end+1;
        }
    }
    m=a[0]*12+a[1];
    d=a[2]*7+a[3]+(m-truncl(m))*30.436875L;
    sec=a[4]*3600+a[5]*60+a[6]+a[7]/1e3L+a[8]/1e6L+a[9]/1e9L+(d-truncl(d))*86400;
    gxneed(fabsl(m)<1e12L && fabsl(d)<1e14L && fabsl(sec)<1e17L,"duration overflow");
    return gs_new((int64)m,(int64)d,(int64)sec,llroundl((sec-truncl(sec))*GT_SEC));
}

/* Shift by complete calendar months and clamp to the target month's end. */
static int64 gs_month_day(int y,int m,int d,int64 count)
{
    int64 months=(int64)y*12+m-1+count;
    int year=months/12-(months<0 && months%12!=0);
    int month=months-(int64)year*12+1;
    return gt_wide_day(year,month,Min(d,day_tab[isleap(year)][month-1]));
}
static GV gs_between(const char *unit,GV left,GV right)
{
    GTemporal *a,*b;
    int64 months=0,days=0;
    int64 clock;
    bool both;
    if(!left.tag || !right.tag) return gnull();
    gxneed(left.tag==GTEMP && right.tag==GTEMP,"duration requires two time values");
    a=left.t;b=right.t;
    both=gt_day(a->kind) && gt_day(b->kind);
    clock=b->ns-a->ns;
    if(gt_zone(a->kind) && gt_zone(b->kind)) clock+=(a->offset-b->offset)*GT_SEC;
    else if(*a->zone || *b->zone){
        GTemporal x=*a,y=*b;
        if(!gt_day(x.kind)) x.jd=y.jd;
        if(!gt_day(y.kind)) y.jd=x.jd;
        if(*a->zone) gt_setzone(&y,a->zone);
        else gt_setzone(&x,b->zone);
        clock+=(x.offset-y.offset)*GT_SEC;
    }
    if(gxstr(unit,"inseconds"))
        return gs_new(0,0,both?(int64)(b->jd-a->jd)*86400:0,clock);
    if(gxstr(unit,"indays")){
        int64 days_apart=both?b->jd-a->jd:0;
        if(days_apart>0 && clock<0) days_apart--;
        if(days_apart<0 && clock>0) days_apart++;
        return gs_new(0,days_apart,0,0);
    }
    if(both){
        int y,m,d,by,bm,bd;
        int64 anchor;
        gt_civil(a->jd,&y,&m,&d);gt_civil(b->jd,&by,&bm,&bd);
        months=INT64CONST(12)*(by-y)+bm-m;
        if(months>0 && bd<d) months--;
        if(months<0 && bd>d) months++;
        anchor=gs_month_day(y,m,d,months);
        days=b->jd-anchor;
        if(!days && months && ((months>0 && clock<0) || (months<0 && clock>0))){
            months+=months>0?-1:1;
            days=b->jd-gs_month_day(y,m,d,months);
        }
        if(days>0 && clock<0){days--;clock+=GT_DAY;}
        if(days<0 && clock>0){days++;clock-=GT_DAY;}
    }
    if(gxstr(unit,"inmonths")) return gs_new(months,0,0,0);
    return gs_new(months,days,0,clock);
}
static int gs_cmp(GSpan *a,GSpan *b)
{
    long double x=a->months*2629746.0L+a->days*86400.0L+a->sec;
    long double y=b->months*2629746.0L+b->days*86400.0L+b->sec;
    if(x!=y) return x>y?1:-1;
    if(a->nano!=b->nano) return a->nano-b->nano;
    if(a->months!=b->months) return a->months>b->months?1:-1;
    if(a->days!=b->days) return a->days>b->days?1:-1;
    return (a->sec>b->sec)-(a->sec<b->sec);
}
