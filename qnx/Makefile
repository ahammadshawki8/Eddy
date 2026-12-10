# QNX 8 builds. From the repo root, after `. qnx/env.sh` (Git Bash / Linux)
# or qnxsdp-env.bat (cmd):
#   make -C qnx                # Raspberry Pi 4 (aarch64le)
#   make -C qnx ARCH=x86_64    # QEMU / VMware virtual target
# Outputs go to build/qnx-<arch>/: hxbench, eddysim (simulator process) and
# the core unit tests (test_*), all built with the same -Werror as the host.
ARCH    ?= aarch64le
QCC     ?= qcc
CFLAGS  ?= -V gcc_nto$(ARCH) -std=gnu11 -O2 -Wall -Wextra -Werror
OUT     := ../build/qnx-$(ARCH)
CORE    := ../src/core
CORE_SRC := $(wildcard $(CORE)/*.c)
CORE_H   := $(wildcard $(CORE)/*.h)
TESTS    := $(patsubst ../tests/%.c,$(OUT)/%,$(filter-out ../tests/test_supervisor.c,$(wildcard ../tests/test_*.c)))

.PHONY: all clean tests
all: $(OUT)/hxbench $(OUT)/eddysim $(TESTS)
tests: $(TESTS)

$(OUT):
	mkdir -p $(OUT)

$(OUT)/hxbench: ../src/qnx/hxbench.c ../src/qnx/gpio_bcm2711.c $(CORE)/hx710b.c | $(OUT)
	$(QCC) $(CFLAGS) -o $@ $^ -lm

$(OUT)/eddysim: ../src/hostsim/hostsim.c $(CORE_SRC) $(CORE_H) | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/hostsim/hostsim.c $(CORE_SRC) -lm

$(OUT)/test_%: ../tests/test_%.c $(CORE_SRC) $(CORE_H) ../tests/unit.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ $< $(CORE_SRC) -lm

clean:
	rm -rf $(OUT)
