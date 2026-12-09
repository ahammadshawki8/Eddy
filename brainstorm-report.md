# QNX Global Hackathon: Idea Brainstorm Report

Date: 5 Dec 2026. Deadline: **15 Dec 2026, 2:00 PM ET (16 Dec, 1:00 AM Dhaka)**.
Team hardware: Raspberry Pi, Arduino, motor driver, DC motors, batteries, IR sensor, breadboard, cables. Extra budget: 5,000 BDT.

---

## Step 1: What the hackathon wants

### Rules that can disqualify you (quoted from the official rules)
- The repo "must show that the project genuinely builds for or runs on QNX 8.0, not merely that QNX 8.0 is named in the README."
- The repo must be public and have "an open source license file ... detectable and visible at the top of the repository page (in the About section)."
- The video must be "less than three (3) minutes", must "show the Project functioning on the device for which it was built", and must be public on YouTube. No copyrighted music.
- Build/run instructions must state "the QNX version, the target (hardware or QEMU), and the toolchain used."
- The project must be new, or "significantly updated", between 2 Nov and 15 Dec 2026.
- In the description, "identify the relevant files, functions, output, or demonstration" that prove the QNX connection.
- Judges "may choose to judge based solely on the text description, images, and video", so **the video is the product**.

### Judging (Stage 2, all four weighted equally)
1. **Technological Implementation:** real engineering that genuinely runs on QNX 8.0.
2. **Design:** "a complete, coherent product experience, not just a technical proof of concept."
3. **Potential Impact:** "a credible, specific case for solving a real problem in a market QNX serves" **and** "why a real-time foundation like QNX is the right choice."
4. **Innovation & AI Creativity:** a non-obvious use of QNX, plus genuine domain understanding.

Tie-break order: Tech > Design > Impact > Innovation. Judging "may utilize ... automated AI-driven analysis", so the README and description must be explicit and easy to scan.

### Prizes and stacking
- Grand Prize: $10k, a podcast episode and a coffee chat with the QNX CEO.
- Best of each category: $4k. Runner-up: $2k. Three honorable mentions: $1k each.
- Bonus prizes, $3.5k each:
  - **Best use of QNX-specific technologies:** "native message passing, resource managers, microkernel architecture, startup and boot customization, real-time services, and security policies."
  - **Best Codelab/Tutorial:** need not relate to your project.
- Community Choice: decided by public vote.
- A project can win **1 Overall + 1 Bonus + Community Choice**.
- **Multiple submissions are allowed** if they are "substantially different". That is a real lever (see the recommendation).

### Winners' recipe (from QNX's own write-ups of past QNX hackathons)
- Hardware winners almost always use a **Raspberry Pi running QNX with real sensors and actuators**: QNXFighter (cuHacking 6, 1st hardware), Plantr, Team Agnisense (India finale, Pi 5), Team Vibrado (CMU vibration monitor), EchoRoam (an obstacle-navigation robot that used QNX for timing).
- Software winners showed **QNX internals**: QNXtainer (process isolation and resource control) and RPM (remote process monitor).
- QNX staff praised projects with "scope and depth" when teams actually understood QNX concepts.
- **The recipe:**
  1. Physical hardware doing something time-critical.
  2. An explicit reason QNX beats Linux there.
  3. Visible use of QNX-unique mechanisms.
  4. A clean story about the end user.

### Technical facts that shape the ideas
- **QNX 8.0 does NOT support the Adaptive Partitioning Scheduler (APS).** It is confirmed by the QNX 8.0 IDE docs and a QNX staff forum reply. Sporadic scheduling and per-thread runtime clocks are the suggested replacements. *Any idea built on APS is dead.*
- **High Availability Manager (HAM) is in 8.0.** It can restart a crashed process, run multistage recovery, and its Guardian watches the HAM itself. This enables a "crash it live" demo.
- Pi 4 has the most sample code: the `rpi_gpio` module with hardware PWM, I2C/SPI driver examples, and a hardware-samples repo. Pi 5 is supported through `gpio-rp1`, `i2c-dwc-rpi5` and `spi-dwc`, but has fewer examples. **Which Pi model do you have?** Pi 4 lowers risk.
- QNX's tracing stack (tracelogger, traceparser library, System Profiler) exists, but finding priority inversion is a **manual** workflow in the docs.

