#!/bin/sh
# Eddy T1 check: run on the QNX target. Prints one line per check:
#   PASS|FAIL|INFO <name> <detail>
# Always exits 0 so the whole report is printed.

say() { echo "$1 $2 $3"; }

have() {
    # have <name>: found on PATH or in the boot image
    if command -v "$1" >/dev/null 2>&1; then echo "$(command -v "$1")"; return 0; fi
    if [ -e "/proc/boot/$1" ]; then echo "/proc/boot/$1"; return 0; fi
    return 1
}

rel=$(uname -r 2>/dev/null)
case "$rel" in
    8*) say PASS qnx_version "$(uname -a)" ;;
    *)  say FAIL qnx_version "uname -r=$rel" ;;
esac

say INFO cpu "$(uname -m)"
mem=$(pidin info 2>/dev/null | grep -i -m1 "freemem")
say INFO memory "${mem:-unknown}"

for tool in ham hamctrl secpolcompile secpol slay pidin on mkifs; do
    p=$(have "$tool") && say PASS "tool_$tool" "$p" || say FAIL "tool_$tool" "not found"
done

if pidin -p ham >/dev/null 2>&1 && pidin -p ham | grep -q ham; then
    say PASS ham_running "ham process present"
else
    say INFO ham_running "ham not running (may need to be started)"
fi

if [ -e /proc/boot/secpol.bin ] || ls /etc/secpol* >/dev/null 2>&1; then
    say PASS secpol_policy "policy file present"
else
    say INFO secpol_policy "no policy file found in /proc/boot or /etc"
fi

# Sporadic scheduling: 'on -p <prio>s' requests SCHED_SPORADIC if supported.
if on -p 10s true >/dev/null 2>&1; then
    say PASS sched_sporadic "on -p 10s accepted"
else
    say INFO sched_sporadic "on -p 10s rejected; check with a test program"
fi

if pidin -p rpi_gpio 2>/dev/null | grep -q rpi_gpio; then
    say PASS rpi_gpio "resource manager running"
else
    say INFO rpi_gpio "rpi_gpio not running"
fi

ip=$(ifconfig 2>/dev/null | grep "inet " | grep -v 127.0.0.1 | head -1)
if [ -n "$ip" ]; then say PASS network "$ip"; else say FAIL network "no inet address"; fi

if [ -w /data ] || [ -w /tmp ]; then say PASS writable_storage "/data or /tmp writable"; else say FAIL writable_storage "no writable dir"; fi

exit 0
