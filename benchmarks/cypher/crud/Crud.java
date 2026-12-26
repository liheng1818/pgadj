import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;
import java.sql.SQLException;
import org.neo4j.driver.exceptions.TransientException;

/** Closed-loop, single-statement Cypher benchmark. Read cases run before mutating cases. */
public class Crud {
    static final String[] DB = {"old","new","neo"};
    static final String[] ORDER = {"NR","ER","RC","RL","NU","EU","EM1","NC","EC","EM0","ED","ND"};
    static final Map<String,String> SQL = new HashMap<>();
    static final Db[][] sessions = new Db[3][4];
    static final ExecutorService pool = Executors.newFixedThreadPool(4);
    static PrintWriter csv;
    static int warm = Integer.getInteger("warm",1000), sample = Integer.getInteger("sample",3000);
    static record Input(Map<String,Object> args, int want, int src) {}
    static int dst(int s,int offset) { return 1+(s-1+4*offset)%40000; }

    // Slots 0,1,2,3 correspond to warm1, score1, warm4, score4. Slot 4 is for preflight.
    // Multiplication by an odd coprime stride preserves the four worker partitions.
    static Input input(String op,int slot,int k) {
        int s=slot==4 ? 40000 : 1+(int)((7919L*k+4000L*slot)%39996);
        int value=1000000+100000*slot+k;
        int j=switch(op) {
            case "ER" -> 25;
            case "EU" -> 1+slot;
            case "EM1" -> 6+slot;
            case "ED" -> 11+slot;
            case "EC" -> 26+slot;
            case "EM0" -> 31+slot;
            default -> 0;
        };
        if (op.equals("ND") && k>=12000 || op.equals("NC") && k>=25000 ||
            j!=0 && !op.equals("ER") && k>=39996)
            throw new IllegalStateException("exhausted "+op+" at "+k);
        int id=switch(op) {
            case "NC" -> 100001+slot*25000+k;
            case "ND" -> 40001+slot*12000+k;
            case "NU" -> 1+slot*8000+(k*7919)%8000;
            case "NR" -> s==32001 ? 39997 : s; // preflight NU updated kid 32001
            default -> s;
        };
        return switch(op) {
            case "NR","ND" -> new Input(Map.of("id",id),id,s);
            case "NC","NU" -> new Input(Map.of("id",id,"v",value),op.equals("NC")?id:value,s);
            case "RC","RL" -> new Input(Map.of("s",s),25,s);
            case "ER","ED" -> new Input(Map.of("s",s,"t",dst(s,j)),j,s);
            default -> new Input(Map.of("s",s,"t",dst(s,j),"v",value),value,s);
        };
    }
    static int execute(Db d, String op, Input x) throws Exception {
        boolean list=op.equals("RL");
        int attempt=0;
        List<Object[]> r;
        for(;;) {
            try {
                r=d.run(SQL.get(op),list?"bigint,bigint":"bigint",x.args());
                break;
            } catch (SQLException | TransientException ex) {
                boolean ok=ex instanceof SQLException se
                    ? "40001".equals(se.getSQLState()) || "40P01".equals(se.getSQLState())
                    : ((TransientException)ex).code().endsWith("DeadlockDetected");
                if(!ok || ++attempt>3) throw ex;
                Thread.sleep(ThreadLocalRandom.current().nextInt(1,6));
            }
        }
        if(r.size()!=(list?20:1))throw new IllegalStateException(op+" row count "+r.size()+" "+x);
        for (int i=0;i<r.size();i++){
            Object[] row=r.get(i);
            int want=list?dst(x.src(),25-i):x.want();
            if(((Number)row[0]).longValue()!=want || list && ((Number)row[1]).longValue()!=25-i)
                throw new IllegalStateException(op+" "+x+" got "+Arrays.toString(row)+" expected "+want);
        }
        return attempt;
    }
    record Part(long[] times,int retries, int errors) {}
    static double pct(long[] a,double p){return a.length==0?0:a[(int)Math.ceil(p*a.length)-1]/1e6;}
    static void run(int e,String op,int n,int slot,int ms) throws Exception {
        long[] epoch=new long[2];
        CyclicBarrier gate=new CyclicBarrier(n,()->{epoch[0]=System.nanoTime();epoch[1]=epoch[0]+1000000L*ms;});
        List<Future<Part>> futures=new ArrayList<>();
        AtomicBoolean cancel=new AtomicBoolean();
        for (int w=0;w<n;w++) {
            final int tid=w;
            futures.add(pool.submit(()->{
                Db d=sessions[e][tid];
                int completed=0,retries=0,errors=0;
                long[] times=new long[16384];
                gate.await();
                while((ms==0 ? completed==0 : System.nanoTime()<epoch[1]) && !cancel.get()){
                    try{
                        Input x=input(op,slot,completed*n+tid);
                        long start=System.nanoTime();
                        retries+=execute(d,op,x);
                        long ns=System.nanoTime()-start;
                        if(completed==times.length) times=Arrays.copyOf(times,2*completed);
                        times[completed++]=ns;
                    }catch(Exception ex){
                        errors++;cancel.set(true);
                        System.out.println("ERR "+op+" "+DB[e]+" "+slot+" "+ex);
                    }
                }
                return new Part(Arrays.copyOf(times,completed),retries,errors);
            }));
        }
        List<Part> parts=new ArrayList<>();
        for(var f:futures)parts.add(f.get(ms+35000,TimeUnit.MILLISECONDS));
        double sec=(System.nanoTime()-epoch[0])*1e-9;
        long[] a=parts.stream().flatMapToLong(z->Arrays.stream(z.times())).sorted().toArray();
        int errors=parts.stream().mapToInt(Part::errors).sum(),retries=parts.stream().mapToInt(Part::retries).sum();
        StringJoiner counts=new StringJoiner("|");
        for(Part part:parts)counts.add(Integer.toString(part.times().length));
        String phase=slot==4?"probe":slot%2==0?"warm":"score";
        String line=String.format(Locale.ROOT,"%s,%s,%s,%d,%d,%d,%.6f,%.3f,%.4f,%.4f,%.4f,%.4f,%d,%d,%s",
            phase,DB[e],op,n,slot,a.length,sec,a.length/sec,pct(a,.5),pct(a,.95),pct(a,.99),pct(a,1),retries,errors,counts);
        csv.println(line); csv.flush();
        if(!phase.equals("warm"))System.out.println(line);
    }
    public static void main(String[] args)throws Exception{
        for(String line:Files.readAllLines(Path.of("cases.tsv"))){
            String[] pair=line.split("\t",2); SQL.put(pair[0],pair[1]);
        }
        if(!SQL.keySet().equals(Set.of(ORDER)))throw new IllegalArgumentException("case inventory");
        List<String> requested=args.length==0?List.of(ORDER):Arrays.asList(args);
        if(!SQL.keySet().containsAll(requested) || warm<1 || sample<1)throw new IllegalArgumentException();
        try{
            csv=new PrintWriter(System.getProperty("file","results.csv"));
            csv.println("phase,engine,op,clients,slot,ops,seconds,ops_s,p50_ms,p95_ms,p99_ms,max_ms,retries,errors,per_thread");
            for(int e:new int[]{2,0,1}){
                System.setProperty("dbPort",""+(55510+e));
                for(int j=0;j<4;j++){
                    sessions[e][j]=new Db(e==2?"neo":"pg","lb");
                    sessions[e][j].run("MATCH (a:V {kid:1}) RETURN a.kid","bigint",Map.of());
                }
            }
            if(!Boolean.getBoolean("skipProbe")){
                for(String op:requested)for(int e:new int[]{0,1,2})run(e,op,1,4,0);
            }
            if(Boolean.getBoolean("onlyProbe"))return;
            int group=0;
            for(String op:requested){
                for(int n:new int[]{1,4}){
                    for(int z=0;z<3;z++){
                        int e=(group+(n==1?z:2-z))%3;
                        int slot=n==1?0:2;
                        run(e,op,n,slot,warm);
                        run(e,op,n,slot+1,sample);
                    }
                }
                group++;
            }
        }finally{
            if(csv!=null)csv.close();
            pool.shutdownNow();
            for(Db[] group:sessions)for(Db d:group)if(d!=null)d.close();
            Db.end();
        }
    }
}