---

## Step 2–3: Idea pool and kill log

| # | Idea | Verdict | Why |
|---|---|---|---|
| 1 | Tremor-stabilising spoon | Killed | Crowded: many GitHub and Devpost builds (StabiSpoon, CLiz17, Hackster); Liftware sells it |
| 2 | Low-cost ventilator / CPAP | Killed | Crowded since COVID; makes a controversial medical claim |
| 3 | IV drip-rate monitor for gravity drips | Killed | Dripo and DripAssist exist; drops are about 1 Hz, so no real-time need |
| 4 | Mixed-criticality demo built on APS | Killed | APS is not in QNX 8.0 |
| 5 | Self-balancing robot that survives a CPU hog | Killed | Extremely common robot; the "why QNX" angle is only latency, which PREEMPT_RT Linux nearly matches |
| 6 | Port llama.cpp / an LLM to QNX | Killed | Low impact, no real-time story, looks like an AI wrapper |
| 7 | QNX process monitor / container tool | Killed | Already won at cuHacking 6 (QNXtainer, RPM) |
| 8 | Light-curtain machine guard for workshops | Shelved | Good data (Bangladesh machine-injury incidence about 250 per 100k per year), but SawStop and commercial curtains exist, and filming a blade near a hand is risky |
| 9 | Standalone HX711 / MPU6050 QNX driver | Folded into #10 | Little wow on its own; good as a component |
| 10 | **Fail-operational syringe pump with fast occlusion detection** | **Survived** | See Idea A |
| 11 | **Safety co-pilot for battery rickshaws** | **Survived (narrow)** | See Idea B |
| 12 | **Automatic root cause for missed deadlines from QNX traces** | **Survived** | See Idea C |

---

## Idea A: **Lifeline**, a syringe pump that won't miss a beat
**Hook:** *A pinched IV line is caught in seconds, not minutes, and the pump keeps dosing exactly even while we crash its screen, Wi-Fi and sensor driver live.*
**Category:** Robotics & Medical.

