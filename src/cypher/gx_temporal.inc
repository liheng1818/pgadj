/* Cypher calendar values have nanosecond resolution. Keep local date, clock,
 * and zone separate. PostgreSQL's Julian calendar and tzdata do the conversion. */
#include "utils/date.h"
#include "utils/datetime.h"
#define GT_SEC INT64CONST(1000000000)
#define GT_DAY (86400 * GT_SEC)
enum {GT_DATE=1,GT_LOCALTIME,GT_TIME,GT_LOCALDT,GT_DT};
struct GTemporal {
    int kind,offset;
    int64 jd;
    int64 ns;
    char zone[TZ_STRLEN_MAX+1];
};

static int gt_kind(const char *fn)
{
    if(gxstr(fn,"date")) return GT_DATE;
    if(gxstr(fn,"time")) return GT_TIME;
    if(gxstr(fn,"localtime")) return GT_LOCALTIME;
    if(gxstr(fn,"localdatetime")) return GT_LOCALDT;
    if(gxstr(fn,"datetime")) return GT_DT;
    return 0;
}
static bool gt_day(int k){return k==GT_DATE || k>=GT_LOCALDT;}
static bool gt_zone(int k){return k==GT_TIME || k==GT_DT;}
static int gt_cmp(GTemporal *a,GTemporal *b)
{
    int64 x=a->ns-a->offset*GT_SEC,y=b->ns-b->offset*GT_SEC;
    int64 days=a->jd-b->jd;
    if(a->kind!=b->kind) return a->kind-b->kind;
    if(days>2 || days< -2) return days>0?1:-1;
    x+=days*GT_DAY;
    if(x!=y) return x>y?1:-1;
    if(a->offset!=b->offset) return a->offset-b->offset;
    return strcmp(a->zone,b->zone);
}
/* ISO extended years can exceed PostgreSQL DateADT. A Gregorian cycle
 * of 400 years contains exactly 146097 days, including leap years. */
static int64 gt_wide_day(int year,int month,int day)
{
    int cycles=(year-2000)/400-(year<2000 && (year-2000)%400!=0);
    int y=year-400*cycles;
    gxneed(month>0 && month<=12 && day>0 && day<=day_tab[isleap(y)][month-1],
           "invalid calendar day");
    return date2j(y,month,day)+(int64)cycles*146097;
}
static void gt_civil(int64 jd,int *y,int *m,int *d)
{
    int64 delta=jd-POSTGRES_EPOCH_JDATE;
    int cycles=delta/146097-(delta<0 && delta%146097!=0);
    j2date((int)(jd-(int64)cycles*146097),y,m,d);
    *y+=cycles*400;
}
static char *gt_format(GTemporal *t)
{
    StringInfoData s;
    int y,m,d,secs=t->ns/GT_SEC;
    int frac=t->ns%GT_SEC;
    initStringInfo(&s);
    if(gt_day(t->kind)){
        gt_civil(t->jd,&y,&m,&d);
        if(y>9999) appendStringInfoChar(&s,'+');
        if(y<0) appendStringInfoChar(&s,'-');
        appendStringInfo(&s,"%04d-%02d-%02d",abs(y),m,d);
        if(t->kind==GT_DATE) return s.data;
        appendStringInfoChar(&s,'T');
    }
    appendStringInfo(&s,"%02d:%02d",secs/3600,secs/60%60);
    if(secs%60 || frac) appendStringInfo(&s,":%02d",secs%60);
    if(frac){
        appendStringInfo(&s,".%09d",frac);
        while(s.data[s.len-1]=='0') s.data[--s.len]=0;
    }
    if(gt_zone(t->kind)){
        int z=abs(t->offset);
        if(!z) appendStringInfoChar(&s,'Z');
        else{
            appendStringInfo(&s,"%c%02d:%02d",t->offset<0?'-':'+',z/3600,z/60%60);
            if(z%60) appendStringInfo(&s,":%02d",z%60);
        }
        if(*t->zone) appendStringInfo(&s,"[%s]",t->zone);
    }
    return s.data;
}

