# Eddy (formerly Lifeline) v2: the pivoted spec

Updated 9 Dec 2026 after the validation research ([full report](reports/Lifeline%20idea%20validation.md), written under the old name).
Target: QNX Global Hackathon, **Robotics & Medical**. Deadline: **15 Dec 2026, 2:00 PM ET = 16 Dec, 01:00 Dhaka**.
Prize target: **Best Robotics & Medical ($4,000) + Best use of QNX-specific tech bonus ($3,500)**, which can be won together. The grand prize is an upside, not the plan.

Verdict: **pivot, then go.** v1 scored 7.5 (fail). v2 scores 8.25 (pass), *if* the day-one tests in section 6 pass.

---

## 1. Why v1 had to change (one paragraph each)

- **Most problems are already solved in premium pumps.** Post-occlusion bolus is limited to 0.2–0.3 mL (Medfusion, Agilia). Every pump has a 7–8 h battery. Pressure-trend occlusion detection exists (Medfusion FlowSentry, Fresenius DPS), though alarms still take 9–31 min at 1 mL/h.
- **The one unsolved problem is the shared line.** When one pump on a shared neonatal line changes rate, the other drug's delivery swings **+48.2% / −32.5%** (Snijder 2016). A June 2026 *Scientific Reports* simulation found a new drug reaching half its target only after ~55 min and reports no commercial product that compensates ([PMC13575159](https://pmc.ncbi.nlm.nih.gov/articles/PMC13575159/)). v1 buried this at 0:40 in the video.
- **Every feature has prior art.** Doesburg 2021 (fast + co-occlusion detection, tested only at 1–32 mL/h), Konings 2017 (dead-volume model), a UMC Utrecht bedside tool, MGH patent US10758672 (prediction + staged changes), anti-bolus patents from ~2002, UPenn/FDA GPCA safety case. We cite them; we do not claim invention.
- **At least 10 rival QNX pump projects exist** (e.g. Pulsekeeper: 44 s vs 7.5 min occlusion alarm, 2.4 ms driver respawn, already submitted). All reviewed run **only in QEMU**, are **single-channel**, and none covers **whole-system power loss, HAM, secpol or a custom IFS**. Those gaps are our edge, so they lead.
- **Some v1 numbers were wrong.** "19 s" occlusion alarms at neonatal rates are not physically realistic (expect 3–10 min at 1 mL/h). See section 9.

## 2. Pitch

**One line:** *Two pumps, one neonatal line. Eddy predicts and measures what one pump's change does to the other drug, catches blocked lines in minutes instead of hours below 1 mL/h, and keeps dosing state through crashes and load-shedding reboots: on QNX, on real hardware, open source.*

**Honest novelty claim:** the first open-source, on-device, real-time implementation found that combines Doesburg-style fast and co-occlusion detection with a Konings-style shared-line transport model, on an RTOS, with a safety case checked by fault injection on the real device; plus new measured data below 1 mL/h.

**Elevator pitch ( locked):**
> An open-source, QNX-powered neonatal infusion safety system that monitors shared drug lines, predicts dosing disruptions, detects blockages sooner, and ensures reliable recovery from system failures.

## 2a. Brand ( locked 9 Dec 2026)

| | |
|---|---|
| **Name** | Eddy |
| **Tagline** | Intelligence in Every Infusion. |
| **Avatar design board** | [`avatar-desing-board.png`](avatar-desing-board.png): expressions (happy, curious, thinking, alert), poses (neutral, explaining, listening), states (idle, processing, success), movement (floating, looking up, jumping) |
| **Thumbnail** | [`thumbnail.png`](thumbnail.png) |
| **Brand colour** | Cyan/blue swirl on white, navy wordmark (clear of alarm red and yellow) |

**Why the name:** an eddy is the swirl where two flows meet. That swirl is exactly where the shared-line dosing error happens. *Eddy is the one who watches the eddies.*

