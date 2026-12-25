import com.facebook.LinkBench.*;
import java.io.*;
import java.util.*;
public class Dump extends MemoryLinkStore {
  static PrintWriter nodes, edges;
  static {
    try {
      nodes = new PrintWriter(new BufferedWriter(new FileWriter("work/nodes.tsv")));
      edges = new PrintWriter(new BufferedWriter(new FileWriter("work/edges.tsv")));
      Runtime.getRuntime().addShutdownHook(new Thread(() -> {
        nodes.close();
        edges.close();
      }));
    } catch (Exception e) {
      throw new RuntimeException(e);
    }
  }
  public boolean addLink(String db, Link a, boolean no) {
    edges.println(a.id1 + "\t" + a.link_type + "\t" + a.id2 + "\t" + a.visibility + "\t" + a.version
        + "\t" + a.time + "\t" + Base64.getEncoder().encodeToString(a.data));
    return true;
  }
  public long addNode(String db, Node a) {
    nodes.println(a.id + "\t" + a.type + "\t" + a.version + "\t" + a.time + "\t"
        + Base64.getEncoder().encodeToString(a.data));
    return a.id;
  }
}
