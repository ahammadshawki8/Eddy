#!/bin/sh
# Build Eddy for the Raspberry Pi 4 and copy it to the Pi over SSH.
#   sh qnx/deploy.sh <user>@<pi-ip>
# Then on the Pi:  cd eddy && su -c "sh eddy-start.sh sim"   (or without "sim" on real hardware)
set -e
[ -n "$1" ] || { echo "usage: sh qnx/deploy.sh <user>@<pi-ip>"; exit 2; }
( . qnx/env.sh >/dev/null && make -C qnx ARCH=aarch64le >/dev/null )
FILES=""
for f in build/qnx-aarch64le/*; do
    case "$(basename "$f")" in *.o|*.sym) continue ;; esac
    FILES="$FILES $f"
done
FILES="$FILES qnx/startup/eddy-start.sh qnx/scripts/t1_check.sh"
# QNX HAM from the SDP (the quick start image may not include it)
T="${QNX_BASE:-$HOME/qnx800}/target/qnx/aarch64le"
for f in "$T/usr/sbin/ham" "$T/usr/sbin/hamctrl" "$T/usr/lib/libham.so.2"; do [ -f "$f" ] && FILES="$FILES $f"; done
ssh "$1" "mkdir -p eddy"
# shellcheck disable=SC2086
scp $FILES "$1":eddy/
echo "deployed to $1:eddy/ ($(echo $FILES | wc -w) files)"
echo "next, on the Pi:  cd eddy && su -c 'sh t1_check.sh' && su -c 'sh eddy-start.sh sim'   (HAM: sh eddy-start.sh ham sim)"
