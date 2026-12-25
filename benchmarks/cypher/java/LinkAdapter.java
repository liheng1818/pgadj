import static java.util.Map.of;

import com.facebook.LinkBench.*;
import java.util.*;
class LinkAdapter extends MemoryLinkStore {
  final Db db;
  final HashSet<Long> mutatedNodes = new HashSet<>();
  record Edge(long s, int t, long b) {}
  final HashSet<Edge> mutatedEdges = new HashSet<>();
  boolean track = false;
  void journal(java.io.PrintWriter pw) {
    for (var n : mutatedNodes) pw.println(n);
    for (var e : mutatedEdges) pw.println(e.s() + " " + e.t() + " " + e.b());
  }
  static String[] names = {"getnode", "addnode", "updatenode", "deletenode", "getlink",
      "getlinklist", "countlink", "addlink", "updatelink", "deletelink"};
  int op, rows, bytes;
  long started;
  LinkAdapter(Db db) {
    this.db = db;
  }
  static final String it = "bigint", nodecols = "bigint,bigint,bigint,bigint,text",
                      relcols = "bigint,bigint,bigint,bigint,bigint,bigint,text";
  static String ty(long t) {
    return "LB" + (t - DEFAULT_LINK_TYPE);
  }
  static String enc(byte[] b) {
    return Base64.getEncoder().encodeToString(b);
  }
  static byte[] dec(Object b) {
    return Base64.getDecoder().decode((String) b);
  }
  static long z(Object v) {
    return ((Number) v).longValue();
  }
  void start(int i) {
    op = i;
    rows = 0;
    bytes = 0;
    started = System.nanoTime();
  }
  List<Object[]> q(String query, String format, Map<String, Object> pars) throws Exception {
    List<Object[]> r = db.run(query, format, pars);
    rows = r.size();
    return r;
  }
  public Node getNode(String dbid, int type, long id) throws Exception {
    start(0);
    var r =
        q("MATCH (n:LBObject {oid:$id}) WHERE n.kind=$kind RETURN n.oid,n.kind,n.ver,n.ts,n.data64",
            nodecols, of("id", id, "kind", type));
    if (r.isEmpty())
      return null;
    var a = r.get(0);
    byte[] b = dec(a[4]);
    bytes = b.length;
    return new Node(z(a[0]), (int) z(a[1]), z(a[2]), (int) z(a[3]), b);
  }
  public long addNode(String dbid, Node n) throws Exception {
    start(1);
    var r = q("MATCH (s:LBCounter {sid:1}) SET s.lastId=s.lastId+1 WITH s.lastId AS nextId CREATE "
              + "(n:LBObject {oid:nextId,kind:$kind,ver:$ver,ts:$ts,data64:$x}) RETURN n.oid",
        it, of("kind", n.type, "ver", n.version, "ts", n.time, "x", enc(n.data)));
    long key = z(r.getFirst()[0]);
    if (track)
      mutatedNodes.add(key);
    return key;
  }
  public boolean updateNode(String dbid, Node n) throws Exception {
    start(2);
    if (track)
      mutatedNodes.add(n.id);
    return !q("MATCH (n:LBObject {oid:$id}) WHERE n.kind=$kind SET n.ver=$ver,n.ts=$ts,n.data64=$x "
              + "RETURN n.oid",
        it, of("id", n.id, "kind", n.type, "ver", n.version, "ts", n.time, "x", enc(n.data)))
                .isEmpty();
  }
  public boolean deleteNode(String dbid, int type, long id) throws Exception {
    start(3);
    if (track)
      mutatedNodes.add(id);
    return !q(
        "MATCH (n:LBObject {oid:$id}) WHERE n.kind=$kind WITH n,n.oid AS old DELETE n RETURN old",
        it, of("id", id, "kind", type))
                .isEmpty();
  }
  static final String proj = " RETURN a.kid AS src, $t AS k, b.kid AS dst, r.vis AS vis, r.ver AS "
                             + "ver, r.ts AS ts,r.data64 AS data64";
  Link[] links(List<Object[]> r) {
    Link[] result = new Link[r.size()];
    int i = 0;
    for (var a : r) {
      byte[] b = dec(a[6]);
      bytes += b.length;
      result[i++] = new Link(z(a[0]), z(a[1]), z(a[2]), (byte) z(a[3]), b, (int) z(a[4]), z(a[5]));
    }
    return result;
  }
  String base(long t) {
    return "MATCH (a:LBKey {kid:$s})-[r:" + ty(t) + "]->(b:LBKey) ";
  }
  public Link[] multigetLinks(String dbid, long s, long t, long[] targets) throws Exception {
    start(4);
    return links(q(base(t) + "WHERE b.kid IN $ids" + proj, relcols,
        of("s", s, "t", t, "ids", Arrays.stream(targets).boxed().toList())));
  }
  public Link getLink(String d, long s, long t, long u) throws Exception {
    Link[] ls = multigetLinks(d, s, t, new long[] {u});
    return ls.length == 0 ? null : ls[0];
  }
  public Link[] getLinkList(String dbid, long s, long t) throws Exception {
    return getLinkList(dbid, s, t, 0, Long.MAX_VALUE, 0, getRangeLimit());
  }
  public Link[] getLinkList(String dbid, long s, long t, long lo, long hi, int skip, int lim)
      throws Exception {
    start(5);
    return links(q(base(t) + "WHERE r.vis=1 AND r.ts >= $lo AND r.ts <= $hi" + proj
            + " ORDER BY ts DESC,dst ASC SKIP " + skip + " LIMIT " + lim,
        relcols, of("s", s, "t", t, "lo", lo, "hi", hi)));
  }
  public long countLinks(String d, long s, long t) throws Exception {
    start(6);
    return z(q(base(t) + "WHERE r.vis=1 RETURN count(r)", it, of("s", s)).getFirst()[0]);
  }
  public boolean addLink(String d, Link l, boolean inv) throws Exception {
    start(7);
    if (track)
      mutatedEdges.add(new Edge(l.id1, (int) (l.link_type - DEFAULT_LINK_TYPE), l.id2));
    var r = q("MATCH (a:LBKey {kid:$s}) MERGE (b:LBKey {kid:$b}) MERGE (a)-[r:" + ty(l.link_type)
            + "]->(b) SET r.ts=$ts,r.vis=$vis,r.ver=$ver,r.data64=$x RETURN r.vis",
        it,
        of("s", l.id1, "b", l.id2, "ts", l.time, "vis", (long) l.visibility, "ver", l.version, "x",
            enc(l.data)));
    if (r.size() != 1 || z(r.get(0)[0]) != l.visibility)
      throw new IllegalStateException("unexpected upsert " + r.size() + " " + l);
    return true;
  }
  public boolean updateLink(String d, Link l, boolean inv) throws Exception {
    boolean ok = addLink(d, l, inv);
    op = 8;
    return ok;
  }
  public boolean deleteLink(String d, long s, long t, long b, boolean no, boolean expunge)
      throws Exception {
    start(9);
    if (track)
      mutatedEdges.add(new Edge(s, (int) (t - DEFAULT_LINK_TYPE), b));
    return !q("MATCH (a:LBKey {kid:$s})-[r:" + ty(t) + "]->(b:LBKey {kid:$b}) "
            + (expunge ? "WITH r,r.ts AS old DELETE r RETURN old" : "SET r.vis=0 RETURN r.vis"),
        it, of("s", s, "b", b))
                .isEmpty();
  }
}
