# Eddy: Intelligence in Every Infusion

**Eddy is an open-source, two-channel syringe-pump safety system on QNX 8.0 that sees what one drug's rate change does to another on a shared newborn IV line, catches blockages sooner, and comes back safely after a crash or a power cut.**

Two stepper-driven syringe pumps feed one shared line. A Raspberry Pi 4 running QNX 8.0 reads a pressure sensor on each line, predicts how drugs mix in the line before a rate change is applied, runs five blockage detectors at once (including a trained model), and journals every state change so a power cut loses nothing. An independent Arduino cuts motor power if the Pi ever stops answering. It is not a simulation dressed up as a product: **we built the two-pump rig, wired it, brought every subsystem up on the bench and ran Eddy on it under QNX**, and we **trained our own machine-learning blockage detector** that runs inside the QNX control loop.

- **Live demo:** [ahammadshawki8.github.io/Eddy](https://ahammadshawki8.github.io/Eddy/) (the real dashboard replaying a recorded session of the Eddy simulator, no install)
- **Code:** [github.com/ahammadshawki8/Eddy](https://github.com/ahammadshawki8/Eddy) (MIT licence)
- **Built on:** QNX SDP 8.0, Raspberry Pi 4 B (aarch64le) and QEMU x86_64
- **Category:** Robotics & Medical, plus Best Use of QNX-specific Technologies

> **Try it in 60 seconds (no QNX, no hardware needed)**
> 0. Fastest: open the [live demo](https://ahammadshawki8.github.io/Eddy/) and watch a full session play out.
> 1. `git clone https://github.com/ahammadshawki8/Eddy && cd Eddy`
> 2. `make && make test` (227 checks, prints ALL PASS)
> 3. `node dashboard/server.mjs --sim`, then open http://localhost:8080
> 4. Start both pumps, raise pump B's rate to see the Interaction Guard, press **Block A** to see a blockage alarm, press **Pull plug** to watch Eddy come back paused.
> 5. On QNX: `. qnx/env.sh && sh qnx/vm/run_qemu.sh` boots a QNX 8 image and runs every unit and fault test inside it.

Research prototype, not a medical device.

![Labelled photo of the Eddy rig: printed pumps A and B, shared line with pressure sensors, Raspberry Pi 4 on QNX, tube clamps, line outlet and the dashboard on an iPad](https://ahammadshawki8.github.io/panaroma/files/81ff0be4-c6b7-41aa-a9ee-a2aea9b9f724.png)
*The real rig, built from real parts and running QNX 8.0 on a Raspberry Pi 4.*

---

## 3:10 a.m., bed 4

Rumana is the only nurse on the night shift of a newborn unit in Dhaka. Baby Nabil in bed 4 is two days old and weighs 1.4 kg. Two syringe pumps feed one thin line into his hand: dextrose as the carrier, and dopamine at a fraction of a millilitre per hour to hold his blood pressure up.

At 3:10 his sugar is low, so Rumana raises the dextrose rate. It is the right decision. Neither pump complains, because each pump only knows its own rate.

But the dopamine that was already sitting in the shared line is now pushed into Nabil faster than anyone ordered. His blood pressure jumps. Twenty minutes later, after the old line has flushed, it sags again. No screen ever showed her why.

At 3:40 the power drops, as it often does. The pumps' old batteries give up. When the lights come back, nobody is sure how much of either drug Nabil actually received.

Rumana and Nabil are imagined. Every number around them is not.

**We built Eddy for the nurse who has to make that call at 3 a.m., and for the baby on the end of the line.**

## Inspiration

- **Shared lines change doses that nobody changed.** When one pump on a shared neonatal line changes rate, the other drug's delivery swings by **+48.2% / -32.5%** ([Snijder 2016](https://pubmed.ncbi.nlm.nih.gov/27497614/)).
- **The delay is long, and nothing on the market corrects it.** A 2026 Scientific Reports simulation found a newly started drug reaching half its target only after **about 55 minutes**, and reports no commercial product that compensates ([PMC13575159](https://pmc.ncbi.nlm.nih.gov/articles/PMC13575159/)).
- **Blockages at newborn rates are caught late.** Even a current premium pump lists **9 to 31 minutes** to an occlusion alarm at 1 mL/h ([Medfusion 4000 manual, 2022](https://www.icumed.com/media/ipelltd0/10024593-002_enpdf-medfusion-4000-v16-122022.pdf)).
- **Slack in the syringe delays the start.** Start-up delay ranges from **3.6 to 74.5 minutes** depending on syringe and rate ([Neff 2007](https://pubmed.ncbi.nlm.nih.gov/17261217)).
- **The need is growing where we live.** Bangladesh's special newborn care admissions rose from **81,397 in 2017 to 148,209 in 2023** ([D4I brief](https://data4impactproject.org/wp-content/uploads/2024/07/Technical-Brief_small-and-sick-newborns_FS-24-701-D4I_508c.pdf)); neonatal mortality is **22 per 1,000 live births** ([UNICEF, MICS 2025 preliminary](https://www.unicef.org/bangladesh/en/stories/stronger-start-newborns-and-new-moms)); and hospitals report repeated power cuts ([The Daily Star](https://www.thedailystar.net/news/bangladesh/news/power-cuts-leave-barishal-hospitals-struggling-4266586)).

![Three numbers: +48.2% dose swing on a shared line, 55 min for a new drug to reach half its target, 9 to 31 min to an occlusion alarm at 1 mL/h](https://ahammadshawki8.github.io/panaroma/files/44b02a3d-cdc2-41f3-a2d0-26ef07cf3177.png)
*The problem in three cited numbers.*

Every pump in that unit is smart about itself and blind to its neighbour. **So we asked a different question: what if the pumps on one line thought as one system, on an operating system built for exactly this kind of job?**

## What it does

Eddy watches the whole line, not one syringe. Here is what the nurse sees.

**1. Set up two drugs on one line.** The dashboard shows both pumps feeding a shared line into the baby, with live pressure for each line, the mix entering the line and the time it takes to reach the baby. The first start of each pump primes the line, and while it primes, Eddy learns how that line behaves.

![Dashboard: both pumps start, prime and learn their lines, then run](https://ahammadshawki8.github.io/panaroma/files/8dc2eb5f-c7e5-484d-8990-d0e36513ec8e.gif)
*Both pumps start, prime and learn their lines, then run (simulator, sped up).*

**2. Change a rate, and see the consequence first.** When the nurse raises pump B, Eddy's **Interaction Guard** predicts what that does to drug A, which is already in the shared line. If the swing is large, Eddy explains it in plain words and offers **Change in steps**: a staged change that keeps drug A close to its prescribed delivery. Nothing changes until the nurse confirms. In our simulator test, a rate change that would have pushed drug A **+100%** was staged into 11 steps that kept it **within 9%** ([safety-results.json](https://github.com/ahammadshawki8/Eddy/blob/main/dashboard/public/safety-results.json)).

![Interaction Guard dialog: changing pump B affects drug A, +100% peak, staged in 11 steps within 9%](https://ahammadshawki8.github.io/panaroma/files/96e62360-2456-44b1-b013-bbba51d812a4.gif)
*The Interaction Guard: raising pump B would push drug A +100%; changing in steps keeps it within 9% (simulator).*

**3. Block the line, and Eddy catches it.** A motorised clamp on the rig pinches the tube shut. Pressure starts to rise. Five detectors watch every channel at once, and any one of them can stop the pump. The pump stops, backs the plunger off 0.05 mL so the trapped pressure does not reach the baby as a bolus when the line is cleared, and raises a standard alarm on screen and on the rig's own buzzer. One click silences both for two minutes; a new alarm sounds again at once.

![Dashboard: line A is blocked, the line turns red, pump A alarms with a standard banner](https://ahammadshawki8.github.io/panaroma/files/a22ac37f-7291-4d7f-a21b-bea8123a7f5d.gif)
*Line A is blocked: pressure climbs, Eddy alarms with a standard red banner and stops pump A (simulator).*

![A gear motor turns a printed cam that pinches the tube shut](https://ahammadshawki8.github.io/panaroma/files/b929f02d-adf4-41a9-93e5-fb49f63feb0c.gif)
*On the real rig, a motorised cam pinches the line, so every blockage test is repeatable (slowed down).*

**4. Pull the plug, and Eddy remembers.** Every state change is written to a journal with `fsync`. After a crash or a full power cut, both channels come back **PAUSED** with their delivered volume intact, and need one press of Resume. No silent restart at the wrong rate.

![Dashboard after a power cut: state recovered from the journal, both pumps paused, then resumed](https://ahammadshawki8.github.io/panaroma/files/3b2983a5-2e95-4fc6-bc42-35b507132f46.gif)
*Power cut: Eddy comes back with its state recovered from the journal, both pumps paused, then resumed with one press each (simulator).*

**5. Read what happened.** After an alarm, Eddy writes a plain-English incident report from its black-box journal, then checks that every number in the report appears in the journal itself ([sample report](https://github.com/ahammadshawki8/Eddy/blob/main/docs/results/sample_incident_simulated.md)).

**6. Trust it because it is tested.** A live **safety case** maps each infusion-pump hazard from the FDA and UPenn Generic Infusion Pump analysis to the code that mitigates it and to an automated test that breaks something on purpose. The dashboard shows each result and when it last ran.

The avatar, Eddy, explains what is happening, but alarms stay standard: red and yellow priority colours, tones and text. Eddy may explain an alarm after it fires. It never softens, delays or hides one.

## Proven on the real rig

Most pump projects in this hackathon stop at an emulator. We built the hardware, and we tested it piece by piece before we trusted it as a whole.

**Every subsystem has its own bench test, run on the Pi under QNX.** We wrote a QNX tool for each part of the rig, so a fault is found where it lives, not guessed at from the dashboard:

| Subsystem | QNX bench tool | What it proves on the real rig |
|---|---|---|
| Pressure sensors | `hxdiag`, `hxbench` | Each HX710B answers, and every frame's clock timing is checked in nanoseconds |
| Syringe drive | `jog` | Both NEMA17 channels drive their carriages, with a live Arduino heartbeat |
| Tube clamps | `bench clamp` | Each cam closes and opens its line; half-turn time measured per motor (about 0.27 s for the metal-gear clamp) |
| Arduino supervisor | `bench hbloss` | The heartbeat is frozen on purpose: the Arduino must cut both stepper drivers and sound the buzzer |
| Alarm line | `bench alarm` | The Pi raises the alarm line and the rig buzzer answers |

**Calibration lives on the Pi.** A bench test panel runs those tools over SSH and saves the real numbers (sensor counts per mmHg, clamp close and open times, the blockage limit) to the Pi, and the pump software starts with them. The blockage limit on our rig is calibrated to 50 mmHg.

**Then the whole system, end to end.** With the calibration loaded, the dashboard's **Live pump** switch starts Eddy on the Pi. Both pumps prime and run; pressing **Block A** drives the real clamp shut, the pressure on line A climbs, Eddy stops pump A and the alarm sounds on the dashboard and on the rig's own buzzer together. One click silences both; unblock, resume, and the rig is dosing again. We ran this loop on the bench from a laptop and from an iPad over Wi-Fi.

**The real rig made the software better.** Hardware found problems no simulator would have shown us, and each one became a fix and a test:
- The stepper's start-up jolt looked like a blockage 5 to 35 s after every resume. That jolt is now part of the ML training data, and the residual detector waits 40 s after any start.
- An unplugged pressure sensor read as a perfect zero. Eddy now rejects all-zero and all-one frames and pulls the data line up, so a missing sensor raises a fault instead of a fake reading.
- The as-cut lead screws were 5 mm shorter than designed. We re-ran the virtual fit check on the as-built lengths instead of reprinting, and it passes.

![Both syringes, red and blue, held in their printed carriages](https://ahammadshawki8.github.io/panaroma/files/485b75b0-2f50-4bdb-98c4-af31eb932af3.gif)
*The real rig running: both printed pumps with their syringes (slowed down).*

## A real run on QNX

This is one end-to-end run of the full QNX process set on a QNX 8.0 virtual machine, from our automated fault test ([`qnx/vm/procs_test.sh`](https://github.com/ahammadshawki8/Eddy/blob/main/qnx/vm/procs_test.sh)). The rig is simulated; the operating system, the processes, the message passing and the timing are real.

- **t = 0:** QNX boots; the resource manager publishes `/dev/eddy/press0` and `/dev/eddy/press1`; the guardian reports "ready" with its boot-to-ready time.
- **Start channel A.** While it primes, we kill doser A. The guardian sees its doser stop answering and **pauses channel A at once**.
- **We kill the pressure resource manager.** The guardian raises **SENSOR_FAULT within 3 s** and stops the channel.
- **The line runs open for 200 s.** **No false alarm.**
- **We block line A.** Eddy raises an **occlusion alarm about 31 s later**, from its ML detector running inside the guardian on QNX.
- **We kill every Eddy process at once**, as a power cut would. On restart the guardian replays its journal: **channel A comes back PAUSED**, delivered volume kept.
- **Under QNX HAM, we kill press_rm and the guardian.** HAM restarts both, and the guardian restores its state from the journal.
- **With the security policy enforced**, a process running as the bridge's type tries to open a doser channel and gets **"Operation not permitted"**. The guardian's type connects.

## How we built it

### QNX is the heart of Eddy

Eddy is not an app that happens to run on QNX. Every safety promise it makes is kept by a QNX mechanism, and we can point to the line of code for each one:

| Eddy's promise | The QNX mechanism that keeps it |
|---|---|
| The motors obey only the safety logic | Message passing: only the guardian can `MsgSend` to a doser |
| The network can never move a motor | secpol: the bridge's type has no right to connect to a doser, enforced at boot |
| Dosing is never late because of the dashboard | `SCHED_FIFO` for dosing, `SCHED_SPORADIC` budget for the network bridge |
| A crash is a hiccup, not an outage | HAM restarts the process; the guardian restores from its journal |
| A sensor fault is seen, not missed | `press_rm` resource manager; no fresh sample in 500 ms means SENSOR_FAULT |
| Pressure is read precisely | Direct GPIO via `mmap_device_memory`, `InterruptDisable`, `ClockCycles` timing |
| The control loop keeps time | A 10 ms QNX timer pulse drives every decision |

Take QNX away and none of these hold. That is why we built Eddy on it.

![Eddy on QNX in four stages: press_rm senses, the guardian decides, the dosers act, the bridge shows; QNX HAM restarts any process; secpol gives the bridge no right to reach a motor](https://ahammadshawki8.github.io/panaroma/files/a5f20b98-2d41-4b3a-bc4b-2171e5355e70.png)
*Sense, decide, act, show: small isolated QNX processes with one authority over the motors.*

All control logic lives in one portable C11 core with no OS headers. The same code runs in the QNX processes, in a host simulator and in 227 unit checks. Thin QNX processes wrap it, each with one job and only the rights that job needs.

### QNX, feature by feature

- **Message passing.** Every process finds its peers with `name_attach` and talks with `MsgSend`, `MsgReceive` and `MsgReply`. Only the guardian may command a doser. Priority inheritance through `MsgSend` keeps the control path ahead of everything else. (`src/qnx/guardian_proc.c`, `doser_proc.c`, `clamp_proc.c`)
- **A real resource manager.** `press_rm` publishes `/dev/eddy/press0` and `/dev/eddy/press1` with `resmgr_attach` and a custom `io_read`. Anything that can `read()` a file can read line pressure. (`src/qnx/press_rm.c`)
- **Deterministic timing.** A QNX timer delivers a pulse every 10 ms to the guardian (`timer_create`, `SIGEV_PULSE_INIT`). Dosers run at `SCHED_FIFO` 40, the guardian at 35, the sampler at 30, and the network bridge under `SCHED_SPORADIC`, so a flood of dashboard traffic can never starve dosing. (`src/qnx/qnx_common.c`)
- **High Availability Manager.** `eddy_ham` registers every Eddy process with HAM (`ham_attach`, `ham_condition(CONDDEATH)`, `ham_action_restart`). Kill any process and HAM brings it back, and the guardian restores from its journal. (`src/qnx/eddy_ham.c`)
- **Security policy.** We recorded Eddy's real behaviour with `secpolgenerate`, gave every process its own type, then removed one right: the network-facing bridge cannot connect to a doser. Enforced at boot, the denial is proven by test. (`qnx/secpol/eddy.secpol`, `qnx/vm/secpol.sh`)
- **Direct hardware access.** `ThreadCtl(_NTO_TCTL_IO)` and `mmap_device_memory` map the Pi's BCM2711 GPIO. The HX710B pressure chips are bit-banged with `InterruptDisable` around each clock pulse, and every clock-high phase is timed with `ClockCycles()` so a corrupt frame is rejected, not trusted. (`src/qnx/gpio_bcm2711.c`)
- **Crash-consistent journal.** Every state change is written with `fsync`; on start, `recover()` replays it. (`src/qnx/guardian_proc.c`, `src/core/journal.c`)
- **QNX images.** `mkqnximage` builds a QNX 8 x86_64 image with Eddy and HAM inside; the same tests run there on every change. The Pi runs the QNX 8 quick start image.

### Five detectors, one rule: they can only add alarms

| Detector | What it looks for |
|---|---|
| Hard limit | Pressure above 300 mmHg, always on |
| Calibrated threshold | Pressure above the limit set for this rig |
| 2xSD | 10 s mean above a learned baseline plus two standard deviations ([Doesburg 2021](https://pmc.ncbi.nlm.nih.gov/articles/PMC8555317)) |
| Residual | Measured pressure drifting from what the learned line model expects |
| ML | Gradient-boosted trees over 13 pressure-trend features, alarm after 5 s of high confidence |

The **learned line model** uses recursive least squares while the line primes to learn its compliance and offset.

### A blockage detector we trained ourselves

Classic detectors force a trade: fast ones cry wolf, quiet ones are slow. Our own rig showed us exactly why: a stepper's start-up jolt looks like the first seconds of a blockage. So we trained a model to tell them apart.

- **Our own dataset.** A generator (`tools/ml/gen_dataset.c`) runs the real guardian code against our rig simulator with randomised line physics and every disturbance we saw on the bench: start-up jolts, pauses and resumes, rate changes, syringe height steps, tube bumps and slow sensor drift. About half of the episodes contain a full or partial blockage at a random moment, sometimes right after a resume, the case that fooled the classic detectors.
- **Training.** 4,000 episodes: 3,200 to fit a gradient-boosted tree model (200 trees, 13 causal pressure-trend features), 800 to choose the alarm threshold so that at most 1% of episodes raise a false alarm.
- **An honest test.** 1,000 episodes the model never saw. **AUC 0.992. 94.9% of blockages caught, median 44 s, a false alarm in 0.5% of episodes.** The 2xSD baseline caught 79.8% with false alarms in 11.7%; a fixed threshold caught 55.3% with 19.8%.
- **Shipped as C, running on QNX.** The trained model is exported to plain C with no runtime dependencies, and a unit test proves the C port matches Python on 2,700 rows. It runs inside the guardian on QNX once a second. In our QNX fault test it caught the blocked line about 31 s after the block.
- **It can only add safety.** The model is one of five detectors. The hard limit, the calibrated threshold, 2xSD and the residual detector keep running underneath; the model cannot cancel their alarms.

![Simulated results: time to occlusion alarm per rate for Eddy, 2xSD and a fixed threshold; and on 1,000 held-out episodes, blockages caught and false alarms for the ML detector, 2xSD and a threshold](https://ahammadshawki8.github.io/panaroma/files/cf3e63e0-3d3d-4054-af0a-44b6adae636f.png)
*Simulated results from the open repository ([dataset](https://github.com/ahammadshawki8/Eddy/tree/main/data)).*

**Results, all simulated and labelled as such:**

| Rate | Eddy (residual) | 2xSD baseline | Fixed threshold |
|---|---|---|---|
| 0.25 mL/h | 40 s | 60 s | no alarm in the trial window |
| 0.5 mL/h | 23 s | 43 s | no alarm in the trial window |
| 1 mL/h | 14 s | 38 s | 62 min |


### The rig

![Tausif's 3D model of the Eddy rig: the assembled rig and an exploded view with syringe, printed mounts, lead screws, NEMA17 motors, Pi 4, Arduino and drivers](https://ahammadshawki8.github.io/panaroma/files/2c81badf-9069-414b-8fdd-f140807ed6ee.png)
*Every part modelled in 3D by Tausif before it was printed and wired.*

![NEMA17 motors, couplers and lead screws turning](https://ahammadshawki8.github.io/panaroma/files/20657b48-e12a-4138-ac2f-305e8f89c6d3.gif)
*The drive train: NEMA17 motors turn the M8 lead screws through their couplers (slowed down).*

- **Mechanics.** Each channel: a NEMA17 stepper, an M8 lead screw at 1.25 mm pitch with 1/16 microstepping (about 0.26 microlitres per microstep), a 3D-printed carriage and a retainer that traps the plunger so the syringe cannot siphon. Every printed part is generated by a Blender script and passes a virtual fit check before it is printed.
- **Sensing.** An HX710B and MPS20N0040D pressure sensor per line, behind an air stub.
- **Motorised tube clamps.** Two gear motors with printed cams pinch each line on command, so every blockage test is repeatable and driven from the software.
- **Independent supervisor.** An Arduino watches the guardian's heartbeat pin. If it stops for **300 ms**, the Arduino pulls the stepper drivers' ENABLE line and sounds the buzzer. The drivers are pulled to "off" by default, so an unplugged or resetting supervisor also means motors off.
- **One alarm sound.** The guardian raises a dedicated alarm line to the Arduino, so the dashboard and the rig buzzer sound together and one Silence mutes both.

![The Raspberry Pi 4 running QNX, wired to the drivers and sensors](https://ahammadshawki8.github.io/panaroma/files/4b882d3b-7e2e-44b2-b132-e3d81493d706.gif)
*The Raspberry Pi 4 running QNX 8.0, wired to the drivers and pressure sensors (slowed down).*

### Safety and privacy by design

- The language model that writes incident reports runs on the laptop, reads only the journal, and never touches pump control. Every number it writes is checked against the journal.
- No patient data anywhere. Our lab tests use water and food colouring only.
- The dashboard over Wi-Fi needs an access key, refuses cross-origin commands and refuses unknown hosts.

## Challenges we ran into

- **The motor's first step looked like a blockage.** On the real rig, the stepper's start-up jolt made the residual detector fire 5 to 35 s after each resume. We made the residual detector wait 40 s after any start, resume or rate change while the hard and calibrated limits stay active throughout, and then trained the ML detector on exactly those jolts, so alarms stay early without the noise.
- **HAM and the Pi image were not one click away.** The Pi 4 image failed on a missing `libyuv` entitlement. We installed the dependency with the command-line tool and streamed the 12.5 GB image into a 2.3 GB flashable file. Where a target lacks HAM, our own supervisor (`eddy_super`) does the same job through `posix_spawn` and `SIGCHLD`.
- **A missing sensor read as a perfect zero.** A disconnected HX710B returned a "valid" 0. We added a pull-up on the data line and reject all-zero and all-one frames, with a unit test for each.
- **A half-learned model is dangerous.** After an interrupted prime, the residual detector trusted a model that had not finished learning. It now waits for the line to settle, and a fault test covers that exact path.

## Accomplishments that we're proud of

- **A real two-channel rig on QNX 8.0:** printed pumps, pressure sensors, motorised clamps and an independent Arduino, all driven by QNX processes on a Raspberry Pi 4.
- **227 unit checks** on the control core, also run on QNX 8 itself, plus fault-injection tests that kill processes, cut power and enforce the security policy inside a QNX VM.
- **Seven QNX-specific technologies used for real jobs:** message passing, a resource manager, timer pulses, FIFO and sporadic scheduling, HAM, secpol, and direct GPIO with interrupt control.
- **A hardware rig that works:** two printed pumps, two pressure sensors, motorised clamps and an Arduino watchdog, each brought up with its own QNX bench tool, then run end to end from the dashboard.
- **Our own trained ML detector:** 4,000 training episodes, AUC 0.992 and 94.9% of blockages caught on 1,000 unseen episodes with 0.5% false-alarm episodes, shipped as C and running inside the QNX control loop.
- **Everything open:** code, printed parts, wiring guides, dataset and the safety case, under MIT.

## What we learned

- **Safety is a property of the system, not of a pump.** The dangerous dose change in a shared line is invisible to each pump alone.
- **A microkernel makes failure ordinary.** Because every QNX process is isolated, killing one is a test case, not a catastrophe.
- **Real hardware lies in useful ways.** Jolts, drift and floating pins taught us more about detection than any clean simulation, and they became our training data.
- **Least privilege is easy to state and hard to prove.** Recording real behaviour with `secpolgenerate`, then removing one right, gave us a policy we could test.

## What's next

- **The full sweep on the rig** at 0.25, 0.5 and 1 mL/h, published to the open dataset.
- **Dye-based validation** of the Interaction Guard: predicted against measured drug delivery.
- **A custom QNX boot image** that boots straight to dosing-ready with the security policy enforced.
- **Clinician review** with newborn-unit staff in Dhaka, and a path toward a low-cost safety add-on for the pumps hospitals already own.

## Why Eddy deserves Best Robotics & Medical and Best Use of QNX

- **Technological implementation:** a real two-pump rig, tested subsystem by subsystem and end to end, driven by seven QNX technologies doing real jobs, proven by fault injection on a QNX 8 VM and 227 checks that also run on QNX.
- **Design:** a bedside dashboard where alarms stay standard and the avatar only explains, a trained detector that can only add alarms, and an Arduino that cuts the motors on its own.
- **Potential impact:** it targets a shared-line dosing error that, per a 2026 study, no commercial product compensates, in newborn units where admissions nearly doubled in six years.
- **Quality of the idea:** it treats the pumps on one line as one system, and puts that system on an RTOS built for safety.

## Above and beyond

We reviewed more than 10 public QNX 8 infusion-pump projects from this hackathon. They share one playbook: a resource manager, a kill-the-driver demo, one occlusion detector and a watchdog, run in an emulator. Eddy goes further on every axis:

| | Typical QNX pump entry | Eddy |
|---|---|---|
| Hardware | Simulated sensors in QEMU | A real two-pump rig, tested piece by piece and end to end |
| Channels | One infusion | Two pumps on one shared line, with the Interaction Guard |
| Blockage detection | One threshold | Five detectors, including our own trained ML model, compiled to C |
| Recovery | Restart a killed driver | HAM restarts, plus a journal that survives full power loss and restores PAUSED |
| Security | No security policy | secpol: the network-facing process cannot reach a motor, proven by test |
| Independent safety | Software watchdog | An Arduino that cuts motor power in hardware |
| Evidence | A demo | 227 unit checks, QNX fault tests and a live safety case |

## Research and sources

- Snijder et al. 2016, dose swings on shared lines: [PubMed 27497614](https://pubmed.ncbi.nlm.nih.gov/27497614/)
- Scientific Reports 2026, neonatal multi-infusion simulation: [PMC13575159](https://pmc.ncbi.nlm.nih.gov/articles/PMC13575159/)
- Doesburg et al. 2021, fast and co-occlusion detection: [PMC8555317](https://pmc.ncbi.nlm.nih.gov/articles/PMC8555317)
- Konings et al. 2017, compliance and dead-volume model: [PMC5240402](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC5240402/)
- Neff et al. 2007, start-up delay: [PubMed 17261217](https://pubmed.ncbi.nlm.nih.gov/17261217)
- Medfusion 4000 operator's manual, 2022: [ICU Medical](https://www.icumed.com/media/ipelltd0/10024593-002_enpdf-medfusion-4000-v16-122022.pdf)
- MGH patent US10758672, prediction and staged changes: [Google Patents](https://patents.google.com/patent/US10758672)
- Small and sick newborns in Bangladesh: [D4I technical brief](https://data4impactproject.org/wp-content/uploads/2024/07/Technical-Brief_small-and-sick-newborns_FS-24-701-D4I_508c.pdf)
- Neonatal mortality, MICS 2025 preliminary: [UNICEF Bangladesh](https://www.unicef.org/bangladesh/en/stories/stronger-start-newborns-and-new-moms)
- Hospital power cuts: [The Daily Star](https://www.thedailystar.net/news/bangladesh/news/power-cuts-leave-barishal-hospitals-struggling-4266586)
- FDA and UPenn Generic Infusion Pump hazard analysis (GPCA), the basis of our safety case
- Open-source foundations: QNX SDP 8.0 and QNX Everywhere, Node.js, scikit-learn, NumPy, pandas, matplotlib, Blender, Arduino

## Built with

qnx, qnx-neutrino, qnx-ham, secpol, c, raspberry-pi, arduino, qemu, node.js, javascript, html5, css3, python, scikit-learn, numpy, pandas, matplotlib, blender, 3d-printing, stepper-motors, hx710b, a4988, machine-learning, real-time-systems

## Team

- **Ahammad Shawki:** software: QNX processes, drivers, control core, ML detector, safety case, dashboard and firmware.
- **Ashfaq:** hardware: parts, mechanics, wiring, fluid path, bench tests and the demo video.
- **Tausif:** 3D design: the full rig modelled in Blender, from the printed parts to the electronics.

Eddy. **Intelligence in Every Infusion.**

---

## Other Devpost fields

**Elevator pitch (about 200 characters):** Open-source, QNX-powered neonatal infusion safety: two real pumps on one line, predicts dose swings before a rate change, catches blockages sooner, and recovers safely from crashes and power loss.

**Main technology requirement (QNX):**
- Native message passing between isolated processes (`name_attach`, `MsgSend`, `MsgReceive`): `src/qnx/guardian_proc.c`, `doser_proc.c`
- Resource manager publishing `/dev/eddy/press0` and `/dev/eddy/press1`: `src/qnx/press_rm.c` `io_read()`
- 100 Hz control loop on QNX timer pulses: `src/qnx/guardian_proc.c`
- `SCHED_FIFO` and `SCHED_SPORADIC`: `src/qnx/qnx_common.c` `set_fifo()`, `set_sporadic()`
- High Availability Manager: `src/qnx/eddy_ham.c` `watch()`
- Security policy, one type per process, enforced at boot: `qnx/secpol/eddy.secpol`
- Direct GPIO with `mmap_device_memory`, `InterruptDisable`, `ClockCycles`: `src/qnx/gpio_bcm2711.c`
- Builds with `qcc` from QNX SDP 8.0 for aarch64le (Pi 4) and x86_64 (QEMU)

**Testing instructions:**
1. No hardware: `make && make test`, then `node dashboard/server.mjs --sim` and open http://localhost:8080 (Node 20 or later, gcc). Start both pumps; change pump B's rate to see the Interaction Guard; press Block A for a blockage alarm; press Pull plug to see the paused recovery; open the Safety case tab.
2. On QNX: with QNX SDP 8.0 at `~/qnx800` and QEMU installed, `. qnx/env.sh && sh qnx/vm/run_qemu.sh` builds a QNX 8 image and prints PASS or FAIL for each unit and fault test. `MODE=demo sh qnx/vm/run_qemu.sh` then `node dashboard/server.mjs --pi 127.0.0.1` drives Eddy running on QNX from the dashboard.
3. On a Raspberry Pi 4: `docs/pi-setup.md` in the repo.

**Try it out links:** https://ahammadshawki8.github.io/Eddy/ (live demo), https://github.com/ahammadshawki8/Eddy (code)
