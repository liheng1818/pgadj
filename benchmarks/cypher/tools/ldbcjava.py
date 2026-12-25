from pathlib import Path

base = Path(__file__).resolve().parents[1]

src = Path("work/impl/cypher/src/main/java/org/ldbcouncil/snb/impls/workloads/cypher")
dst = Path("work/clients")
dst.mkdir(exist_ok=True)
for f in src.rglob("*.java"):
    if "Test" in f.name:
        continue
    txt = f.read_text()
    if f.name == "CypherDbConnectionState.java":
        txt = (
            txt[: txt.index("    protected final Driver")]
            + """
    final java.util.List<paired.Db> active=new java.util.concurrent.CopyOnWriteArrayList<>();
    final ThreadLocal<paired.Db> local=ThreadLocal.withInitial(()->{
        try {paired.Db db=new paired.Db(System.getProperty("engine"),"sfadj");active.add(db);return db;}
        catch(Exception e){throw new RuntimeException(e);}
    });
    public CypherDbConnectionState(Map<String,String> properties,TDbQueryStore store){super(properties,store);}
    public java.util.List<org.neo4j.driver.Record> perform(int type,String query,Map<String,Object> params)throws Exception {
      String code=switch(type){
        case 1 -> "itiii tttjj t jj";
        case 2,9 -> "ittiti";
        case 31,32 -> "ittiii";
        case 4,5,6 -> "ti";
        case 7 -> "ittii tib";
        case 8 -> "ittiit";
        case 10 -> "ittitt";
        case 11 -> "ittti";
        case 12 -> "ittji";
        case 131,132 -> "i";
        case 101 -> "ttittiti";
        case 102 -> "itiiitt";
        case 103 -> "itti";
        case 104 -> "it";
        case 105 -> "itt";
        case 106 -> "ititt";
        case 107 -> "itiittb";
        default -> "i";
      };
      String types=code.replace(" ","").replace("i","I,").replace("t","T,").replace("j","J,").replace("b","B,")
                     .replace("I","bigint").replace("T","text").replace("J","jsonb").replace("B","boolean").replaceAll(",$","");
      java.util.List<org.neo4j.driver.Record> res=new java.util.ArrayList<>();
      for(Object[] row:local.get().run(query,types,params)){
        org.neo4j.driver.Value[] values=new org.neo4j.driver.Value[row.length];
        for(int i=0;i<values.length;i++)values[i]=org.neo4j.driver.Values.value(row[i]);
        res.add(new org.neo4j.driver.internal.InternalRecord(java.util.Collections.nCopies(row.length,"x"),values));
      }
      return res;
    }
    @Override public void close() throws IOException{
      for(var c:active)try{c.close();}catch(Exception ex){throw new IOException(ex);}
      paired.Db.end();
    }
}
"""
        )
    if "OperationHandler" in f.name:
        start = txt.index("        try ( final Session session")
        end = txt.index("        catch", start)
        if "List" in f.name:
            end = txt.rindex("        catch")
            body = """            final List<TOperationResult> results = new ArrayList<>();
            for (Object obj:state.perform(operation.type(),query,parameters))results.add(toResult((Record)obj));
            resultReporter.report(results.size(), results, operation);"""
        elif "Singleton" in f.name:
            body = """            var records=state.perform(operation.type(),query,parameters);
            resultReporter.report(records.isEmpty()?0:1,toResult(records.isEmpty()?null:(Record)records.get(0)),operation);"""
        else:
            body = "            state.perform(operation.type(),query,parameters);"
        txt = (
            txt[:start]
            + "        try {\n"
            + body
            + "\n        }\n        catch (Exception e) {throw new DbException(e);}\n"
            + (
                "        resultReporter.report(0,LdbcNoResult.INSTANCE,operation);\n"
                if "Update" in f.name
                else ""
            )
            + "    }\n}\n"
        )
    (dst / f.name).write_text(txt)
(dst / "Db.java").write_text("package paired;\n" + (base / "java/Db.java").read_text())
