#!/bin/sh
# Start Eddy on the Pi (or any QNX 8 target) under its supervisor, which restarts
# any process that crashes.
#   sh eddy-start.sh          hardware: HX710B sensors, A4988 drivers, power-fail pin
#   sh eddy-start.sh sim      simulated rig (no hardware attached)
#   sh eddy-start.sh stop     stop everything (dosing stops; the journal keeps the state)
# Copy build/qnx-aarch64le/* and this script into one folder (for example
# /data/home/qnxuser/eddy) and run as root. Logs: $DIR/logs/eddy.log
DIR=$(cd "$(dirname "$0")" && pwd)
mkdir -p $DIR/logs
J=${EDDY_JOURNAL:-$DIR/eddy.journal}

if [ "$1" = stop ]; then
    slay -f eddy_super bridge guardian doser press_rm simrig 2>/dev/null
    echo "eddy: stopped"
    exit 0
fi
SIM=""
[ "$1" = sim ] && SIM="-sim"
$DIR/eddy_super $SIM -d $DIR -j $J >> $DIR/logs/eddy.log 2>&1 &
sleep 3
pidin -F "%a %p %P %J %N" | grep -E "eddy_super|simrig|press_rm|doser|guardian|bridge"
echo "eddy: running ($([ -n "$SIM" ] && echo simulated rig || echo hardware)); dashboard: node dashboard/server.mjs --pi <this-ip>"
