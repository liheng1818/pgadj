#pragma once
// openGauss Lite omits executor/spi.h. ABI from src/include/executor/spi.h
// and tcop/dest.h (7.0.0). Use the database's SQL parser for internal DML.
#include "og7.h"
#include "nodes/pg_list.h"
#include "plan.h"
#if __has_include("executor/spi.h")
#include "executor/spi.h"
#include "parser/parser.h"
#else
struct HeapTupleData;
struct SPITupleTable {
    MemoryContext tuptabcxt;
    uint32 alloced, free;
    TupleDesc tupdesc;
    HeapTupleData **vals;
};
static_assert(offsetof(SPITupleTable,vals)==24,"unexpected SPI tuple ABI");
enum CommandDest { DestSPI=4 };
extern THR_LOCAL uint32 SPI_processed;
extern THR_LOCAL SPITupleTable *SPI_tuptable;
extern int SPI_connect(CommandDest,void (*)(void*),void*);
extern int SPI_finish();
extern List *raw_parser(const char *,List **);
extern int SPI_execute_with_args(const char *,int,Oid *,Datum *,const char *,bool,long,
                                 Cursor_Data *,List *(*)(const char *,List **));
extern Datum SPI_getbinval(HeapTupleData *,TupleDesc,int,bool *);
extern char *SPI_getvalue(HeapTupleData *,TupleDesc,int);
extern void SPI_freetuptable(SPITupleTable *);
#endif
extern char *text_to_cstring(const text *);
extern TupleDesc BlessTupleDesc(TupleDesc);
extern HeapTupleData *heap_form_tuple(TupleDesc,Datum *,bool *);
extern Datum heap_copy_tuple_as_datum(HeapTupleData *,TupleDesc);
