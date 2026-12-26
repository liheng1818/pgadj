import java.io.*;
import java.nio.file.*;
import java.sql.*;
import java.util.*;

/** Reconstruct the expected final graph from the per-thread commit counts.
 * Reads use an independent full scan instead of the timed templates. */
public class Verify {
    static final int BASE=40000;
    final int[] nodes=new int[225001];
    final int[][] edges=new int[BASE+1][36];
    int nv=100000, ne=1000000;
    final Set<String> seen=new HashSet<>();
    Verify(){
        for(int i=1;i<=100000;i++)nodes[i]=i;
        for(int s=1;s<=BASE;s++)for(int j=1;j<=25;j++)edges[s][j]=j;
    }
    static void require(boolean ok,String why){ if(!ok)throw new IllegalStateException(why); }
    void apply(String op,int slot,int k){
        if(Set.of("NR","RL","RC","ER").contains(op))return;
        int v=1000000+100000*slot+k;
        if(op.equals("NU")) {
            int id=1+8000*slot+(int)((7919L*k)%8000);
            require(nodes[id]>0 && nodes[id]!=v,"bad update");
            nodes[id]=v;
        } else if(op.equals("NC")){
            int id=100001+25000*slot+k;
            require(nodes[id]==0,"reused node");
            nodes[id]=v;nv++;
        } else if(op.equals("ND")){
            int id=40001+12000*slot+k;
            require(nodes[id]==id,"unexpected node deletion");
            nodes[id]=0;nv--;
        } else {
            int start=slot==4?40000:1+(int)((k*7919L+slot*4000L)%39996);
            int j=slot+switch(op){case "EU"->1;case "EM1"->6;case "ED"->11;
                case "EC"->26;case "EM0"->31;default->throw new IllegalArgumentException(op);};
            require(edges[start][j]==(j<=25?j:0),"bad edge prior state");
            if(op.equals("ED")){edges[start][j]=0;ne--;}
            else {edges[start][j]=v;if(j>25)ne++;}
        }
    }
    void replay(String engine,String file) throws Exception {
        var lines=Files.readAllLines(Path.of(file));
        for(String row:lines.subList(1,lines.size())){
            String[] a=row.split(",");
            if(!a[1].equals(engine))continue;
            String op=a[2]; int n=Integer.parseInt(a[3]),slot=Integer.parseInt(a[4]);
            require(seen.add(op+"/"+slot),"duplicate "+row);
            String[] done=a[14].split("[|]");
            require(a[13].equals("0") && done.length==n,"errors "+row);
            int sum=0;
            for(int t=0;t<n;t++){
                int count=Integer.parseInt(done[t]);
                require(count>0,"no progress "+row);
                sum+=count;
                for(int i=0;i<count;i++)apply(op,slot,i*n+t);
            }
            require(sum==Integer.parseInt(a[5]),"bad count "+row);
        }
    }
    void vertex(long id,long v){
        if(id<1 || id>=nodes.length || v==0 || nodes[(int)id]!=v)
            throw new IllegalStateException("vertex "+id+" ts="+v);
        nodes[(int)id]=0; nv--;
    }
    void edge(long src,long dst,long v){
        int s=(int)src, d=(int)dst;
        int delta=(d-s+BASE)%BASE, j=delta/4;
        if(src<1 || src>BASE || dst<1 || dst>BASE || delta%4!=0 || j==0 || j>=36 ||
            v==0 || edges[s][j]!=v)throw new IllegalStateException("edge "+src+" -> "+dst+" ts="+v);
        edges[s][j]=0;ne--;
    }
    void scan(Db d)throws Exception{
        if(d.pg!=null) {
            d.pg.setAutoCommit(false);
            try(Statement st=d.pg.createStatement()){
                st.setFetchSize(8192);
                try(ResultSet rows=st.executeQuery("SELECT kid,ts FROM v")){
                    while(rows.next())vertex(rows.getLong(1),rows.getLong(2));
                }
                // Only preloaded IDs 1..40000 participate in edges. Verify their business-key mapping.
                try(ResultSet rows=st.executeQuery("SELECT count(*) FROM v WHERE vid=kid AND vid BETWEEN 1 AND 40000")){
                    rows.next();require(rows.getLong(1)==40000,"changed mapping");
                }
                try(ResultSet rows=st.executeQuery("SELECT src,dst,ts,type_id FROM e")){
                    while(rows.next()){
                        if(rows.getInt(4)!=1)throw new IllegalStateException("edge type");
                        edge(rows.getLong(1),rows.getLong(2),rows.getLong(3));
                    }
                }
            }finally{d.pg.rollback();}
        }else{
            var r=d.neo.run("MATCH (n:V) RETURN n.kid,n.ts");
            while(r.hasNext()){
                var x=r.next();vertex(x.get(0).asLong(),x.get(1).asLong());
            }
            r.consume();
            r=d.neo.run("MATCH (a:V)-[r:R]->(b:V) RETURN a.kid,b.kid,r.ts");
            while(r.hasNext()){
                var x=r.next();edge(x.get(0).asLong(),x.get(1).asLong(),x.get(2).asLong());
            }
            r.consume();
        }
        require(nv==0 && ne==0,"missing nodes="+nv+" edges="+ne);
    }
    public static void main(String[] args) throws Exception {
        boolean success=true;
        for(String engine:args){
            try{
                var v=new Verify();
                v.replay(engine,"probe.csv");
                v.replay(engine,"results.csv");
                require(v.seen.size()==60,"incomplete workload "+engine);
                int nn=v.nv,ee=v.ne;
                System.setProperty("dbPort",engine.equals("old")?"55510":"55511");
                try(Db db=new Db(engine.equals("neo")?"neo":"pg","lb")) {v.scan(db);}
                System.out.println("VERIFY "+engine+" nodes="+nn+" edges="+ee+" PASS");
            }catch(Throwable t){
                t.printStackTrace();success=false;
            }finally{Db.end();}
        }
        if(!success)throw new IllegalStateException("verification failed");
    }
}
