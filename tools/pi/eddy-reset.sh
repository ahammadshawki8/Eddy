#!/bin/sh
# Reset the live pump: stop Eddy, set the saved state aside, start Eddy fresh.
# Run with sudo from ~/eddy. The dashboard's "Reset & restart" uploads and runs it.
# The journal holds delivered volumes, alarms, syringe fill and the learned line
# models; a fresh guardian starts both channels idle with full syringes, and the
# first start primes again. The old journal is kept in logs/ as a dated backup.
cd "$(dirname "$0")" || exit 1
mkdir -p logs
for p in eddy_super bridge clamp guardian doser press_rm bench jog; do slay -f -Q -s SIGTERM $p >/dev/null 2>&1; done
sleep 2
if pidin arg | grep -q '[.]/guardian'; then echo "eddy: guardian would not stop, reset cancelled"; exit 1; fi
if [ -f eddy.journal ]; then
  stamp=$(date +%Y%m%d-%H%M%S)
  mv eddy.journal "logs/eddy.journal.$stamp.bak" || { echo "eddy: could not move the journal, reset cancelled"; exit 1; }
fi
echo "[reset] journal cleared, starting fresh" >> logs/eddy.log
out=$(./eddy-start.sh) ; rc=$?
echo "$out" | tail -1 | sed "s/^eddy: started/eddy: reset and restarted/"
exit $rc
