#!/bin/sh
# Runs on the Pi (sent by sensor-test.cmd): checks both HX710B pressure sensors
# and, for each one that answers, reads 10 frames so you can see real numbers.
cd ~/eddy || { echo "No ~/eddy folder on the Pi"; exit 1; }

check() {   # name clk data pins
    echo
    echo "================ SENSOR $1  (Pi pins $4) ================"
    out=$(sudo -n ./hxdiag -c "$2" -d "$3")
    case "$out" in
        *FLOATING*) echo "  NOT CONNECTED - no power on VCC, or OUT wire not on its pin" ;;
        *HIGH*)     echo "  POWERED BUT NOT READY - check the SCK (clock) wire" ;;
        *LOW*|*toggling*)
            echo "  OK - sensor answers. 10 readings (counts column should be steady):"
            sudo -n ./hxbench -c "$2" -d "$3" -n 10 2>/dev/null | awk -F, 'NR>1 && $3!="" && $3!~/[a-z]/ {print "    " $3}'
            ;;
        *)          echo "$out" ;;
    esac
}

check A 23 24 "VCC 1, GND 6, SCK 16, OUT 18"
check B 17 27 "VCC 17, GND 9, SCK 11, OUT 13"
echo
