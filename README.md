# Eddy

**Intelligence in Every Infusion.**

![Eddy thumbnail](thumbnail.png)

An open-source, QNX-powered neonatal infusion safety system that monitors shared drug lines, predicts dosing disruptions, detects blockages sooner, and ensures reliable recovery from system failures.

Built for the [QNX Global Hackathon](https://qnx.devpost.com/) (Robotics & Medical) on QNX 8.0 and a Raspberry Pi 4.

> **Research prototype. Not a medical device. Not for clinical use.**

## The problem

In newborn intensive care two or three syringe pumps often feed one IV line. When one pump changes rate, the other drug's delivery swings for many minutes, and no pump can see it because each pump only knows its own rate. At neonatal flow rates (often 1 mL/h or less) a blocked line can also take many minutes to raise an alarm.

## What Eddy does

- **Interaction Guard:** before a rate change on one channel, predicts what it does to the other drug's delivery on the shared line, and offers to stage the change so the swing stays small.
- **Earlier blockage alarms:** a learned line model (recursive least squares) and a residual detector, with a fixed hard pressure limit always running underneath.
- **Recovery from failure:** every state change is journalled with fsync; after a crash or power cut both channels come back PAUSED and need one Resume. Crashed processes are restarted by QNX HAM.
- **Live safety case:** each infusion-pump hazard is mapped to the code that mitigates it and to an automated test that breaks something on purpose.

## QNX architecture

```
 dashboard (laptop) --TCP 7070--> bridge ---MsgSend---> guardian ---MsgSend---> doser A, doser B
                                  SCHED_SPORADIC        FIFO 35, 10 ms timer      FIFO 40, STEP/DIR
                                                          |   pulse, fsync journal      |
                                                          | read()                      v
                                          press_rm: /dev/eddy/press0, press1     (A4988 / simrig)
                                          resource manager, sampler FIFO 30
                                          (HX710B over GPIO, or simrig)
        HAM (or eddy_super) restarts any process that dies; the guardian pauses a channel
        whose doser stops answering and raises SENSOR_FAULT when pressure samples stop.
```

Only the guardian may command a doser; the bridge only talks to the guardian. The QNX security policy enforces this: the network-facing bridge has no right to connect to a doser channel.

## Evidence of QNX use

| QNX feature | Where |
|---|---|
| Native message passing (`name_attach`, `MsgReceive`, `MsgSend`, `MsgReply`) | [`src/qnx/guardian_proc.c`](src/qnx/guardian_proc.c) `send_steps()`, `main()`; [`src/qnx/doser_proc.c`](src/qnx/doser_proc.c) `main()`; [`src/qnx/ipc.h`](src/qnx/ipc.h) message types |
| Resource manager (`resmgr_attach`, `iofunc_*`, custom `io_read`) | [`src/qnx/press_rm.c`](src/qnx/press_rm.c) `io_read()`, `main()`: publishes `/dev/eddy/press0` and `/dev/eddy/press1` |
| Timer pulses driving a 100 Hz control loop | [`src/qnx/guardian_proc.c`](src/qnx/guardian_proc.c): `timer_create` + `SIGEV_PULSE_INIT` at priority 35 |
| Real-time scheduling (`SCHED_FIFO`, `SCHED_SPORADIC`) | [`src/qnx/qnx_common.c`](src/qnx/qnx_common.c) `set_fifo()`, `set_sporadic()`; dosers 40, guardian 35, sampler 30, bridge sporadic |
| High Availability Manager (`ham_attach`, `ham_condition(CONDDEATH)`, `ham_action_restart`) | [`src/qnx/eddy_ham.c`](src/qnx/eddy_ham.c) `watch()` |
| Direct hardware access (`ThreadCtl(_NTO_TCTL_IO)`, `mmap_device_memory`, `InterruptDisable`, `ClockCycles`) | [`src/qnx/gpio_bcm2711.c`](src/qnx/gpio_bcm2711.c) `gpio_open()`, `hx_read_frame()` (HX710B bit-bang, clock-high phase timed in ns) |
| Security policy (secpol): one type per process, enforced at boot | [`qnx/secpol/eddy.secpol`](qnx/secpol/eddy.secpol) (recorded by `secpolgenerate`, then `bridge_t` loses `channel_connect:doser_t`); [`qnx/vm/secpol.sh`](qnx/vm/secpol.sh) |
| Power-loss journal and recovery | [`src/qnx/guardian_proc.c`](src/qnx/guardian_proc.c) `journal_write()` (fsync), `recover()`; [`src/core/journal.c`](src/core/journal.c) |
| QNX images | [`qnx/vm/run_qemu.sh`](qnx/vm/run_qemu.sh) builds a QNX 8 x86_64 image with `mkqnximage`; the Pi runs the QNX 8 quick start image |

## Results so far

All numbers below are from the simulator or the QNX virtual target and are labelled as such. Rig measurements on the Raspberry Pi come next.

**Time to occlusion alarm, simulated** (median of 10 trials, 20 mL syringe, [`data/sim_trials.csv`](data/sim_trials.csv), [`docs/results/time_to_alarm.png`](docs/results/time_to_alarm.png)):

| Rate | Eddy (residual) | 2xSD baseline | Fixed threshold |
|---|---|---|---|
| 0.25 mL/h | 40 s | 60 s | no alarm in the trial window |
| 0.5 mL/h | 23 s | 43 s | no alarm in the trial window |
| 1 mL/h | 14 s | 38 s | 62 min |

**Fault tests on QNX 8.0 (x86_64 under QEMU, simulated rig, real time)**, [`qnx/vm/procs_test.sh`](qnx/vm/procs_test.sh):

| Fault injected | Result |
|---|---|
| Doser A killed while priming | guardian paused channel A at once |
| Pressure resource manager killed | SENSOR_FAULT within 3 s |
| Line open after both faults | no false alarm |
| Line A blocked | occlusion alarm |
| All processes killed (power cut) | restored from the journal, channel A PAUSED |
| press_rm and guardian killed under HAM | HAM restarted both; the guardian restored from the journal |
| Security policy enforced (`--secpol=secure`) | Eddy runs; a `bridge_t` process opening a doser channel gets "Operation not permitted"; `guardian_t` connects |

The 10 core unit-test programs also pass on QNX 8 (199 checks on the host build).

**Incident narrative:** after an alarm, [`tools/narrative/narrate.mjs`](tools/narrative/narrate.mjs) turns the black-box journal into a plain-English report through a language model (OpenRouter, Groq or the Claude API), then checks that every number in the text appears in the journal's fact table. Sample for a simulated incident: [`docs/results/sample_incident_simulated.md`](docs/results/sample_incident_simulated.md).

## Build and run

**QNX version:** QNX SDP 8.0 (free non-commercial licence). **Targets:** Raspberry Pi 4 (aarch64le, QNX 8 quick start image) and QEMU x86_64 (`mkqnximage`). **Toolchain:** `qcc` (GCC 12.2) from SDP 8.0.

```sh
. qnx/env.sh                       # QNX toolchain (Git Bash or Linux; SDP at ~/qnx800)
make -C qnx                        # Raspberry Pi 4 build -> build/qnx-aarch64le/
make -C qnx ARCH=x86_64            # virtual target build -> build/qnx-x86_64/
sh qnx/vm/run_qemu.sh              # QNX VM: unit tests + fault tests, prints PASS/FAIL
MODE=demo sh qnx/vm/run_qemu.sh    # QNX VM running Eddy under HAM, bridge on localhost:7070
sh qnx/deploy.sh <user>@<pi-ip>    # copy the Pi build to the Pi
```

On the Pi (as root, in the copied folder): `sh eddy-start.sh sim` (simulated rig) or `sh eddy-start.sh` (sensors and motors). With HAM: `ham &` then `./eddy_ham -d $(pwd) -j $(pwd)/eddy.journal`.

Dashboard (Node 20 or later): `node dashboard/server.mjs --pi <ip>` for the Pi or the VM (`127.0.0.1`), or `node dashboard/server.mjs --sim` for the laptop simulator; then open http://localhost:8080.

Host tests (gcc): `make test`. Dashboard tests: `node --test dashboard/test/server.test.mjs`. Safety case: `node safety/run_safety.mjs --sim`.

## Repository

| Path | What it is |
|---|---|
| [`src/core/`](src/core/) | Portable C11 control core: line model, detectors, Interaction Guard, guardian state machine, journal, protocol, rig simulator |
| [`src/qnx/`](src/qnx/) | QNX processes: press_rm, doser, guardian, bridge, simrig, eddy_ham, eddy_super, eddyctl, GPIO and HX710B bench |
| [`qnx/`](qnx/) | QNX Makefile, VM image and tests, Pi start and deploy scripts |
| [`dashboard/`](dashboard/) | Node server and web dashboard (monitor and safety case) |
| [`safety/`](safety/) | Hazard list and the safety-case runner |
| [`firmware/supervisor/`](firmware/supervisor/) | Arduino watchdog that cuts the motor drivers if the guardian heartbeat stops |
| [`hardware/cad/`](hardware/cad/) | Blender script for the 3D-printed chassis, STL files and a virtual fit check |
| [`tools/`](tools/) | Trial runner, analysis plots, incident narrative |
| [`docs/pi-setup.md`](docs/pi-setup.md) | Flashing the Pi and deploying Eddy |
| [`Plan.md`](Plan.md) | Project plan and progress log |

## Licence

[MIT](LICENSE)