**Eddy as a character.** A friendly, calm swirl-shaped avatar: the "voice" of the system. It is only worth doing where it carries real information, never as decoration:
| Where Eddy appears | What it does | Feeds |
|---|---|---|
| Interaction Guard prompt (C1) | Explains the prediction in one plain sentence: *"Raising dextrose will push 0.08 mL of dopamine into the baby over 4 min. Want me to stage it?"* | C1 |
| Incident report (C8) | Narrates the LLM report from the black-box journal, in Eddy's voice, with every number from the journal | C8 |
| Dashboard idle/status | Calm state when all channels are verified; shows which channel it is watching | C7 |
| Video, README, Devpost thumbnail | Recognisable identity across a field of look-alike pump projects; helps Community Choice | Design score |

**Rule: Eddy never replaces an alarm.** Alarms stay standard: red/yellow priority colours, tones and text, in the style of IEC 60601-1-8. The avatar may *explain* an alarm after it fires; it never softens, delays or hides one. A cute character must not make a blocked line look friendly.

**Avatar state → system state mapping** (so every pose carries information): idle = all channels verified; processing = priming / learning the line model; explaining = Interaction Guard prompt or incident report; alert = shown *next to* a standard alarm, never instead of it; success = safety-case test pass or recovery complete.

**Name clashes to check before publishing:** GitHub and the hackathon's Devpost gallery for "Eddy" (not checked; the GitHub connector was down). "Eddy" is a common word and first name, so add a descriptor in repos and titles, e.g. `eddy-infusion` and "Eddy: shared-line infusion safety on QNX".

## 3. Features (v2)

Everything shares one sensor driver, one line model and one message-passing backbone.

| # | Feature | Role | Prior art to cite |
|---|---|---|---|
| **C1 ** | **Interaction Guard.** Dead-volume transport model predicts the drug actually reaching the baby when any channel changes rate; warns before confirm; offers a staged change. **Validated predicted-vs-measured with dye** and a phone camera or light sensor, with error bars. | **Lead feature.** The unsolved problem; no rival is multi-channel. | Konings 2017, Utrecht tool, MGH US10758672, Snijder 2016 |
| **C2 ** | **Learned line model.** During priming, an online RLS estimator fits this syringe + tubing's compliance and stiction. Feeds C1 (transport delay), C3 (expected-pressure residual) and C4 (slack take-up). A deterministic hard pressure limit always runs underneath; the model can only make alarms *earlier*. | The honest "AI that needs real time". One model, three consumers. | Patents on model-based detection |
| **C3** | **Low-flow occlusion + co-occlusion detection.** Threshold vs Doesburg 2×SD vs our model-residual detector, plus Doesburg's correlation for which channel is blocked. **Measured sweep at 0.25, 0.5, 1 mL/h**, released as an **open dataset**. | Strongest Tech evidence; new data below Doesburg's 1 mL/h floor. | Doesburg 2021 |
| C4 | **Completeness:** zero-slack start and post-occlusion back-off, measured by weight with/without. | Not novelty; shows a complete pump. | Neff 2007, EP1188454, US11850395 |
| **C5 ** | **Load-shedding reboot.** Mains-fail interrupt → journal flush → after a full power loss, custom IFS boots to dosing-ready, state restored, **paused**, one-press resume. Boot-to-ready time measured. | QNX boot customization; no rival does whole-system power loss. | Batteries are standard; fast stateful recovery is the angle |
| **C6 ** | **Fault isolation.** HAM restarts any process with multistage recovery; secpol so the UI can't command motors; Arduino independent supervisor cuts motor ENABLE if the Pi's heartbeat stops. | Bonus-prize core. | - |
| C7 | **Live safety case.** FDA/UPenn GIP hazards → mitigation in code → fault-injection test on the Pi → dashboard "verified N min ago". | Rigour judges can see. | UPenn GPCA |
| C8 | **Black-box journal + incident narrative.** Crash-consistent journal on the Pi; a host-side LLM writes a plain-English incident report from it. Every number comes from the journal; the LLM never touches pump control. | Addresses nurses recording the cause of only 22.7% of occlusion alarms (Fonzo-Christe 2020). | - |

