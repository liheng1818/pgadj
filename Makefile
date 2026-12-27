# PGXS builds and installs the native extension only. The historical
# PL/Python frontend is kept in the checkout for old benchmark replays.
EXTENSION = pgadj
MODULE_big = pgadj
CYPHER_OBJS = src/cypher/point.o src/cypher/age_scope.o src/cypher/binder.o src/cypher/frontend.o src/cypher/cypher_keywords.o src/cypher/cypher_parser.o src/cypher/generated/ag_scanner.o src/cypher/generated/cypher_gram.o
OBJS = $(CYPHER_OBJS) src/storage/page.o src/storage/node.o src/storage/pool.o src/storage/rxd.o src/storage/dense.o src/storage/scan.o src/storage/store.o src/access/binding.o src/access/candidate.o src/access/reach.o src/access/expand.o src/access/program.o
DATA = sql/pgadj--0.9.0.sql
PG_CPPFLAGS = -I$(srcdir)/include
PG_CPPFLAGS += -I$(srcdir)/src/cypher/include -I$(srcdir)/src/cypher/generated -I$(srcdir)/src/cypher/generated/parser
PG_CONFIG ?= pg_config
PGXS := $(shell $(PG_CONFIG) --pgxs)
include $(PGXS)

src/storage/scan.o src/storage/scan.bc: src/storage/expand.inc include/expand.h src/storage/reach.inc src/storage/multi.inc src/storage/reduce.inc include/reach.h

$(CYPHER_OBJS): override CFLAGS += -fvisibility=hidden
$(CYPHER_OBJS) $(CYPHER_OBJS:.o=.bc): $(wildcard src/cypher/include/*/*.h) src/cypher/generated/parser/cypher_gram_def.h src/cypher/names.inc src/cypher/include/binder.h
.PHONY: cypher-regen
cypher-regen:
	bash src/cypher/regenerate.sh

src/cypher/point.o src/cypher/point.bc: src/cypher/expand.inc src/cypher/hop_bounds.h include/expand.h
src/access/expand.o src/access/expand.bc: include/expand.h

src/storage/scan.o src/storage/scan.bc: src/storage/program.inc src/storage/range.inc include/program.h
src/access/program.o src/access/program.bc src/cypher/point.o src/cypher/point.bc: include/program.h
src/cypher/point.o src/cypher/point.bc: $(wildcard src/cypher/gx_*.inc)

src/storage/dense.o src/storage/dense.bc: src/storage/dense_edit.inc
src/storage/pool.o src/storage/pool.bc: src/storage/reuse.inc src/storage/rxd_stats.inc src/storage/rxd_shared.inc src/storage/rxd_manager.inc
src/storage/node.o src/storage/node.bc: src/storage/version.inc src/storage/mutation.inc src/storage/locator.inc src/storage/refresh.inc
$(OBJS) $(OBJS:.o=.bc): include/graph.h include/rxd.h
