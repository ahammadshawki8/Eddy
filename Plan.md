# Eddy: Plan.md

This file is the persistent memory for the project. Read it at the start of every session. Update the checkboxes and the progress log after every meaningful piece of work. Any new session or handover continues from here.

---

## 0. Rules

1. Do not use emojis or long em dashes anywhere: docs, code, UI, commit messages. Use icons and favicons where visuals are needed.
2. No AI-sloppy UI or UX. The dashboard, video and visuals must look polished and distinctive and follow the Eddy brand (cyan/blue swirl on white, navy wordmark), not a generic template.
3. Maintain the GitHub repo (github.com/ahammadshawki8/Eddy). Commit and push when it makes sense. Never commit or push as Claude, Kiro, srotdev or any other AI agent, and never add one as a co-author, contributor or collaborator. All commits go strictly through the team members' own GitHub accounts (Shawki: `ahammadshawki8`).
4. Do not create unnecessary docs or summary files after every task. Plan.md is the single source of truth; the spec and research files are reference only.
5. Update the progress log and the checkboxes in this file after every meaningful piece of work.
6. Only claim what we measured. Every number in the README, Devpost story and video must come from our own measurements or a cited source (see section 6, Claims). Cite prior art; never claim we invented a known method.
7. Eddy never replaces an alarm. Alarms stay standard (red/yellow priority colours, tones, text). The avatar may explain an alarm after it fires; it never softens, delays or hides one.
8. Safety in the lab: water and food colouring only, never real drugs. Do not open or modify a borrowed or rented commercial pump, and keep it electrically separate from our hardware.
9. Privacy: no patient names, photos or records anywhere. Quote a clinician only with their explicit permission (name, role, exact words).
10. "Research prototype, not a medical device" appears in the README, the Devpost story and the video.

---

## 1. Identity (locked)

| | |
|---|---|
| Name | Eddy |
| Tagline | Intelligence in Every Infusion. |
| Elevator pitch | An open-source, QNX-powered neonatal infusion safety system that monitors shared drug lines, predicts dosing disruptions, detects blockages sooner, and ensures reliable recovery from system failures. |
| Competition | QNX Global Hackathon (qnx.devpost.com), category Robotics & Medical |
| Deadline | 15 Dec 2026, 2:00 PM ET = 16 Dec 2026, 01:00 Dhaka. Internal target: submit by 15 Dec, 22:00 Dhaka. |
| Prize target | Best Robotics & Medical ($4,000) + Best use of QNX-specific tech bonus ($3,500). Grand prize ($10,000) is an upside. |
| Repo | github.com/ahammadshawki8/Eddy |
| Platform | QNX 8.0 (QNX Everywhere, free non-commercial licence) on Raspberry Pi 4 B |
| Brand assets | `avatar-desing-board.png`, `thumbnail.png` |

**Team**
| Member | Owns |
|---|---|
| Ashfaq | Hardware: buying parts, mechanics, wiring, fluid path, physical bench tests, running the trials and measurements on the rig, the commercial-pump baseline (only if one is borrowed), recording raw demo footage, demo video editing |
| Shawki | Software: QNX setup, drivers, firmware (including the Arduino), models, safety features, backend and frontend; then final submission and finalizing the whole project before submission |

---

## 2. Description

In newborn intensive care, two or three syringe pumps often feed one IV line. When one pump changes rate, the other drug's delivery swings for many minutes, and no pump can see it, because each pump only knows its own rate. At neonatal flow rates (often 1 mL/h or less) a blocked line can also take many minutes to raise an alarm.

Eddy is a two-channel syringe-pump system on QNX that:
- predicts what one pump's change does to the other drug before the nurse confirms it, and offers a staged change (Interaction Guard),
- learns the line's behaviour during priming and uses it to catch blockages sooner,
- keeps dosing state through software crashes and full power loss, coming back paused with one-press resume,
- proves its safety claims with fault-injection tests that run on the real device.

It runs on real hardware with real sensors, which none of the visible competing QNX pump projects do.

## 3. Problem statement

- **Shared-line dosing error is real and commercially unsolved.** When one pump on a shared neonatal line changes rate, the other drug's delivery swings +48.2% / -32.5% (Snijder 2016, in vitro). A June 2026 Scientific Reports simulation found a newly started drug reaching half its target only after about 55 min, and reports no commercial product that compensates (PMC13575159).
- **Low-flow occlusion alarms are still slow.** Even a current premium pump lists 9 to 31 min to occlusion alarm at 1 mL/h (Medfusion 4000 manual, 2022). Older pumps took up to 117 min at 0.5 mL/h (Donmez 2005, one brand).
- **Start-up delay** from mechanical slack: 3.6 to 74.5 min depending on syringe and rate (Neff 2007); still relies on the nurse remembering to prime.
- **Context:** Bangladesh SCANU admissions grew from 81,397 (2017) to 148,209 (2023); neonatal mortality 22 per 1,000 live births (MICS 2025, preliminary); hospitals report power outages every 1 to 2 hours with broken generators (Daily Star, Sept 2026); about 25% of newborn-unit equipment is non-functional.

## 4. Features

Every feature shares one sensor driver, one line model and one message-passing backbone. Nothing is an orphan.

