// Map (label, business ID) to dense VIDs from make_snb.py. Keep just one
// 64-bit ID per vertex, including at SF100. Write both engines from one
// traversal.
#include <zlib.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
using ID = long long;
static vector<ID> ids[9];
static ID start[9]{};
static const char* types[] = {"",
                              "KNOWS",
                              "HAS_CREATOR",
                              "REPLY_OF",
                              "IS_LOCATED_IN",
                              "CONTAINER_OF",
                              "HAS_MODERATOR",
                              "HAS_MEMBER",
                              "LIKES",
                              "HAS_TAG",
                              "HAS_INTEREST",
                              "STUDY_AT",
                              "WORK_AT",
                              "IS_PART_OF",
                              "IS_LOCATED_IN",
                              "HAS_TYPE",
                              "IS_SUBCLASS_OF"};
static char buf[1024 * 1024];
static char* field[128];
static int split(int limit = 128) {
  int n = 1;
  field[0] = buf;
  for (char* p = buf; *p; p++) {
    if (*p == '|') {
      *p = 0;
      if (n == limit) {
        if (limit < 128) break;
        throw runtime_error("too many columns");
      }
      field[n++] = p + 1;
    } else if (*p == '\n' || *p == '\r') {
      *p = 0;
      break;
    }
  }
  return n;
}
static ID number(const char* s) {
  ID n = 0;
  auto end = s + strlen(s);
  auto r = from_chars(s, end, n);
  if (r.ec != errc{} || r.ptr != end)
    throw runtime_error(string("bad integer: ") + s);
  return n;
}
static ID when(const char* s) {
  if (strlen(s) < 19) throw runtime_error("expected UTC timestamp");
  tm t = {};
  char* p = strptime(s, "%Y-%m-%dT%H:%M:%S", &t);
  if (!p) throw runtime_error(string("bad timestamp: ") + s);
  int ms = 0;
  if (*p == '.') {
    p++;
    for (int i = 0; i < 3; i++) {
      ms *= 10;
      if (*p >= '0' && *p <= '9') ms += *p++ - '0';
    }
  }
  return timegm(&t) * 1000LL + ms;
}
static ID vid(int label, const char* raw) {
  auto& v = ids[label];
  ID id = number(raw);
  auto it = lower_bound(v.begin(), v.end(), id);
  if (it == v.end() || *it != id)
    throw runtime_error(string("unknown vertex ") + raw);
  return start[label] + (it - v.begin());
}
struct Rel {
  int slot, type, u, i, v, j, prop, isDate;
};
int main() try {
  auto f = fopen("work/sf/v.csv", "r");
  if (!f) throw runtime_error("missing vertex file");
  ID vertices = 0;
  while (fgets(buf, sizeof(buf), f)) {
    if (split(4) != 4 || number(field[0]) != ++vertices)
      throw runtime_error("non-contiguous vid");
    ID label = number(field[2]), key = number(field[3]);
    if (label < 1 || label > 8) throw runtime_error("unknown label");
    auto& v = ids[label];
    if (v.empty()) start[label] = vertices;
    if ((!v.empty() && v.back() >= key) ||
        vertices != start[label] + (ID)v.size())
      throw runtime_error("duplicate or unsorted vertex");
    v.push_back(key);
  }
  if (ferror(f) || !vertices) throw runtime_error("cannot read vertices");
  fclose(f);
  ofstream pg("work/sf/allpg.csv");
  pg.exceptions(ios::failbit | ios::badbit);
  array<ofstream, 23> outs;
  for (int j = 0; j < 23; j++) {
    outs[j].exceptions(ios::badbit | ios::failbit);
    outs[j].open("work/sf/e" + to_string(j) + ".csv");
  }
  string name;
  int n;
  ID total = 0;
  while (cin >> name >> n) {
    vector<Rel> spec(n);
    for (auto& r : spec)
      if (!(cin >> r.slot >> r.type >> r.u >> r.i >> r.v >> r.j >> r.prop >>
            r.isDate))
        throw runtime_error("missing mapping");
    auto z = gzopen(name.c_str(), "rb");
    if (!z || !gzgets(z, buf, sizeof(buf)))
      throw runtime_error("bad input " + name);
    int count = split();
    for (auto& r : spec)
      if (max({r.i, r.j, r.prop}) >= count)
        throw runtime_error("bad header " + name);
    while (gzgets(z, buf, sizeof(buf))) {
      if (split() != count)
        throw runtime_error("unescaped | or truncated row in " + name);
      for (auto& r : spec) {
        if (!*field[r.i] || !*field[r.j]) continue;
        ID s = vid(r.u, field[r.i]), t = vid(r.v, field[r.j]);
        string value;
        if (r.prop >= 0)
          value =
              to_string(r.isDate ? when(field[r.prop]) : number(field[r.prop]));
        outs.at(r.slot) << s << '|' << t << '|' << r.type << '|'
                        << types[r.type] << '|' << value << '\n';
        pg << s << '|' << t << '|' << r.type << '|' << value << '|' << ++total
           << '\n';
      }
    }
    if (!gzeof(z) || gzclose(z) != Z_OK)
      throw runtime_error("corrupt input " + name);
  }
  pg.close();
  for (auto& out : outs) out.close();
  if (!total) throw runtime_error("no edges");
  ofstream counts("work/sf/edges.count");
  counts << total << endl;
  return !counts;
} catch (const exception& e) {
  cerr << "SF edge export failed: " << e.what() << endl;
  return 1;
}
