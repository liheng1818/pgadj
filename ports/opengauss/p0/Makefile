# Build with the headers of the *target* 7.0.0 server.
CXX ?= g++
inc := $(GAUSSHOME)/include/postgresql/server
lib := $(GAUSSHOME)/lib/postgresql
CPPFLAGS += -I$(inc) -I$(inc)/port -I$(inc)/port/linux -I$(inc)/libpq -I$(inc)/knl -I$(GAUSSHOME)/include
CXXFLAGS ?= -O2 -g
.PHONY: all install clean check-env
all: pgadj_p0.so
check-env:
	@test -n "$(GAUSSHOME)" && test -f "$(inc)/postgres.h" || { echo "Set GAUSSHOME to the openGauss 7.0.0 installation"; exit 1; }
	@grep 'DEF_GS_VERSION' "$(inc)/pg_config.h" | grep -qi 'opengauss.*7\.0\.0 ' || { echo "Requires openGauss 7.0.0 headers"; exit 1; }
	@test -f "$(oginc)/access/ustore/knl_utuple.h" || { echo "Set OG_SRC to matching openGauss 7.0.0 server sources"; exit 1; }
	@nm -D "$(GAUSSHOME)/bin/gaussdb" | grep -q "spq_do_query" || { echo "Requires the SPQ-enabled 7.0.0 ABI"; exit 1; }
.DELETE_ON_ERROR:
define check-native-symbols
	@symbols=$$(nm -DC --undefined-only "$@") || exit 1; \
	if printf '%s\n' "$$symbols" | grep -E 'SPI_|raw_parser|plpgsql_'; then exit 1; fi
endef
pgadj_p0.so: Makefile $(wildcard engine/*.h) p0.cpp host.cpp og7.h dense.h cursor.h properties.h read.h plan.h write.h gateway.h $(wildcard match*.h) scanner.o grammar.o keywords.o parser.o runtime.o bind.o | check-env
	$(CXX) $(CPPFLAGS) $(planflags) $(CXXFLAGS) -std=c++11 -Wno-write-strings -fPIC -shared -o $@ p0.cpp host.cpp $(grammar)
	$(check-native-symbols)
install: pgadj_p0.so
	install -m 755 $< "$(DESTDIR)$(lib)/pgadj_p0.so.new"
	mv -f "$(DESTDIR)$(lib)/pgadj_p0.so.new" "$(DESTDIR)$(lib)/pgadj_p0.so"
clean:
	rm -f pgadj_p12.so pgadj_p0.so pgadj_p0_plan.so graph_plan.o $(grammar)

# The graph grammar is the same as the PostgreSQL extension's. PG18 headers
# describe private parse trees only; no PostgreSQL libraries are linked.
pgsrc := ../../../src/cypher
PG18_INCLUDEDIR ?= $(shell pg_config --includedir-server 2>/dev/null)
pgflags := -I$(pgsrc)/include -I$(pgsrc)/generated -I$(pgsrc)/generated/parser -I$(pgsrc) -I$(PG18_INCLUDEDIR)
grammar := scanner.o grammar.o keywords.o parser.o runtime.o bind.o
scanner.o: $(pgsrc)/generated/ag_scanner.c
grammar.o: $(pgsrc)/generated/cypher_gram.c
keywords.o: $(pgsrc)/cypher_keywords.c
parser.o: $(pgsrc)/cypher_parser.c
runtime.o: runtime.c
bind.o: bind.c plan.h labels.h match.h match_bind.inc match_opt.inc $(pgsrc)/hop_bounds.h
$(grammar): $(wildcard $(pgsrc)/include/*/*.h $(pgsrc)/generated/parser/*.h) $(pgsrc)/names.inc
	@grep -q '^#define PG_VERSION_NUM 18' "$(PG18_INCLUDEDIR)/pg_config.h" || { echo "Set PG18_INCLUDEDIR to PostgreSQL 18 server headers"; exit 1; }
	$(CC) $(pgflags) -std=gnu11 -DYYREALLOC=repalloc -O2 -fPIC -fvisibility=hidden -c $(filter %.c,$^) -o $@

# P1-0 is opt-in. Lite ships pg_config.h but omits the planner headers.
# Use the source tree for the same server build, never PG18 executor headers.
oginc := $(OG_SRC)/src/include
# SPQ shifts NodeTag and several executor layouts, even in 7.0.0 Lite.
planflags := -DPGXC -DUSE_SPQ $(OG_PLAN_INCLUDES) -I$(oginc) -I$(oginc)/knl -I$(oginc)/libpq -I$(oginc)/port -I$(oginc)/port/linux
.PHONY: plan install-plan
plan: pgadj_p0_plan.so
graph_plan.o: graph_plan.cpp graph_reader.h match_plan.inc match_api.h match.h plan.h | check-env
	@test -f "$(oginc)/executor/node/nodeExtensible.h" || { echo "Set OG_SRC to the matching openGauss 7.0.0 source root"; exit 1; }
	@nm -D "$(GAUSSHOME)/bin/gaussdb" | grep -q "spq_do_query" || { echo "plan requires the SPQ-enabled 7.0.0 server ABI"; exit 1; }
	$(CXX) $(CPPFLAGS) $(planflags) $(CXXFLAGS) -std=c++11 -Wno-write-strings -fPIC -c -o $@ $<
pgadj_p0_plan.so: pgadj_p0.so graph_plan.o
	$(CXX) $(CPPFLAGS) $(planflags) $(CXXFLAGS) -Wno-write-strings -DPGADJ_GRAPH_PLAN -std=c++11 -fPIC -shared -o $@ p0.cpp host.cpp $(grammar) graph_plan.o
	$(check-native-symbols)
install-plan: pgadj_p0_plan.so
	install -m 755 $< "$(DESTDIR)$(lib)/pgadj_p0.so.new"
	mv -f "$(DESTDIR)$(lib)/pgadj_p0.so.new" "$(DESTDIR)$(lib)/pgadj_p0.so"

# Runs from a checkout or an unpacked archive without a server installation.
.PHONY: check-architecture
check-architecture:
	python3 -B tests/check_architecture.py --strict
	python3 -B tests/test_architecture.py

# Standalone, optional native API probes. No PG18 parser, Lite ABI shims or SPI.
.PHONY: probe install-probe
probe: pgadj_p12.so
pgadj_p12.so: engine/dml.h $(wildcard native/*.cpp native/*.h native/*.inc) Makefile | check-env
	$(CXX) $(CPPFLAGS) $(planflags) $(CXXFLAGS) -std=c++11 -Wno-write-strings -fPIC -shared -o $@ native/probe.cpp
	$(check-native-symbols)
install-probe: probe
	install -m 755 pgadj_p12.so "$(DESTDIR)$(lib)/pgadj_p12.so.new"
	mv -f "$(DESTDIR)$(lib)/pgadj_p12.so.new" "$(DESTDIR)$(lib)/pgadj_p12.so"
