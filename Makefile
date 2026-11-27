# TrackNamer host build: unit tests for the pure-C modules.
#   make test      (Windows: mingw32-make test; WSL/macOS/Linux: make test)
# The Mac app itself is built with Retro68 (see tools/*/build.sh).

ifeq ($(origin CC),default)
CC      := gcc
endif
CFLAGS  ?= -std=c99 -O1 -g -Wall -Wextra -Wno-unused-parameter -pedantic
PURE    := src/discid.c src/charset.c src/cddb.c src/cdremote.c src/prefs.c
TESTS   := $(wildcard tests/host/*.c)
EXE     := build/host_tests$(if $(filter Windows_NT,$(OS)),.exe,)

.PHONY: test clean py-test

test: $(EXE) py-test
	$(EXE)

$(EXE): $(PURE) $(TESTS) $(wildcard src/*.h tests/host/*.h)
	@mkdir -p build
	$(CC) $(CFLAGS) -Isrc -Itests/host -DFIXTURES='"tests/fixtures"' -o $@ $(PURE) $(TESTS)

py-test:
	python -m unittest discover -s tools -p "test_*.py"  # fails if no tests ran

clean:
	rm -rf build
