#!/bin/sh
# Build a QNX 8 x86_64 VM image containing Eddy, boot it under QEMU and print
# the serial console (unit tests + a simulated occlusion run on QNX).
# Needs: QNX SDP 8.0 at ~/qnx800, QEMU for Windows. Run from the repo root in Git Bash.
set -e
ROOT=$(pwd -W 2>/dev/null || pwd)
VM=build/vmq
mkdir -p "$VM"
( . qnx/env.sh >/dev/null && make -C qnx ARCH=x86_64 >/dev/null )
SDPENV="$(cygpath -w "$HOME/qnx800/qnxsdp-env.bat")"
VMW="$(cygpath -w "$ROOT/$VM")"
# first call creates local/snippets, second call includes Eddy
cmd //c "call $SDPENV >nul && cd /d $VMW && mkqnximage --type=qemu --ssh-ident=none --noprompt --build" >/dev/null
cp qnx/vm/system_files.custom "$VM/local/snippets/system_files.custom"
grep -q run_on_boot "$VM/local/snippets/post_start.custom" || \
  printf '\nsh /system/eddy/run_on_boot.sh\n' >> "$VM/local/snippets/post_start.custom"
cmd //c "call $SDPENV >nul && cd /d $VMW && mkqnximage --type=qemu --ssh-ident=none --noprompt --build" >/dev/null
cd "$VM"
rm -f qemu.out
# Software CPU (tcg): QEMU's Hyper-V mode (whpx) hangs this image on Windows.
"/c/Program Files/qemu/qemu-system-x86_64.exe" -accel tcg -cpu max -smp 1 -m 1024 \
  -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 -kernel output/ifs.bin \
  -serial file:qemu.out -display none -monitor none &
QPID=$!
i=0; until grep -q EDDY_DONE qemu.out 2>/dev/null || [ $i -ge 150 ]; do sleep 2; i=$((i+1)); done
kill $QPID 2>/dev/null || true
sed -n '/=== EDDY ON QNX/,/EDDY_DONE/p' qemu.out
grep -q "EDDY_TESTS: ALL PASS" qemu.out
