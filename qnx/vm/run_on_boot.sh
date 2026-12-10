#!/bin/sh
# Runs on the QNX VM at the end of boot (from post_start.custom). Output goes to
# the serial console, which VirtualBox logs to output/console.log on the host.
echo "=== EDDY ON QNX: $(uname -a)"
if [ -e /system/eddy/demo ]; then
    # demo mode: Eddy on the simulated rig under HAM, bridge on TCP 7070, no tests
    ham > /data/ham.log 2>&1 &
    sleep 2
    /system/eddy/eddy_ham -sim -d /system/eddy -j /data/eddy.journal
    sleep 2
    pidin -F "%a %p %P %J %N" | grep -E "ham|simrig|press_rm|doser|guardian|bridge"
    echo "EDDY_DEMO_READY"
    exit 0
fi
fail=0
for t in /system/eddy/test_*; do
    echo "== $t"
    $t || fail=1
done
if [ $fail = 0 ]; then echo "EDDY_TESTS: ALL PASS"; else echo "EDDY_TESTS: SOME FAILED"; fi

echo "=== EDDY SIM: 1 mL/h on channel A, line blocked after 8 s wall (480 s simulated) at 60x"
( echo '{"c":"set_rate","ch":"A","rate":1}'
  echo '{"c":"start","ch":"A"}'
  sleep 8
  echo '{"c":"occlude","ch":"A","on":true}'
  sleep 30 ) | /system/eddy/eddysim --speed 60 --journal /data/eddy.journal > /data/eddysim.log 2>&1 &
sleep 40
slay -f eddysim >/dev/null 2>&1
echo "telemetry lines: $(grep -c '"tel"' /data/eddysim.log)"
grep '"evt"' /data/eddysim.log | head -20
echo "EDDY_DONE"

# Multi-process test (real time, about 5 minutes); skip with: touch /data/skip_procs
[ -x /system/eddy/procs_test.sh ] && [ ! -e /data/skip_procs ] && sh /system/eddy/procs_test.sh
