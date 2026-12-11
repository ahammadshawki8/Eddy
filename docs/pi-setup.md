# Raspberry Pi 4 setup for Eddy (Discord session, 10 Dec night)

Goal: QNX 8 running on the Pi at Ashfaq's home, reachable over Ethernet or Wi-Fi, and the T1 checks recorded.

Official guide: [QNX Quick Start Target Image](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/intro.html) and [installing it on a board](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/install.html).

## Before the call (Shawki)

1. Get the free non-commercial licence at https://www.qnx.com/getqnx, accept and deploy it.
2. Install QNX Software Center, then QNX SDP 8.0, then the package `com.qnx.qnx800.quickstart.rpi4` (if the Software Center reports "Artifact not found" for `libyuv`, install `com.qnx.qnx800.osr.libyuv` first with `qnxsoftwarecenter_clt -installPackage ... -unmanaged`).
3. The image arrives as three pieces in `~/qnx800/images/rpi4/` and unpacks to a 12.5 GB `rpi4.img`. Without that much free space, stream it into a compressed file Raspberry Pi Imager can flash directly:
   `cat qnx_sdp8.0_rpi4_quickstart_*.tar.gz.* | tar -xzOf - rpi4/rpi4.img | gzip -1 > qnx_rpi4_eddy.img.gz`
   Send `qnx_rpi4_eddy.img.gz` to Ashfaq (Google Drive).
4. Send Ashfaq `qnx/scripts/t1_check.sh`.

## On the call (Ashfaq does, Shawki guides)

Needs: Pi 4 + its power supply, the 64 GB microSD card + card reader, an HDMI display with a micro-HDMI cable, a USB keyboard (not Bluetooth), an Ethernet cable to the router, or Wi-Fi (see step 4).

1. Note the Pi's RAM (printed on the board: 1, 2, 4 or 8 GB). QNX's guide recommends 8 GB; other boards are reported to boot. Tell Shawki.
2. Flash `qnx_rpi4_eddy.img.gz` to the card with Raspberry Pi Imager (Choose OS, then "Use custom", pick the .img.gz as it is; no need to unzip). This erases the card.
3. Insert the card, connect HDMI, keyboard, Ethernet, then power on. Wait for the QNX Welcome screen and open a terminal from its icon.
4. In the terminal run `ifconfig` and read the `inet` address of the Ethernet interface (not 127.0.0.1). If there is none, the cable or router is the problem. Wi-Fi works too: put your network in `wpa_supplicant.conf` on the card's boot partition before the first boot. If the Pi still has no address afterwards, copy it across by hand and reboot: `cp /boot/wpa_supplicant.conf /data/var/etc/settings/` (as root).
5. From the laptop on the same network: `ssh <user>@<ip>`. The default user name and password are shown in the QNX docs ("Interacting with the system" page) or on the Welcome screen; write them in the team chat, not in the repo.
6. Copy and run the check script:
   ```
   scp qnx/scripts/t1_check.sh <user>@<ip>:/tmp/
   ssh <user>@<ip> sh /tmp/t1_check.sh
   ```
7. Paste the full output into the Discord chat. Shawki records PASS/FAIL in `Plan.md` (Tier 0, T1).

## If something fails

| Problem | Try |
|---|---|
| Black screen | Re-flash; try another card; check the power supply is the official 5 V 3 A |
| No IP address | Plug Ethernet into the router (not the laptop), reboot the Pi. On Wi-Fi: `cp /boot/wpa_supplicant.conf /data/var/etc/settings/` as root, then reboot |
| `ham` or `secpol` missing | Record it; Eddy falls back to its own supervisor (Plan.md section 8) |
| Pi does not boot at all with less than 8 GB RAM | Record it; plan B is the QEMU/VMware virtual target for software, real Pi only for the sensor tests |

## Run Eddy on the Pi (after T1 passes)

1. On Shawki's laptop: `. qnx/env.sh && make -C qnx` builds everything for the Pi into `build/qnx-aarch64le/`.
2. Copy it and the start script to the Pi:
   ```
   ssh <user>@<ip> mkdir -p eddy
   scp build/qnx-aarch64le/* qnx/startup/eddy-start.sh <user>@<ip>:eddy/
   ```
3. On the Pi, as root (`su`), in that folder:
   - `./hxbench -n 50` with one HX710B wired (CLK 23, DATA 24): every frame `ok`, `max_high_ns` under 40000. Then `./hxbench -n 200 -s 4` (CPU stress) must still show no bad frames (T3).
   - `sh eddy-start.sh sim`: all processes start on the simulated rig. On the laptop: `node dashboard/server.mjs --pi <ip>` and open http://localhost:8080.
   - `sh eddy-start.sh stop`, then with sensors and motors wired: `EDDY_K=<counts per mmHg> sh eddy-start.sh` (lines open to air at start: press_rm zeroes itself).
4. Crash recovery under QNX HAM instead of eddy_super: `ham &` then `./eddy_ham -d $(pwd) -j $(pwd)/eddy.journal` (add `-sim` for the simulated rig). Kill any process with `slay`; HAM restarts it.