static int gt_digits(const char *s,int n)
{
    int v=0;
    gxneed(n>0 && n<=9,"bad temporal precision");
    for(int i=0;i<n;i++){
        gxneed(s[i]>='0' && s[i]<='9',"invalid temporal component");
        v=10*v+s[i]-'0';
    }
    return v;
}
static int gt_julian(int y,int m,int d)
{
    gxneed(y>=1 && y<=9999 && m>=1 && m<=12 && d>=1 && d<=day_tab[isleap(y)][m-1],
           "date out of range");
    return date2j(y,m,d);
}
static int gt_week(int y,int w,int d)
{
    int jd;
    gxneed(y>=1 && y<=9999 && w>0 && w<=53 && d>0 && d<=7,"invalid week date");
    jd=isoweek2j(y,w)+d-1;
    gxneed(jd<isoweek2j(y+1,1),"invalid ISO week");
    return jd;
}
static int64 gt_parse_day(const char *s)
{
    int y,n;
    if(*s=='-' || *s=='+'){
        const char *dash=strchr(s+1,'-');
        gxneed(dash && strlen(dash)==6 && dash[3]=='-',"invalid extended date");
        y=gt_digits(s+1,dash-s-1)*(*s=='-'?-1:1);
        return gt_wide_day(y,gt_digits(dash+1,2),gt_digits(dash+4,2));
    }
    y=gt_digits(s,4);
    s+=4;
    if(!*s) return gt_julian(y,1,1);
    if(*s=='-') s++;
    if(*s=='W'){
        int w=gt_digits(s+1,2);
        s+=3;
        if(*s=='-') s++;
        gxneed(strlen(s)<=1,"invalid week date");
        return gt_week(y,w,*s?gt_digits(s,1):1);
    }
    n=strlen(s);
    if(n==3){
        int ordinal=gt_digits(s,3);
        gxneed(ordinal>0 && ordinal<=365+isleap(y),"invalid ordinal day");
        return gt_julian(y,1,1)+ordinal-1;
    }
    gxneed(n==2 || n==4 || (n==5 && s[2]=='-'),"invalid date");
    return gt_julian(y,gt_digits(s,2),n==2?1:gt_digits(s+n-2,2));
}
static int gt_clock(const char *s,bool zone)
{
    int h,m=0,sec=0;
    h=gt_digits(s,2);
    s+=2;
    if(*s){
        if(*s==':') s++;
        m=gt_digits(s,2);
        s+=2;
        if(*s){
            if(*s==':') s++;
            sec=gt_digits(s,2);
            s+=2;
        }
    }
    gxneed(!*s && m<60 && sec<60 && h<=(zone?18:23) && (!zone || h!=18 || (!m && !sec)),
           "invalid clock or offset");
    return (h*60+m)*60+sec;
}
static void gt_setzone(GTemporal *t,const char *zone)
{
    if(!*zone || !strcmp(zone,"Z")){
        t->offset=0;t->zone[0]=0;
    }else if(*zone=='+' || *zone=='-'){
        t->offset=(*zone=='-'?-1:1)*gt_clock(zone+1,true);
        t->zone[0]=0;
    }else{
        struct pg_tm tm={0};
        pg_tz *tz=pg_tzset(zone);
        int s=t->ns/GT_SEC;
        gxneed(tz && strlen(zone)<sizeof(t->zone),"unknown time zone");
        gxneed(t->jd>=date2j(1,1,1) && t->jd<=date2j(9999,12,31),"time zone date out of range");
        j2date(t->jd,&tm.tm_year,&tm.tm_mon,&tm.tm_mday);
        tm.tm_hour=s/3600;tm.tm_min=s/60%60;tm.tm_sec=s%60;
        t->offset=-DetermineTimeZoneOffset(&tm,tz);
        if(zone!=t->zone) strlcpy(t->zone,zone,sizeof(t->zone));
    }
}
static void gt_parse(GTemporal *t,const char *input)
{
    char *s=pstrdup(input),*zone,*region,*frac;
    if(gt_day(t->kind)){
        char *clock=strchr(s,'T');
        if(clock) *clock++=0;
        t->jd=gt_parse_day(s);
        if(!clock) return;
        gxneed(t->kind!=GT_DATE,"time in date value");
        s=clock;
    }
    region=strchr(s,'[');
    if(region){
        char *end=strchr(region,']');
        gxneed(end && !end[1] && end>region+1,"invalid zone name");
        *region++=0;*end=0;
    }
    zone=strpbrk(s,"+-Z");
    if(zone){
        char *start=zone;
        zone=pstrdup(zone);*start=0;
    }
    frac=strchr(s,'.');
    if(frac){
        int n;
        *frac++=0;n=strlen(frac);
        t->ns=gt_digits(frac,n);
        while(n++<9) t->ns*=10;
    }
    t->ns+=gt_clock(s,false)*GT_SEC;
    gxneed(gt_zone(t->kind) || (!zone && !region),"zone in local time");
    if(zone) gt_setzone(t,zone);
    if(region){
        int offset=t->offset;
        gt_setzone(t,region);
        gxneed(!zone || t->offset==offset,"zone and offset disagree");
    }
}
static GV gt_field(GV map,const char *name)
{
    if(map.tag==GMAP) for(int i=0;i<map.l->n;i++)
        if(!pg_strcasecmp(map.l->names[i],name)) return map.l->v[i];
    return gnull();
}
static int gt_num(GV map,const char *key,int def,int lo,int hi)
{
    GV v=gt_field(map,key);
    if(!v.tag) return def;
    gxneed(v.tag==GINT && v.i>=lo && v.i<=hi,"invalid temporal field %s",key);
    return v.i;
}
static void gt_trunc(GTemporal *t,const char *unit)
{
    int y,m,d;
    gt_civil(t->jd,&y,&m,&d);
    gxneed(y>=1 && y<=9999,"calendar operation outside supported date range");
    if(!pg_strcasecmp(unit,"microsecond")){t->ns-=t->ns%1000;return;}
    if(!pg_strcasecmp(unit,"millisecond")){t->ns-=t->ns%1000000;return;}
    if(!pg_strcasecmp(unit,"second")){t->ns-=t->ns%GT_SEC;return;}
    if(!pg_strcasecmp(unit,"minute")){t->ns-=t->ns%(60*GT_SEC);return;}
    if(!pg_strcasecmp(unit,"hour")){t->ns-=t->ns%(3600*GT_SEC);return;}
    t->ns=0;
    if(!pg_strcasecmp(unit,"day")) return;
    if(!pg_strcasecmp(unit,"week")) t->jd-=t->jd%7;
    else if(!pg_strcasecmp(unit,"weekYear")) t->jd=isoweek2j(date2isoyear(y,m,d),1);
    else if(!pg_strcasecmp(unit,"month")) t->jd=date2j(y,m,1);
    else if(!pg_strcasecmp(unit,"quarter")) t->jd=date2j(y,(m-1)/3*3+1,1);
    else{
        int k=!pg_strcasecmp(unit,"year")?1:!pg_strcasecmp(unit,"decade")?10:
              !pg_strcasecmp(unit,"century")?100:!pg_strcasecmp(unit,"millennium")?1000:0;
        gxneed(k && y>=k,"unsupported truncation unit or year");
        t->jd=date2j(y/k*k,1,1);
    }
}