### The problem
- FDA: about **56,000 adverse-event reports** linked to infusion pumps (2005–2009), including deaths, and **87 recalls** (14 Class I). FDA names **software defects**, including "failure to activate pre-programmed alarms", among the most common problems. ([FDA Infusion Pumps](https://www.fda.gov/infusion-pumps), [FDA white paper](https://www.fda.gov/medical-devices/infusion-pumps/white-paper-infusion-pump-improvement-initiative))
- Recent example: the Smiths Medfusion 3500/4000 syringe pump software recall, Class I, **118,055 devices**, 1 death and 7 serious injuries. ([FDA recall](https://www.fda.gov/medical-devices/medical-device-recalls/smiths-medical-recalls-certain-medfusion-3500-and-4000-syringe-infusion-pumps-software-issues-may))
- Blocked-line (occlusion) detection is slow at low flow rates. Pressure builds slowly, so a fixed-threshold alarm "can become long enough that occlusion detection is ineffective" ([US 5681285](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/5681285)). In a NICU/PICU pilot, occlusion alarms made up **220 of 843** infusion alarms ([PMC7439949](https://pmc.ncbi.nlm.nih.gov/articles/PMC7439949)). Low rates are exactly what neonates get.
- *Unverified, find a source before using:* the exact minutes-to-alarm figure at 1 mL/h for commercial pumps, and syringe-pump availability in Bangladeshi district hospitals and NICUs.

### What's novel, and what isn't
- **Not novel:** open-source syringe pumps (Pearce lab and others), load-cell occlusion sensing (patents, and a 2018 dual-pump paper with a shutdown time of about 5 s).
- **Novel:**
  1. **Model-based early occlusion detection.** The pump samples plunger force at a fixed high rate with hard timing. It compares the force to the expected force-versus-rate curve and uses a sequential change detector (CUSUM) instead of a fixed pressure threshold. This needs deterministic sampling: jitter in the timing becomes noise in the force slope.
  2. **Fail-operational architecture on a microkernel.** Every non-dosing part can crash and be restarted by HAM while dosing continues. This is demonstrated live, with external measurement.

  We found no open project that combines these, and none on QNX.

### The product
- **Pump:**
  - NEMA17 stepper and lead screw pushing a real syringe.
  - Load cell on the plunger, read through an HX711.
  - OLED or LCD with keypad: rate, volume, alarms.
  - Buzzer and LED.
- **Nurse-station dashboard** (web, over Wi-Fi): live rate, delivered volume, force trace, alarms, and an event log.
- **"Chaos panel"** for the demo: buttons that `kill -9` the UI, kill telemetry, kill the force driver, start a CPU bomb, start a memory hog. Each event is shown on the dashboard together with the result ("0 missed steps").
- **Metrology rig:** an Arduino timestamps every step pulse, which gives independent proof of jitter. A kitchen scale does gravimetric accuracy, plotted as a **trumpet curve**, the IEC 60601-2-24 style accuracy chart pump makers use.

### How QNX is used (and how to prove it)
| QNX feature | Where it lives | Proof |
|---|---|---|
| **Resource manager** `/dev/force0` | `hx711-resmgr`, which bit-bangs the HX711. Its clock-high must stay under about 60 µs or the chip powers down, so this is a real timing constraint | Source file, plus `cat /dev/force0` in the video |
| **Native message passing** with priority inheritance | doser  guardian  ui  telemetry over `MsgSend`/`MsgReceive`; pulses for timer ticks | Architecture diagram, plus `pidin` output |
| **Real-time services** | `SCHED_FIFO` doser on a timer pulse; **sporadic scheduling** and **per-thread runtime clocks** to cap UI and telemetry (the QNX 8 replacement for APS) | Jitter histogram |
| **HAM** | Restarts any crashed component; multistage recovery for the driver | `/proc/ham` view, live kill on camera |
| **Security policies (secpol)** | The UI process cannot command the motor beyond a rate limit; telemetry is read-only | Policy file, plus a denied attempt shown in the video |
| **Boot customization** | Custom IFS buildfile: the pump starts dosing-ready in N seconds | Buildfile in the repo, plus boot time |

### Engineering core (why it isn't an AI wrapper)
- A multi-process real-time system with its own driver, a control loop, a statistical detector, fault recovery, and external metrology.
- AI and statistics are a small, auditable detector (CUSUM, optionally a tiny learned compliance model). No LLM.
- **Before/after measurements:**
  - Step jitter on QNX vs. the same POSIX code on Raspberry Pi OS (stock and PREEMPT_RT) under `stress-ng`.
  - Occlusion time-to-alarm: CUSUM vs. the fixed-threshold baseline at 1, 5 and 20 mL/h.
  - Dose error during each injected fault.

### Bonus-prize fit
- **Best of Robotics & Medical / Grand:** medical is a QNX market, and the case for why real-time matters is concrete.
- **Best use of QNX-specific tech:** hits five of the six listed items (message passing, resource manager, microkernel restart, real-time, security policy) plus boot customization.
- **Codelab:** write "Build a crash-restartable sensor resource manager on QNX 8 + Raspberry Pi". Only one bonus can be won, but entering both costs little.
- **Community Choice:** the emotional medical story is easy to share with Bangladeshi communities and university networks. Ask for votes honestly, with no manipulation.

### Demo video (2:50)
- **0:00–0:15 WOW:** split screen. A hand pinches the IV line. Lifeline alarms in about 2 s, while the on-screen "threshold pump" timer keeps counting. Caption: *"Now watch us break it."*
- **0:15–0:35:** the problem (FDA numbers, neonatal low-rate infusions) and who it's for.
- **0:35–1:05:** product tour: set a rate, the nurse dashboard, the trumpet-curve accuracy.
- **1:05–1:55 Chaos:** kill the UI, then telemetry, then the force driver (HAM restarts it, shown in the log), then a CPU bomb. The Arduino step-jitter graph stays flat. The same code on Linux under the same CPU bomb shows a smeared histogram.
- **1:55–2:25:** architecture in 30 s: message-passing diagram, resource manager, secpol denial.
- **2:25–2:50:** numbers recap, the open-source repo, and "why a microkernel".

### Weaknesses → mitigations
- **Medical claims.** Label it clearly as a research prototype that is not for clinical use. Use the standard accuracy chart and say what's missing for IEC 62304.
- **Mechanics** (lead screw, syringe clamp). Buy a stepper/lead-screw kit, or salvage a CD/DVD-drive sled for small syringes. Use 3D-printed or wooden clamps.
- **Linux comparison fairness.** Also test PREEMPT_RT, and say honestly that QNX's big win is fault isolation and recovery, not just latency.
- **HX711 bit-bang on the Pi 5 RP1.** Latency is unknown. Test it in the first two days; fall back to a Pi 4 or an ADS1115 over I2C.
- **Ten days left.** The scope is large. A cut list is ready: drop secpol and the boot work first.

### Scores (skeptical judge, polished execution)
| Criterion | Score | Reason |
|---|---|---|
| Tech | 9 | Custom resource manager, message passing, HAM, externally measured |
| Design | 8 | Pump, dashboard and chaos panel form a full product; the enclosure will look homemade |
| Impact | 9 | Medical is a QNX market; FDA data; the reason real-time matters is literal (dose timing, detection) |
| Innovation | 8 | Fast detection plus fail-operational on a microkernel; the pump itself isn't new |
| **Average** | **8.5** | **PASS** |

**My rubric:**
- Yes recipe
- Yes deep QNX
- Yes unique part
- Yes emotional impact
- Yes easy to grasp
- Yes wow plus before/after
- Yes engineering core
- Partly local numbers still needed
- Yes prize fit
- Yes theme fit

**Parts** (approximate, from Bangladeshi retailers; RoboticsBD prices not verified):
- NEMA17 about ৳1,000
- A4988 or DRV8825 about ৳200
- T8 lead screw, nut and coupler about ৳1,000–1,200
- 5 kg load cell plus HX711 about ৳350
- OLED about ৳350
- Syringes and IV extension tubing about ৳150
- Buzzer about ৳50

**Total: about ৳3,200–3,400.**

---

## Idea B: **SafeRide**, a crash-proof safety brain for battery rickshaws
**Hook:** *Bangladesh's easy-bikes have no brain. We gave a scale model one that brakes on time even while the rest of its software is on fire.*
**Category:** Automotive & Mobility.

### The problem
- Auto-rickshaw crashes killed **1,376 people in 2025, 18.69% of all road deaths** (Road Safety Foundation, via [Financial Express](https://today.thefinancialexpress.com.bd/print/9754-died-15096-injured-in-7369-accidents-1767548033) and [Bonik Barta](https://en.bonikbarta.com/bangladesh/gyWM582NKumWKeL8/)).
- Battery rickshaws and easy-bikes were **13.54% of vehicles involved** in 2025 crashes (Passenger Welfare Association).
- In January 2025 these vehicles had the highest share of crashes: 163 crashes and 139 deaths ([Financial Express](https://today.thefinancialexpress.com.bd/print/battery-run-easy-bikes-auto-rickshaws-cause-highest-road-accidents-in-january-1739210068)).
- *Unverified:* rollover share of these crashes, and fleet size.

### Novel / not novel
- **Not novel:** automatic emergency braking on RC cars is a common hackathon build.
- **Novel:** a **stability-aware speed governor**. The IMU gives roll rate and lateral acceleration, which predict tip-over risk on turns for a top-heavy three-wheeler. It is combined with braking and a mixed-criticality software stack aimed at an ultra-low-cost vehicle class that has no ECU at all.

### The product
- 3-wheel scale chassis (motors and driver already owned).
- MPU6050 IMU, VL53L0X distance sensor, wheel encoders, INA219 battery monitor.
- Driver "dashboard" (infotainment and telemetry) plus a fleet-owner web view.
- The same chaos panel as Lifeline.

### QNX use
- `imu` and `tof` resource managers.
- Message passing between the safety loop (brake/governor) and infotainment.
- HAM.
- Sporadic scheduling to keep infotainment in check.
- secpol so infotainment cannot write motor commands.
- Same proof table as Lifeline.

### Engineering core
- Measured stopping distance and time-to-brake at speed, with and without CPU attack, QNX vs. Linux.
- A rollover-margin model validated on a tilt test.

### Prize fit
Best Automotive (QNX is in hundreds of millions of cars, per BlackBerry's claim, unverified), Best-use-QNX, Community Choice (a local story).

### Demo (2:50)
- **0:00–0:15:** the model rickshaw speeds at a wall with the CPU pegged at 100% and stops 3 cm short. The Linux run hits the wall.
- **0:15–0:40:** the problem in Bangladesh.
- **0:40–1:30:** the governor on a tight turn.
- **1:30–2:10:** the chaos panel.
- **2:10–2:50:** architecture and numbers.

### Weaknesses
- Scale-model physics don't transfer to a real easy-bike, and judges know that.
- The braking demo is common.
- The Linux "crash" may not reproduce reliably (PREEMPT_RT may also stop in time).

### Scores
| Criterion | Score | Reason |
|---|---|---|
| Tech | 8 | Solid, but simple controllers |
| Design | 8 | Car plus dashboard plus fleet view |
| Impact | 8 | Strong local data; a toy-scale credibility gap |
| Innovation | 7 | AEB robots are common; the governor and the vehicle class help |
| **Average** | **7.75** | **Narrow FAIL** (below 8.0) |

**My rubric:** Yes Yes Partly unique Yes Yes Yes Yes Yes Yes Yes

**Parts:** about ৳1,500–2,000 (MPU6050 ৳220–580, VL53L0X about ৳540, 2 encoders about ৳440, INA219 about ৳220).

---

## Idea C: **Deadline Detective**, which tells you *why* your QNX system missed its deadline
**Hook:** *Your robot glitched for 3 ms. Deadline Detective reads the kernel trace and names the culprit: thread, lock and fix.*
**Category:** Developer Tooling & Host Tools.

### The problem
- QNX's own docs describe finding priority inversion as manual detective work in System Profiler: notice the missed deadline, then examine "thread state change events that happened very rapidly" ([QNX 8 docs](https://qnx.com/developers/docs/8.0/com.qnx.doc.ide.userguide/topic/detecting_priority_inversion.html)).
- Semaphores don't propagate priority, which is a common root cause.
- We found no automated root-cause tool for QNX traces.
- Trace Compass on Linux does critical-path analysis, so the concept has precedent elsewhere.

### Novel / not novel
- **Not novel:** trace viewers (System Profiler, Trace Compass).
- **Novel:** automatic causal analysis for QNX's message-passing model. It follows the chain `client blocked on MsgSend → server preempted by X → X waiting on a semaphore held by low-priority Y` back to the root cause. Output is a ranked explanation plus a fix (for example, "replace the semaphore with a mutex, which gives priority inheritance", or "the server needs a higher priority or a separate channel").
- An LLM layer only phrases the deterministic findings in plain English.

### The product
- A CLI plus a web UI on the host.
- Ingests `.kev` traces through QNX's traceparser library.
- Builds a happens-before graph of threads, channels, mutexes, semaphores and interrupts.
- Detects deadline misses, from user-declared periods or auto-inferred ones.
- Finds the critical path and classifies the cause:
  - priority inversion
  - an interrupt storm
  - a starving server
  - a CPU hog
  - page faults
- A **QNX target agent** (resource manager `/dev/deadline`): apps declare deadlines with one `write()`, and the agent triggers trace capture around each miss (flight-recorder mode).
- A **bug zoo:** a set of small QNX programs with planted bugs, used as a benchmark. Score: root cause found correctly in X of Y cases.

### QNX use
- Kernel instrumentation (tracelogger).
- traceparser.
- A resource manager on the target.
- Understanding of message-passing semantics: blocked states such as SEND, REPLY and RECEIVE.

### Prize fit
- Best Dev Tooling.
- Best-use-QNX (strong: it understands QNX IPC).
- Codelab ("Debug a priority inversion on QNX in 10 minutes").
- **Pairs with Lifeline as a second, different submission.** Lifeline's chaos glitches become its showcase.

### Demo (2:50)
- **0:00–0:15:** a Pi robot or pump stutters. One command, and the tool prints "Root cause: semaphore held by logger (prio 10) blocked doser (prio 60) for 2.8 ms", with a red causal chain.
- Then: the bug zoo results, the flame and causal views, and the fix applied, with the deadline met again.

### Weaknesses
- Less emotional.
- Judges must care about debugging.
- Requires deep understanding of the trace format; traceparser documentation is mainly from older SDP versions, so verify it on 8.0.

### Scores
| Criterion | Score | Reason |
|---|---|---|
| Tech | 9 | Trace parsing, causal graph analysis, target agent, benchmark |
| Design | 7 | Developer UI; the end experience is narrower |
| Impact | 8 | Every QNX developer has missed deadlines; it saves days |
| Innovation | 9 | No automated QNX root-cause tool found |
| **Average** | **8.25** | **PASS** |

**My rubric:**
- Yes recipe (software winners)
- Yes deep QNX
- Yes unique
- No emotional
- Partly easy to grasp
- Partly wow
- Yes engineering core
- Yes research backing
- Yes prize fit
- Yes theme fit

**Parts:** none (uses the Pi you already have).

---

## Comparison
| | Lifeline | SafeRide | Deadline Detective |
|---|---|---|---|
| Official average | **8.5** | 7.75 | 8.25 |
| Lowest criterion | 8 | 7 | 7 |
| Chance at Grand | **High** | Low–Med | Medium |
| Demo strength | **Very high** | High | Medium |
| Bonus fit | QNX-tech + Codelab | QNX-tech | QNX-tech + Codelab |
| Community Choice | **Strong** | Strong (local) | Weak |
| Biggest risk | Mechanics and scope in 10 days | "Seen it before" | Trace-format depth; less emotional |

## Recommendation
**Build Lifeline as the main entry (Robotics & Medical).** It is the only idea that hits all four criteria at 8 or above. It also answers the "why real-time" question with a physical result (dose timing, detection speed) and runs a live crash test that only a microkernel can pass.

**Optional second entry:** submit Deadline Detective in Developer Tooling. The rules allow several "substantially different" entries. It reuses Lifeline's traces as test cases, doubles your chances for category prizes, and both can compete for the Best-use-QNX bonus.

**Elevator pitch (≤200 chars):**
> Lifeline is an open syringe pump on QNX that spots a blocked IV line in seconds, not minutes, and keeps dosing exactly while we crash its screen, Wi-Fi and sensor driver live.

## Sources
- Hackathon: [Overview](https://qnx.devpost.com/), [Rules](https://qnx.devpost.com/rules), [Updates](https://qnx.devpost.com/updates)
- Past winners: [QNX at cuHacking 6](https://devblog.qnx.com/qnx-at-cuhacking-6), [India QNX Everywhere hackathon](https://qnx.software/en/blog/2026/judging-the-first-qnx-everywhere-hackathon-in-india), [CMU](https://qnx.software/en/blog/2026/how-cmu-students-experimented-with-qnx-everywhere), [Hack the 6ix 2025](https://devblog.qnx.com/hack-the-6ix-2025-recap), [EchoRoam](https://devpost.com/software/echoroam)
- QNX technical:
  - [APS not in 8.0 (IDE docs)](https://qnx.com/developers/docs/8.0/com.qnx.doc.ide.userguide/topic/APS_view.html), [forum](https://community.qnx.com/sf/go/post122569)
  - [HAM 8.0](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.sys_arch/topic/ham_HAM.html), [HAM restart](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.ham/topic/hamapi/ham_action_restart.html)
  - [Priority-inversion detection](https://qnx.com/developers/docs/8.0/com.qnx.doc.ide.userguide/topic/detecting_priority_inversion.html), [SAT components](https://www.qnx.com/developers/docs/6.3.2/instr_en/instr/parts.html)
  - [Pi hardware samples](https://devblog.qnx.com/sample-code-for-hardware-components-on-qnx-pi/), [rpi_gpio APIs](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.interfacing/topic/rpi/rpi_GPIO-apis.html), [Pi 5 BSP release notes](https://www.qnx.com/developers/docs/BSP8.0/com.qnx.doc.bsp.releasenotes/topic/rel_sdp80.bsp.broadcom.rpi5.bcm2712.html)
  - [qnx-ports](https://github.com/qnx-ports/build-files)
- Medical:
  - [FDA Infusion Pumps](https://www.fda.gov/infusion-pumps), [FDA white paper](https://www.fda.gov/medical-devices/infusion-pumps/white-paper-infusion-pump-improvement-initiative), [Medfusion recall](https://www.fda.gov/medical-devices/medical-device-recalls/smiths-medical-recalls-certain-medfusion-3500-and-4000-syringe-infusion-pumps-software-issues-may)
  - [NICU alarm pilot PMC7439949](https://pmc.ncbi.nlm.nih.gov/articles/PMC7439949), [US 5681285](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/5681285), [Dual-syringe pump paper](https://www.orientjchem.org/?p=101459)
- Road safety: [FE 2025 deaths](https://today.thefinancialexpress.com.bd/print/9754-died-15096-injured-in-7369-accidents-1767548033), [FE Jan 2025](https://today.thefinancialexpress.com.bd/print/battery-run-easy-bikes-auto-rickshaws-cause-highest-road-accidents-in-january-1739210068), [Bonik Barta](https://en.bonikbarta.com/bangladesh/gyWM582NKumWKeL8/)
- Workshop injuries: [PMC9745989](https://pmc.ncbi.nlm.nih.gov/articles/PMC9745989)
- Prior-art checks: [StabiSpoon](https://devpost.com/software/stabispoon), [CLiz17 spoon](https://github.com/CLiz17/tremor-stabilising-spoon)
- Parts prices: [Othoba/RobotronicsBD MPU6050](https://othoba.com/gy-521-mpu-6050-6dof-module-3-axis-accelerometer-gyroscope-sensor-for-arduino-esp32-robotics-projects-blue-robotronicsbd-970836), [VL53L0X ElectronicsBD](https://electronics.com.bd/modules-shields/vl53l0x-laser-ranging-sensor-module-940nm-gy-vl53l0x), [INA219 TechShopBD](https://techshopbd.com/product/ina219-current-sensor-module), [encoder TT motor](https://electronics.com.bd/rc-hobby-components/right-angle-geared-tt-motors-with-wheel-and-encoder)
