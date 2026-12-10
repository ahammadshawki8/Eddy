#!/bin/sh
# Start Eddy on the Pi (or any QNX 8 target) under its supervisor, which restarts
# any process that crashes.
#   sh eddy-start.sh          hardware: HX710B sensors, A4988 drivers, power-fail pin
#   sh eddy-start.sh sim      simulated rig (no hardware attached)
#   sh eddy-start.sh ham [sim] same, but QNX HAM restarts crashed processes (ham, hamctrl
#                             and libham.so.2 copied here by qnx/deploy.sh)
#   EDDY_TRIALS=1 sh eddy-start.sh ...   allow measurement trials (trial_mode, run_trials.mjs)
#   sh eddy-start.sh stop     stop everything (dosing stops; the journal keeps the state)
# Copy build/qnx-aarch64le/* and this script into one folder (for example
# /data/home/qnxuser/eddy) and run as root. Logs: $DIR/logs/eddy.log
DIR=$(cd "$(dirname "$0")" && pwd)
mkdir -p $DIR/logs
J=${EDDY_JOURNAL:-$DIR/eddy.journal}
T=""
[ -n "$EDDY_TRIALS" ] && T="-trials"

export LD_LIBRARY_PATH=$DIR:$LD_LIBRARY_PATH
if [ "$1" = stop ]; then
    # stop HAM first, or it restarts what we stop
    (command -v hamctrl >/dev/null && hamctrl -stop || { [ -x $DIR/hamctrl ] && $DIR/hamctrl -stop; }) >/dev/null 2>&1
    slay -f eddy_super bridge guardian doser press_rm simrig clamp 2>/dev/null
    echo "eddy: stopped"
    exit 0
fi
SIM=""
if [ "$1" = ham ]; then
    [ "$2" = sim ] && SIM="-sim"
    H=$(command -v ham || echo $DIR/ham)
    $H > $DIR/logs/ham.log 2>&1 &
    sleep 2
    $DIR/eddy_ham $SIM $T -d $DIR -j $J >> $DIR/logs/eddy.log 2>&1 || { echo "eddy: eddy_ham failed, see $DIR/logs/eddy.log"; exit 1; }
else
    [ "$1" = sim ] && SIM="-sim"
    $DIR/eddy_super $SIM $T -d $DIR -j $J >> $DIR/logs/eddy.log 2>&1 &
fi
sleep 3
pidin -F "%a %p %P %J %N" | grep -E "ham|eddy_super|simrig|press_rm|doser|guardian|bridge"
echo "eddy: running ($([ -n "$SIM" ] && echo simulated rig || echo hardware)); dashboard: node dashboard/server.mjs --pi <this-ip>"
