import com.facebook.LinkBench.*;
import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;
import org.HdrHistogram.Histogram;
public class Bench {
  static String engine;
  static final int nodes = Integer.parseInt(System.getenv("LB_NODES"));
  // Repeatable permutation, including data sets whose size is divisible by 49999.
  static long step() {
    long k = 49999;
    while (!java.math.BigInteger.valueOf(k)
            .gcd(java.math.BigInteger.valueOf(nodes))
            .equals(java.math.BigInteger.ONE))
      k++;
    return k;
  }
  static final long stride = step();
  static class Stats {
    Histogram h = new Histogram(600000000, 2);
    long rows, bytes;
    void rec(long us, long r, long b) {
      h.recordValue(us);
      rows += r;
      bytes += b;
    }
    void merge(Stats s) {
      h.add(s.h);
      rows += s.rows;
      bytes += s.bytes;
    }
    long n() {
      return h.getTotalCount();
    }
    long p(double p) {
      return h.getValueAtPercentile(p);
    }
    String values() {
      return n() + "," + rows + "," + bytes + "," + p(50) + "," + p(95) + "," + p(99) + ","
          + h.getMaxValue() + "," + Math.round(h.getMean());
    }
  }
  static class Hist {
    Stats[] a = new Stats[11];
    Hist() {
      for (int i = 0; i < 11; i++) a[i] = new Stats();
    }
    void add(Hist o) {
      for (int i = 0; i < 11; i++) a[i].merge(o.a[i]);
    }
    void record(LinkAdapter l, long duration) {
      a[l.op].rec(duration, l.rows, l.bytes);
      a[10].rec(duration, l.rows, l.bytes);
    }
  }
  static boolean stable(List<Hist> h) {
    int n = h.size();
    if (n < 3)
      return false;
    double x = 0, y = 0;
    long[] p = new long[3];
    for (int i = 0; i < 3; i++) {
      Stats a = h.get(n - 1 - i).a[10];
      double k = a.n();
      if (k < 100)
        return false;
      x += k;
      y += k * k;
      p[i] = a.p(95);
    }
    Arrays.sort(p);
    return Math.sqrt(Math.max(0, 3 * y / x / x - 1)) <= 0.05 && p[2] - p[0] <= .15 * p[1];
  }
  static final java.lang.reflect.Method one;
  static {
    try {
      one = LinkBenchRequest.class.getDeclaredMethod("oneRequest", boolean.class);
      one.setAccessible(true);
    } catch (Exception e) {
      throw new RuntimeException(e);
    }
  }
  static void emit(PrintWriter out, String window, long ms, Hist h) {
    for (int i = 0; i < 11; i++)
      if (h.a[i].n() != 0)
        out.println(window + "," + ms + "," + (i == 10 ? "overall" : LinkAdapter.names[i]) + ","
            + h.a[i].values());
    out.flush();
  }
  static Properties props(String mix) throws Exception {
    Properties p = new Properties();
    for (String f : new String[] {"FBWorkload.properties", "LinkConfigMysql.properties"})
      try (var in = new FileInputStream(System.getenv("LINKBENCH_HOME") + "/config/" + f)) {
        p.load(in);
      }
    p.setProperty("maxid1", Long.toString(nodes + 1L));
    p.setProperty("debuglevel", "ERROR");
    if (!mix.equals("mix"))
      for (String op : LinkAdapter.names) p.setProperty(op, op.equals(mix) ? "100" : "0");
    return p;
  }
  static long reads() {
    long sum = 0;
    for (var ph : ProcessHandle.allProcesses().toList()) {
      try {
        String cmd = Files.readString(Path.of("/proc/" + ph.pid() + "/comm")).strip();
        if (cmd.equals("java") || cmd.startsWith("postgres")) {
          for (String l : Files.readAllLines(Path.of("/proc/" + ph.pid() + "/io")))
            if (l.startsWith("read_bytes:"))
              sum += Long.parseLong(l.split(" ")[1]);
        }
      } catch (Exception ignore) {
      }
    }
    return sum;
  }
  static long epoch;
  static volatile boolean stop;
  static void run(String mix, int threads, String file, Db[] connections, int mode)
      throws Exception {
    int seconds = mode == 1 ? 2 : 10;
    final int cap = mode == 1 ? 2 : 18;
    stop = false;
    AtomicInteger errors = new AtomicInteger();
    AtomicInteger serial = new AtomicInteger();
    CyclicBarrier sync = new CyclicBarrier(threads + 1, () -> epoch = System.nanoTime());
    CyclicBarrier ready = new CyclicBarrier(threads + 1);
    Properties p = props(mix);
    List<Thread> all = new ArrayList<>();
    // One monitor per worker. Closing a window must not race a histogram update.
    Hist[][] samples = new Hist[threads][64];
    LinkAdapter[] ad = new LinkAdapter[threads];
    for (int i = 0; i < threads; i++) {
      var adapter = ad[i] = new LinkAdapter(connections[i]);
      adapter.track = Set.of("mix", "updatelink", "addlink", "deletelink").contains(mix);
      int id = i;
      var req = new LinkBenchRequest(
          adapter, adapter, p, null, null, null, new Random(7021L + id * 113), i, threads);

      Thread t = new Thread(() -> {
        try {
          ready.await();
          sync.await();
          while (!stop) {
            boolean ok;
            if (mix.equals("deletenode")) {
              int key = serial.getAndIncrement();
              if (key >= nodes)
                break;
              ok = adapter.deleteNode("", 2048, 1 + (key * stride + 3181L) % nodes);
            } else
              ok = (boolean) one.invoke(req, false);
            long now = System.nanoTime();
            if (!ok) {
              int ne = errors.incrementAndGet();
              System.out.println("FAILED_OP " + adapter.op + " " + (now - epoch) / 1000000);
              stop = true;
              break;
            }
            synchronized (samples[id]) {
              int w = (int) ((now - epoch) / (1000000000L * seconds));
              if (w >= 64)
                break;
              if (samples[id][w] == null)
                samples[id][w] = new Hist();
              samples[id][w].record(adapter, Math.max(1, (now - adapter.started) / 1000));
            }
          }
        } catch (Throwable e) {
          e.printStackTrace();
          errors.incrementAndGet();
          stop = true;
        }
      });
      t.start();
      all.add(t);
    }
    ready.await();
    long io = reads();
    sync.await();
    System.out.println("BEGIN " + file + " " + System.currentTimeMillis());
    List<Hist> hist = new ArrayList<>();
    List<Double> readRates = new ArrayList<>();
    int passes = 0, first = -1;
    boolean good = false;
    Hist selected = new Hist();
    int selectedCount = 0;
    try (var wr = new PrintWriter(new FileWriter(file + ".csv"))) {
      wr.println("window,ms,op,n,rows,bytes,p50us,p95us,p99us,maxus,meanus");
      for (int w = 0; w < 60; w++) {
        long end = epoch + (w + 1) * 1000000000L * seconds;
        while (!stop && System.nanoTime() < end)
          Thread.sleep(Math.min(100, 1 + Math.max(0, end - System.nanoTime()) / 1000000L));
        long next = reads();
        Hist window = new Hist();
        for (int i = 0; i < threads; i++) synchronized (samples[i]) {
            if (samples[i][w] != null)
              window.add(samples[i][w]);
          }
        hist.add(window);
        var a = window.a[10];
        double readB = Math.max(0, next - io) / (double) Math.max(1, a.n());
        io = next;
        readRates.add(readB);
        boolean ok = stable(hist) && errors.get() == 0;
        if (w >= 2) {
          double r0 = readRates.get(w - 2), r1 = readRates.get(w - 1);
          if (r0 > r1 && r1 > readB && r0 - readB > 1024 && readB < r0 * .8)
            ok = false;
        }
        System.out.println(
            "W " + (w + 1) + " " + a.values() + " stable=" + ok + " readB=" + Math.round(readB));
        emit(wr, "" + (w + 1), seconds * 1000, window);
        if (stop)
          break;
        if (mode == 1) {
          first = 0;
          selected.add(window);
          selectedCount++;
          if (w >= Integer.getInteger("probeWindows", 2) - 1)
            break;
          continue;
        }
        if (serial.get() >= nodes)
          break;
        if (first < 0) {
          passes = ok ? passes + 1 : 0;
          if (passes >= 2 || w + 1 >= cap) {
            first = w + 1;
            good = passes >= 2;
          }
        } else {
          selected.add(window);
          selectedCount++;
          if ((selectedCount >= 6 && selected.a[10].n() >= 5000) || (!good && selectedCount >= 6)
              || selectedCount >= 18)
            break;
        }
      }
      stop = true;
      for (var t : all) t.join();
      if (ad[0].track)
        try (var pw = new PrintWriter(new FileWriter(file + ".changed"))) {
          for (var a : ad) a.journal(pw);
        }
      String status = errors.get() > 0                     ? "ERROR"
          : mode == 1                                      ? "SMOKE"
          : serial.get() >= nodes                          ? "INSUFFICIENT"
          : !good                                          ? "UNSTABLE"
          : selectedCount < 6 || selected.a[10].n() < 5000 ? "INSUFFICIENT"
                                                           : "OK";
      System.out.println("END " + file + " " + status + " warm=" + Math.max(first, 0) * seconds
          + " sample=" + selectedCount * seconds + " errors=" + errors.get() + " "
          + selected.a[10].values());
      emit(wr, status, (long) selectedCount * seconds * 1000, selected);
      if (errors.get() > 0)
        throw new IllegalStateException("adapter errors");
    }
  }
  public static void main(String[] args) throws Exception {
    engine = args[0];
    org.apache.log4j.BasicConfigurator.configure();
    org.apache.log4j.Logger.getRootLogger().setLevel(org.apache.log4j.Level.ERROR);
    int threads = Integer.parseInt(args[1]);
    Db[] ds = new Db[threads];
    try {
      for (int i = 0; i < threads; i++) {
        ds[i] = new Db(engine, "lb");
        ds[i].run("MATCH (a:LBKey {kid:1}) RETURN a.kid", "bigint", Map.of());
      }
      for (String op : args[2].split(","))
        run(op, threads, args[3] + "/" + engine + "-" + op + "-" + threads, ds,
            args.length > 4 ? 1 : 0);
    } finally {
      for (var d : ds)
        if (d != null)
          d.close();
      Db.end();
    }
  }
}