**Cut from v1:** ESP Wi-Fi pager, separate gradient-boosted classifier, battery-percentage estimate. **Optional:** DFPlayer spoken alarms (only if time remains). **Skip:** camera syringe check, IEEE 11073 SDC, drug-label OCR, "AI alarm triage".

**Cut order if behind:** C8 narrative → C7 dashboard polish → C4 → co-occlusion part of C3. **Never cut:** C1, C2, C3 sweep, C5, C6.

## 4. QNX architecture

```
            ┌───────────── secpol: each process gets only its abilities ─────────────┐
 [doser-A] [doser-B]  ← SCHED_FIFO high prio, timer pulses, own channels
     ▲  MsgSend (priority inheritance)
 [guardian]  line model (C2), occlusion/co-occlusion (C3), Interaction Guard (C1); sole STOP authority
     ▲
 [/dev/press0..1]  ← ONE resource manager, HX710B µs bit-bang via mmap'd GPIO,
     │               frame validation, timestamped samples, secpol_resmgr_attach()
 [/dev/power]  mains-fail GPIO interrupt     [/dev/journal]  crash-consistent black box
     │
 [ui (web, Ethernet)]  [safety-case runner]  ← SCHED_SPORADIC budgets, can crash freely
 [HAM] restarts any of the above; multistage: driver restart → re-zero → resume
 [custom IFS buildfile] → dosing-ready boot, state restored from /dev/journal
 [Arduino supervisor] heartbeat watch → pulls A4988 ENABLE (pull-up default = motors off)
```
- If `ham`, secpol tools or `SCHED_SPORADIC` are missing from the free licence (day-one test 1): replace HAM with a small `procmgr_event`-based supervisor and say so.
- No Wi-Fi in the Pi 4 BSP: the web UI runs over **Ethernet**.
- README must include a **QNX feature → file → function** table (judges may score from README + video alone).

## 5. Measurements (each one shown or linked)

1. **Interaction Guard accuracy:** predicted vs measured dose swing on drug A when B changes rate (dye), with error bars.
2. **Time to occlusion alarm** at 0.25 / 0.5 / 1 mL/h, 10 and 20 mL syringes: threshold vs 2×SD vs ours vs **rented commercial pump**. 10+ trials each via the gear-motor clamp. Open dataset.
3. **Load-shedding reboot:** boot-to-dosing-ready time and state recovered.
4. **Fault injection:** dose error and alarm latency while killing each process, CPU bomb, heartbeat loss (Arduino cut-off).
5. **Start-up delay and post-occlusion bolus**, with/without C4, by weight, vs the rented pump.
6. **Accuracy:** ±5% over a 1-hour average after gravimetric calibration per syringe brand (not ±2%).
7. *README only:* HX710B frame-corruption rate under load, Linux vs QNX (a participant reports a possible licence clause on publishing performance comparisons; unverified, so keep it out of the headline).

## 6. Day-one bench tests (buy the HX710B modules first; spend the rest only if 2 and 3 pass)

| # | Test | Pass | If it fails |
|---|---|---|---|
| 1 | Boot QNX 8 on your Pi 4 (check RAM: quick-start guide asks for 8 GB). Check `ham`, secpol tools, `SCHED_SPORADIC`. Ethernet + SSH. | All present | QEMU is allowed by the rules; replace HAM with own supervisor |
| 2 | **Pressure range:** 1 m water column (73.6 mmHg), then BP-cuff bulb vs a reference gauge | HX710B tracks linearly to ≥250 mmHg, no clipping | Analogue sensor + ADS1115, or plunger load cell + HX711 |
| 3 | **HX710B timing under CPU load:** log clock-high duration with `ClockCycles()` | No high phase >40 µs; no corrupt frames | Arduino reads the ADC over UART (weakens the QNX timing story) |
| 4 | Wet isolation through a ≥10 cm air stub, occluded 30 min | Liquid rise ≤3 cm, stable zero | Longer stub, mount sensor higher |
| 5 | Torque: occlude and drive to 300 mmHg with a **20 mL** syringe | No skipped steps | Bearings + grease, Vref, then 17HS4401 (+৳726, drop rental) |
| 6 | Gear-motor cam fully occludes the tube | Pressure rises at predicted slope | Bigger cam lever / manual clamp |
| 7 | Power-fail divider ≤3.0 V on GPIO | Interrupt within 1 ms of unplug | Polled fallback |

