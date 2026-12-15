# Eddy

**Intelligence in Every Infusion.**

![Eddy thumbnail](thumbnail.png)

An open-source, QNX-powered neonatal infusion safety system that monitors shared drug lines, predicts dosing disruptions, detects blockages sooner, and ensures reliable recovery from system failures.

Built for the [QNX Global Hackathon](https://qnx.devpost.com/) (Robotics & Medical) on **QNX 8.0** and a **Raspberry Pi 4**, with two real syringe pumps, two real pressure sensors and an independent Arduino safety supervisor.

> **Research prototype, not a medical device. Not for clinical use.** All lab tests use water and food colouring, never real drugs.

## Contents

- [The problem](#the-problem)
- [What Eddy does](#what-eddy-does)
- [The rig](#the-rig)
- [Software architecture on QNX](#software-architecture-on-qnx)
- [Evidence of QNX use](#evidence-of-qnx-use)
- [How blockages are detected](#how-blockages-are-detected)
- [Results](#results)
- [Build and run](#build-and-run)
- [Tests](#tests)
- [Repository layout](#repository-layout)
- [Prior art](#prior-art)
- [Limitations](#limitations)
- [Licence](#licence)

## The problem

In newborn intensive care two or three syringe pumps often feed one IV line. Every pump knows only its own rate, so none of them can see what its rate change does to the other drugs already in the shared line.

- **Shared-line dosing error.** When one pump on a shared neonatal line changes rate, the other drug's delivery swings +48.2% / -32.5% (Snijder 2016, in vitro). A 2026 Scientific Reports simulation found a newly started drug reaching half its target only after about 55 min, and reports no commercial product that compensates ([PMC13575159](https://pmc.ncbi.nlm.nih.gov/articles/PMC13575159/)).
- **Slow occlusion alarms at low flow.** A current premium pump lists 9 to 31 min to an occlusion alarm at 1 mL/h (Medfusion 4000 manual, 2022). A 2005 bench test of one brand measured up to 117 min at 0.5 mL/h (Donmez 2005).
- **Start-up delay** from mechanical slack: 3.6 to 74.5 min depending on syringe and rate (Neff 2007).
- **Context.** Bangladesh's special newborn care unit admissions grew from 81,397 (2017) to 148,209 (2023); neonatal mortality is 22 per 1,000 live births (MICS 2025, preliminary), and newborn units face frequent power cuts.

Full sources: [`reports/Eddy idea validation.md`](reports/Eddy%20idea%20validation.md) and [`research_notes/`](research_notes/).

## What Eddy does

| Feature | What it does | Where |
|---|---|---|
| **Interaction Guard** | Before a rate change on one channel is applied, a dead-volume transport model predicts what it does to the other drug's delivery on the shared line. If the swing is large, Eddy explains it and offers a staged change. The rate never changes until the user confirms. | [`src/core/transport.c`](src/core/transport.c), [`src/core/guardian.c`](src/core/guardian.c) |
| **Learned line model** | Recursive least squares learns each line's compliance and offset while it primes, then predicts the pressure the line should have. | [`src/core/line_model.c`](src/core/line_model.c) |
| **Earlier blockage alarms** | Four detectors run side by side on every channel (fixed limit, Doesburg-style 2xSD, line-model residual, a trained ML model), with a fixed hard pressure limit always underneath. They can only add alarms, never remove one. | [`src/core/detect.c`](src/core/detect.c), [`src/core/ml_detect.c`](src/core/ml_detect.c) |
| **Back-off after occlusion** | On an occlusion alarm the plunger backs off 0.05 mL so stored pressure does not reach the baby as a bolus when the line is cleared. | [`src/core/doser.c`](src/core/doser.c) |
| **Recovery from failure** | Every state change is journalled with `fsync`. After a crash or power cut both channels come back PAUSED with their delivered volume, and need one Resume. Crashed processes are restarted by QNX HAM. | [`src/core/journal.c`](src/core/journal.c), [`src/qnx/eddy_ham.c`](src/qnx/eddy_ham.c) |
| **Fault isolation** | One process per job, real-time priorities, a QNX security policy so the network-facing process cannot command a motor, and an Arduino that cuts motor power if the Pi's heartbeat stops for 300 ms. | [`src/qnx/`](src/qnx/), [`qnx/secpol/eddy.secpol`](qnx/secpol/eddy.secpol), [`firmware/supervisor/`](firmware/supervisor/) |
| **Live safety case** | Ten infusion-pump hazards (FDA / UPenn Generic Infusion Pump categories) each mapped to the code that mitigates it and to a test that breaks something on purpose. The dashboard shows each result and when it last ran. | [`safety/hazards.json`](safety/hazards.json), [`safety/run_safety.mjs`](safety/run_safety.mjs) |
| **Incident narrative** | After an alarm, a laptop tool turns the black-box journal into a plain-English report, then checks that every number in the text appears in the journal. The language model never touches pump control. | [`tools/narrative/`](tools/narrative/) |
| **Bedside dashboard** | Web monitor with the Eddy avatar. Alarms stay standard (colour, tone, text); the avatar explains an alarm after it fires and never softens, delays or hides one. | [`dashboard/`](dashboard/) |

## The rig

Two identical pump channels on one plywood board. Each channel is a NEMA17 stepper turning an M8 lead screw (1.25 mm pitch, 1/16 microstepping, about 0.26 uL per microstep) that pushes a 3D-printed carriage against the syringe plunger. A printed retainer traps the plunger so the syringe cannot siphon.

![CAD assembly](hardware/cad/renders/assembly_iso.png)

| Part | Role |
|---|---|
| Raspberry Pi 4 B, QNX 8.0 | Main controller |
| 2x A4988 stepper drivers | STEP/DIR from the Pi; ENABLE held by the Arduino, pulled up so motors are off by default |
| 2x HX710B + MPS20N0040D | Line pressure, one per channel, bit-banged from Pi GPIO through an air stub that keeps liquid off the sensor |
| Arduino Uno | Independent supervisor: cuts both drivers if the Pi heartbeat stops for 300 ms; sounds the alarm buzzer |
| L298N + 2 TT gear motors with printed cams | Motorised tube clamps, so blockage tests are repeatable and driven from the software |
| 12 V adapter sense divider | Mains-fail input on a Pi GPIO |

- Printed parts, print settings, assembly and a virtual fit check: [`hardware/cad/README.md`](hardware/cad/README.md).
- Every wire, step by step: [`hardware/wiring/eddy-wiring-steps.pdf`](hardware/wiring/eddy-wiring-steps.pdf); soldered version: [`hardware/wiring/eddy-soldering-guide.pdf`](hardware/wiring/eddy-soldering-guide.pdf).
- Pin map: [`src/core/config.h`](src/core/config.h).

## Software architecture on QNX

```
 dashboard (laptop, browser)
        | TCP 7070, JSON lines
        v
     bridge  ------MsgSend------>  guardian  ------MsgSend------>  doser A, doser B
  SCHED_SPORADIC               SCHED_FIFO 35                       SCHED_FIFO 40
  no right to reach a doser    10 ms timer pulse                   STEP/DIR to the A4988s
  (secpol)                     line model, detectors, ML,
                               Interaction Guard, alarms,
                               fsync journal, heartbeat
                                 |  read()            \  MsgSend
                                 v                     v
          press_rm: /dev/eddy/press0, press1          clamp (tube-clamp motors)
          resource manager, sampler SCHED_FIFO 30
          HX710B over GPIO (or simrig on the virtual target)

  HAM (or eddy_super) restarts any Eddy process that dies.
  The guardian pauses a channel whose doser stops answering and raises SENSOR_FAULT
  when pressure samples stop for 500 ms.
  Arduino: watches the guardian's heartbeat pin; cuts motor ENABLE if it stops.
```

The control logic lives in a portable C11 core ([`src/core/`](src/core/)) with no OS headers, so the same code runs in the QNX processes, in the host simulator and in the unit tests. The QNX processes in [`src/qnx/`](src/qnx/) wrap it with message passing, a resource manager, timers, real-time scheduling, HAM and direct GPIO access.

Only the guardian may command a doser; the bridge only talks to the guardian. The QNX security policy enforces this: the network-facing bridge has no right to connect to a doser channel.

## Evidence of QNX use

| QNX feature | File and function |
|---|---|
| Native message passing (`name_attach`, `MsgReceive`, `MsgSend`, `MsgReply`) | [`src/qnx/guardian_proc.c`](src/qnx/guardian_proc.c) `send_steps()`, `main()`; [`src/qnx/doser_proc.c`](src/qnx/doser_proc.c) `main()`; [`src/qnx/clamp_proc.c`](src/qnx/clamp_proc.c) `main()`; [`src/qnx/ipc.h`](src/qnx/ipc.h) message types |
| Resource manager (`resmgr_attach`, `iofunc_*`, custom `io_read`) | [`src/qnx/press_rm.c`](src/qnx/press_rm.c) `io_read()`, `main()`: publishes `/dev/eddy/press0` and `/dev/eddy/press1` |
| Timer pulses driving a 100 Hz control loop (`timer_create`, `SIGEV_PULSE_INIT`) | [`src/qnx/guardian_proc.c`](src/qnx/guardian_proc.c) `main()`, pulse at priority 35 |
| Real-time scheduling (`SCHED_FIFO`, `SCHED_SPORADIC`) | [`src/qnx/qnx_common.c`](src/qnx/qnx_common.c) `set_fifo()`, `set_sporadic()`; dosers 40, guardian 35, sampler 30, bridge sporadic |
| High Availability Manager (`ham_attach`, `ham_condition(CONDDEATH)`, `ham_action_restart`) | [`src/qnx/eddy_ham.c`](src/qnx/eddy_ham.c) `watch()` |
| Own supervisor when HAM is not running (`spawn`, `waitpid`) | [`src/qnx/eddy_super.c`](src/qnx/eddy_super.c) |
| Direct hardware access (`ThreadCtl(_NTO_TCTL_IO)`, `mmap_device_memory`, `InterruptDisable`, `ClockCycles`) | [`src/qnx/gpio_bcm2711.c`](src/qnx/gpio_bcm2711.c) `gpio_open()`, `hx_read_frame()`: HX710B bit-bang with each clock-high phase timed in ns |
| Security policy (secpol): one type per process, enforced at boot | [`qnx/secpol/eddy.secpol`](qnx/secpol/eddy.secpol), recorded by `secpolgenerate`, then `bridge_t` loses `channel_connect:doser_t`; [`qnx/vm/secpol.sh`](qnx/vm/secpol.sh) |
| Power-loss journal and recovery | [`src/qnx/guardian_proc.c`](src/qnx/guardian_proc.c) `journal_write()` (`fsync`), `recover()`; [`src/core/journal.c`](src/core/journal.c) |
| QNX images | [`qnx/vm/run_qemu.sh`](qnx/vm/run_qemu.sh) builds a QNX 8 x86_64 image with `mkqnximage` and runs the tests in it; the Pi runs the QNX 8 quick start image |

## How blockages are detected

Every channel runs all detectors at once. Any one of them can raise an alarm; none can cancel another's.

| Detector | Rule | Source |
|---|---|---|
| Hard limit | Pressure above 300 mmHg | Standard pump practice |
| Fixed threshold | Pressure above a calibrated limit (50 mmHg on our rig) | Standard pump practice |
| 2xSD | 10 s mean pressure above the mean plus two standard deviations of a 120 s baseline | Doesburg 2021 |
| Residual | CUSUM on measured minus expected pressure from the learned line model | Model-based detection, ours on this rig |
| ML | Gradient-boosted trees (200 trees, 13 causal pressure-trend features), probability at least 0.99 for 5 s | Trained here, see below |

The residual detector waits 40 s after a start, resume or rate change, because the stepper's start-up jolt looked like a blockage on the real rig. The fixed and hard limits stay active throughout.

The ML model is trained on randomised simulator episodes that include the disturbances seen on the bench (start-up jolts, pause and resume, rate changes, syringe height steps, tube bumps, sensor drift). [`tools/ml/gen_dataset.c`](tools/ml/gen_dataset.c) runs the real guardian code against the rig simulator, [`tools/ml/train.py`](tools/ml/train.py) trains and scores it against the classic detectors, and [`tools/ml/export_c.py`](tools/ml/export_c.py) writes the model as plain C ([`src/core/ml_model.c`](src/core/ml_model.c)) with golden vectors so a unit test proves the C port matches Python.

## Results

Every number below comes from our simulator, the QNX virtual target or the safety-case runner, and is labelled as such. Measurements on the physical rig are not in this table.

**Time to occlusion alarm, simulated** (median of 10 trials, 20 mL syringe; data [`data/sim_trials.csv`](data/sim_trials.csv), chart [`docs/results/time_to_alarm.png`](docs/results/time_to_alarm.png)):

| Rate | Eddy (residual) | 2xSD baseline | Fixed threshold |
|---|---|---|---|
| 0.25 mL/h | 40 s | 60 s | no alarm in the trial window |
| 0.5 mL/h | 23 s | 43 s | no alarm in the trial window |
| 1 mL/h | 14 s | 38 s | 62 min |

For comparison, the Medfusion 4000 manual lists 9 to 31 min at 1 mL/h (manufacturer specification, not our measurement).

![Time to alarm](docs/results/time_to_alarm.png)

**Detectors on 1,000 held-out simulated episodes** with randomised line physics and bench-like disturbances, about half of them blocked (`build/ml/results.json` from the ML pipeline below; the shipped model in `src/core/ml_model.c` is reproduced exactly by it):

| Detector | Blockages caught | Median time to alarm | Episodes with a false alarm |
|---|---|---|---|
| **ML (gradient-boosted trees)** | **94.9%** | **44 s** | **0.5%** |
| 2xSD baseline | 79.8% | 148 s | 11.7% |
| Fixed threshold, 50 mmHg | 55.3% | 154 s | 19.8% |
| Fixed hard limit, 300 mmHg | 0% | none | 0% |
| Residual alone | 97.2% | 14 s | 85.0% |

At 1 mL/h or less the ML detector caught 89.5% of blockages (median 65 s). The residual detector is the fastest but also raised false alarms in most of these disturbed episodes, which is why the ML detector was added. All numbers in this table are simulated.

**Fault tests on QNX 8.0** (x86_64 under QEMU, simulated rig, real time; [`qnx/vm/procs_test.sh`](qnx/vm/procs_test.sh)):

| Fault injected | Result |
|---|---|
| Doser A killed while priming | guardian paused channel A at once |
| Pressure resource manager killed | SENSOR_FAULT within 3 s |
| Line open after both faults | no false alarm |
| Line A blocked | occlusion alarm |
| All processes killed (power cut) | restored from the journal, channel A PAUSED |
| press_rm and guardian killed under HAM | HAM restarted both; the guardian restored from the journal |
| Security policy enforced (`--secpol=secure`) | Eddy runs; a `bridge_t` process opening a doser channel gets "Operation not permitted"; `guardian_t` connects |

**Safety case, simulator** ([`safety/run_safety.mjs`](safety/run_safety.mjs) `--sim`): 7 of 7 simulator checks pass; 3 more (heartbeat loss, process crash, secpol) need the rig or QNX and are covered by the QNX tests above and `bench hbloss` on the rig.

| Hazard | Measured in the simulator |
|---|---|
| H1 Low-flow occlusion | alarm 14 s after blockage at 1 mL/h (RESIDUAL) |
| H2 Bolus on release | plunger backed off 0.046 mL after the alarm |
| H3 Sensor failure | SENSOR_FAULT raised, channel stopped |
| H6 Power loss | restored PAUSED, delivered volume kept |
| H8 Empty syringe | EMPTY alarm |
| H9 Rate change during alarm | rejected |
| H10 Interaction Guard | predicted +100% for drug A on a rate change; 11 steps keep it within 9%; rate unchanged until confirmed |

**Incident narrative:** a sample report for a simulated incident is in [`docs/results/sample_incident_simulated.md`](docs/results/sample_incident_simulated.md).

## Build and run

**QNX version:** QNX SDP 8.0 (free non-commercial licence). **Targets:** Raspberry Pi 4 B (aarch64le, QNX 8 quick start image) and QEMU x86_64 (`mkqnximage`). **Toolchain:** `qcc` (GCC 12.2) from SDP 8.0, all code built with `-Wall -Wextra -Werror`.

### Prerequisites

| For | Needs |
|---|---|
| Host tests and simulator | gcc (MSYS2 on Windows, or any gcc / clang) and make |
| QNX builds | QNX SDP 8.0 at `~/qnx800`, Git Bash or Linux |
| QNX virtual target | QEMU (`qemu-system-x86_64`) |
| Dashboard, safety case, trials, narrative | Node.js 20 or later |
| Charts and ML training | Python 3 with numpy, pandas, matplotlib, scikit-learn |
| Arduino supervisor | `arduino-cli` with the `arduino:avr` core |

### 1. Try it on a laptop (no QNX, no hardware)

```sh
make                                # control core, host simulator and unit tests
make test                           # 12 test programs, prints ALL PASS
node dashboard/server.mjs --sim     # then open http://localhost:8080
```

The dashboard runs the host simulator. Start both pumps, change a rate to see the Interaction Guard, press **Block A** to see a blockage alarm, **Pull plug** to see the paused recovery.

### 2. QNX builds and the virtual target

```sh
. qnx/env.sh                        # QNX toolchain
make -C qnx                         # Raspberry Pi 4 build -> build/qnx-aarch64le/
make -C qnx ARCH=x86_64             # virtual target build -> build/qnx-x86_64/
sh qnx/vm/run_qemu.sh               # QNX VM: unit tests + fault tests, prints PASS/FAIL
MODE=demo sh qnx/vm/run_qemu.sh     # QNX VM running Eddy under HAM, bridge on localhost:7070
node dashboard/server.mjs --pi 127.0.0.1
sh qnx/vm/secpol.sh                 # record and enforce the security policy in the VM
```

### 3. The Raspberry Pi

Flashing, deploying, the bench tools and calibration: [`docs/pi-setup.md`](docs/pi-setup.md). In short:

```sh
sh qnx/deploy.sh <user>@<pi-ip>     # build and copy to ~/eddy on the Pi
# on the Pi, as root, in ~/eddy:
sh eddy-start.sh sim                # simulated rig
sh eddy-start.sh                    # sensors and motors
sh eddy-start.sh ham                # same, under QNX HAM
# on the laptop:
node dashboard/server.mjs --pi <pi-ip>
```

On Windows, [`tools/eddy-dashboard.cmd`](tools/eddy-dashboard.cmd) opens the dashboard with a Simulation / Live pump switch; **Live pump** starts Eddy on the Pi over SSH with the saved calibration. [`tools/eddy-dashboard-ipad.cmd`](tools/eddy-dashboard-ipad.cmd) (`--lan`) also serves a tablet on the same Wi-Fi, which must open the printed `?key=` link once; without the key every page, stream and command is refused.

### 4. Arduino supervisor

```sh
arduino-cli compile --fqbn arduino:avr:uno firmware/supervisor
arduino-cli upload  --fqbn arduino:avr:uno -p <port> firmware/supervisor
```

### 5. Tools

```sh
node safety/run_safety.mjs --sim                                      # live safety case -> dashboard Safety tab
node tools/trials/run_trials.mjs --sim --rate 1 --n 10 --out data/sim_trials.csv
python tools/analysis/plot_trials.py data/sim_trials.csv docs/results
node tools/narrative/narrate.mjs <journal> --out incident.md          # needs OPENROUTER_API_KEY, GROQ_API_KEY or ANTHROPIC_API_KEY
```

ML pipeline (writes to `build/ml/`, about 20 to 30 min on a laptop):

```sh
mkdir -p build/ml
gcc -std=c11 -O2 -D_USE_MATH_DEFINES -o build/gen_dataset tools/ml/gen_dataset.c src/core/*.c -lm
./build/gen_dataset 0 2000 build/ml/train1
./build/gen_dataset 2000 2000 build/ml/train2
./build/gen_dataset 4000 1000 build/ml/test
python tools/ml/train.py            # build/ml/results.json
python tools/ml/export_c.py         # regenerate src/core/ml_model.c and tests/ml_golden.h
```

## Tests

| Suite | Command | Checks |
|---|---|---|
| Control core, host | `make test` | 12 programs, 227 checks |
| Control core, QNX 8 | `sh qnx/vm/run_qemu.sh` | 11 programs on QNX x86_64 (the Arduino logic test runs on the host only) |
| QNX processes and fault injection | `sh qnx/vm/run_qemu.sh` | see the fault table above |
| Safety case | `node safety/run_safety.mjs --sim` | 7 hazards in the simulator |
| Dashboard server | `node --test dashboard/test/server.test.mjs` | 6 tests |
| Incident narrative | `cd tools/narrative && node --test test/*.test.mjs` | 7 tests |
| Chart script | `python -m pytest tools/analysis` | 3 tests |
| Arduino supervisor | `make test` (`test_supervisor`) and `arduino-cli compile` | timeout and cut-off logic |
| Printed parts fit | `blender --background --factory-startup --python hardware/cad/fit_check.py` | [`hardware/cad/fit_report.txt`](hardware/cad/fit_report.txt) |

## Repository layout

| Path | What it is |
|---|---|
| [`src/core/`](src/core/) | Portable C11 control core: doser, line model, detectors, ML detector, Interaction Guard, guardian state machine, journal, protocol, rig simulator, HX710B frame decoding |
| [`src/qnx/`](src/qnx/) | QNX processes (press_rm, doser, guardian, bridge, clamp, simrig, eddy_ham, eddy_super, eddyctl), GPIO access and the bench tools (hxbench, hxdiag, bench, jog) |
| [`src/hostsim/`](src/hostsim/) | Host simulator that the dashboard runs without QNX |
| [`tests/`](tests/) | Unit tests for the core and the Arduino logic |
| [`qnx/`](qnx/) | QNX Makefile, toolchain setup, VM image and tests, security policy, Pi start and deploy scripts, target check |
| [`dashboard/`](dashboard/) | Node server and web dashboard (monitor and safety case) |
| [`safety/`](safety/) | Hazard list and the safety-case runner |
| [`firmware/supervisor/`](firmware/supervisor/) | Arduino watchdog |
| [`hardware/`](hardware/) | Printed chassis (Blender generator, STL, renders, fit check) and wiring guides |
| [`tools/`](tools/) | Trial runner, charts, ML pipeline, incident narrative, rig test panel, Pi scripts |
| [`data/`](data/) | Open dataset of occlusion trials, with its own [README](data/README.md) |
| [`docs/`](docs/) | Pi setup guide and result files |
| [`reports/`](reports/), [`research_notes/`](research_notes/) | Validation research and sources |
| [`branding/`](branding/) | Eddy sticker sheet |
| [`Plan.md`](Plan.md) | Project plan and progress log |

## Prior art

Every Eddy feature has prior art, and we cite it:

- Shared-line transport and staged changes: Konings 2017 (dead-volume model), a UMC Utrecht bedside tool, MGH patent US10758672; dose swings measured by Snijder 2016.
- Fast and co-occlusion detection: Doesburg 2021 (tested at 1 to 32 mL/h).
- Start-up slack and post-occlusion bolus: Neff 2007, EP1188454, US11850395.
- Safety case structure: the FDA / UPenn Generic Infusion Pump (GPCA) hazard analysis.

What we add is the combination: as far as we found, the first open-source, on-device, real-time implementation of Doesburg-style detection together with a Konings-style shared-line transport model, on a real-time OS, running on real hardware, with a safety case checked by fault injection on the device.

## Limitations

- **Research prototype, not a medical device.** No clinical validation; water and dye only.
- **Simulated numbers.** The alarm times and ML scores above come from our simulator. The simulator models compliance, noise and the disturbances seen on the bench, but a real line is softer and noisier.
- **Security policy and HAM fault tests** are shown on the QEMU target. On the Pi, Eddy runs under `eddy_super` or HAM; the policy is not yet enforced in the Pi's boot image.
- **No custom boot image yet.** Recovery after a power cut works from the journal, but the Pi boots the standard quick start image and Eddy is started by script.
- **Sensor B stand-in.** `press_rm -dummyb` (enabled on the Pi by the file `~/eddy/dummy-b`) replaces a broken sensor B with a steady synthetic signal so pump B can still run. While it is on, line B is not monitored for blockages. It is off by default.
- **Line volumes** are fixed in [`src/qnx/guardian_proc.c`](src/qnx/guardian_proc.c) (0.5 mL per own line, 1.0 mL shared) and must match the tubing used.

## Licence

[MIT](LICENSE)
