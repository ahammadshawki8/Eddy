# QNX 8 builds. Run from the repo root after sourcing the SDP environment
# (qnxsdp-env.bat on Windows, qnxsdp-env.sh on Linux):
#   make -C qnx            # Raspberry Pi 4 (aarch64le)
#   make -C qnx ARCH=x86_64  # QEMU / VMware virtual target
ARCH    ?= aarch64le
QCC     ?= qcc
CFLAGS  ?= -V gcc_nto$(ARCH) -std=gnu11 -O2 -Wall -Wextra
OUT     := ../build/qnx-$(ARCH)
CORE    := ../src/core

.PHONY: all clean
all: $(OUT)/hxbench

$(OUT):
	mkdir -p $(OUT)

$(OUT)/hxbench: ../src/qnx/hxbench.c ../src/qnx/gpio_bcm2711.c $(CORE)/hx710b.c | $(OUT)
	$(QCC) $(CFLAGS) -o $@ $^ -lm

clean:
	rm -rf $(OUT)
