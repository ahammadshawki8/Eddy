# QNX 8 builds. From the repo root, after `. qnx/env.sh` (Git Bash / Linux)
# or qnxsdp-env.bat (cmd):
#   make -C qnx                # Raspberry Pi 4 (aarch64le)
#   make -C qnx ARCH=x86_64    # QEMU / VMware virtual target
# Outputs go to build/qnx-<arch>/: the Eddy processes, the bench tools (hxbench,
# hxdiag, bench, jog), eddysim and the core unit tests (test_*), all built with
# the same -Werror as the host.
ARCH    ?= aarch64le
QCC     ?= qcc
CFLAGS  ?= -V gcc_nto$(ARCH) -std=gnu11 -O2 -Wall -Wextra -Werror
OUT     := ../build/qnx-$(ARCH)
CORE    := ../src/core
CORE_SRC := $(wildcard $(CORE)/*.c)
CORE_H   := $(wildcard $(CORE)/*.h)
TESTS    := $(patsubst ../tests/%.c,$(OUT)/%,$(filter-out ../tests/test_supervisor.c,$(wildcard ../tests/test_*.c)))

.PHONY: all clean tests procs
PROCS := $(OUT)/simrig $(OUT)/press_rm $(OUT)/doser $(OUT)/guardian $(OUT)/bridge $(OUT)/eddyctl $(OUT)/eddy_super $(OUT)/eddy_ham $(OUT)/clamp $(OUT)/jog $(OUT)/bench $(OUT)/hxdiag
all: $(OUT)/hxbench $(OUT)/eddysim $(TESTS) $(PROCS)
tests: $(TESTS)
procs: $(PROCS)
QC := ../src/qnx/qnx_common.c
GPIO := ../src/qnx/gpio_bcm2711.c

$(OUT):
	mkdir -p $(OUT)

$(OUT)/hxbench: ../src/qnx/hxbench.c ../src/qnx/gpio_bcm2711.c $(CORE)/hx710b.c | $(OUT)
	$(QCC) $(CFLAGS) -o $@ $^ -lm

$(OUT)/eddysim: ../src/hostsim/hostsim.c $(CORE_SRC) $(CORE_H) | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/hostsim/hostsim.c $(CORE_SRC) -lm

$(OUT)/test_%: ../tests/test_%.c $(CORE_SRC) $(CORE_H) ../tests/unit.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ $< $(CORE_SRC) -lm

$(OUT)/simrig: ../src/qnx/simrig_proc.c $(QC) $(CORE)/rig_sim.c ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/simrig_proc.c $(QC) $(CORE)/rig_sim.c -lm

$(OUT)/press_rm: ../src/qnx/press_rm.c $(QC) $(GPIO) $(CORE)/hx710b.c ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/press_rm.c $(QC) $(GPIO) $(CORE)/hx710b.c -lm

$(OUT)/doser: ../src/qnx/doser_proc.c $(QC) $(GPIO) ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/doser_proc.c $(QC) $(GPIO) -lm

$(OUT)/guardian: ../src/qnx/guardian_proc.c $(QC) $(GPIO) $(CORE_SRC) $(CORE_H) ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/guardian_proc.c $(QC) $(GPIO) $(CORE_SRC) -lm

$(OUT)/bridge: ../src/qnx/bridge_proc.c $(QC) ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/bridge_proc.c $(QC) -lsocket

$(OUT)/eddyctl: ../src/qnx/eddyctl.c $(QC) ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/eddyctl.c $(QC)

$(OUT)/eddy_super: ../src/qnx/eddy_super.c $(QC) ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/eddy_super.c $(QC)

$(OUT)/eddy_ham: ../src/qnx/eddy_ham.c $(QC) ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/eddy_ham.c $(QC) -lham

$(OUT)/clamp: ../src/qnx/clamp_proc.c $(CORE)/config.h $(QC) $(GPIO) ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/clamp_proc.c $(QC) $(GPIO)

$(OUT)/jog: ../src/qnx/jog.c $(CORE)/config.h $(GPIO) ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/jog.c $(GPIO) -lm

$(OUT)/bench: ../src/qnx/bench.c $(CORE)/config.h $(GPIO) $(CORE)/hx710b.c ../src/qnx/ipc.h | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/bench.c $(GPIO) $(CORE)/hx710b.c -lm

$(OUT)/hxdiag: ../src/qnx/hxdiag.c $(GPIO) | $(OUT)
	$(QCC) $(CFLAGS) -o $@ ../src/qnx/hxdiag.c $(GPIO)

clean:
	rm -rf $(OUT)
