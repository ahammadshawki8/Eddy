#!/bin/sh
# Start the Eddy software on the Pi (run with sudo from ~/eddy). The dashboard's
# "Live pump" switch uploads and runs this. Calibration comes from calib.env,
# which the test panel writes; defaults below if it has never been saved.
cd "$(dirname "$0")" || exit 1
EDDY=$(pwd)
export LD_LIBRARY_PATH=$EDDY
mkdir -p logs
KA=20000 KB=20000 TCA=700 TOA=700 TCB=700 TOB=700 THR=50
[ -f calib.env ] && . ./calib.env
# demo stand-in for a broken sensor B: present while the file dummy-b exists (rm it to undo)
DUMMYB=""
[ -f dummy-b ] && DUMMYB="-dummyb"
if pidin arg | grep -q '[.]/guardian'; then echo "eddy: already running"; exit 0; fi
# the bench tools own the same pins: stop them first
for p in bench jog; do slay -f -Q -s SIGTERM $p >/dev/null 2>&1; done
sleep 1
./press_rm -ka "$KA" -kb "$KB" $DUMMYB >> logs/eddy.log 2>&1 &
sleep 2
./doser -c A >> logs/eddy.log 2>&1 &
./doser -c B >> logs/eddy.log 2>&1 &
sleep 1
./guardian -j "$EDDY/eddy.journal" -trials -thr "$THR" >> logs/eddy.log 2>&1 &
sleep 1
./clamp -tca "$TCA" -toa "$TOA" -tcb "$TCB" -tob "$TOB" >> logs/eddy.log 2>&1 &
./bridge >> logs/eddy.log 2>&1 &
sleep 1
if pidin arg | grep -q '[.]/guardian'; then echo "eddy: started (k A $KA, B $KB; blockage limit $THR mmHg; clamp A $TCA/$TOA ms, B $TCB/$TOB ms)"; else echo "eddy: guardian did not start, see logs/eddy.log"; exit 1; fi
