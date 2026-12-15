# Raspberry Pi 4 setup for Eddy

How to put QNX 8 on a Raspberry Pi 4, copy Eddy onto it and run it, first on the simulated rig and then on the real sensors and motors.

Official guides: [QNX Quick Start Target Image](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/intro.html) and [installing it on a board](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/install.html).

## 1. Get the image (on the laptop)

1. Get the free non-commercial licence at https://www.qnx.com/getqnx, accept and deploy it.
2. Install QNX Software Center, then QNX SDP 8.0, then the package `com.qnx.qnx800.quickstart.rpi4`. If the Software Center reports "Artifact not found" for `libyuv`, install `com.qnx.qnx800.osr.libyuv` first with `qnxsoftwarecenter_clt -installPackage ... -unmanaged`.
3. The image arrives in pieces in `~/qnx800/images/rpi4/` and unpacks to a 12.5 GB `rpi4.img`. Without that much free space, stream it into a compressed file that Raspberry Pi Imager can flash directly:
   ```sh
   cat qnx_sdp8.0_rpi4_quickstart_*.tar.gz.* | tar -xzOf - rpi4/rpi4.img | gzip -1 > qnx_rpi4_eddy.img.gz
   ```

## 2. Flash and boot

Needs: Pi 4 with its official 5 V 3 A supply, a microSD card (64 GB used here), an HDMI display with a micro-HDMI cable and a USB keyboard for the first boot, and Ethernet or Wi-Fi.

1. Raspberry Pi Imager: Choose Device "Raspberry Pi 4", Choose OS "Use custom" and pick `qnx_rpi4_eddy.img.gz` as it is. This erases the card.
2. Boot the Pi and wait for the QNX Welcome screen. The default user name and password are on the Welcome screen and in the QNX docs ("Interacting with the system"). Keep them out of the repository.
3. Open a terminal and run `ifconfig` to read the Pi's address. Wi-Fi: put your network in `wpa_supplicant.conf` on the card's boot partition before the first boot; if the Pi still has no address, run `cp /boot/wpa_supplicant.conf /data/var/etc/settings/` as root and reboot.
4. From the laptop: `ssh <user>@<pi-ip>`.

## 3. Check the target

`qnx/scripts/t1_check.sh` prints one PASS or FAIL line per capability Eddy uses (QNX 8 kernel, HAM, secpol tools, SCHED_SPORADIC, RAM, network):

```sh
scp qnx/scripts/t1_check.sh <user>@<pi-ip>:/tmp/
ssh <user>@<pi-ip> sh /tmp/t1_check.sh
```

If `ham` is missing from the image, `qnx/deploy.sh` copies it from the SDP. Without HAM, Eddy's own supervisor (`eddy_super`) restarts crashed processes instead.

## 4. Build and deploy

```sh
. qnx/env.sh                     # QNX toolchain (SDP at ~/qnx800)
sh qnx/deploy.sh <user>@<pi-ip>  # builds build/qnx-aarch64le/ and copies it, the start script and HAM to ~/eddy
```

## 5. Run

On the Pi, as root, in `~/eddy`:

| Command | What it does |
|---|---|
| `sh eddy-start.sh sim` | All Eddy processes on the simulated rig, under `eddy_super` |
| `sh eddy-start.sh ham sim` | The same, under QNX HAM |
| `sh eddy-start.sh` | Real sensors and motors (lines open to air at start: `press_rm` zeroes itself) |
| `EDDY_TRIALS=1 sh eddy-start.sh ...` | Also allow measurement trials (`tools/trials/run_trials.mjs`) |
| `sh eddy-start.sh stop` | Stop everything; the journal keeps the state |

Then on the laptop: `node dashboard/server.mjs --pi <pi-ip>` and open http://localhost:8080.

## 6. Bench tools on the real rig

All run as root on the Pi and own the GPIO pins, so stop Eddy first.

| Tool | Use |
|---|---|
| `./hxdiag [-c clk] [-d data]` | Is the HX710B data line driven? Tells a floating wire from a powered but not ready module |
| `./hxbench -n 50` (then `-n 200 -s 4` with CPU stress) | HX710B frames and clock-high timing: every frame `ok`, `max_high_ns` under 40000 |
| `./jog` | Move one carriage directly (steps or mL), with its own Arduino heartbeat |
| `./bench` | Stream sensors and the power-fail pin, drive the clamps, test the Arduino cut-off (`bench hbloss`) and the alarm line |

On the laptop, `node tools/testpanel/server.mjs` (or `tools/test-panel.cmd`) opens a bench panel at http://localhost:8090 that runs these over SSH and saves the calibration (sensor counts per mmHg, clamp close and open times, blockage limit) to `calib.env` on the Pi. `tools/sensor-test.cmd` checks both pressure sensors in one double-click.

## 7. Live pump from the dashboard

The dashboard's **Live pump** switch uploads `tools/pi/eddy-start.sh` over SSH and runs it with `sudo -n`; that script starts Eddy with the saved `calib.env`. **Reset & restart** uploads `tools/pi/eddy-reset.sh`, which stops Eddy, moves the journal to `logs/` as a dated backup and starts fresh. Both need:

- an SSH key at `~/.ssh/eddy_pi` on the laptop whose public half is in the Pi user's `authorized_keys`,
- passwordless `sudo` for that user on the Pi,
- Eddy deployed in `~/eddy`.

If sensor B is broken, `touch ~/eddy/dummy-b` makes `press_rm` report a steady stand-in signal for channel B (`-dummyb`) so pump B can still run. Line B is then **not monitored**: a blockage on B is not detected. `rm ~/eddy/dummy-b` undoes it.

## Troubleshooting

| Problem | Try |
|---|---|
| Black screen | Re-flash; try another card; use the official 5 V 3 A supply |
| No IP address | Ethernet to the router (not the laptop), reboot. Wi-Fi: copy `wpa_supplicant.conf` as in step 2.3 |
| `ham` or `secpol` missing | Eddy falls back to `eddy_super`; secpol is shown on the QEMU target |
| Sensor reads 0 or never ready | `./hxdiag` names the faulty wire; 3.3 V only, never 5 V |