**Tests 2 and 3 decide the hardware.** If both fail, Eddy loses its real-sensor edge and becomes one more QEMU pump: reconsider before spending more.

## 7. Hardware and budget (cap ৳6,000)

**Owned parts and their jobs**
| Owned | Role |
|---|---|
| Raspberry Pi 4 B + 64 GB A2 card | Main QNX 8 board |
| Arduino | Independent safety supervisor (heartbeat → cuts motor ENABLE, sounds alarm) |
| 2× gear motor + your motor driver | Automatic tube clamps for repeatable occlusion trials (C3 sweep, co-occlusion) |
| Batteries | Backup for the load-shedding demo |
| DFPlayer Mini | Optional spoken alarms |
| ESP, Bluetooth audio receiver | Not used |

**To buy** (prices from shop pages; confirm by phone; buy from Dhaka shops with 1–2 day delivery or pickup)
| Where | Item | ≈ ৳ |
|---|---|---|
| [BDTronics](https://www.bdtronics.com) | 2× [HX710B pressure module](https://www.bdtronics.com/hx710b-air-pressure-sensor-barometer-0-40kpa.html) - **buy first, run tests 2–3** | 1,300 |
| BDTronics | 2× [NEMA17 17HS4023](https://bdtronics.com/nema-17-17hs4023-stepper-motor-22mm-for-3d-printer-extruder.html) | 1,434 |
| BDTronics | 2× A4988 (~৳186 each) | ~370 |
| BDTronics | 2× [rigid coupler 5→8 mm](https://bdtronics.com/rigid-shaft-coupler-lead-screw-aluminum-couplings-for-nema17-3d-printer-and-cnc.html) (confirm bore) | 476 |
| BDTronics | Delivery | ~100 |
| Surgical shop / Arogga / ePharma | 4× 20 mL + 4× 10 mL + 2× 50 mL Luer-lock syringes, 4× 3-way stopcock with extension, 2–3 extension lines, food colouring | 500 |
| Hardware market | M8 rod 1 m (cut in two), nuts, washers, wood base, screws, 2 L-brackets, **2× 608 bearings + grease** | 500 |
| Local electronics | Buzzer, LEDs, buttons, 2× 100 µF caps, resistors (power-fail divider, ENABLE pull-ups), Schottky diodes | 150 |
| 3D print (৳6/g) | 2× plunger carriage with M8 nut trap (60 g) + 2× clamp cams (20 g) | 480 |
| Rental | Real syringe pump, 1 day, self-pickup ([Oxygen Cylinder BD](https://www.oxygencylinderbd.com/product-category/medical-equipment-rental-services-in-dhaka/) lists ৳600/day; deposit likely). Free if a friend lends one. | 600 |
| | **Total** | **≈ 5,900** |

Backup shops: [ElectronicsBD](https://electronics.com.bd) (17HS4401 ৳1,080, A4988 ৳120, pressure module ৳795, coupler ৳190), [TechShopBD](https://techshopbd.com) (A4988 ৳140).
Only if not owned: 12 V 2 A adapter (~৳300), DFPlayer speaker + ≤32 GB microSD (~৳400). These push you over the cap; skip the rental or the DFPlayer if needed.

**Mechanics notes (corrected):** dry M8 rod with no bearing needs ~7–12 N·cm on a 50 mL syringe, a thin margin for the 14 N·cm motor. Run occlusion trials on **10–20 mL syringes** (less than half the force; also clinical guidance at low flow) and use the 608 bearings and grease. The M8 thread is self-locking, so cutting ENABLE can't let line pressure push the plunger back. Pressure sensor needs a **≥10 cm air stub** between it and the liquid; 1 cm of height ≈ 0.74 mmHg offset.

## 8. Demo video (≤3:00), ordered by what rivals lack

- **0:00–0:20:** two real syringes, one line, coloured dye. Channel B's rate changes; drug A's measured delivery swings on screen, with the Interaction Guard prediction overlaid. *"Every hospital pump knows its own rate. None knows what it's doing to the other drug."*
- **0:20–0:45:** the problem with correct numbers: +48% / −33% swings (Snijder 2016), ~55 min to half-dose (Sci Rep 2026), 9–31 min occlusion alarms at 1 mL/h even on premium pumps, Bangladesh SCANU admissions 81k → 148k (2017–2023), hospitals losing power every 1–2 h (Barishal, Sept 2026).
- **0:45–1:20:** the product: set two drugs, Interaction Guard warns and stages the change; occlusion sweep chart, **ours vs the rented commercial pump**, measured.
- **1:20–2:00:** break it: yank the power, reboot, state comes back paused; `kill -9` the driver, HAM restores it; secpol denies the UI's motor write; Pi heartbeat stops, the Arduino cuts the motors.
- **2:00–2:35:** under the hood: architecture, QNX feature → file table, safety-case board turning green, LLM incident report from the journal.
- **2:35–3:00:** numbers recap, prior art acknowledged, open dataset, clinician quote, "research prototype, not a medical device".

## 9. Claims: use these, not the v1 ones

| Don't say | Say |
|---|---|
| ±48% | **+48.2% / −32.5%** (Snijder 2016, in vitro) |
| 117-minute alarms (as typical) | 117 min was one 2005 bench test of JMS pumps at 0.5 mL/h; **current premium pumps: 9–31 min at 1 mL/h** (Medfusion 4000 manual) |
| Start-up delays of an hour or more | **3.6–74.5 min** (Neff 2007); up to 42.6 min in a neonatal schedule (Snijder 2016) |
| Toronto 11.7 min | Drop it (unverified as an occlusion study) |
| Occlusion in 19 s | Only measured values; expect ~3–10 min at 1 mL/h |
| Interaction Guard is novel | First open-source on-device real-time implementation found; cite Konings, Utrecht, MGH patent |
| 1 in 50 newborns | **22 per 1,000** live births (Bangladesh MICS 2025, prelim.) |
| 3–4 h/day load-shedding | Outages every 1–2 h lasting over an hour, broken generator, ICU without backup (Daily Star, Sept 2026) |
| Pump deaths | "More than 500" (2005–09); never "710" |
| Hits 6 of 6 bonus items | Only after day-one test 1 confirms HAM, secpol, sporadic scheduling |

## 10. Risks

| Risk | Severity | Mitigation |
|---|---|---|
| Scope vs ~6 days | High | Cut order in section 3; C1/C2/C3/C5/C6 are the product |
| Pressure chain clips or timing fails (tests 2–3) | High | Decide on day one before buying the rest |
| Free licence lacks HAM/secpol/sporadic | Medium | Own supervisor; claim only what runs |
| Expert judge spots misquoted numbers or claimed invention | Medium | Section 9; prior-art slide; cite everything |
| Looks like the other 10 pump projects | Medium | Open on two pumps + dye + real hardware; power yank early |
| DIY medical device unease | Low | "Research prototype, not a medical device"; GIP traceability; clinician quote |
| Interaction model accuracy | Low | Show predicted vs measured with error bars, even if imperfect |

## 11. Score

| Criterion | v1 | v2 | Why |
|---|---|---|---|
| Technological Implementation | 8 | **9** | Real hardware, deep QNX use, sub-1 mL/h measured data, commercial-pump baseline |
| Design | 7 | **8** | One problem, one model, one workflow instead of a ten-feature sprawl; homemade enclosure caps it |
| Potential Impact | 8 | **8** | Real, documented problem; harm evidence is in vitro; a SCANU clinician quote could lift it to 9 |
| Innovation & AI Creativity | 7 | **8** | Shared learned line model, new low-flow data, first open on-device shared-line implementation; prior art caps it below 9 |
| **Average** | **7.5 - FAIL** | **8.25 - PASS** | Lowest criterion 8 |

Scores are judgement, not sourced facts. Grand-prize odds: low single digits even for a top-decile entry. The biggest risk is not a rival; it's shipping headline numbers an expert can show are wrong.
