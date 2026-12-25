import com.facebook.LinkBench.*;
import java.util.*;
public class Check {
  static void ck(boolean ok, String msg) {
    if (!ok)
      throw new RuntimeException(msg);
    System.out.println("PASS " + msg);
  }
  public static void main(String[] args) throws Exception {
    try (var db = new Db(args[0], "lb")) {
      var a = new LinkAdapter(db);
      String d = "lb";
      long t = 123456789L;
      long[] existing;
      try (var lines = java.nio.file.Files.lines(java.nio.file.Path.of("work/edges.tsv"))) {
        existing = lines.map(row -> row.split("\t", 4))
                       .filter(row -> row[0].equals(row[2]))
                       .findFirst()
                       .map(row -> new long[] {Long.parseLong(row[0]), Long.parseLong(row[1])})
                       .orElseThrow();
      }
      Node seed = a.getNode(d, 2048, 1);
      ck(seed != null, "node get");

      ck(a.getLink(d, existing[0], existing[1], existing[0]) != null, "self edge");
      long dst = Long.MAX_VALUE - 1;
      long c = a.countLinks(d, 1, t);
      Link l = new Link(1, t, dst, (byte) 1, new byte[] {1, 2, 3}, 2, 9999999999999L);
      a.addLink(d, l, true);
      ck(a.countLinks(d, 1, t) == c + 1 && a.getLinkList(d, 1, t)[0].equals(l),
          "new key and visible edge");
      l.version++;
      a.updateLink(d, l, true);
      ck(a.getLink(d, 1, t, dst).equals(l) && a.countLinks(d, 1, t) == c + 1, "replace");
      a.deleteLink(d, 1, t, dst, true, false);
      ck(a.getLink(d, 1, t, dst).visibility == 0 && a.countLinks(d, 1, t) == c, "hidden");
      a.addLink(d, l, true);
      ck(a.countLinks(d, 1, t) == c + 1, "restore");
      a.deleteLink(d, 1, t, dst, true, true);
      ck(a.getLink(d, 1, t, dst) == null, "expunge");
      long id = a.addNode(d, seed);
      ck(id == Long.parseLong(System.getenv("LB_NODES")) + 1, "counter seed");
      seed.id = id;
      ck(a.getNode(d, 2048, id).equals(seed), "allocated " + id);
      seed.data = new byte[] {3, 5};
      ck(a.updateNode(d, seed) && a.getNode(d, 2048, id).equals(seed), "node update");
      ck(a.deleteNode(d, 2048, id) && a.getNode(d, 2048, id) == null, "node delete");
    } finally {
      Db.end();
    }
  }
}
