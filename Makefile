# Host build and tests (MSYS2 gcc on Windows, or any gcc/clang).
CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Werror -O2 -D_USE_MATH_DEFINES
LDLIBS  ?= -lm
EXE     ?= .exe

CORE_SRC := $(wildcard src/core/*.c)
TESTS    := $(patsubst tests/%.c,build/%$(EXE),$(wildcard tests/test_*.c))

.PHONY: all test clean hostsim

all: $(TESTS) build/hostsim$(EXE)

build:
	mkdir -p build

build/test_%$(EXE): tests/test_%.c $(CORE_SRC) tests/unit.h $(wildcard src/core/*.h) | build
	$(CC) $(CFLAGS) -o $@ $< $(CORE_SRC) $(LDLIBS)

build/hostsim$(EXE): src/hostsim/hostsim.c $(CORE_SRC) $(wildcard src/core/*.h) | build
	$(CC) $(CFLAGS) -pthread -o $@ src/hostsim/hostsim.c $(CORE_SRC) $(LDLIBS)

hostsim: build/hostsim$(EXE)

test: $(TESTS)
	@fail=0; for t in $(TESTS); do echo "== $$t"; ./$$t || fail=1; done; \
	if [ $$fail -eq 0 ]; then echo "ALL PASS"; else echo "SOME TESTS FAILED"; exit 1; fi

clean:
	rm -rf build
