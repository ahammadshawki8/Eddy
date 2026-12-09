# Raspberry Pi 4 setup for Eddy (Discord session, 10 Dec night)

Goal: QNX 8 running on the Pi at Ashfaq's home, reachable over Ethernet, and the T1 checks recorded.

Official guide: [QNX Quick Start Target Image](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/intro.html) and [installing it on a board](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/install.html).

## Before the call (Shawki)

1. Get the free non-commercial licence at https://www.qnx.com/getqnx, accept and deploy it.
2. Install QNX Software Center, then QNX SDP 8.0, then the package `com.qnx.qnx800.quickstart.rpi4`.
3. Find the `.img` file in the SDP installation folder and send it to Ashfaq (Google Drive), or Ashfaq installs the same package with his own account.
4. Send Ashfaq `qnx/scripts/t1_check.sh`.

## On the call (Ashfaq does, Shawki guides)

Needs: Pi 4 + its power supply, the 64 GB microSD card + card reader, an HDMI display with a micro-HDMI cable, a USB keyboard (not Bluetooth), an Ethernet cable to the router or the laptop.

1. Note the Pi's RAM (printed on the board: 1, 2, 4 or 8 GB). QNX's guide recommends 8 GB; other boards are reported to boot. Tell Shawki.
2. Flash the `.img` to the card with Raspberry Pi Imager ("Use custom" image). This erases the card.
3. Insert the card, connect HDMI, keyboard, Ethernet, then power on. Wait for the QNX Welcome screen and open a terminal from its icon.
4. In the terminal run `ifconfig` and read the `inet` address of the Ethernet interface (not 127.0.0.1). If there is none, the cable or router is the problem.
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
| No IP address | Plug Ethernet into the router (not the laptop), reboot the Pi |
| `ham` or `secpol` missing | Record it; Eddy falls back to its own supervisor (Plan.md section 8) |
| Pi does not boot at all with less than 8 GB RAM | Record it; plan B is the QEMU/VMware virtual target for software, real Pi only for the sensor tests |