static void gt_shift(GTemporal *t,int seconds)
{
    t->ns+=seconds*GT_SEC;
    while(t->ns<0){t->ns+=GT_DAY;t->jd--;}
    while(t->ns>=GT_DAY){t->ns-=GT_DAY;t->jd++;}
}

static void gt_map(GTemporal *t,GV map,bool trunc)
{
    GV date=gt_field(map,"date"),time=gt_field(map,"time"),dt=gt_field(map,"datetime");
    GV zone=gt_field(map,"timezone");
    int y,m,d,sec,frac,part,oldoffset;
    bool inherited=false;
    static const char *const fields[]={
        "date","time","datetime","timezone","year","month","day","quarter","week",
        "dayofweek","dayofquarter","ordinalday","hour","minute","second",
        "millisecond","microsecond","nanosecond"
    };
    gxneed(map.tag==GMAP,"expected temporal fields");
    for(int i=0;i<map.l->n;i++){
        unsigned j;
        for(j=0;j<lengthof(fields);j++) if(!pg_strcasecmp(fields[j],map.l->names[i])) break;
        gxneed(j<lengthof(fields) && map.l->v[i].tag,"unsupported temporal field %s",map.l->names[i]);
    }
    if(dt.tag) date=time=dt;
    if(date.tag){
        gxneed(date.tag==GTEMP && gt_day(date.t->kind),"invalid date component");
        t->jd=date.t->jd;
    }
    if(time.tag){
        gxneed(time.tag==GTEMP && time.t->kind!=GT_DATE,"invalid time component");
        t->ns=time.t->ns;
        if(gt_zone(time.t->kind)){
            t->offset=time.t->offset;
            strlcpy(t->zone,time.t->zone,sizeof(t->zone));
            inherited=true;
        }
    }
    gt_civil(t->jd,&y,&m,&d);
    gxneed(y>=1 && y<=9999,"calendar operation outside supported date range");
    if(date.tag && gt_field(map,"week").tag) y=date2isoyear(y,m,d);
    y=gt_num(map,"year",y,1,9999);
    if(gt_field(map,"week").tag){
        t->jd=gt_week(y,gt_num(map,"week",1,1,53),gt_num(map,"dayOfWeek",date.tag?t->jd%7+1:1,1,7));
    }else if(gt_field(map,"dayOfWeek").tag){
        t->jd+=gt_num(map,"dayOfWeek",1,1,7)-1-t->jd%7;
    }else if(gt_field(map,"ordinalDay").tag){
        t->jd=date2j(y,1,1)+gt_num(map,"ordinalDay",1,1,365+isleap(y))-1;
    }else if(gt_field(map,"quarter").tag){
        int start=gt_num(map,"quarter",1,1,4)*3-2;
        if(date.tag && !gt_field(map,"dayOfQuarter").tag)
            t->jd=gt_julian(y,start+(m-1)%3,d);
        else t->jd=date2j(y,start,1)+gt_num(map,"dayOfQuarter",1,1,92)-1;
        gxneed(t->jd<(start==10?date2j(y+1,1,1):date2j(y,start+3,1)),"invalid quarter day");
    }else{
        m=gt_num(map,"month",m,1,12);
        d=gt_num(map,"day",d,1,31);
        t->jd=gt_julian(y,m,d);
    }
    sec=t->ns/GT_SEC;frac=t->ns%GT_SEC;
    sec=3600*gt_num(map,"hour",sec/3600,0,23)+
        60*gt_num(map,"minute",sec/60%60,0,59)+gt_num(map,"second",sec%60,0,59);
    part=gt_num(map,"millisecond",-1,0,999);
    if(part>=0) frac=1000000*part;
    if(gt_field(map,"microsecond").tag){
        int micro=gt_num(map,"microsecond",0,0,part>=0?999:999999);
        frac=(part>=0?frac:0)+1000*micro;
    }
    if(gt_field(map,"nanosecond").tag){
        int mod=gt_field(map,"microsecond").tag?1000:part>=0?1000000:1000000000;
        int ns=gt_num(map,"nanosecond",0,0,mod-1);
        frac=(trunc?frac:frac-frac%mod)+ns;
        gxneed(frac<GT_SEC,"invalid subsecond");
    }
    t->ns=sec*GT_SEC+frac;
    if(!gt_day(t->kind)) t->zone[0]=0;
    if(*t->zone) gt_setzone(t,t->zone);
    oldoffset=t->offset;
    if(zone.tag){
        gxneed(zone.tag==GSTR && gt_zone(t->kind),"invalid timezone");
        gt_setzone(t,zone.s);
        if(inherited && !trunc) gt_shift(t,t->offset-oldoffset);
    }
}

