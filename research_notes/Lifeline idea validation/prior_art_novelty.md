# Prior Art and Novelty Assessment: "Lifeline" (open-source NICU dual-syringe-pump stack on QNX 8 / Raspberry Pi 4)

Research date: 2026-12-09. About 20 search and fetch calls. Many web results were patents, and patents mostly appear as abstracts or excerpts; claims were not read in full unless noted. Items marked **[UNVERIFIED]** come from search snippets or background knowledge and were not confirmed against a primary page.

## Q1. Open-source syringe pumps: do any have occlusion detection, pressure sensing, multi-channel control, safety cases or an RTOS?

### Takeaway
Open-source syringe pumps are a crowded field: Wijnen/Pearce 2014, Poseidon 2019, NIH 3D entries and many Hackaday and Instructables builds. They are lab (microfluidics) pumps. None that I found combines an in-line pressure sensor, occlusion detection, a safety case and an RTOS. Multi-channel control already exists (Poseidon drives 3 pumps), but not as clinical channels sharing one IV line. Calling Lifeline "an open-source syringe pump" is not novel. Calling it "an open-source pump built around infusion-safety functions" is much rarer.

### Cited Findings
- Wijnen, Hunt, Anzalone, Pearce, "Open-Source Syringe Pump Library", PLoS ONE 9(9): e107216 (2014). RepRap 3-D printed parts and open CAD. — [PLOS One](https://www.plosone.org/article/info%3Adoi%2F10.1371%2Fjournal.pone.0107216)
- Poseidon (Booeshaghi, da Veiga Beltrame, Bannon, Gehring, Pachter; Scientific Reports 2019). Arduino plus CNC shield drives up to 3 pumps. Costs under $400, assembles in under an hour, and is based on the Pearce-group design. It is a lab or microfluidics system with no clinical safety functions. — [PMC6711986](https://pmc.ncbi.nlm.nih.gov/articles/PMC6711986); [project site](https://pachterlab.github.io/poseidon/about)
- NIH 3D Print Exchange hosts syringe-pump entries. — [3d.nih.gov entry](https://3d.nih.gov/entries/3DPX-002087/2)
- AutoSyP, a low-cost, low-power clinical syringe pump for low-resource hospitals (Malawi magnesium sulfate study). It had a pressure-threshold occlusion alarm (+50 mmHg pediatric, +100 mmHg adult over the baseline of the first 10 steps). In 466 h of testing it raised 129 occlusion alarms, of which 71 were false positives. The team later added a compression load cell. — [PMC5062807](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC5062807/); [PMC5474875](https://pmc.ncbi.nlm.nih.gov/articles/PMC5474875/)
- A non-electric low-cost syringe pump paper explicitly lists missing occlusion alarms, rate-deviation alarms and downstream-pressure compensation as limitations. — [ResearchGate](https://www.researchgate.net/publication/319863824_Design_of_a_Novel_Adjustable_Flow_Rate_Reusable_Electricity-Free_Low-Cost_Syringe_Infusion_Pump)
- University of Utah student project (2022, not peer-reviewed): motor-control-based occlusion detection without a pressure sensor ("pressure modeling"). It detected full occlusion in 6.2 s on average and cost $127.50. — [Utah Team 8 PDF](https://www.mech.utah.edu/wp-content/uploads/2022/04/Team-8.pdf)
- 2025/2026 low-cost in-line add-on for air-in-line detection and automatic occlusion on peripheral IV lines that works independently of the pump. — [PMC12978512](https://pmc.ncbi.nlm.nih.gov/articles/PMC12978512/)
- Hobbyist HX710B pressure-sensor code and forum threads exist. The HX710B module's stated range is 0–400 mbar (about 300 mmHg), and getting valid readings needs a sealed setup. I found no Hackaday project that pairs an HX710 with a syringe pump for occlusion detection. — [Arduino forum](https://forum.arduino.cc/t/using-hx710b-pressure-sensor/648374.md); [gist](https://gist.github.com/philipmorg/93907949fc039166434b6abfe5be7b7e)
- InfuLink (James Dyson Award 2025): a Raspberry Pi plus AI-camera add-on for remote syringe-pump monitoring. — [James Dyson Award](https://www.jamesdysonaward.org/en-MY/2025/project/infulink)
- Raspberry Pi blog: a homemade model insulin pump driven by a stepper. — [raspberrypi.com](https://www.raspberrypi.com/news/learning-with-a-homemade-model-insulin-pump/)
- ASU capstone: an IoT-enabled infusion syringe pump. — [ASU capstones](https://capstones.engineering.asu.edu/?p=361)

### Inferences
- The MPS20N0040D/HX710B sensor has a 0–40 kPa range (about 300 mmHg). That is close to typical syringe-pump occlusion limits, so it can saturate during a real occlusion. A judge with domain knowledge may ask about this. (Inference from the sensor range, not a sourced claim.)
- AutoSyP's 55% false-positive rate (71/129) is good motivation for Lifeline's statistical and self-calibrating detectors over a fixed threshold.

### Gaps
- I did not find the specific COVID-era open infusion pump projects named in the brief ("Open Infusion", "Raven"), and I cannot confirm they exist. A HardwareX-specific search returned only patents. Searching HardwareX directly is worthwhile before claiming "no open-source pump has occlusion detection."
- GitHub search through the web tool gave nothing useful (the GitHub MCP failed to connect). Running a direct GitHub search for "infusion pump firmware" and "syringe pump occlusion" is advisable.

## Q2. Academic work on occlusion detection, multi-infusion dosing-error prediction and compensation, anti-bolus, and start-up compensation

### Takeaway
Every algorithmic idea in Lifeline has close academic or patent precedent. Doesburg 2021 already does fast statistical detection (the 2×SD detector), a logistic-regression detector **and co-occlusion correlation across pumps**. Konings/Snijder/Timmerman provide the analytical dead-volume and compliance model. Gevers et al. (2024) already built a **bedside visualisation tool** predicting drug-B deviation after a pump-A rate change. Peterfreund/Lovich (MGH) patented prediction, visualization **and recommended staged flow changes** for multiple pumps. Plunger back-off after occlusion is patented (Smiths, about 2002). What remains new is the implementation: running these on-device, in real time, on an open embedded stack with real pressure data.

### Cited Findings
**Occlusion detection**
- Doesburg F, Oelen R, Renes MH, Lourenço PM, Touw DJ, Nijsten MW, "Multi-infusion with integrated multiple pressure sensing allows earlier detection of line occlusions", BMC Med Inform Decis Mak 21:295 (2021). It describes three algorithms: logistic regression on Q(t) and P(t); a 2×SD-from-baseline detector; and a **correlation algorithm for co-occlusions across multiple pumps**, which "may be used to localize the segment of tubing in which the occlusion occurs." Mean alarm delays were 1.8±0.8 min (regression) and 0.4±0.2 min (SD), versus conventional alarms that "can be up to 2 h" at ≤1 ml/h. These are reductions of 76% and 95%. It was bench-only, at 1–32 ml/h. — [PMC8555317](https://pmc.ncbi.nlm.nih.gov/articles/PMC8555317); [BMC PDF](https://bmcmedinformdecismak.biomedcentral.com/counter/pdf/10.1186/s12911-021-01668-7.pdf)
- Patent: SVM classifier on pump pressure feature vectors for occlusion detection (US 2022/0203026). — [Justia](https://patents.justia.com/patent/20220203026)
- Patent families on model-based detection: modelling tubing stress relaxation and comparing measured force with predicted force (US10792420, US12491315 and others), and separating slow forces such as tube settling from fast occlusion forces (US12496394). — [US10792420](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/10792420); [US12496394](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12496394)
- Patents on "Syringe pump rapid occlusion detection system" (US8182461, US8900213, US9427521) and on delta-pressure-after-steady-state for earlier detection (US10004847). — [US8182461](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8182461); [US10004847](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/10004847)
- A "Fast occlusion detection in infusion devices" patent (US12194277) exists. The PDF was a scanned image, so I could not read its method or assignee **[UNVERIFIED content]**. — [USPTO](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12194277)
- I found no paper or patent naming **CUSUM** specifically for infusion occlusion. Patents use trend-change, slope-run and consecutive-reading rules, which are conceptually change-point detection. — [US5935106](https://patents.google.com/patent/US5935106)

**Multi-infusion dosing-error models and tools ("Interaction Guard")**
- Konings MK, Snijder RA, Radermacher JH, Timmerman AM, "Analytical method for calculation of deviations from intended dosages during multi-infusion", BioMed Eng OnLine 2017 (doi 10.1186/s12938-016-0309-4). It gives closed-form formulas combining syringe compliance, Poiseuille resistance and push-out/dead volume. A rate change on one pump deforms other syringes. Theory and experiment differed by 14% SD for catheter delay and 13% for bolus duration. — [PMC5240402](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC5240402/); [Springer](https://link.springer.com/10.1186/s12938-016-0309-4)
- Timmerman, Snijder et al. 2014 (Biomed Tech), "How physical infusion system parameters cause clinically relevant dose deviations after setpoint changes": dead volume and compliance act in opposite directions. — [UMC Utrecht](https://researchinformation.umcutrecht.nl/en/publications/how-physical-infusion-system-parameters-cause-clinically-relevant/)
- Snijder/Timmerman on syringe exchange: 0.17 ml of undiluted drug accumulated, which could mean a 2400% dosing error. — [De Gruyter](https://www.degruyterbrill.com/document/doi/10.1515/pthp-2017-0002/html)
- **Gevers et al. (about 2024), "Bedside visualisation tool for prediction of deviation from intended dosage…"**: built on the existing mathematical model for a two-pump system. A rate change at one pump affects the dose from the other. Keywords include push-out effect, mechanical compliance and NICU. Clinicians said it improved their understanding. **[UNVERIFIED details: the page returned 403; this comes from the search snippet.]** — [UMC Utrecht portal](https://researchinformation.umcutrecht.nl/en/publications/bedside-visualisation-tool-for-prediction-of-deviation-from-inten/)
- Lovich et al., Anesthesiology 2015: computer-coordinated carrier and drug flows. Algorithm 1 (infusion initiation) cut delivery delay by 69% (low dead volume) and 78% (high dead volume). Algorithm 2 better matched intended rate changes in vitro and in vivo. — summarized via search; primary not fetched **[UNVERIFIED numbers]**
- **US10758672B2 (and US9764087B2), "Prediction, visualization, and control of drug delivery by multiple infusion pumps"** (Peterfreund, Parker, Lovich, Sims; General Hospital Corp). Priority 2014-05-15. Listed Active, with expected expiry 2035-05-14. It predicts concentration at the patient end with a Taylor-dispersion model and a fitted empirical dead volume. It displays intended versus predicted delivery in real time, with alarms when the prediction leaves a safe range. It describes **staged flow changes**: a high initial flow for about one time constant, then steady state; carrier ramp-down; and stepwise total-flow increases that keep other drugs within variance limits. It also has an **"assist" mode that recommends pump settings for clinician approval** and a "predictive" what-if mode. — [Google Patents US10758672](https://patents.google.com/patent/US10758672); [US9764087](https://patents.google.com/patent/US9764087)

**Start-up delay ("zero-slack start")**
- Start-up delay comes from gear engagement and syringe compliance. Measured start-up times ranged from about 3.6 min (1 ml/h, 10 ml syringe) to about 74.5 min (0.1 ml/h, 50 ml syringe) (Eur J Anaesthesiol 2007). — [PubMed 17261217](https://pubmed.ncbi.nlm.nih.gov/17261217)
- A review found the syringe is the largest compliance source: start-up times up to about 70 min and occlusion alarm delays up to 117 min. — [Biomed Tech (De Gruyter)](https://www.degruyterbrill.com/document/doi/10.1515/bmt-2014-0139/html)
- A 2023 study found venting gives faster start-up but no timelier drug delivery, because backflow increases. — [J Clin Monit Comput 2023](https://link.springer.com/10.1007/s10877-023-01068-4)
- A patent describes a syringe driver with adaptive acceleration to take up drivetrain and syringe slack. — [US11850395](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/11850395)

**Anti-bolus back-off**
- EP1188454 / US7635349 (Smiths Group, "Syringe pumps"): in response to a detected occlusion, the pump reverses the plunger drive to relieve excess force, so that no bolus is delivered when the occlusion clears. — [EP1188454B1](https://data.epo.org/gpi/EP1188454B1); [US7635349](https://patents.google.com/patent/US7635349)
- US8900213: after an alarm, the pump may resume at a reduced rate. — [US8900213](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8900213)

### Inferences
- **Co-occlusion detection between two channels is not novel.** Doesburg 2021 did it explicitly. Lifeline should cite Doesburg and frame its own version as a reproduction or extension, for example on low-cost sensors or at NICU flows below 1 ml/h.
- **Interaction Guard is not conceptually novel.** The analytical model (Konings/Snijder/Timmerman), a bedside tool for the two-pump NICU case (Gevers), and staged or recommended rate changes (MGH patent, Lovich 2015) all exist. What may be new is running the transport model on the pump itself, in real time, in open source, tied to actual pump state. Note that the MGH patent is active until about 2035 and claims recommendation and control of multiple pumps, which is a freedom-to-operate concern if the project is ever commercialized (irrelevant for a hackathon).
- Zero-slack start and anti-bolus back-off are standard engineering features, known for decades in commercial pumps and patents. They are incremental at best. Their value is completeness, not novelty.
- Benchmarking several detectors (CUSUM, self-calibrating compliance model, ML) against Doesburg's 2×SD and a threshold detector on the same rig is a reasonable small contribution. I found no paper doing that exact head-to-head comparison including CUSUM.

### Gaps
- I did not verify the full Gevers 2024 paper (author list, journal, whether code is public, whether it suggests mitigations). This needs a check: if it already recommends staged changes, Interaction Guard loses even its UI angle.
- I found no peer-reviewed (non-patent) ML occlusion-detection paper in the searches. IEEE Xplore was not searched directly.
- I could not confirm whether specific shipping pumps (BD Alaris, B. Braun Perfusor, Fresenius) implement automatic back-off. Background knowledge says several advertise "bolus reduction" after occlusion **[UNVERIFIED]**.
- A "MIDAS" simulator was not found.

## Q3. Formal methods and safety cases: FDA GIP, UPenn GPCA, assurance cases; any open implementation on real hardware with fault injection?

### Takeaway
The FDA/UPenn/Fraunhofer GPCA reference model is the canonical prior art. UPenn verified it in UPPAAL, generated code with TIMES, deployed it onto a real PCA pump, and built a safety case and conformance testbed around it. Minnesota did a parallel Simulink/AADL version that produces C code for real hardware. So "safety case for an infusion pump mapped to code" is well-trodden academically. I found no open hackathon-scale project that maps GIP hazards to code **and** runs on-device fault-injection tests as a live, demoable safety case. That framing is the most distinctive presentation angle, but it is not a research novelty.

### Cited Findings
- GIP project page (UPenn RTG): FDA, UPenn and Fraunhofer CESE collaboration, academic-research use. — [rtg.cis.upenn.edu/gip-UPenn](https://rtg.cis.upenn.edu/gip-UPenn)
- "Safety-Assured Development of the GPCA Infusion Pump Software" (UPenn): FDA reference model turned into UPPAAL timed automata, verified against FDA safety requirements, with code generated via TIMES. The code was "equipped with auxiliary facilities to interface with pump hardware and deployed onto a real PCA pump". The work includes a conformance-testing testbed. — [UPenn repository](https://repository.upenn.edu/handle/20.500.14332/6530); [PMC4052948](https://pmc.ncbi.nlm.nih.gov/articles/PMC4052948)
- GPCA safety-case slides: implementation feeds evidence into the safety case, and the "from_to" safety-case pattern was proposed. They warn that a poorly constructed assurance case gives false confidence. — [GPCA-assurance slides](https://rtg.cis.upenn.edu/MDCPS/SiteVisit/GPCA-assurance-oleg.pdf); [assurance cases page](https://rtg.cis.upenn.edu/medical/assurance_cases.html)
- Demo video page: GPCA running on pump hardware, with empty-reservoir sensing and drop counting. — [GPCA video page](https://rtg.cis.upenn.edu/medical/gpca/rtg_gpca_video_v1.html)
- University of Minnesota GPCA: Simulink/Stateflow models with C code for testing on real hardware pumps, and proofs via Simulink Design Verifier and OSATE AADL. — [crisys.cs.umn.edu/gpca](https://crisys.cs.umn.edu/gpca.shtml)
- NSF GPCA poster (2012). — [poster PDF](https://rtg.cis.upenn.edu/MDCPS/Posters/NSF-GPCA-poster-Jan-2012-30x40-ver1.pdf)
- FDA Infusion Pump Software Safety Research page: the GIP project provides reference safety models and hazard-based requirements. Modern pumps can run more than 100,000 lines of code. — [FDA](https://www.fda.gov/medical-devices/infusion-pumps/infusion-pump-software-safety-research-fda)
- 2024 arXiv paper: automatic instantiation of assurance cases with LLMs, using the GPCA as a case study. — [arXiv 2410.05488](https://arxiv.org/pdf/2410.05488)

### Inferences
- Judges familiar with medical-CPS research will recognise GIP/GPCA. Citing it boosts credibility, but the project cannot claim "first safety case for an infusion pump."
- The differentiator is that the safety case is **executable**: each hazard links to code and to a fault-injection test that runs on the real device during the demo. I found nothing identical, though this is absence of evidence from a limited search.

### Gaps
- I found no published GPCA work using fault injection on hardware. Searches for "GPCA fault injection", "Arduino" and "BeagleBone" returned nothing, so this cannot be confirmed either way.
- I did not identify the make of the physical PCA pump used at UPenn.

## Q4. QNX in medical devices, and prior infusion-pump demos on QNX or other RTOSes

### Takeaway
QNX markets OS for Safety as IEC 62304 Class C certified and lists infusion pumps as a target use case. Commercial RTOS infusion-pump UI demos exist (Qt Safe Renderer on INTEGRITY). I found no public infusion-pump demo or hackathon project on QNX, Zephyr or FreeRTOS. "Infusion pump on QNX" is plausible industry practice (likely in closed commercial products) but unseen in open source.

### Cited Findings
- QNX medical solutions page and guides: QNX OS for Safety is pre-certified to IEC 62304 Class C (third-party assessed) and to IEC 61508 SIL 3, with qualified toolchains. Infusion pumps are named among target devices. These are vendor claims. — [QNX medical](https://www.qnx.com/content/qnx/en/solutions/industries/medical/index.html); [QNX certifications](https://www.qnx.com/products/certifications.html); [Medical Solutions Guide 2021](https://blackberry.qnx.com/content/dam/qnx/campaigns/2021/safe-reliable-medical-devices/Medical-Solutions-Guide-DIGITAL-FINAL-June-2021.pdf)
- Qt infusion-pump UI demo with Qt Safe Renderer on Green Hills INTEGRITY RTOS. — [Qt video](https://www.qt.io/development/resources/videos/medical-demo-created-with-qt-design-studio-running-qt-safe-renderer-on-integrity-rtos)
- Zephyr Safety WG is pursuing IEC 61508 for a kernel subset. A CEUR-WS paper presents an open minimal safety-oriented demo application. — [zephyrproject.org](https://zephyrproject.org/zephyr-overview); [CEUR-WS Vol-4184](https://ceur-ws.org/Vol-4184/paper6.pdf)

### Inferences
- In a QNX-sponsored hackathon, using QNX-specific features (resource managers, HAM, secpol, SCHED_SPORADIC, custom IFS fast boot) in a medical safety story fits the sponsor's marketing exactly. That helps "use of platform" scoring more than novelty scoring.
- I found no public case study naming a specific commercial infusion pump that runs QNX **[gap; do not claim one]**.

### Gaps
- I did not search the QNX Everywhere / QNX hackathon project galleries specifically. Previous QNX hackathon entries could include medical devices, so this is worth checking directly.

## Q5. Past hackathon projects on syringe pumps and infusion safety

### Takeaway
Hackathon syringe-pump projects exist but are rare and shallow: a Lego pump built in 30 minutes, an app, a QR-code pump-programming tool that won NHS Hack Day 2015. Student capstones (Georgia Tech, WashU, ASU, NTU) are more common. I found nothing close to Lifeline's depth (pressure sensing, multi-channel interaction, safety case, RTOS) on Devpost.

### Cited Findings
- Devpost "30minsyringepump": a Lego-built DIY syringe pump focused on steady flow. — [Devpost](https://devpost.com/software/30minsyringepump); [team page](https://devpost.com/software/team-30minsyringepump)
- Devpost "Injecsulin/InjecusLine": an Android app for a medical-device concept. — [Devpost](https://devpost.com/software/injecusline)
- NHS Hack Day winner (2015): QR-coded preprogrammed infusion packages for pump programming. — [Digital Health](https://digitalhealth.net/?p=39611)
- Student and capstone projects: Georgia Tech "Pumped Up" (F23), WashU BME401, NTU PS5888 2025, ASU IoT syringe pump. — [GT Design Garden](https://designgarden.bme.gatech.edu/f23-pumped-up); [WashU](https://sites.wustl.edu/bme401group6/?p=328); [NTU](https://blogs.ntu.edu.sg/ps5888-2025-g13/project-overview); [ASU](https://capstones.engineering.asu.edu/?p=361)
- Hackaday.io syringe-driver project log (2023). — [hackaday.io 192637](https://hackaday.io/project/192637/log/225642-update-11302023-syringe-driver)

### Inferences
- From a judge's perspective, "syringe pump" alone will look familiar, possibly as a common student project. Lifeline must lead with the safety problem, not the pump: NICU multi-infusion dose disturbances, alarm delays of up to 2 h at low flow, and false alarms.

### Gaps
- Devpost search through the web tool is shallow. Searching devpost.com directly for "infusion", "IV pump" and "occlusion" would be more complete.

## Q6. Verdict per feature, and the most defensible novel combination

### Takeaway
No single Lifeline feature is new to the world. Each has a peer-reviewed or patent precedent, and several (co-occlusion, multi-pump dose-disturbance prediction with staged-change recommendations) match Lifeline's flagship features closely. The defensible claim is about **integration and openness**. Lifeline would be the first **open-source** implementation (as far as these searches show) that runs Doesburg-style fast occlusion and co-occlusion detection **and** a Konings/Gevers-style multi-infusion interaction model **on-device in real time**, on a real-time OS, with an executable GIP-derived safety case verified by on-device fault injection.

### Verdict table (based on the cited findings above)
| Feature | Verdict | Closest prior art |
|---|---|---|
| Open-source syringe pump hardware (stepper, RPi) | Already done | Wijnen 2014; Poseidon 2019; many hobby builds |
| Two channels / multi-pump | Already done (lab); incremental for clinical shared-line | Poseidon (3 pumps); Doesburg multi-pump rig |
| In-line pressure sensing for occlusion | Already done (commercial and academic); rare in open source | Doesburg 2021; AutoSyP; many patents |
| Statistical (2×SD) detector | Already done | Doesburg 2021 (the baseline itself) |
| CUSUM detector | Incremental (no infusion-specific CUSUM paper found; change-point ideas exist in patents) | US5935106 trend-change patents |
| Self-calibrating compliance-model detector | Incremental | Model-based stress-relaxation patents (US10792420 family) |
| ML occlusion classifier (advisory) | Already done (patent; Doesburg used logistic regression) | US2022/0203026 (SVM); Doesburg regression |
| Head-to-head benchmark of detectors on the same rig | Modest contribution | No identical comparison found |
| Zero-slack start | Already done / standard engineering | Adaptive-acceleration patent US11850395; start-up literature |
| Anti-bolus back-off after occlusion | Already done (patented about 2002) | EP1188454 / US7635349 |
| Co-occlusion detection between channels | **Already done** | Doesburg 2021 correlation algorithm |
| Interaction Guard (dead-volume transport prediction plus staged-change suggestions) | **Concept already done**; on-device open implementation is incremental | Konings 2017; Gevers ~2024 bedside tool; MGH patent US10758672 (assist mode, staged changes) |
| Power-cut resilient stateful reboot resuming paused | Standard in commercial pumps (expected); novel only as a QNX fast-boot demo | No open-source example found **[unverified for commercial specifics]** |
| Black-box journal | Standard (commercial pumps keep event logs) | **[unverified; not searched]** |
| Live safety case (GIP hazards → code → on-device fault injection) | Incremental; most distinctive presentation | UPenn GPCA safety case and real-pump deployment; Minnesota GPCA |
| Independent Arduino safety supervisor | Standard architecture (watchdog / dual-processor) | Common in medical device design **[not searched]** |
| QNX features (message passing, resmgr, HAM, secpol, IFS, SCHED_SPORADIC) | Not novel in itself; strong sponsor fit | QNX markets OS for Safety for infusion pumps |

### Inferences
- **How a judge would see it.** A generalist judge will likely see this as unusually deep and polished for a hackathon. The NICU framing plus the safety case reads as novel to non-experts. A domain-expert judge (biomedical, medical CPS) will know Doesburg, Snijder/Timmerman and GPCA. If Lifeline presents co-occlusion or Interaction Guard as "invented here", it risks a credibility hit. **Citing the prior art up front, and positioning it as "the first open, real-time, on-device implementation of published bench-only science", is stronger and harder to attack.**
- **Most defensible novel combination:** (1) on-device, real-time Interaction Guard tied to live pump state and pressure feedback, **plus** (2) co-occlusion and fast detection, **plus** (3) an executable safety case with on-device fault injection, all (4) on an RTOS using its isolation and restart features, all (5) open source. I found no single prior project combining even two of (1), (3) and (5).
- Strong honest claims: "reproduces Doesburg 2021 and Konings 2017 on $X hardware", "measured detection latency versus Doesburg 2×SD at NICU flow rates (≤1 ml/h)" (Doesburg only tested 1–32 ml/h, so sub-1 ml/h results would be genuinely new data), and "every GIP hazard we cover has a test you can watch fail-safe live."
- Risk flags: the MPS20N0040D sensor range (about 0–300 mmHg) versus real occlusion pressures; the HX710B's low sample rate (about 10–40 Hz, **[UNVERIFIED from background knowledge]**); and the MGH patent (US10758672, active to about 2035) if the project is ever commercialized.

### Gaps
- Gevers et al. full text, and whether its tool suggests staged changes.
- Direct GitHub, HardwareX and QNX-hackathon gallery searches were not completed. A quick manual check is recommended before claiming "first open-source" in a pitch.
