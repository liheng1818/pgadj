// libpq transport for the upstream mgbench C++ client's worker.
// PostgreSQL pgadj requires constant graph and query arguments at plan time.
// Quote them with libpq, bind all workload parameters separately.
#pragma once

#include <libpq-fe.h>

#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace pgadj {

inline std::string setting(const char *name, const char *fallback) {
  const auto *value = std::getenv(name);
  return value && *value ? value : fallback;
}

// pgadj.cypher returns SETOF record. Even a write without RETURN needs
// one placeholder column. The benchmark operator supplies the row signature.
inline std::string statement(const std::string &types) {
  std::string sql = ",$1::jsonb) AS r(";
  std::istringstream input(types);
  std::size_t n = 0;
  for (std::string type; std::getline(input, type, ','); ++n) {
    bool known = false;
    for (auto base : {"bigint", "integer", "smallint", "boolean", "real", "double precision", "numeric",
                      "text", "varchar", "date", "timestamp", "timestamptz", "jsonb", "pgadj.vertex", "pgadj.edge"}) {
      if (type == base || type == std::string(base) + "[]") known = true;
    }
    if (!known) throw std::invalid_argument("Unsupported PGADJ_TYPES entry: " + type);
    if (n) sql += ',';
    sql += "c" + std::to_string(n) + " " + type;
  }
  if (!n || types.back() == ',') throw std::invalid_argument("Empty PGADJ_TYPES entry");
  return sql + ")";
}

class Session {
  using Connection = std::unique_ptr<PGconn, decltype(&PQfinish)>;
  using Result = std::unique_ptr<PGresult, decltype(&PQclear)>;
  const std::string graph_ = setting("PGADJ_GRAPH", "lb");
  const std::string suffix_ = statement(setting("PGADJ_TYPES", "bigint"));
  Connection db_{nullptr, PQfinish};

  std::string sql_, last_query_;

  std::string literal(const std::string &s) {
    if (s.find('\0') != std::string::npos) throw std::invalid_argument("NUL in Cypher");
    std::unique_ptr<char, decltype(&PQfreemem)> value{PQescapeLiteral(db_.get(), s.data(), s.size()), PQfreemem};
    if (!value) throw std::runtime_error(PQerrorMessage(db_.get()));
    return value.get();
  }

 public:
  Session() {
    const char *keys[] = {"host", "port", "dbname", "user", "password", "connect_timeout", nullptr};
    const char *vals[] = {std::getenv("PGHOST"), std::getenv("PGPORT"), std::getenv("PGDATABASE"),
                          std::getenv("PGUSER"), std::getenv("PGPASSWORD"), "10", nullptr};
    if (!vals[0] || !*vals[0] || !vals[1] || !*vals[1] || !vals[2] || !*vals[2])
      throw std::invalid_argument("Set PGHOST, PGPORT and PGDATABASE for the preloaded graph");
    db_.reset(PQconnectdbParams(keys, vals, 0));
    if (!db_) throw std::runtime_error("libpq connection allocation failed");
    if (PQstatus(db_.get()) != CONNECTION_OK) throw std::runtime_error(PQerrorMessage(db_.get()));
    // Register the optional openGauss plan provider before the first plan.
    if (setting("PGADJ_GRAPH_PLAN", "0") == "1") {
      Result init{PQexec(db_.get(), "SELECT pgadj_p0.enable_graph_expand()"), PQclear};
      if (!init || PQresultStatus(init.get()) != PGRES_TUPLES_OK)
        throw std::runtime_error(PQerrorMessage(db_.get()));
    }
  }

  // Materialize the same scalar rows for normal runs and --validation.
  // Never repeat a failed transaction with an unknown commit outcome.
  template <class QueryData>
  QueryData execute(const std::string &cypher, const std::string &json) {
    if (sql_.empty() || last_query_ != cypher) {
      sql_ = "SELECT * FROM pgadj.cypher(" + literal(graph_) + "," + literal(cypher) + suffix_;
      last_query_ = cypher;
    }
    const char *params[] = {json.c_str()};
    Result res{PQexecParams(db_.get(), sql_.c_str(), 1, nullptr, params, nullptr, nullptr, 0), PQclear};
    if (!res || PQresultStatus(res.get()) != PGRES_TUPLES_OK)
      throw std::runtime_error(res ? PQresultErrorMessage(res.get()) : PQerrorMessage(db_.get()));
    QueryData data;
    auto *r = res.get();
    const int cols = PQnfields(r);
    data.records.resize(PQntuples(r));
    for (int i = 0; i < PQntuples(r); ++i) {
      auto &row = data.records[i];
      row.reserve(cols);
      for (int j = 0; j < cols; ++j) {
        if (PQgetisnull(r, i, j)) {
          row.emplace_back();
          continue;
        }
        const char *s = PQgetvalue(r, i, j);
        switch (PQftype(r, j)) {
          case 16: row.emplace_back(*s == 't'); break;  // boolean
          case 20: case 21: case 23: {                  // int8, int2, int4
            std::int64_t value{};
            const auto *end = s + PQgetlength(r, i, j);
            auto parsed = std::from_chars(s, end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end) throw std::runtime_error("Invalid integer");
            row.emplace_back(value);
            break;
          }
          case 700: case 701: row.emplace_back(std::stod(s)); break;
          default: row.emplace_back(std::string(s, PQgetlength(r, i, j)));
        }
      }
    }
    return data;
  }
};

}  // namespace pgadj
