import com.facebook.LinkBench.*;
import java.io.*;
import java.nio.file.*;
import java.util.*;
public class Cross {
  record Request(long s, long t, long[] targets) {}
  static class Trace extends LinkAdapter {
    ArrayList<Request> work = new ArrayList<>();
    Trace() {
      super(null);
    }
    public Node getNode(String d, int kind, long id) {
      work.add(new Request(id, kind, null));
      return null;
    }
    public Link[] multigetLinks(String d, long s, long t, long[] targets) {
      work.add(new Request(s, t, targets.clone()));
      return new Link[0];
    }
  }
  static Request[] make(String profile, int count) throws Exception {
    Trace trace = new Trace();
    var req = new LinkBenchRequest(
        trace, trace, Bench.props(profile), null, null, null, new Random(7021L), 0, 1);
    for (int i = 0; i < count; i++)
      if (!(boolean) Bench.one.invoke(req, false))
        throw new Exception("trace");
    if (trace.work.size() != count)
      throw new Exception("trace length");
    return trace.work.toArray(new Request[0]);
  }
  static final String batch =
      "UNWIND $ids AS keyValue MATCH (n:LBObject {oid:keyValue}) WHERE n.kind=2048 RETURN "
      + "n.oid,n.kind,n.ver,n.ts,n.data64 ORDER BY n.oid";
  static String tiny = "RETURN 1 AS n";
  static Object request(LinkAdapter a, int type, Request[] jobs, int i) throws Exception {
    var job = jobs[i];
    if (type == 0)
      return a.getNode("", (int) job.t, job.s);
    if (type == 1)
      return a.multigetLinks("", job.s, job.t, job.targets);
    if (type == 2)
      return a.db.run(tiny, "bigint", Map.of()).getFirst()[0];
    List<Long> ids = new ArrayList<>();
    for (int j = i; j < i + 32; j++) ids.add(jobs[j].s);
    var rs = a.db.run(batch, LinkAdapter.nodecols, Map.of("ids", ids));
    Node[] ans = new Node[rs.size()];
    int h = 0;
    for (Object[] row : rs)
      ans[h++] = new Node(LinkAdapter.z(row[0]), (int) LinkAdapter.z(row[1]), LinkAdapter.z(row[2]),
          (int) LinkAdapter.z(row[3]), LinkAdapter.dec(row[4]));
    return ans;
  }
  static long pct(long[] ts, double p) {
    return ts[(int) Math.ceil(ts.length * p) - 1] / 1000;
  }
  static final int W = 256, N = 1024;
  static final String[] labels = {"node", "edge", "tiny", "batch32"};
  static void run(LinkAdapter[] a, Request[] jobs, int type, PrintWriter wr, Object[][] refs)
      throws Exception {
    int stride = type == 3 ? 32 : 1, n = type == 2 ? 512 : N;
    for (int e = 0; e < 2; e++)
      for (int i = 0; i < W; i += stride) request(a[e], type, jobs, i);
    int[] order = type % 2 == 0 ? new int[] {0, 1, 1, 0} : new int[] {1, 0, 0, 1};
    for (int r = 0; r < 4; r++) {
      int e = order[r];
      String engine = e == 0 ? "pg" : "neo";
      long[] lat = new long[n / stride];
      Object[] answers = new Object[n / stride];
      long start = System.nanoTime();
      for (int i = 0; i < n; i += stride) {
        long begin = System.nanoTime();
        answers[i / stride] = request(a[e], type, jobs, W + i);
        lat[i / stride] = System.nanoTime() - begin;
      }
      long stop = System.nanoTime();
      Arrays.sort(lat);
      int rows = 0, bytes = 0, bad = 0;
      for (int i = 0; i < answers.length; i++) {
        Object v = answers[i];
        if (v instanceof Link[] arr) {
          Arrays.sort(arr, Comparator.comparingLong(b -> b.id2));
          rows += arr.length;
          for (var m : arr) bytes += m.data.length;
        } else if (v instanceof Node node) {
          rows++;
          bytes += node.data.length;
          if (node.id != jobs[W + i].s)
            bad++;
        } else if (v instanceof Node[] arr) {
          rows += arr.length;
          for (var m : arr) bytes += m.data.length;
          Node[] oracle = new Node[32];
          for (int j = 0; j < 32; j++) oracle[j] = (Node) refs[0][i * 32 + j];
          Arrays.sort(oracle, Comparator.comparingLong(b -> b.id));
          if (!Arrays.equals(arr, oracle))
            bad++;
        } else if (v != null)
          rows++;
        if (r > 0 && !Objects.deepEquals(refs[type][i], v))
          bad++;
      }
      if (r == 0)
        refs[type] = answers;
      wr.printf(Locale.ROOT, "%s,%s,%d,%d,%d,%d,%d,%.3f,%.3f,%d,%d,%d,%d%n", labels[type], engine,
          r + 1, lat.length, n, rows, bytes, (stop - start) / 1e6, n * 1e9 / (stop - start),
          pct(lat, .5), pct(lat, .95), pct(lat, .99), bad);
      wr.flush();
      if (bad > 0 || type == 0 && rows != n)
        throw new Exception("data divergence " + labels[type] + " " + bad + " rows " + rows);
    }
  }
  public static void main(String[] args) throws Exception {
    org.apache.log4j.BasicConfigurator.configure();
    org.apache.log4j.Logger.getRootLogger().setLevel(org.apache.log4j.Level.ERROR);
    var nodes = make("getnode", W + N);
    var edges = make("getlink", W + N);
    try (var tw = new PrintWriter("raw/cross-keys.tsv")) {
      for (int i = 0; i < W + N; i++)
        tw.println(i + "\t" + nodes[i].s + "\t" + edges[i].s + "\t" + edges[i].t + "\t"
            + Arrays.toString(edges[i].targets));
    }
    try (var pg = new Db("pg", "lb"); var neo = new Db("neo", "lb");
        var wr = new PrintWriter("raw/cross.csv")) {
      var a = new LinkAdapter[] {new LinkAdapter(pg), new LinkAdapter(neo)};
      Object[][] refs = new Object[4][];
      wr.println("profile,engine,order,requests,items,rows,decoded_bytes,elapsed_ms,items_s,p50us,"
                 + "p95us,p99us,mismatches");
      try {
        request(a[0], 2, nodes, 0);
      } catch (Exception ex) {
        tiny = "MATCH (n:LBCounter {sid:1}) RETURN n.sid";
      }
      System.out.println("control: " + tiny);
      run(a, nodes, 0, wr, refs);
      run(a, edges, 1, wr, refs);
      run(a, nodes, 2, wr, refs);
      run(a, nodes, 3, wr, refs);
      System.out.println("checks completed");
    } finally {
      Db.end();
    }
  }
}
