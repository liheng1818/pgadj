/* Test-only backend probe for physical TID limits without a huge heap. */
#include "rxd.h"
PG_MODULE_MAGIC;
PG_FUNCTION_INFO_V1(g3_codec);
Datum
g3_codec(PG_FUNCTION_ARGS)
{
    unsigned mode=PG_GETARG_INT32(0);
    unsigned off;
    admin_only();
    for(off=1;off<=MaxHeapTuplesPerPage;off++){
        char data[8];
        Adj a={0},back;
        a.neighbor=65535;
        a.eid=16777215;
        a.td=65535;
        ItemPointerSet(&a.root,32767,off);
        short_pack(data,&a);
        if(mode==1) s64(data,g64(data)&~UINT64CONST(511));
        if(mode==2) s64(data,g64(data)|511);
        if(mode==3) s64(data,g64(data)&~UINT64CONST(0xffffff000000));
        if(mode==4) s64(data,g64(data)&UINT64CONST(0xffffffffffff));
        short_unpack(data,a.td,mode==5 ? 65534 : 65535,&back);
        if(a.neighbor!=back.neighbor || a.eid!=back.eid || a.td!=back.td ||
           !ItemPointerEquals(&a.root,&back.root))
            PG_RETURN_INT32(-1);
        ItemPointerSet(&a.root,32768,off);
        if(short_key_ok(&a)) PG_RETURN_INT32(-2);
        if(mode==6) short_pack(data,&a);
    }
    PG_RETURN_INT32(MaxHeapTuplesPerPage);
}