| ID | Feature | Depends on | Cite as prior art |
|---|---|---|---|
| C1 | **Interaction Guard (lead feature).** Dead-volume transport model predicts the drug actually reaching the baby when any channel changes rate; warns before confirm; offers a staged change. Validated predicted vs measured with dye. | C2, two channels, line-volume config | Konings 2017, UMC Utrecht bedside tool, MGH patent US10758672, Snijder 2016 |
| C2 | **Learned line model.** Online RLS fit of syringe + tubing compliance and stiction during priming. Feeds C1 (transport delay), C3 (expected-pressure residual), C4 (slack take-up). A fixed hard pressure limit always runs underneath; the model can only make alarms earlier. | Pressure driver, doser | Model-based detection patents |
| C3 | **Low-flow occlusion + co-occlusion detection.** Threshold vs Doesburg 2xSD vs our model-residual detector; correlation to find which channel is blocked. Measured sweep at 0.25 / 0.5 / 1 mL/h, released as an open dataset. | C2, gear-motor clamps | Doesburg 2021 (tested only 1 to 32 mL/h) |
| C4 | **Completeness:** zero-slack start and post-occlusion back-off, measured by weight with and without. | C2, C3 | Neff 2007, EP1188454, US11850395 |
| C5 | **Load-shedding reboot.** Mains-fail GPIO interrupt, journal flush, custom IFS boots to dosing-ready, state restored, paused, one-press resume. Boot-to-ready time measured. | Journal, power-fail divider | Batteries are standard; fast stateful recovery is the angle |
| C6 | **Fault isolation.** HAM restarts any process (multistage recovery); secpol so the UI cannot command motors; Arduino supervisor cuts motor ENABLE if the Pi heartbeat stops. | All processes | None |
| C7 | **Live safety case.** FDA/UPenn GIP hazards mapped to mitigation in code, to a fault-injection test on the Pi, to a dashboard showing "verified N min ago". | C1 to C6 | UPenn GPCA |
| C8 | **Black-box journal + incident narrative.** Crash-consistent journal on the Pi; a laptop-side LLM writes a plain-English incident report in Eddy's voice. Every number comes from the journal; the LLM never touches pump control. | Journal | None |
| UI | **Bedside dashboard (web, over Ethernet)** with the Eddy avatar. Avatar states map to system states: idle = all channels verified; processing = priming / learning; explaining = Interaction Guard prompt or incident report; alert = shown next to a standard alarm, never instead of it; success = test pass or recovery complete. | All | None |

**Not doing:** ESP Wi-Fi pager, separate gradient-boosted classifier, battery-percentage estimate, camera syringe check, IEEE 11073 SDC, drug-label OCR, "AI alarm triage". DFPlayer spoken alarms only if Tier 4 time remains.

## 5. Research summary

Full sources: `reports/Eddy idea validation.md` and `research_notes/`.

- Every Eddy feature has prior art. The defensible claim: **the first open-source, on-device, real-time implementation found that combines Doesburg-style fast and co-occlusion detection with a Konings-style shared-line transport model, on an RTOS, with a safety case checked by fault injection on the real device, plus new measured data below 1 mL/h.**
- At least 10 public QNX 8 infusion-pump projects exist (e.g. Pulsekeeper: 44 s vs 7.5 min occlusion alarm, 2.4 ms driver respawn, already submitted). All reviewed run only in QEMU, are single-channel, and none covers whole-system power loss, HAM, secpol or a custom IFS. That is our edge, so it leads the video.
- Judges (unverified list) are QNX engineering and developer-ecosystem leaders, not clinicians. They may score from the README and video alone, and automated AI analysis may be used.
- Possible licence clause on publishing performance comparisons without BlackBerry's approval (unverified): keep the Linux vs QNX chart in the README, not the headline.
- Score estimate: 8.25 / 10 (Tech 9, Design 8, Impact 8, Innovation 8), if the Tier 0 tests pass.

## 6. Claims (use these exact forms)

| Do not say | Say |
|---|---|
| +-48% | +48.2% / -32.5% (Snijder 2016, in vitro) |
| 117-minute alarms (as typical) | Up to 117 min in a 2005 bench test of one brand at 0.5 mL/h; current premium pumps list 9 to 31 min at 1 mL/h |
| Start-up delays of an hour or more | 3.6 to 74.5 min (Neff 2007) |
| Occlusion detected in seconds | Only our measured values (expect about 3 to 10 min at 1 mL/h) |
| Interaction Guard is novel | First open-source on-device real-time implementation found; cite Konings, Utrecht, MGH patent |
| 1 in 50 newborns | 22 per 1,000 live births (Bangladesh MICS 2025, preliminary) |
| Pump deaths | "More than 500" (2005 to 2009); never "710" |
| Uses all six QNX bonus items | Only after Tier 0 confirms HAM, secpol and SCHED_SPORADIC |
| Saves lives | Brings premium-pump safety features to standard syringes, as open firmware |

## 6a. Working clinical assumptions (until the clinician answers, due Fri 11 Dec)

Nothing in Tier 0 or Tier 1 depends on these. They are config values and wording, so they can change on Friday without rework.

| Question | Assumption we build on | Source | Used in |
|---|---|---|---|
| Do several drugs share one line? | **Confirmed (9 Dec):** yes, several drugs usually share one line in the units our medical-student contact knows. Still informal; the clinician's answer on Fri 11 Dec firms it up | Medical-student contact; Snijder 2016; Sci Rep 2026 neonatal model | C1, pitch |
| Demo drug pair | Dextrose 10% (carrier) + dopamine (low-rate drug) | Typical neonatal pairing in the multi-infusion literature | C1 dye demo, video |
| Rates | Carrier 1 to 5 mL/h; drug 0.25 to 1 mL/h | Doesburg 2021; Snijder 2016 | C3 sweep, C1 |
| Syringe sizes at low rate | 10 and 20 mL (50 mL only for the carrier) | BD guidance: smallest syringe at low flow | Hardware, C3 |
| Line length | About 150 cm extension line to the junction | Common extension-line length; confirm | C1 transport model |
| Pumps in use | Mix of premium and low-cost pumps; batteries often degraded | Daily Star 2025 (25% equipment non-functional) | Pitch only |

