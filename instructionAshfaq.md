# Ashfaq: Pi session (do it yourself, about 1 hour)

Goal: QNX running on the Raspberry Pi 4, Eddy running on it, and (if the parts arrived) the pressure sensor timing test. Send Shawki the results at the end (section 9).

Work through the sections in order. If a step fails, write down exactly what you saw, skip what depends on it, and carry on with the rest.

## 0. What you need

- Raspberry Pi 4 with its official power supply
- The 64 GB microSD card and a card reader
- HDMI screen with a micro-HDMI cable, and a USB keyboard (not Bluetooth)
- Ethernet cable from the Pi to your router, or Wi-Fi (see section 8), and your laptop on the same network
- On the laptop: [Raspberry Pi Imager](https://www.raspberrypi.com/software/), [Node.js](https://nodejs.org) (version 20 or newer) and this repository
- From Shawki's Google Drive link: `qnx_rpi4_eddy.img.gz` (2.3 GB) and `eddy-pi.zip` (0.4 MB)
- If the BDTronics parts arrived: one HX710B pressure module and 4 female-to-female jumper wires

## 1. Flash QNX onto the card (10 min)

1. Open Raspberry Pi Imager.
2. **Choose Device**: Raspberry Pi 4. **Choose OS**: scroll down to **Use custom** and pick `qnx_rpi4_eddy.img.gz`. Do not unzip it first.
3. **Choose Storage**: the microSD card. This erases the card.
4. If it asks about OS customisation settings, choose **No**.
5. Write, wait for the verify step to finish, then take the card out.

## 2. Boot the Pi (5 min)

1. Put the card in the Pi. Connect HDMI, the keyboard and Ethernet, then power on.
2. Wait for the QNX welcome screen. **Write down the user name and password it shows**, and look for the board's RAM printed on the Pi (1, 2, 4 or 8 GB).
3. Open a terminal on the Pi (terminal icon on the welcome screen) and run:
   ```
   ifconfig
   ```
   Find the `inet` address of the Ethernet interface (not `127.0.0.1`). That is the **Pi's IP**, for example `192.168.0.42`. If there is none, check the cable goes to the router, then reboot the Pi.

## 3. Copy Eddy to the Pi (5 min)

On the laptop, unzip `eddy-pi.zip`. You get a folder named `eddy`. Open a terminal (PowerShell on Windows) in the folder that **contains** `eddy` and run, with the user name and IP from section 2:

```
scp -r eddy <user>@<pi-ip>:
ssh <user>@<pi-ip>
```

Type the password from the welcome screen when asked. You are now logged into the Pi. Everything in sections 4 to 7 runs in this SSH window.

Become root (the Eddy processes need hardware access):

```
cd eddy
su
```

(`su` asks for the root password. The quick start image documentation lists it under "Interacting with the system": https://www.qnx.com/developers/docs/qnxeverywhere/index.html)

## 4. System check (5 min)

```
sh t1_check.sh > t1.txt; cat t1.txt
for t in ./test_*; do $t | tail -1; done
```

Expected: a `PASS qnx_version` line, and every test line ends with `0 failures`. Save the output for section 9.

## 5. Run Eddy on the Pi with the simulated rig (10 min)

```
sh eddy-start.sh ham sim
```

Expected: a list including `ham`, `simrig`, `press_rm`, two `doser` lines, `guardian` and `bridge`, then `eddy: running (simulated rig)`.

Check the pressure device exists:

```
ls /dev/eddy
```

Expected: `press0  press1`.

**See it on the dashboard.** On the laptop, in a new terminal, in the repository folder:

```
node dashboard/server.mjs --pi <pi-ip>
```

Open http://localhost:8080 in a browser. The top bar should say it is connected. Click **Start** on Pump A. Within a few seconds Pump A shows **Priming** and the pressure trace starts moving. Take a screenshot.

**Crash test (QNX HAM restarts a killed process).** Back in the SSH window:

```
slay -f press_rm; sleep 2; pidin -p press_rm
slay -f guardian; sleep 3; pidin -p guardian
```

Expected: both commands still show the process (HAM started a new one). On the dashboard Pump A shows an alarm (sensor fault, then restored from the journal and paused). Take a screenshot.

Stop everything:

```
sh eddy-start.sh stop
```

## 6. Boot-to-ready time (5 min)

Pull the Pi's power, plug it back in, wait for the welcome screen, then from the laptop SSH in again, `cd eddy`, `su`, and run:

```
sh eddy-start.sh ham sim
./eddyctl watch 2 | grep "after boot"
```

It prints a line containing `ready N ms after boot`: the time from power-on until Eddy was ready to dose. Do this straight after the reboot. Send the line. (This one is a bonus: skip it if short of time.)

Stop again: `sh eddy-start.sh stop`

## 7. Pressure sensor test (only if the HX710B arrived, 20 min)

**Power off the Pi before wiring.** Connect one HX710B module with female-to-female jumpers:

| HX710B pin | Pi header pin |
|---|---|
| VCC | pin 1 (3.3 V) |
| GND | pin 6 (GND) |
| SCK (clock) | pin 16 (GPIO 23) |
| OUT (data) | pin 18 (GPIO 24) |

Check each wire twice (3.3 V, not 5 V). Power on, SSH in, `cd eddy`, `su`, then:

```
./hxbench -n 50
./hxbench -n 200 -s 4
```

Each line is `ms,raw,counts,mmhg,max_high_ns,ok` (the `mmhg` column stays empty until we calibrate). The second run adds heavy CPU load. Expected for both: the last column is `1` on every line (no `timeout` lines), `max_high_ns` stays under 40000, and the summary printed at the end (`frames,bad,timeouts,max_high_ns`) shows `bad` and `timeouts` = 0.

Then gently squeeze the sensor's tube (or blow softly into it) while running `./hxbench -n 100` once more: the `counts` column should rise and fall with the pressure.

Power off before unplugging the wires.

## 8. If something goes wrong

| Problem | Try |
|---|---|
| Black screen | Re-flash the card; try the official 5 V 3 A power supply |
| No IP address | Ethernet to the router (not the laptop); reboot the Pi. On Wi-Fi: as root, `cp /boot/wpa_supplicant.conf /data/var/etc/settings/`, then reboot |
| `scp` or `ssh` not found on Windows | Settings, Apps, Optional features, add "OpenSSH Client" |
| `Permission denied` running a file | Run `chmod +x *` inside the `eddy` folder |
| `eddy_ham: cannot reach HAM` | Run `sh eddy-start.sh stop`, then `sh eddy-start.sh sim` (uses Eddy's own supervisor instead of HAM) and report it |
| `GPIO access refused` | You are not root: run `su` first |
| hxbench `timeout` or every frame bad | Check the 4 wires and that VCC is on pin 1 (3.3 V) |

## 9. Send Shawki

Copy this list into a message and fill it in:

```
1. Pi RAM: ___ GB    Pi IP worked over Ethernet or Wi-Fi: yes / no
2. t1.txt: (paste the whole output)
3. Unit tests on the Pi: all "0 failures"? yes / no (paste any line that is not)
4. eddy-start.sh ham sim: all processes listed? yes / no (paste the list)
5. /dev/eddy shows press0 press1: yes / no
6. Dashboard connected and Pump A primed: yes / no (screenshot)
7. HAM restarted press_rm and guardian: yes / no (paste the pidin lines)
8. Boot-to-ready line: (paste, or "skipped")
9. HX710B: parts arrived? yes / no
   hxbench -n 50 summary (frames,bad,timeouts,max_high_ns):
   hxbench -n 200 -s 4 summary:
   counts changed when squeezing: yes / no
10. Anything that failed, with the exact error text:
```

Also send: the screenshots, and a photo of the wiring if you did section 7.