static GV gt_new(int kind,GV v,const char *unit,GV fields)
{
    GTemporal *t=gxnew(GTemporal,1);
    if(!v.tag) return gnull();
    t->kind=kind;t->jd=date2j(1,1,1);
    if(v.tag==GTEMP){
        *t=*v.t;t->kind=kind;
        if(unit) gt_trunc(t,unit);
        if(fields.tag) gt_map(t,fields,true);
        else if(*t->zone) gt_setzone(t,t->zone);
    }else if(v.tag==GSTR && !unit) gt_parse(t,v.s);
    else if(!unit && kind==GT_DT && gt_field(v,"epochMillis").tag){
        GV ms=gt_field(v,"epochMillis");
        int64 days;
        gxneed(ms.tag==GINT && v.l->n==1,"expected epochMillis");
        days=ms.i/86400000-(ms.i%86400000<0);
        gxneed(days>=date2j(1,1,1)-UNIX_EPOCH_JDATE &&
               days<=date2j(9999,12,31)-UNIX_EPOCH_JDATE,"datetime out of range");
        t->jd=UNIX_EPOCH_JDATE+days;
        t->ns=(ms.i-days*86400000)*1000000;
    }else{
        gxneed(!unit,"expected temporal input");
        gt_map(t,v,false);
    }
    if(!gt_day(kind)){t->jd=UNIX_EPOCH_JDATE;t->zone[0]=0;}
    if(!gt_zone(kind)){t->offset=0;t->zone[0]=0;}
    if(kind==GT_DATE) t->ns=0;
    return (GV){.tag=GTEMP,.t=t};
}
static GV gt_prop(GTemporal *t,const char *key)
{
    int y,m,d,sec=t->ns/GT_SEC;
    gt_civil(t->jd,&y,&m,&d);
    gxneed(y>=1 && y<=9999,"calendar operation outside supported date range");
    if(gt_day(t->kind)){
        if(gxstr(key,"year")) return gint(y);
        if(gxstr(key,"quarter")) return gint((m-1)/3+1);
        if(gxstr(key,"month")) return gint(m);
        if(gxstr(key,"week")) return gint(date2isoweek(y,m,d));
        if(gxstr(key,"weekYear")) return gint(date2isoyear(y,m,d));
        if(gxstr(key,"day")) return gint(d);
        if(gxstr(key,"dayOfWeek")) return gint(t->jd%7+1);
        if(gxstr(key,"ordinalDay")) return gint(t->jd-date2j(y,1,1)+1);
    }
    if(t->kind!=GT_DATE){
        if(gxstr(key,"hour")) return gint(sec/3600);
        if(gxstr(key,"minute")) return gint(sec/60%60);
        if(gxstr(key,"second")) return gint(sec%60);
        if(gxstr(key,"millisecond")) return gint(t->ns%GT_SEC/1000000);
        if(gxstr(key,"microsecond")) return gint(t->ns%GT_SEC/1000);
        if(gxstr(key,"nanosecond")) return gint(t->ns%GT_SEC);
    }
    if(t->kind==GT_DT && gxstr(key,"epochMillis"))
        return gint((int64)(t->jd-UNIX_EPOCH_JDATE)*86400000+t->ns/1000000-t->offset*1000);
    invalid("pgadj: unsupported temporal property %s",key);
    return gnull();
}

