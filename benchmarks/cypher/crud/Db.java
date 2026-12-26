import com.fasterxml.jackson.databind.ObjectMapper;
import java.sql.*;
import java.util.*;
import java.util.concurrent.TimeUnit;
import org.neo4j.driver.*;
public class Db implements AutoCloseable {
  static final ObjectMapper json = new ObjectMapper();
  static org.neo4j.driver.Driver bolt;
  final String graph;
  final Connection pg;
  final Session neo;
  final int timeout;
  Map<String, PreparedStatement> stmts = new HashMap<>();
  public static synchronized Session sess() {
    if (bolt == null)
      bolt = GraphDatabase.driver(System.getenv("BOLT_URL"), AuthTokens.none(),
          Config.builder()
              .withEventLoopThreads(2)
              .withMaxTransactionRetryTime(0, TimeUnit.SECONDS)
              .build());
    return bolt.session(SessionConfig.forDatabase("neo4j"));
  }
  public Db(String engine, String graph) throws Exception {
    this.graph = graph;
    timeout = graph.startsWith("lb") ? 30 : 120;
    if (engine.equals("pg")) {
      pg = DriverManager.getConnection("jdbc:postgresql://127.0.0.1:" + System.getProperty("dbPort")
              + "/" + (graph.startsWith("lb") ? "lb" : "snb")
              + "?sslmode=disable&prepareThreshold=1&preferQueryMode=extended",
          System.getenv("PGUSER"), "");
      try (var s = pg.createStatement()) {
        s.execute("LOAD 'pgadj'");
        s.execute("SET statement_timeout='" + timeout + "s'");
        s.execute("SET timezone='UTC'");
      }
      neo = null;
    } else {
      if (!engine.equals("neo"))
        throw new Exception(engine);
      pg = null;
      neo = sess();
    }
  }
  public List<Object[]> run(String q, String types, Map<String, Object> pars) throws Exception {
    List<Object[]> out = new ArrayList<>();
    if (pg != null) {
      var st = stmts.get(q + "#" + types);
      if (st == null) {
        String[] cols = types.split(",");
        StringJoiner j = new StringJoiner(",");
        for (int i = 0; i < cols.length; i++) j.add("v" + i + " " + cols[i]);
        st = pg.prepareStatement(
            "SELECT * FROM pgadj.cypher(?::text,?::text,?::jsonb) AS t(" + j + ")");
        st.setString(1, graph);
        st.setString(2, q);
        stmts.put(q + "#" + types, st);
      }
      st.setString(3, json.writeValueAsString(pars));
      try (ResultSet r = st.executeQuery()) {
        int n = r.getMetaData().getColumnCount();
        while (r.next()) {
          Object[] row = new Object[n];
          for (int i = 0; i < n; i++) {
            Object v = r.getObject(i + 1);
            if (v instanceof java.sql.Array ar)
              v = Arrays.asList((Object[]) ar.getArray());
            else if (v instanceof org.postgresql.util.PGobject ob)
              v = json.readValue(ob.getValue(), Object.class);
            row[i] = v;
          }
          out.add(row);
        }
      }
    } else {
      var r = neo.run(q, pars,
          TransactionConfig.builder().withTimeout(java.time.Duration.ofSeconds(timeout)).build());
      while (r.hasNext()) {
        var rec = r.next();
        Object[] row = new Object[rec.size()];
        for (int i = 0; i < row.length; i++) row[i] = rec.get(i).asObject();
        out.add(row);
      }
      r.consume();
    }
    return out;
  }
  public void close() throws Exception {
    if (pg != null)
      pg.close();
    if (neo != null)
      neo.close();
  }
  public static void end() {
    if (bolt != null) {
      bolt.close();
      bolt = null;
    }
  }
}