When the answers arrive: update this table, the C1 config, and the pitch wording; if an answer contradicts the pitch (for example, shared lines turn out to be rare in Bangladeshi SCANUs), reframe the impact section rather than the build. Use a clinician quote only with explicit permission. A named quote is unlikely. Fallback order: (1) anonymous quote attributed only by role, e.g. "a SCANU nurse in Dhaka", with explicit permission to quote it anonymously; (2) no quote: write "practice confirmed with a SCANU clinician" in the README and Devpost, without quoting words.

---

## 7. Hardware design

**Mechanics (per channel):** NEMA17 17HS4401S (42 N.cm; the 17HS4023 was out of stock) -> rigid 5 to 8 mm coupler -> M8 threaded rod (1.25 mm pitch, self-locking) with an F688 flanged bearing and grease -> 3D-printed carriage with two M8 nut traps and a per-size plunger retainer -> syringe flange in a slot, barrel in a printed V (any 10 to 50 mL syringe). Virtual fit check in `hardware/cad/fit_check.py`. Occlusion trials use 10 and 20 mL syringes (less force, and clinical guidance at low flow). About 0.26 uL per microstep at 1/16 stepping.

**Fluid path:** syringe A and syringe B -> extension lines -> 3-way stopcocks -> shared line -> pressure T per channel with a 10 cm or longer air stub to the MPS20N0040D sensor (dry-gas sensor; keep liquid out) -> outlet into a cup on a kitchen scale. Gear-motor cams pinch the tube for automated occlusion trials.

**Electronics:**
| Part | Connects to | Role |
|---|---|---|
| Raspberry Pi 4 B (QNX 8) | Everything | Main controller |
| 2x A4988 | Pi GPIO (STEP/DIR), ENABLE via Arduino | Stepper drivers; ENABLE pulled up by default = motors off |
| 2x HX710B + MPS20N0040D | Pi GPIO (bit-banged CLK/DATA) | Line pressure, one per channel |
| Arduino | Pi heartbeat GPIO, A4988 ENABLE, buzzer | Independent safety supervisor. 10 kOhm pull-downs on D2 and D3, 10 kOhm pull-up on EN |
| Owned motor driver + 2x gear motor (1 yellow plastic TT, 1 blue metal-gear TT 1:90, 3 to 6 V) | Arduino or Pi GPIO | Automatic tube clamps. Power from 5 to 6 V, never the 12 V rail. Blue (stronger) on the 10 mL channel used for the main trials |
| Resistor divider from 12 V rail | Pi GPIO (3.3 V max) | Mains-fail interrupt |
| Battery + Schottky diodes | 12 V rail and Pi supply | Ride-through and power-cut demo |
| Buzzer, LEDs, buttons | Pi GPIO | Local alarm and one-press resume |

