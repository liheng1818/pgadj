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
pgadj_p0.so: p0.cpp og7.h dense.h cursor.h | check-env
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++11 -fPIC -shared -o $@ p0.cpp
install: pgadj_p0.so
	install -m 755 $< "$(DESTDIR)$(lib)/pgadj_p0.so.new"
	mv -f "$(DESTDIR)$(lib)/pgadj_p0.so.new" "$(DESTDIR)$(lib)/pgadj_p0.so"
clean:
	rm -f pgadj_p0.so
