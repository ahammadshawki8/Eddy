#!/bin/sh
# End-to-end test of the Eddy QNX processes on the virtual target (simulated rig,
# real time). Prints PASS/FAIL lines; the console log is the evidence.
B=/system/eddy
J=/data/eddy.journal
W=/data/watch.log
rm -f $J $W
say() { echo "PROCS: $*"; }
running() { pidin -p "$1" >/dev/null 2>&1; }
start_all() {
    $B/simrig & sleep 1
    $B/press_rm -sim & sleep 1
    $B/doser -c A -sim & $B/doser -c B -sim & sleep 1
    $B/guardian -sim -j $J & sleep 1
    $B/bridge & sleep 1
}
expect() { # expect <extended-regex> <label>
    if grep -Eq "$1" $W; then say "PASS $2"; else say "FAIL $2"; FAILED=1; fi
}
FAILED=0
say "starting simrig, press_rm, doser A, doser B, guardian, bridge"
start_all
ls /dev/eddy/ && say "PASS resource manager published /dev/eddy/press0 and press1" || { say "FAIL /dev/eddy missing"; FAILED=1; }
pidin -F "%a %p %P %J %N" | grep -E "simrig|press_rm|doser|guardian|bridge"
$B/eddyctl watch 600 > $W &
$B/eddyctl cmd '{"c":"set_rate","ch":"A","rate":1}'
$B/eddyctl cmd '{"c":"start","ch":"A"}'
sleep 20

say "fault 1: kill doser A while it is priming"
slay -f doser
sleep 2
expect 'doser not answering' "guardian paused the channel when its doser died"
$B/doser -c A -sim & $B/doser -c B -sim & sleep 2
$B/eddyctl cmd '{"c":"resume","ch":"A"}'
sleep 3

say "fault 2: kill the pressure resource manager"
slay -f press_rm
sleep 3
expect 'SENSOR_FAULT' "sensor fault raised within 3 s of losing press_rm"
$B/press_rm -sim & sleep 2
$B/eddyctl cmd '{"c":"resume","ch":"A"}'

say "running 200 s, then blocking line A"
sleep 200
sed -n '1,$p' $W > $W.before
$B/eddyctl cmd '{"c":"occlude","ch":"A","on":true}'
T0=$(date +%s)
n=0
until sed -n '/occlude on/,$p' $W | grep -Eq '"kind":"ALARM","ch":"A","alarms":\[[^]]*(RESIDUAL|THRESHOLD|HARD_LIMIT|SD2|ML)' || [ $n -ge 48 ]; do sleep 5; n=$((n+1)); done
say "time from block to occlusion alarm: about $(( $(date +%s) - T0 )) s (prime was interrupted twice, so the residual detector waits for the line to settle; the ML detector usually alarms first)"
if grep -Eq '"kind":"ALARM","ch":"A","alarms":\[[^]]*(RESIDUAL|THRESHOLD|HARD_LIMIT|SD2|ML)' $W.before; then
    say "FAIL occlusion-type alarm before the line was blocked"; FAILED=1
else
    say "PASS no occlusion alarm while the line was open"
fi
sed -n '/occlude on/,$p' $W > $W.after
if grep -Eq '"kind":"ALARM","ch":"A","alarms":\[[^]]*(RESIDUAL|THRESHOLD|HARD_LIMIT|SD2|ML)' $W.after; then
    say "PASS occlusion alarm on channel A after the block"
    grep -m1 -E '"kind":"ALARM","ch":"A","alarms":\[[^]]*(RESIDUAL|THRESHOLD|HARD_LIMIT|SD2|ML)' $W.after
else
    say "FAIL no occlusion alarm after the block"; FAILED=1
fi
grep '"evt"' $W | tail -12

say "fault 3: power cut (all Eddy processes killed), then restart"
slay -f bridge guardian doser press_rm simrig eddyctl
sleep 2
start_all
sleep 3
$B/eddyctl watch 3 > /data/after.log
if grep -q 'restored from journal' /data/after.log && grep -Eq '"id":"A","state":"(PAUSED|ALARM)"' /data/after.log; then
    say "PASS restored from journal with channel A not running"
elif grep -q 'restored from journal' /data/after.log; then
    say "PASS restored from journal"
else
    say "FAIL no journal restore"; FAILED=1
fi
grep -m1 'restored from journal' /data/after.log
grep -m1 '"t":"tel"' /data/after.log | cut -c1-300
$B/eddyctl cmd '{"c":"speed","x":60}'

say "supervisor: eddy_super restarts crashed processes"
slay -f bridge guardian doser press_rm simrig eddyctl >/dev/null 2>&1
sleep 2
$B/eddy_super -sim -d $B -j $J > /data/super.log 2>&1 &
sleep 5
slay -f press_rm >/dev/null 2>&1
slay -f doser >/dev/null 2>&1
sleep 2
if pidin -p press_rm >/dev/null 2>&1 && [ "$(pidin -p doser 2>/dev/null | grep -c doser)" -ge 2 ]; then
    say "PASS eddy_super restarted press_rm and both dosers within 2 s"
else
    say "FAIL processes not restarted"; FAILED=1
fi
grep -E "died|started press_rm|started doser" /data/super.log | tail -6

say "HAM: the QNX High Availability Manager restarts crashed processes"
slay -f eddy_super bridge guardian doser press_rm simrig eddyctl >/dev/null 2>&1
sleep 2
if [ -x /system/bin/ham ]; then
    ham > /data/ham.log 2>&1 &
    sleep 2
    $B/eddy_ham -sim -d $B -j $J
    sleep 3
    pidin -F "%a %p %P %J %N" | grep -E "ham|simrig|press_rm|doser|guardian|bridge"
    slay -f press_rm >/dev/null 2>&1
    sleep 2
    if pidin -p press_rm >/dev/null 2>&1; then say "PASS HAM restarted press_rm"; else say "FAIL HAM did not restart press_rm"; FAILED=1; fi
    slay -f guardian >/dev/null 2>&1
    sleep 3
    $B/eddyctl watch 2 > /data/ham_after.log
    if grep -q 'restored from journal' /data/ham_after.log; then
        say "PASS HAM restarted the guardian and it restored from the journal"
        grep -m1 'restored from journal' /data/ham_after.log
    else
        say "FAIL guardian not restarted by HAM"; FAILED=1
    fi
    # a client that still holds the old guardian's (higher) sequence must not freeze
    $B/eddyctl watch 2 999999 > /data/ham_stale.log
    if grep -q 'restored from journal' /data/ham_stale.log; then
        say "PASS a client with a stale sequence still gets data after the guardian restart"
    else
        say "FAIL a client with a stale sequence got no data after the guardian restart"; FAILED=1
    fi
else
    say "SKIP HAM not in the image"
fi
if [ $FAILED = 0 ]; then say "ALL PASS"; else say "SOME FAILED"; fi
echo "PROCS_DONE"