**Bill of materials (original cap 6,000 BDT; current total about 9,900 BDT, see the note below the table):**
| Where | Item | BDT |
|---|---|---|
| BDTronics (cart filled 10 Dec, not yet paid) | 2x HX710B 1,300; 2x NEMA17 17HS4401S 2,700; 2x A4988 372; 2x rigid coupler 5 to 8 mm 476; M8 rod 1 m, 20 nuts, 6 lock nuts, 16 washers; 3x F688ZZ; 16x M3 x 10; 4x 100 uF; 2 buzzers; 4 buttons; 6x SR260 Schottky; 15 LEDs; 30 resistors (220R, 1k, 10k); jumper packs M-M 65 and F-F 40; 12 V 2 A adapter 280; DC barrel male-female pair with screw terminals 70 | 6,978 + delivery (about 100) |
| Ashfaq, local shops (list: `Eddy-shopping-list-Ashfaq.pdf`, not in the repo) | 4x 20 mL, 4x 10 mL, 2x 50 mL syringes (JMI 16 and 8 BDT on Arogga); 2 to 4 three-way stopcocks with extension; 2 to 3 extension lines; 5 m aquarium tubing; food colouring; 12 wood screws (base: Shawki's spare plywood, 180 x 450 x 20 mm); grease; hacksaw blade and file | about 1,200 (900 to 1,500) |
| 3D print (6 BDT/g) | Printed chassis for two channels, see `hardware/cad/README.md` (about 272 g without the 50 mL retainers) | about 1,650 |
| Commercial pump | Not rented: the only rental offer is 7 days for 3,500 BDT. Borrow only (BUET Biomedical Engineering lab, the medical friend, a hospital biomedical department) | 0 |

Total about 9,900 BDT: BDTronics 6,978 + about 100 delivery, Ashfaq's local shopping about 1,200, printing about 1,650. That is about 4,950 each for two members or about 3,300 each for three (a third member is being considered. Official rules, read 10 Dec: no team-size limit; every member must be 18+ and not from an excluded country; one Representative submits for the team and receives any prize, and splitting it is the Representative's job; winners must verify each member's identity and role in building the project). The jump is the motors (17HS4023 out of stock; 17HS4401S is 1,350 each) and the printed chassis replacing the wooden cradle. Ways back toward the cap: ElectronicsBD 17HS4401 at 1,080 each (saves about 540, but splits the order), skip the 50 mL retainers and syringes, print at 15% infill (saves about 150), borrow the hacksaw and file (saves about 200), buy 2 stopcocks instead of 4, use owned jumper wires (saves 280). Backup shops: ElectronicsBD, TechShopBD.

## 8. Software architecture

```
            +------------- secpol: each process gets only its abilities -------------+
 [doser-A] [doser-B]   SCHED_FIFO high priority, timer pulses, own channels
     ^  MsgSend (priority inheritance)
 [guardian]   line model (C2), occlusion/co-occlusion (C3), Interaction Guard (C1); sole STOP authority
     ^
 [/dev/press0..1]   ONE resource manager: HX710B bit-bang via mmap'd GPIO,
     |              frame validation, timestamped samples, secpol_resmgr_attach()
 [/dev/power]  mains-fail GPIO interrupt      [/dev/journal]  crash-consistent black box
     |
 [ui (web, Ethernet)]  [safety-case runner]   SCHED_SPORADIC budgets, may crash freely
 [HAM]  restarts any of the above; multistage: driver restart -> re-zero -> resume
 [custom IFS buildfile]  dosing-ready boot, state restored from /dev/journal
 [Arduino supervisor]  heartbeat watch -> pulls A4988 ENABLE (default off)
 [laptop]  incident narrative (LLM) from exported journal; never on the control path
```

- If HAM, secpol tools or SCHED_SPORADIC are missing in the free licence: replace HAM with a small `procmgr_event`-based supervisor and say so.
- Pi 4 has no Wi-Fi in the QNX BSP: the dashboard runs over Ethernet.
- The README must contain a **QNX feature -> file -> function** table.

## 9. Measurements (what the video and README show)

1. Interaction Guard: predicted vs measured dose swing on drug A when B changes rate (dye), with error bars.
2. Time to occlusion alarm at 0.25 / 0.5 / 1 mL/h, 10 and 20 mL syringes: threshold vs 2xSD vs ours (plus a borrowed commercial pump if available; otherwise cite the Medfusion 4000 manual figure of 9 to 31 min at 1 mL/h, labelled as a manufacturer spec, not our measurement); 10 or more trials each; open dataset.
3. Load-shedding reboot: boot-to-dosing-ready time and state recovered.
4. Fault injection: dose error and alarm latency while killing each process, a CPU bomb, and heartbeat loss (Arduino cut-off).
5. Start-up delay and post-occlusion bolus, with and without C4, by weight (vs a borrowed commercial pump if available).
6. Accuracy: within 5% over a 1-hour average after gravimetric calibration per syringe brand.
7. README only: HX710B frame-corruption rate under load, Linux vs QNX.

---

## 10. Tier-by-tier tasks

Order matters: finish a tier before starting the next. If behind, cut from the bottom of the cut list (section 11). Hardware and software run in parallel inside each tier.

### Schedule (revised 9 Dec): software first, field days 12 and 13 Dec at BUET

All hardware stays at Ashfaq's home until Saturday. Shawki builds as much software as possible on 10 and 11 Dec against a virtual QNX target and a simulated rig, so the field days are for buying, building, testing and integration only. The tier task lists below give the what; this schedule gives the when.

| Date | Where | Shawki | Ashfaq |
|---|---|---|---|
| 9 Dec (Wed) night | Home | Place the online electronics order (BDTronics, delivery to Ashfaq's home in Mirpur, fastest option); start the Blender chassis design; myQNX account, licence, downloads | Check the Pi's RAM; identify the gear-motor model |
| 10 Dec (Thu) | Home | 10:00 call BDTronics to confirm the order ships for Friday delivery. Finish the Blender design, review it with the architecture friend, send the STLs to the printer friend by evening (printing takes 10 to 15 h). Software in the VM | Buy all hardware-store items and the fluid parts (see "Purchases") |
| 10 Dec (Thu) night | Discord | Session 1: guide Ashfaq through flashing QNX on the Pi; T1 checks (HAM, secpol, SCHED_SPORADIC, RAM, Ethernet/SSH) | Runs the steps on the Pi at home |
| 11 Dec (Fri) | Home | Software in the VM. Medical friend's answers expected: update section 6a | Receive the electronics delivery |
| 11 Dec (Fri) night | Discord | Session 2 (if the parts arrived): wire both HX710B to the Pi; T3 timing test; T2 water column down the stairwell. Go / no-go known before Saturday | Wires and runs the tests |
| 12 Dec (Sat) | BUET, 10:00 to 17:00 | Collect the prints at the hall. Install the software on the rig; integrate and test | Bring all parts, tools and the Pi; build both channels |
| 12 to 13 Dec night | Ashfaq's home | Logging binary ready | Overnight slow trials (0.5 and 1 mL/h) |
| 13 Dec (Sun) | BUET, 10:00 to 17:00 (keep this day booked) | Finish integration, fixes, any changes from the medical friend's answers | Dye rig, Arduino, power-fail demo, all rig footage |
| 14 Dec (Mon) | Home | Analysis, charts, dataset, README, Devpost story | Video edit |
| 15 Dec (Tue) | Home | Final review; submit by 22:00 Dhaka | Video upload, link to Shawki by 18:00 |

If Saturday finishes everything, Sunday's in-person day is dropped and the rest happens from home. Fallback if the delivery has not arrived by Saturday morning: Ashfaq picks up at BDTronics, 77/1 Fakirapool, Motijheel (opens 10:00) on the way to BUET.

**Software head start (Shawki, 10 to 11 Dec), in order**
- [x] QNX SDP 8.0 on the laptop + a virtual QNX target (QEMU or VM)
- [x] Rig simulator: a process that pretends to be the hardware (pressure from syringe/tubing compliance, flow, occlusion on command, transport delay along the line), so every feature is testable without the Pi
- [x] Hardware abstraction: one interface for "read pressure", "step motor", "power-fail event"; simulator and real-Pi backends behind it
- [x] `/dev/press0..1` resource manager (real HX710B bit-bang backend written now, tested on Saturday)
- [x] doser (SCHED_FIFO, timer pulses), guardian (threshold detector, STOP authority)
- [x] C2 line model, C3 detectors (threshold, 2xSD, residual, co-occlusion)
- [x] C1 Interaction Guard (transport model, warning, staged change)
- [ ] `/dev/journal`, power-fail handler, stateful paused resume; custom IFS in the virtual target (done except the custom IFS: journal with fsync, power-fail pin polled by the guardian, PAUSED restore all verified on QNX)
- [x] HAM recovery and secpol policy (verify in the virtual target; T1 on the Pi confirms)
- [x] Web dashboard with the Eddy avatar states
- [x] Safety-case runner and fault-injection tests (run against the simulator first)
- [x] Trial logger + CSV export; analysis scripts for the charts
- [x] Arduino supervisor firmware and gear-motor clamp control
- [x] Cross-compile everything for the Pi (aarch64)

**Field-day checklists**

Kit to bring on Saturday (Ashfaq unless noted): Raspberry Pi 4 + power supply + 64 GB card + card reader; Ethernet cable (QNX on the Pi has no Wi-Fi) and a USB-Ethernet adapter for the laptop if needed (Shawki); Arduino + cable, owned motor driver, 2 gear motors, batteries, breadboard, jumper wires; multimeter, soldering iron + solder, screwdrivers, pliers, hacksaw, drill if available, glue gun, zip ties, tape; the 12 V 2 A adapter and DC jack from the BDTronics order; a 0.01 g jewellery scale (borrow if possible); laptops + chargers (both); cash plus bKash for anything still unpaid (budget total about 9,900 BDT). Book a BUET room with sockets where soldering is allowed.

**Purchases (electronics ordered online on 9 Dec night; hardware and fluid parts bought by Ashfaq on 10 Dec)**

Ordering online replaces the store visits. Delivery to Ashfaq's home means the sensors can be tested on Friday, before the field days. If anything has not arrived by Saturday morning, Ashfaq picks it up at BDTronics (77/1 Fakirapool, Motijheel, opens 10:00) on the way to BUET.

- [ ] BDTronics order is in the cart (6,978 BDT including the 12 V adapter, see the BOM row): pay and choose express delivery to Ashfaq. It now includes the M8 rod, nuts, washers, F688 bearings and M3 screws, so the hardware shop list is short. Backup for anything out of stock: ElectronicsBD (electronics.com.bd)
- [ ] Ashfaq, 10 Dec, hardware shop: 12 pan-head wood screws about 4 x 16 mm, 2 M2 x 8 screws for the clamp cams (if the TT wheel screws are missing), grease, hacksaw blade for the M8 rod. No wooden base to buy: Shawki cuts 180 x 450 mm from his 180 x 2000 x 20 mm plywood (see `hardware/cad/README.md`, Base board)
- [x] Ashfaq, 10 Dec: measure one 10 mL and one 20 mL syringe (barrel OD, plunger rod width, thumb-press diameter, flange length x width x thickness) and send the numbers; the retainers are printed from them. Done 11 Dec: values in `hardware/cad/README.md`; retainers, new flange spacers and the firmware bores updated from them
- [ ] Ashfaq, 10 Dec, pharmacy or surgical shop: 4x 20 mL, 4x 10 mL, 2x 50 mL Luer-lock syringes; 4x 3-way stopcock with extension; 2 to 3 extension lines (100 to 150 cm). Aquarium shop: 5 m clear thin tubing. Grocery: food colouring (2 colours)
- [ ] Collect the printed parts from the friend at the BUET hall on Saturday

Saturday bench (10:00 to 17:00):
- [ ] If not done on Friday: wire both HX710B; T3 timing under CPU load; T2 pressure range with a water column down a stairwell (3.4 m of water is about 250 mmHg)
- [ ] Assemble channel A with the printed parts; step it from the Pi; calibrate steps per mL by weight
- [ ] Channel A fluid path with air stub; T4 wet isolation; first end-to-end occlusion alarm with the software from the head start
- [ ] Photograph the wiring before leaving

Sunday bench (10:00 to 17:00):
- [ ] Channel B; gear-motor clamps (T6); T5 torque; battery and power-fail divider (T7)
- [ ] Arduino supervisor wired and flashed; HAM, secpol, power-pull recovery shown on the real Pi
- [ ] Dye rig; Interaction Guard predicted vs measured, first runs
- [ ] Borrowed commercial pump runs, only if one was found
- [ ] Ashfaq records all rig footage; the rig goes home for overnight trials

### Tier 0: viability gate (T1 on 10 Dec remotely; T2 and T3 on 12 Dec)
**Ashfaq**
- [ ] Flash the QNX 8 quick-start image onto the 64 GB card and boot the Pi 4 (imaging only, no coding; follow the steps Shawki sends)
- [ ] T1 checks over Ethernet/SSH from his laptop: note the Pi's RAM; run the check commands Shawki sends (HAM, secpol tools, SCHED_SPORADIC) and send back the output
- [ ] Buy 2x HX710B modules (BDTronics, pickup or same-day delivery)
- [ ] Wire both HX710B modules to the Pi; set up the 1 m water column and the BP-cuff bulb with a reference gauge
- [ ] Ask the medical friend and the BUET Biomedical Engineering department about borrowing a syringe pump for a few hours (no rental)

**Shawki**
- [x] Install the QNX SDP 8.0 toolchain on the laptop and set up a virtual QNX target (QEMU or VM) for development without the Pi
- [x] Write the step-by-step flashing guide and the T1 check commands for Ashfaq
- [x] First HX710B reader (mmap'd GPIO bit-bang, frame validation, timestamped samples) plus a test binary that logs readings and clock-high timing; cross-compile for the Pi (aarch64) and send it to Ashfaq
- [ ] T2 (Ashfaq runs it): HX710B must track linearly to 250 mmHg or more with no clipping
- [ ] T3 (Ashfaq runs it): HX710B timing under CPU load: no high phase over 40 us, no corrupt frames
- [x] Start the hardware-independent code against a simulated sensor: line model, Interaction Guard maths, journal, doser logic, detectors, dashboard
- [ ] Record go / no-go in the progress log; if both T2 and T3 fail, stop and re-plan
- [x] Add an open-source LICENSE to the repo (MIT, done 9 Dec)
- [ ] Medical friend is asking an authorized SCANU nurse or doctor; answers due Fri 11 Dec. Do not wait: build on the working assumptions in section 6a, then update them when the answers arrive

### Tier 1: one working channel (software 10 Dec, hardware 12 Dec)
**Ashfaq**
- [ ] Buy the rest of the BOM
- [ ] Build channel A mechanics (motor, coupler, rod, bearing, carriage, cradle); 3D print carriages and cams
- [ ] Wire A4988 drivers (ENABLE pull-ups), Arduino, gear-motor clamps, buzzer, LEDs, buttons, power-fail divider
- [ ] Fluid path with the 10 cm air stubs
- [ ] T4: wet isolation through the air stub, occluded 30 min (liquid rise 3 cm or less)
- [ ] T5 (with Shawki's doser): occlude and drive to 300 mmHg with a 20 mL syringe, no skipped steps
- [ ] T6: gear-motor cam fully occludes the tube
- [ ] Calibrate steps/mL by weight per syringe brand

**Shawki**
- [x] `/dev/press0..1` resource manager (from the Tier 0 reader, secpol_resmgr_attach)
- [x] doser process (SCHED_FIFO, timer pulses, calibrated steps/mL)
- [x] guardian with the fixed-threshold detector and STOP authority
- [x] Gear-motor clamp control for automated trials
- [ ] One occlusion alarm demonstrated end to end
- [ ] Commit and push

### Tier 2: the differentiators (software 10 to 11 Dec, hardware 13 Dec)
**Ashfaq**
- [ ] Video storyboard and shot list (section 12)
- [ ] Channel B mechanics and second pressure channel
- [ ] Dye test rig (food colouring, phone camera or light sensor, fixed lighting)
- [ ] Battery ride-through wiring with Schottky diodes; T7: power-fail interrupt fires on unplug
- [ ] If a pump is borrowed: run measurement 2 and 5 baselines on the same tubing
- [ ] Start the slow overnight trials (13 to 14 Dec)

**Shawki**
- [x] C2 learned line model (RLS during priming)
- [x] C3 model-residual detector + Doesburg 2xSD + co-occlusion correlation
- [x] C1 Interaction Guard (transport model, warning, staged change)
- [ ] C5 power-fail handler, `/dev/journal`, custom IFS, stateful paused resume
- [x] C6 HAM recovery, secpol policy, Arduino heartbeat supervisor firmware
- [x] Web dashboard (frontend + backend) with Eddy avatar states (section 4 UI row and the brand rules)
- [x] Trial logging and CSV export for the measurements
- [ ] Commit and push

### Tier 3: evidence (13 to 14 Dec)
**Ashfaq**
- [ ] Measurement sweep at 0.25 / 0.5 / 1 mL/h on the rig
- [ ] Interaction Guard dye runs (predicted vs measured)
- [ ] Boot-to-ready and power-pull recovery runs
- [ ] Record all raw demo clips from the shot list

**Shawki**
- [x] Fault-injection suite + C7 safety-case dashboard
- [ ] Analyse the sweep and dye data: charts with error bars
- [ ] Export the open dataset (CSV + short data README)
- [x] QNX feature -> file -> function table and build instructions (QNX version, target, toolchain)
- [ ] Commit and push

### Tier 4: polish (14 Dec, only if Tier 3 is done)
**Shawki**
- [x] C8 incident narrative on the laptop from the exported journal
- [ ] C4 zero-slack start and back-off
- [ ] DFPlayer spoken alarm via the Arduino (optional)

**Ashfaq**
- [ ] C4 with/without runs by weight

### Tier 5: submission (15 Dec, submit by 22:00 Dhaka)
**Shawki**
- [x] Finalize the README: thumbnail, pitch, disclaimer, QNX feature table, build instructions, measured results, prior-art section, dataset link (rig sweep numbers still to add if measured)
- [ ] Write and finalize the Devpost story (`Desktop/template/devpostStoryRule.md`), thumbnail, screenshots, category and bonus-prize selections
- [ ] Check that the QNX logo on the thumbnail is allowed; remove it if unsure
- [x] Final review of the whole project against sections 0 and 6 (no emojis, no em dashes, only measured or cited numbers, disclaimer present)
- [ ] Submit on Devpost; confirm the submission page shows correctly

**Ashfaq**
- [ ] Edit the demo video (under 3 minutes), upload to YouTube (public or unlisted as the rules require), and send Shawki the link by 15 Dec, 18:00 Dhaka
- [ ] Re-run any trial the final review flags; keep the rig working for last-minute footage

## 11. Cut list (cut from the top first)

1. DFPlayer spoken alarm
2. C8 incident narrative
3. C7 dashboard polish (keep the tests, drop the visuals)
4. C4 with/without numbers
5. Co-occlusion part of C3
6. 0.25 mL/h point in the sweep (keep 0.5 and 1)

Never cut: C1, C2, C3 sweep at 0.5 and 1 mL/h, C5, C6, the real-hardware demo.

## 12. Demo video plan (3:00 max)

| Time | Shot |
|---|---|
| 0:00 to 0:20 | Two real syringes, one line, coloured dye. Channel B's rate changes; drug A's measured delivery swings, with Eddy's prediction overlaid. Line: "Every hospital pump knows its own rate. None knows what it is doing to the other drug." |
| 0:20 to 0:45 | The problem with the exact numbers from section 6 |
| 0:45 to 1:20 | Product: set two drugs; Interaction Guard warns and stages the change; occlusion sweep chart: ours vs the fixed-threshold method on the same rig, with the commercial manual figure shown as a labelled reference (or a borrowed pump if found) |
| 1:20 to 2:00 | Break it: pull the power, reboot, state comes back paused; `kill -9` the driver, HAM restores it; secpol denies the UI's motor write; Pi heartbeat stops, the Arduino cuts the motors |
| 2:00 to 2:35 | Under the hood: architecture, QNX feature table, safety-case board turning green, incident report |
| 2:35 to 3:00 | Results recap, prior art acknowledged, open dataset, clinician quote (if permitted), "Research prototype, not a medical device" |

## 13. Submission checklist

- [x] Public repo with an open-source licence
- [x] Build instructions: QNX version, target, toolchain
- [x] README with the QNX feature -> file -> function table
- [ ] YouTube video under 3 minutes showing the project running on the target
- [ ] Devpost description naming the files and functions that prove QNX use
- [ ] Category: Robotics & Medical; bonus: Best use of QNX-specific tech
- [ ] Disclaimer in README, Devpost and video
- [ ] All numbers measured or cited
- [ ] Submitted before 15 Dec, 22:00 Dhaka

## 14. Risks and fallbacks

| Risk | Level | Fallback |
|---|---|---|
| Pressure chain clips or HX710B timing fails (T2, T3) | High | Analogue sensor + ADS1115, or plunger load cell + HX711; or Arduino reads the ADC over UART |
| Free licence lacks HAM / secpol / SCHED_SPORADIC (T1) | Medium | Own supervisor; claim only what runs |
| Motor stalls under occlusion load (T5) | Medium | Bearings and grease, Vref, smaller syringes, then 17HS4401 |
| QNX on the Pi fails to boot or takes too long | Medium | QEMU target is allowed by the rules; keep the hardware for video |
| Expert judge spots a wrong number or claimed invention | Medium | Section 6; prior-art section; cite everything |
| Looks like the other pump projects | Medium | Open on two pumps + dye + real hardware; power pull early |
| Interaction model inaccurate | Low | Show predicted vs measured with error bars anyway |
| Scope vs 6 days | High | Tier order and cut list |

## 15. Reference files

| File | Use |
|---|---|
| `reports/Eddy idea validation.md` | Validation report with all sources |
| `research_notes/Eddy idea validation/` | Source notes |
| `avatar-desing-board.png`, `thumbnail.png` | Brand assets |
| `Desktop/template/devpostStoryRule.md` | Devpost story rules |

---

## 16. Current status

Software complete and verified (15 Dec): host core 12 test programs (227 checks) pass; QNX builds for aarch64le and x86_64 with -Werror; QNX VM unit and fault tests pass; safety case 7 of 7 simulator checks; dashboard, narrative and chart tests pass; Arduino supervisor compiles. Eddy runs on the real Pi rig (HX710B sensors, A4988 steppers, clamps, Arduino supervisor, shared alarm line). Not done: custom IFS, secpol enforced on the Pi image, rig occlusion sweep and dye runs (README shows simulator and VM numbers only, labelled).

How to run: see the README (Build and run, Tests) and `docs/pi-setup.md`.

## 17. Progress log

| Date (Dhaka) | Who | Entry |
|---|---|---|
| 5 Dec 2026 | Shawki | Brainstormed ideas against the rubric; chose the syringe-pump idea |
| 9 Dec 2026 | Shawki | Deep validation research (problem, prior art, competition, feasibility, impact); pivoted to the shared-line focus; re-scored 7.5 -> 8.25 |
| 9 Dec 2026 | Shawki | Locked name Eddy, tagline, elevator pitch, avatar board and thumbnail; created the public repo |
| 9 Dec 2026 | Shawki | Met a medical-student friend; prepared and shared the question sheet |
| 9 Dec 2026 | Shawki | Wrote Plan.md |
| 9 Dec 2026 | Shawki | Reassigned all software (frontend, backend, firmware, QNX) to Shawki; Ashfaq owns hardware |
| 9 Dec 2026 | Shawki | Moved video storyboard and editing to Ashfaq |
| 9 Dec 2026 | Shawki | Added MIT licence. Medical friend will get answers from an authorized nurse or doctor by Fri 11 Dec; added working assumptions (section 6a) so the build does not wait |
| 9 Dec 2026 | Shawki | Friend confirmed shared lines are common. Named clinician quote unlikely; asking about an anonymous quote by role |
| 9 Dec 2026 | Shawki | Hardware stays at Ashfaq's home: Shawki develops on a virtual QNX target, Ashfaq flashes the Pi and runs test binaries; three in-person integration sessions planned |
| 9 Dec 2026 | Shawki | Dropped the pump rental (only offer: 7 days for 3,500 BDT). Baseline is our fixed-threshold mode plus the manufacturer spec; borrow a pump only if free |
| 9 Dec 2026 | Shawki | Field days moved to Sat 12 and Sun 13 Dec at BUET. Shawki builds software against a simulated rig on 10 and 11 Dec; chassis parts designed in Blender and 3D printed by a friend at BUET (6 BDT/g) |
| 9 Dec 2026 | Shawki | Parts ordered online on Thursday for delivery to Ashfaq (electronics) and Shawki (syringes); T2/T3 can run on Friday at Ashfaq's home; store visits only as fallback |
| 9 Dec 2026 | Shawki | Final schedule: electronics ordered online tonight; Ashfaq buys hardware and fluid parts on 10 Dec; Discord sessions on 10 and 11 Dec nights for Pi setup and sensor tests; build day Sat 12 Dec at BUET; Sun 13 Dec kept as a backup day; submit Mon or Tue |
| 9 Dec 2026 | Shawki | Printed chassis designed in Blender (`hardware/cad/`): motor mount, end block, carriage, flange clamps, clamp cam; about 240 g. Needs the architecture-friend review, then STLs to the printer friend by 10 Dec evening |
| 10 Dec 2026 | Shawki | Software head start: core + simulator + dashboard + trials + safety case + Arduino supervisor + narrative tool (branch feat/software). Waiting on QNX SDP install for the QNX processes |
| 10 Dec 2026 | Shawki | BDTronics cart filled (6,978 BDT, motor changed to 17HS4401S, F688 bearings, 12 V 2 A adapter); chassis refitted to the ordered parts and checked with `hardware/cad/fit_check.py` (PASS); Ashfaq's shopping list PDF made. Budget total now about 9,900 BDT, over the original 6,000 cap; a third member is being considered |
| 10 Dec 2026 | Shawki | QNX SDP 8.0 installed (free non-commercial licence). Whole Eddy core cross-compiles for aarch64le and x86_64 with -Werror (`make -C qnx`). On a QNX 8.0 x86_64 VM under QEMU (`sh qnx/vm/run_qemu.sh`): all 10 core test programs pass (183 checks) and eddysim raises the RESIDUAL occlusion alarm about 14 s (simulated) after the block. VirtualBox and QEMU-WHPX hang on this PC (Hyper-V on); QEMU software CPU works. Next: Pi 4 image, QNX-native processes (Tasks 15 to 17) |
| 10 Dec 2026 | Shawki | Eddy split into QNX processes (simrig, press_rm resource manager at /dev/eddy/press0-1, doser A/B at FIFO 40, guardian at FIFO 35 on a 10 ms timer pulse with fsync journal, bridge on TCP 7070, eddyctl) plus eddy_super, our own supervisor, because HAM is not in the free licence. VM test (`sh qnx/vm/run_qemu.sh`) all pass: doser killed -> channel paused; press_rm killed -> SENSOR_FAULT within 3 s; power cut -> restored PAUSED from journal; eddy_super restarts crashed processes within 2 s. Found and fixed a core false alarm: after an interrupted prime the residual detector trusted a half-learned model; it now waits for the line to settle (block then detected in about 224 s in that case, normal path still about 14 s). Pi 4 image install blocked by a libyuv entitlement error; trying an unmanaged install |
| 10 Dec 2026 | Shawki | HAM and the Pi 4 quickstart image installed after all (libyuv dependency installed first with the command-line tool). eddy_ham registers every Eddy process with QNX HAM (death condition, restart action); VM test: HAM restarted press_rm and the guardian, which restored from the journal. Pi image (12.5 GB unpacked) streamed to D:/Eddy/qnx_rpi4_eddy.img.gz (2.3 GB) for Raspberry Pi Imager; docs/pi-setup.md has the flash and deploy steps |
| 10 Dec 2026 | Shawki | Security policy: recorded with secpolgenerate (--secpol=open) while Eddy ran with one type per process, then bridge_t lost channel_connect:doser_t. Enforced boot (--secpol=secure): Eddy runs, bridge_t -> doser refused (Operation not permitted), guardian_t -> doser allowed. Dashboard connected end to end to Eddy on the QNX VM (MODE=demo, bridge on localhost:7070); README rewritten with the QNX evidence table |
| 12 Dec 2026 | Shawki | Purchase substitutions, none change the printed parts: (1) blue metal-gear dual-shaft TT motor (BDTronics, 3 to 6 V, 110 RPM, 1:90) instead of a second yellow TT; the cam is test-fitted on its shaft (screw or superglue if loose, needle file if tight); clamp motors run from a separate 5 to 6 V supply with grounds joined; half-turn time measured per motor for `clamp -t` (about 0.27 s for the blue one). (2) SR360 (60 V, 3 A) Schottky diodes instead of SR260 (60 V, 2 A): same role, more margin, but thicker leads (about 1.2 mm) that do not fit a breadboard, so solder wires to them. (3) 1% carbon-film resistors instead of 5% (same 220 R, 1 k, 10 k values; 5 colour bands, read or measure before fitting). (4) No hookup wire or heat-shrink: wiring uses the cart's jumper wires plus owned jumpers; insulation tape instead of heat-shrink; doubled jumpers for 12 V and ground; connections taped or hot-glued against vibration. Aquarium tubing bought is 4 mm: use it only for the sensor air stubs and short soft sections at the clamps (run parallel to the motor shaft); use the medical extension lines for the drug, carrier and shared lines, because the software assumes 0.5 mL per own line and 1.0 mL shared (`src/qnx/guardian_proc.c`), only 8 cm of 4 mm tube |
| 12 Dec 2026 | Shawki | Rods cut at 197 mm (lead screws, design 202) and 233 mm (guide rods, design 227). No recut and no reprint: lead screw goes 10 mm into the coupler (design 12.5) so its end is flush with the lock nut (plain nut, which takes the load, fully on the thread); guide rods centred, about 5 mm past the outer nuts. The fit check now models the as-cut rods and passes; printed STLs unchanged; README assembly steps updated |
| 15 Dec 2026 | Shawki | Final pass for submission: all suites re-run and passing (host, QNX aarch64le/x86_64, QEMU fault tests, safety case, dashboard, narrative, charts, Arduino); ML pipeline re-run from scratch; hxdiag added to the QNX build (sensor-test needs it); removed superseded docs (brainstorm, v2 spec, agent plan, session instructions, drawing notes) and the unused CNN experiment; README rewritten in full; Pi guide made general; live-pump Reset & restart, iPad layout and the sensor-B stand-in (-dummyb, documented as unmonitored) committed |
