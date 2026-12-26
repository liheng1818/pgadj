import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;
import java.io.*;

/** Alternating MERGE insert and property update, with disjoint or shared sources. */
public class Quick {
 static boolean hot;
 static String sql="MATCH (a:V {kid:$s}),(b:V {kid:$t}) MERGE (a)-[r:R]->(b) SET r.ts=$v RETURN r.ts";
 static String[] eng={"old","new","neo"};
 static Db[][] db=new Db[3][16];
 static ExecutorService exec=Executors.newFixedThreadPool(16);
 static PrintWriter out;
 static long epoch,stop;
 static int[][][] completed=new int[3][6][];
 static long[][] expected=new long[3][6];
 static void run(int e,int n,int slot,int ms) throws Exception {
   CyclicBarrier gate=new CyclicBarrier(n,()->{epoch=System.nanoTime();stop=epoch+ms*1000000L;});
   List<Future<long[]>> fs=new ArrayList<>();
   AtomicInteger failures=new AtomicInteger(),retries=new AtomicInteger();
   for(int j=0;j<n;j++){
     int id=j;
     fs.add(exec.submit(()->{
       long[] times=new long[100000];
       Db d=db[e][id];
       gate.await();int i=0;
       while(System.nanoTime()<stop && i<times.length){
         int pair=i/2;
         int s=hot ? 1+slot : 1+slot*4096+(pair*n+id)%4096;
         int t=hot ? 17+pair*n+id : 32769+slot*4096+((pair+pair/(4096/n))%(4096/n))*n+id;
         if(t>65536)throw new IllegalStateException("target range exhausted");
         int v=1+(i&1);
         long before=System.nanoTime();
         try{
           List<Object[]> r;
           int attempt=0;
           while(true){
             try{
               r=d.run(sql,"bigint",Map.of("s",s,"t",t,"v",v));
               break;
             }catch(org.neo4j.driver.exceptions.TransientException conflict){
               if(!conflict.code().endsWith("DeadlockDetected")||++attempt>100)throw conflict;
               if(retries.incrementAndGet()==1)System.out.println("RETRY "+conflict.code());
               Thread.sleep(ThreadLocalRandom.current().nextInt(1,6));
             }
           }
           if(r.size()!=1||((Number)r.get(0)[0]).intValue()!=v)throw new Exception("invalid result");
         }catch(Exception err){
           if(failures.getAndIncrement()<3)System.out.println("ERR "+eng[e]+" "+err);
           break;
         }
         times[i++]=System.nanoTime()-before;
       }
       return Arrays.copyOf(times,i);
     }));
   }
   List<long[]> segments=new ArrayList<>();
   for(var f:fs)segments.add(f.get(25,TimeUnit.SECONDS));
   double sec=(System.nanoTime()-epoch)*1e-9;
   long[] a=segments.stream().flatMapToLong(Arrays::stream).sorted().toArray();
   long edges=segments.stream().mapToLong(z->(z.length+1)/2).sum();
   if(failures.get()!=0 || segments.stream().anyMatch(z->z.length==0)) throw new IllegalStateException("incomplete window");
   if(slot<6){
      expected[e][slot]=edges;requests[e][slot]=a.length;
      completed[e][slot]=segments.stream().mapToInt(z->z.length).toArray();
      System.out.println("CLIENTS "+eng[e]+" "+slot+" "+Arrays.toString(completed[e][slot]));
   }

   String line=String.format(Locale.ROOT,"%s,%d,%d,%d,%.4f,%.3f,%.3f,%.3f,%.3f,%d,%d",eng[e],n,slot,a.length,sec,a.length/sec,p(a,.50),p(a,.95),p(a,.99),failures.get(),edges)+","+retries.get();
   System.out.println((slot<6?"SCORE ":"warm ")+line);
   if(slot<6){out.println(line);out.flush();}
 }
 static double p(long[] a,double k){return a.length==0?0:a[(int)Math.ceil(k*a.length)-1]*1e-6;}
 static void checkHot(int e) throws Exception{
   Db d=db[e][0];
   for(int slot=0;slot<6;slot++){
     int src=slot+1;
     long nn=0,sum=0;
     Map<Long,Long> actual=new HashMap<>(),want=new HashMap<>();
     int[] ns=completed[e][slot];
     for(int j=0;j<ns.length;j++) for(int k=0;k<ns[j];k++)
       want.put(17L+j+(k/2)*ns.length,1L+(k&1));
     if(e<2){
       try(var st=d.pg.createStatement();var rs=st.executeQuery("SELECT dst,ts FROM e WHERE src="+src)){
          while(rs.next()){nn++;sum+=rs.getLong(2);actual.put(rs.getLong(1),rs.getLong(2));}
       }
       try(var st=d.pg.createStatement();var rs=st.executeQuery(
            "SELECT count(*),count(distinct a.eid) FROM pgadj.expand('lb',"+src+",'OUT') a "+
            "JOIN e ON e.eid=a.eid AND e.dst=a.neighbor AND e.src="+src+" AND e.ctid=a.visible_tid")){
         rs.next();
         if(rs.getLong(1)!=nn || rs.getLong(2)!=nn) throw new IllegalStateException("adjacency mismatch");
       }
     }else{
       var r=d.neo.run("MATCH (a:V {kid:$s})-[r:R]->(b:V) RETURN b.kid AS k,r.ts AS t",Map.of("s",src));
       while(r.hasNext()){var z=r.next();nn++;sum+=z.get("t").asLong();actual.put(z.get("k").asLong(),z.get("t").asLong());}
       r.consume();
     }
     if(nn!=expected[e][slot] || sum!=requests[e][slot] || !actual.equals(want)) throw new IllegalStateException("hot graph mismatch");
   }
 }
 static void checkDisjoint(int e) throws Exception{
   Db d=db[e][0];
   for(int slot=0;slot<6;slot++){
     long lo=slot*4096+1,hi=lo+4096,nn,sum;
     if(e<2){
       try(var st=d.pg.createStatement();var rs=st.executeQuery("SELECT count(*),coalesce(sum(ts),0) FROM e WHERE src>="+lo+" AND src<"+hi)){
         rs.next();nn=rs.getLong(1);sum=rs.getLong(2);
       }
     }else{
       var r=d.neo.run("MATCH (a:V)-[r:R]->() WHERE a.kid >= $lo AND a.kid < $hi RETURN count(r) AS n, sum(r.ts) AS t",Map.of("lo",lo,"hi",hi)).single();
       nn=r.get("n").asLong();sum=r.get("t").asLong();
     }
     if(nn!=expected[e][slot] || sum!=requests[e][slot]) throw new IllegalStateException("disjoint graph mismatch");
   }
 }
 static long[][] requests=new long[3][6];
 public static void main(String[] args) throws Exception {
   if(args.length!=1 || !Set.of("hot","disjoint").contains(args[0])) throw new IllegalArgumentException("hot or disjoint");
   hot=args[0].equals("hot");
   out=new PrintWriter("results.csv");
   out.println("engine,clients,slot,ops,seconds,ops_s,p50_ms,p95_ms,p99_ms,errors,edges,retries");
   try{
     for(int e:new int[]{2,0,1}){
       System.setProperty("dbPort",String.valueOf(55510+e));
       for(int j=0;j<16;j++){
         db[e][j]=new Db(e==2?"neo":"pg","lb");
         db[e][j].run("MATCH (a:V {kid:1}) RETURN a.kid","bigint",Map.of());
       }
       run(e,4,7,Integer.getInteger("initial",6500));
     }
     int[][] orders={{0,1,2},{1,2,0},{2,0,1},{1,0,2},{0,2,1},{2,1,0}};
     int[] counts={1,4,16,16,4,1};
     for(int slot=0;slot<6;slot++)for(int e:orders[slot]){
       run(e,counts[slot],6,Integer.getInteger("warm",1100));
       run(e,counts[slot],slot,Integer.getInteger("sample",5100));
     }
     for(int e=0;e<3;e++) { if(hot)checkHot(e); else checkDisjoint(e); }
   }finally{
     out.close();exec.shutdownNow();
     for(Db[] group:db)for(Db d:group)if(d!=null)d.close();Db.end();
   }
 }
}
