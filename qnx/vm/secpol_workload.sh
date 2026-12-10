#!/bin/sh
# Runs on the QNX VM: starts every Eddy process with its own security type,
# exercises it, and checks who may talk to the dosers. Used twice by
# qnx/vm/secpol.sh: once under secpolgenerate (to record the policy) and once
# with the policy enforced.
B=/system/eddy
on -T simrig_t $B/simrig &
sleep 1
on -T press_rm_t $B/press_rm -sim &
waitfor /dev/eddy/press0 5
on -T doser_t $B/doser -c A -sim &
on -T doser_t $B/doser -c B -sim &
sleep 1
on -T guardian_t $B/guardian -sim -j /data/eddy.journal &
sleep 1
on -T bridge_t $B/bridge &
sleep 2
on -T eddyctl_t $B/eddyctl cmd '{"c":"set_rate","ch":"A","rate":1}'
on -T eddyctl_t $B/eddyctl cmd '{"c":"start","ch":"A"}'
on -T eddyctl_t $B/eddyctl cmd '{"c":"occlude","ch":"A","on":false}'
sleep 3
echo "SECTEST telemetry: $(on -T eddyctl_t $B/eddyctl watch 2 | grep -c '"tel"') lines"
echo "SECTEST bridge_t -> doser: $(on -T bridge_t $B/eddyctl open eddy_doserA)"
echo "SECTEST guardian_t -> doser: $(on -T guardian_t $B/eddyctl open eddy_doserA)"
echo "SECTEST bridge_t -> guardian: $(on -T bridge_t $B/eddyctl open eddy_guardian)"
pidin -f an_ | grep -E "eddy|simrig|press_rm|doser|guardian|bridge"
