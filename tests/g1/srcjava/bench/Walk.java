package bench;
import java.util.*;
import java.util.stream.Stream;
import org.neo4j.procedure.*;
import org.neo4j.kernel.api.KernelTransaction;
import org.neo4j.graphdb.Direction;
import org.neo4j.graphdb.Node;
import org.neo4j.storageengine.api.RelationshipSelection;
import org.neo4j.storageengine.api.PropertySelection;
import org.neo4j.values.storable.IntegralValue;
import org.neo4j.values.storable.TextValue;

/** Read-only lab probe. Same queue and relationship selection as F3.
 * The IDs belong to a pre-verified compact imported graph. */
public class Walk {
    @Context public KernelTransaction kt;
    @SuppressWarnings("removal")
    @UserFunction("bench.raw")
    public long raw(@Name("n") Node n) { return n.getId(); }

    public record Result(long ns,long reached,long expanded,long examined,long faults,
                         long vcount,long ecount,long vsum,long esum,List<Long> ids,List<Long> ends) {}
    @Procedure(name="bench.props",mode=Mode.READ)
    public Stream<Result> walk(@Name("root") long root,@Name("maximum") long maximum,
                   @Name("hops") long hops,@Name("outgoing") boolean outgoing,
                   @Name("arm") String arm,@Name("check") boolean check) {
        if(root<0||root>maximum||maximum>10000000||hops<1||hops>8||
            !Set.of("T","V","N","E","VE").contains(arm)) throw new IllegalArgumentException();
        boolean name=arm.equals("N"), vertex=name||arm.contains("V"), edge=arm.contains("E");
        var r=kt.dataRead();
        var ct=kt.cursorContext();
        var sel=RelationshipSelection.selection(kt.tokenRead().relationshipType("KNOWS"),
                     outgoing?Direction.OUTGOING:Direction.BOTH);
        var dateSel=PropertySelection.selection(kt.tokenRead().propertyKey("creationDate"));
        var vertexSel=name?PropertySelection.selection(kt.tokenRead().propertyKey("firstName")):dateSel;
        try(var n=kt.cursors().allocateNodeCursor(ct);
            var c=kt.cursors().allocateRelationshipTraversalCursor(ct);
            var p=kt.cursors().allocatePropertyCursor(ct,kt.memoryTracker())){
            long[] queue=new long[40000];
            int[] ends=new int[9];
            byte[] visited=new byte[(int)(maximum/8)+1];
            int head=0,tail=1;
            queue[0]=root;visited[(int)(root>>>3)]|=1<<(root&7);
            long adj=0,expanded=0,vc=0,ec=0,vs=0,es=0;
            long faults=ct.getCursorTracer().faults();
            long begin=System.nanoTime();
            for(int d=0;d<=hops && head<tail;d++){
                int until=tail;
                ends[d]=until;
                while(head<until){
                    long key=queue[head++];
                    r.singleNode(key,n);
                    if(!n.next())throw new IllegalStateException("missing vertex");
                    if(vertex && d>0){
                        n.properties(p,vertexSel);
                        if(!p.next())throw new IllegalStateException("missing vertex property");
                        if(name)vs+=((TextValue)p.propertyValue()).length();
                        else vs+=((IntegralValue)p.propertyValue()).longValue();
                        vc++;
                    }
                    if(d==hops)continue;
                    expanded++;
                    n.relationships(c,sel);
                    while(c.next()){
                        long id=c.otherNodeReference();
                        adj++;
                        if(edge){
                            c.properties(p,dateSel);
                            if(!p.next())throw new IllegalStateException("missing edge property");
                            es+=((IntegralValue)p.propertyValue()).longValue();
                            ec++;
                        }
                        int off=(int)(id>>>3),bit=1<<(id&7);
                        if((visited[off]&bit)!=0)continue;
                        visited[off]|=bit;queue[tail++]=id;
                    }
                }
            }
            long ns=System.nanoTime()-begin;
            faults=ct.getCursorTracer().faults()-faults;
            List<Long> ids=new ArrayList<>(),layers=new ArrayList<>();
            if(check){
                for(int i=1;i<tail;i++)ids.add(queue[i]);
                for(int i=1;i<=hops;i++)layers.add((long)ends[i]);
            }
            return Stream.of(new Result(ns,tail-1,expanded,adj,faults,vc,ec,vs,es,ids,layers));
        }
    }
}