static GV gt_epoch(int64 seconds,int64 nano)
{
    GTemporal *t=gxnew(GTemporal,1);
    t->jd=UNIX_EPOCH_JDATE+seconds/86400;
    t->ns=(seconds%86400)*GT_SEC+nano;
    if(t->ns<0){t->jd--;t->ns+=GT_DAY;}
    gxneed(t->jd>=date2j(1,1,1) && t->jd<=date2j(9999,12,31),"epoch out of range");
    t->kind=GT_DT;
    return (GV){.tag=GTEMP,.t=t};
}
static GV gt_now(int kind,const char *clock,const char *zone)
{
    TimestampTz now=gxstr(clock,"realtime")?GetCurrentTimestamp():
        gxstr(clock,"statement")?GetCurrentStatementStartTimestamp():GetCurrentTransactionStartTimestamp();
    pg_time_t sec=timestamptz_to_time_t(now);
    GV result=gt_epoch(sec,(now%USECS_PER_SEC)*1000);
    GTemporal *t=result.t;
    gt_setzone(t,zone);
    if(*t->zone){
        struct pg_tm *tm=pg_localtime(&sec,pg_tzset(t->zone));
        gxneed(tm,"invalid zoned timestamp");
        t->offset=tm->tm_gmtoff;
    }
    gt_shift(t,t->offset);
    t->kind=kind;
    if(!gt_day(kind)){t->jd=UNIX_EPOCH_JDATE;t->zone[0]=0;}
    if(!gt_zone(kind)){t->offset=0;t->zone[0]=0;}
    if(kind==GT_DATE) t->ns=0;
    return result;
}
