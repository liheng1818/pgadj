import java.util.*;
import java.util.concurrent.*;
import java.sql.*;
import java.io.*;
import java.nio.file.*;
public class Paired {
    static String phase;
    static PrintWriter out;
    static Db[][] d=new Db[2][4];
    static long[][] pid=new long[2][4];
    static String version(int arm) {
        return (phase.equals("aa") || (arm==0)==phase.equals("own")) ? "old":"new";
    }
    static long serverCpu(int arm,int n) {
        long total=0;
        for(int j=0;j<n;j++){
            try {
                String v=Files.readString(Path.of("/proc/"+pid[arm][j]+"/stat"));
                String[] f=v.substring(v.lastIndexOf(')')+2).split(" ");
                total+=Long.parseLong(f[11])+Long.parseLong(f[12]);
            }catch(Exception err){ return -1; }
        }
        return total;
    }
    static void window(String op,int n,int round,int pos,int arm,int count)throws Exception{
        Statement st=d[arm][0].pg.createStatement();
        st.execute("select pg_stat_statements_reset()");
        long[] start=new long[1];
        CyclicBarrier gate=new CyclicBarrier(n,()->start[0]=System.nanoTime());
        List<Future<Long>> futures=new ArrayList<>();
        int offset=(round+2)*2712;
        long[] latency=new long[count];
        long cpu=serverCpu(arm,n);
        for(int j=0;j<n;j++){
            final int t=j;
            futures.add(Crud.pool.submit(()->{
                gate.await();
                for(int k=t;k<count;k+=n) {
                    Crud.Input x=Crud.input(op,n==1?1:3,offset+k);
                    long before=System.nanoTime();
                    if(Crud.execute(d[arm][t],op,x)!=0)throw new IllegalStateException("unexpected retry");
                    latency[k]=System.nanoTime()-before;
                }
                return System.nanoTime();
            }));
        }
        long end=0;
        for(var f:futures)end=Math.max(end,f.get(25,TimeUnit.SECONDS));
        long cost=serverCpu(arm,n)-cpu;
        double sec=(end-start[0])*1e-9;
        Arrays.sort(latency);
        try(ResultSet rs=st.executeQuery("select coalesce(sum(calls),0),sum(total_exec_time)*1000/sum(calls),sum(shared_blks_hit)::float8/sum(calls),sum(shared_blks_read),sum(rows),sum(temp_blks_written) from pg_stat_statements where query like 'SELECT * FROM pgadj.cypher(%'")){
            rs.next();
            if(rs.getLong(1)!=count || rs.getLong(5)!=count*(op.equals("RL")?20:1))throw new IllegalStateException("pgss "+rs.getLong(1)+" "+rs.getLong(5));
            out.printf(Locale.ROOT,"%s,%s,%s,%s,%d,%d,%d,%d,%.7f,%.3f,%.4f,%.4f,%.4f,%.3f,%.3f,%.2f,%d,%d%n",phase,arm==0?"a":"b",version(arm),op,n,round,pos,count,sec,count/sec,
               Crud.pct(latency,.50),Crud.pct(latency,.95),Crud.pct(latency,.99),rs.getDouble(2),cost*10000.0/count,rs.getDouble(3),rs.getLong(4),rs.getLong(6));
            out.flush();
        }
        st.close();
    }
    public static void main(String[] args) throws Exception{
        phase=args[0];
        int rounds=Integer.parseInt(args[1]);
        for(var line:Files.readAllLines(Path.of("cases.tsv"))){
            String[] pair=line.split("\t",2); Crud.SQL.put(pair[0],pair[1]);
        }
        try{
            out=new PrintWriter(phase+".csv");
            out.println("phase,store,version,op,n,pair,position,requests,sec,tps,p50_ms,p95_ms,p99_ms,pg_exec_us,pg_cpu_us,hits_per_op,reads,temp_written");
            for(int arm=0;arm<2;arm++){
                System.setProperty("dbPort",""+(55610+arm));
                for(int worker=0;worker<4;worker++){
                    Db db=d[arm][worker]=new Db("pg","lb");
                    try(Statement st=db.pg.createStatement()){
                        st.execute("set default_transaction_read_only=on");
                        try(var rs=st.executeQuery("select pg_backend_pid()")){rs.next();pid[arm][worker]=rs.getLong(1);}
                    }
                }
            }
            for(String op:List.of("ER","RL")) for(int arm:new int[]{0,1})
                window(op,4,-1,0,arm,5000);
            System.out.println(phase+" warmed");
            for(int round=0;round<rounds;round++){
                for(int i=0;i<4;i++){
                    int idx=(i+round)%4;
                    String op=idx%2==0?"ER":"RL";
                    int n=idx==0||idx==3?1:4;
                    int count=n==1 ? 2400 : 4096;
                    int lead=(round+idx)%2;
                    for(int pos=0;pos<2;pos++)window(op,n,round,pos,lead^pos,count);
                }
                System.out.println(phase+" pair "+round+" finished "+java.time.Instant.now());
            }
        }finally{
            if(out!=null)out.close();
            Crud.pool.shutdownNow();
            for(Db[] a:d)for(Db b:a)if(b!=null)b.close();
            Db.end();
        }
    }
}
