#!/bin/sh
# Security policy for Eddy, the QNX way:
#   1. gen:    boot a QNX VM with --secpol=open; secpolgenerate records every
#              ability, attach and channel connection while Eddy runs with one
#              type per process (qnx/vm/secpol_workload.sh).
#   2. edit:   qnx/secpol/eddy.secpol = the generated policy minus bridge_t's
#              right to connect to doser_t (only the guardian may drive a pump).
#   3. secure: boot with --secpol=secure and that policy; Eddy must still run,
#              bridge_t -> doser must be refused, guardian_t -> doser allowed.
# Usage (repo root, Git Bash): sh qnx/vm/secpol.sh gen | secure | all
set -e
ROOT=$(pwd -W 2>/dev/null || pwd)
SDPENV="$(cygpath -w "$HOME/qnx800/qnxsdp-env.bat")"
QEMU="/c/Program Files/qemu/qemu-system-x86_64.exe"
( . qnx/env.sh >/dev/null && make -C qnx ARCH=x86_64 >/dev/null )

mk() { # mk <vm dir> <extra mkqnximage options>
    cmd //c "call $SDPENV >nul && cd /d $(cygpath -w "$ROOT/$1") && mkqnximage --type=qemu --ssh-ident=none --noprompt $2 --build" > "$1.mkqnximage.log" 2>&1
}
files() { # files <vm dir>
    { for f in build/qnx-x86_64/*; do n=$(basename "$f"); [ "$n" = hxbench ] && continue
        echo "[uid=0 gid=0 perms=755] eddy/$n=../qnx-x86_64/$n"; done
      echo "[uid=0 gid=0 perms=755] eddy/secpol_workload.sh=../../qnx/vm/secpol_workload.sh"
    } > "$1/local/snippets/system_files.custom"
}
boot() { # boot <vm dir> <marker>
    ( cd "$1"; rm -f qemu.out; "$QEMU" -accel tcg -cpu max -smp 1 -m 1024 \
        -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 -kernel output/ifs.bin \
        -serial file:qemu.out -display none -monitor none & echo $! > qemu.pid )
    i=0; until grep -q "$2" "$1/qemu.out" 2>/dev/null || [ $i -ge 150 ]; do sleep 2; i=$((i+1)); done
    kill "$(cat "$1/qemu.pid")" 2>/dev/null || true
    tr -d '\r' < "$1/qemu.out" > "$1/console.txt"
}

gen() {
    V=build/vmsec; mkdir -p $V
    mk $V "--secpol=open"
    files $V
    cat > $V/local/snippets/post_start.custom <<'EOF'
sh /system/eddy/secpol_workload.sh
echo SECPOL_BEGIN
cat /dev/secpolgenerate/policy
echo SECPOL_END
echo SECPOL_ERRORS_BEGIN
cat /dev/secpolgenerate/errors
echo SECPOL_ERRORS_END
echo SECGEN_DONE
EOF
    mk $V "--secpol=open"
    boot $V SECGEN_DONE
    grep SECTEST $V/console.txt || true
    mkdir -p qnx/secpol
    sed -n '/^SECPOL_BEGIN$/,/^SECPOL_END$/p' $V/console.txt | sed '1d;$d' > qnx/secpol/generated.secpol
    echo "generated policy: $(wc -l < qnx/secpol/generated.secpol) lines -> qnx/secpol/generated.secpol"
    python qnx/vm/secpol_edit.py qnx/secpol/generated.secpol qnx/secpol/eddy.secpol
}

secure() {
    V=build/vmsecure; mkdir -p $V
    POL="$(cygpath -m "$ROOT/qnx/secpol/eddy.secpol")"
    mk $V "--secpol=secure --policy=$POL"
    files $V
    printf 'sh /system/eddy/secpol_workload.sh\necho SECURE_DONE\n' > $V/local/snippets/post_start.custom
    mk $V "--secpol=secure --policy=$POL"
    boot $V SECURE_DONE
    grep -E "SECTEST|Startup complete|error" $V/console.txt | head -20
}

case "$1" in
    gen) gen ;;
    secure) secure ;;
    all) gen; secure ;;
    *) echo "usage: sh qnx/vm/secpol.sh gen | secure | all"; exit 2 ;;
esac
