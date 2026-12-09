# QNX Global Hackathon: what wins, and how "Lifeline" (NICU syringe pump on QNX 8 / RPi 4) would likely fare

Research date: 2026-12-09. qnx.devpost.com returned HTTP 403 to direct fetch, so the official rules were reconstructed from the press release, third-party listings, search snippets of the Devpost pages, and a participant's GitHub notes. Anything not confirmed by a primary source is labelled UNVERIFIED.

## 1. Rules, dates, prizes, criteria and judges

### Takeaway
The deadline is **15 Dec 2026, 2:00 PM ET** (00:30 IST on 16 Dec), not "around 16 Dec". That leaves about 6 days. The prizes are a $10K grand prize plus $4K/$2K per category. Four criteria are equally weighted, and judges **may score from the description and video alone**, so the <3-minute video and README matter as much as the code.

### Cited Findings
- QNX (a BlackBerry division) announced the hackathon on 2 Nov 2026. It is a six-week virtual event with $50,000 in prizes, entries close 15 Dec 2026, and winners are announced in February 2027. It is built on QNX SDP 8.0. Categories: Grand Prize; Best Robotics & Medical; Automotive & Mobility; Low-level Software; Developer Tooling & Host Tools; Open-Source Contribution & Ports; Best Codelab/Tutorial; Best use of QNX-specific Technologies; Community Choice. Grant Courville (SVP Products & Strategy) is quoted saying the aim is "production-grade technology from day one". — [Newswire press release](https://www.newswire.com/news/qnx-launches-global-developer-hackathon-with-50-000-in-prizes-to-accelerate)
- The press release describes QNX software as underpinning "safety-critical medical devices, robots, and more than 275 million cars". It says QNX Everywhere (free non-commercial licence, launched 2025) has had more than 30,000 licence downloads and reached more than 24,000 students. — [Newswire](https://www.newswire.com/news/qnx-launches-global-developer-hackathon-with-50-000-in-prizes-to-accelerate)
- **Prizes:** Grand $10,000 plus a "Code the Future" podcast episode and a coffee chat with the QNX CEO. Five category winners get $4,000 each plus a chat with a senior executive. Five runners-up get $2,000 each. Three honourable mentions get $1,000 each. Two bonus prizes (Best Codelab/Tutorial and Best Use of QNX-specific Technologies) pay $3,500 each. Community Choice is a feature plus swag, with no cash. One project can win **one overall prize + one bonus prize + Community Choice**. — [StartupGrantsIndia](https://www.startupgrantsindia.com/qnx-global-hackathon-2026); [participant notes, GitHub issue](https://github.com/JannetEkka/DSProjects/issues/87); [Internshala](https://internshala.com/competitions/qnx-global-hackathon-2026/)
- **Timeline:** submissions close 15 Dec 2026 at 2:00 PM ET. Judging and public voting run 15–29 Jan 2027, and winners are announced around 4 Feb 2027. — [StartupGrantsIndia](https://www.startupgrantsindia.com/qnx-global-hackathon-2026); [GitHub issue #87](https://github.com/JannetEkka/DSProjects/issues/87)
- **Judging:** Stage 1 is pass/fail on theme fit and use of the required SDK. Stage 2 scores four equally weighted criteria, with ties broken in this order: Technological Implementation, Design, **Potential Impact (including why a real-time foundation fits)**, and **Innovation & AI Creativity**. Judging "may use automated AI-driven analysis", and judges may score from the description and video alone. — [GitHub issue #87 (participant paraphrase of the rules; UNVERIFIED against the official text)](https://github.com/JannetEkka/DSProjects/issues/87). Search snippets of qnx.devpost.com confirm "Innovation and AI creativity". They also show the Technological Implementation prompt as "How well is the project built, and how effectively does it use QNX 8.0?" and say judges "are not required to test the Project". — [qnx.devpost.com via search snippet](https://qnx.devpost.com/). The press release instead names "quality of idea" as the fourth criterion, and StartupGrantsIndia says "Innovation and creativity". The Devpost wording, with "AI", appears to be the current one.
- **Submission requirements:** a public OSI-licensed repo on GitHub, GitLab or Bitbucket with everything needed to reproduce the project, plus build/run instructions giving the QNX version, target and toolchain. A public YouTube video **under 3 minutes showing the project running on its target**, with no copyrighted music. The description must name the files, functions or outputs that prove QNX use. Only work done during the period counts, or a significantly updated project with the update explained. QEMU is an acceptable target. — [GitHub issue #87](https://github.com/JannetEkka/DSProjects/issues/87); [StartupGrantsIndia](https://www.startupgrantsindia.com/qnx-global-hackathon-2026)
- **Judges** (from a search snippet of the qnx.devpost.com homepage):
  - Sheridan Ethier, VP Engineering Middleware
  - Patrick Murtha, Senior Director Product Management
  - Cris Sinnott, Senior Director Engineering, Open Source
  - Andy Gryc, Director Developer Ecosystem
  - Dongkai Guo, Director Software Development
  - John Dallas, Principal Academic Partnerships Manager

  Another snippet showed only Guo and Dallas, and the rules allow the panel to change. — [qnx.devpost.com (snippet)](https://qnx.devpost.com/). UNVERIFIED: the full list could not be read directly.
- **Licence caveat** (a participant's reading of the QNX licence v6): clause 4.6(i) bars publishing performance evaluations of the software without BlackBerry's written approval. Clause 4.2.6 bars most cloud use. — [GitHub issue #87](https://github.com/JannetEkka/DSProjects/issues/87). UNVERIFIED. The pattern is common in commercial RTOS EULAs, and many entrants publish timing numbers anyway.
- Support is mainly through the QNX Discord. Resources include qnx.github.io/codelabs, gitlab.com/qnx/projects, oss.qnx.com and learning.qnx.com. — [GitHub issue #87](https://github.com/JannetEkka/DSProjects/issues/87)

### Inferences
- The judges are product, engineering, open-source and developer-ecosystem leaders, not clinicians. They will reward correct, idiomatic and visible use of QNX primitives (message passing, resmgr, priorities, HAM, secpol, IFS) and a clear argument for why the system needs a real-time OS. Medical depth matters only as far as it makes the impact story believable.
- Because judges can score from the video and README alone, and an AI pre-screen may be used, the README needs an explicit "QNX feature → file/function" table and quantified results. The video has to show the real hardware and the failure-and-recovery moments in under 3 minutes.
- "Innovation & AI Creativity" is a quarter of the score. Lifeline's dose-interaction prediction should be framed explicitly as the AI component. Without AI, the project gives up points on that criterion.

### Gaps
- The official rules text, the FAQ, and any updates page could not be read because of the 403. Hardware-specific FAQs could not be confirmed, including Raspberry Pi 4 vs 5 support statements. 

## 2. Visibility of submissions, participant count, and competing ideas

### Takeaway
The Devpost gallery is not public until judging. GitHub shows **about 800+ registrants and about 850 public QNX repos created in the window**. The infusion-pump niche is **already crowded**: at least 10 public QNX 8 infusion/syringe-pump repos use nearly the same playbook as Lifeline. They combine a resource manager, kill-the-driver recovery, an occlusion detector and a watchdog.

### Cited Findings
- 748 registered by 8 Nov and 764 later that day. A GitHub search found 810 public QNX repos created 1 Nov–8 Dec and 849 by 9 Dec. Among them, keyword counts were: trace/priority-inversion/jitter tools 132 (largest group), drivers/resmgrs 102, "AI proposes, QNX supervisor enforces" 79, automotive 66, ports 63, codelabs 59, **medical 46**, robotics 39. — [GitHub issue #87](https://github.com/JannetEkka/DSProjects/issues/87) (participant's own count, UNVERIFIED)
- Public QNX 8 infusion/syringe-pump projects for this hackathon: Pulsekeeper, Dosewall, Sentinel-QNX, VitalGuard (two separate repos), SafeDose, DoseKeeper, PulseGuard/rythmguard, MedPulse-QNX, and TraceLens, which uses an infusion pump as a demo workload. — [search results: pulsekeeper](https://github.com/shineyrbl-byte/pulsekeeper), [dosewall](https://github.com/pswapnajit/dosewall), [sentinel-qnx](https://github.com/Vaishnavi0812-hub/sentinel-qnx), [vitalguard (sagarrana217)](https://github.com/sagarrana217/vitalguard), [vitalguard (hamaddin1)](https://github.com/hamaddin1/vitalguard), [SafeDose](https://github.com/bano1397/SafeDose), [dosekeeper](https://github.com/himanshu748/dosekeeper/pull/1), [rythmguard](https://github.com/Parithosh-Varma/rythmguard), [medpulse-qnx](https://github.com/zhoujie0420/medpulse-qnx), [TraceLens](https://github.com/sheikh2583/QNX-Global-Hackathon)
- **Pulsekeeper** was already submitted on 29 Nov in Robotics & Medical:
  - 1 kHz pulse-driven loop, a `/dev/pump` resmgr, and the sensor driver in a separate process. After `kill -9` the driver respawns in 2.4 ms with no dosing pause.
  - SCHED_SPORADIC budgets hold the worst-case tick at 8 ms during a runaway process, versus a 9.3 s freeze under FIFO.
  - A logistic occlusion detector alarms at 44 s versus about 7.5 min for a fixed threshold, with 2 false alarms in 51 simulated hours.
  - A polished 2:23 YouTube video and a thorough README with a QNX feature→file table.
  - **Limits:** QEMU only, simulated sensors, no HAM/secpol/custom IFS, no power-loss or reboot recovery, and a single infusion. — [Pulsekeeper repo](https://github.com/shineyrbl-byte/pulsekeeper)
- **VitalGuard (sagarrana217):**
  - Multi-process design (supervisor, RT controller, mechanism server, resmgr), a drug library with hard/soft limits, and dual-criteria occlusion detection (1.72 s at 25 mL/h).
  - Post-occlusion bolus back-off and air-in-line detection.
  - Controller-crash recovery about 30 ms with the dose count intact, 1 kHz jitter p99 ≤256 µs, and a 59/59 on-target self-test.
  - **Limits:** QEMU only. The RPi aarch64 build is "not yet run on real hardware". There is no NICU focus, power-loss resilience or multi-infusion. — [VitalGuard repo](https://github.com/sagarrana217/vitalguard)
- SafeDose explicitly says the sensor and pump are simulated and run only in QEMU. Dosewall reports missing 43% of deadlines on an idle QEMU target. — [search summary of repos](https://github.com/bano1397/SafeDose); [dosewall](https://github.com/pswapnajit/dosewall)

### Inferences
- **Brutal honesty:** "infusion pump on QNX with kill-the-driver recovery and smarter occlusion detection" is the obvious medical idea this round. Judges will see several of them. Lifeline's core pitch, minus its differentiators, will read as one of about 10 similar entries. Every competitor seen so far quotes impressive millisecond numbers.
- Lifeline's real differentiators against the visible field:
  1. **Real hardware (RPi 4 plus a physical syringe/stepper/pressure sensor).** Every competitor reviewed is QEMU-only.
  2. **Power-cut resilience with stateful fast reboot (custom IFS).** No competitor covers whole-system power loss.
  3. **Multi-infusion dose-interaction prediction.** All reviewed competitors are single-channel. This is also the natural "AI Creativity" hook.
  4. **HAM + secpol.** None of the reviewed competitors use them, which matters for the "Best use of QNX-specific tech" bonus.
  5. **NICU framing.** None of the reviewed competitors use it.
  6. **A live safety case with fault injection.**

  If these are not visibly demonstrated in the video, Lifeline loses its edge.
- Within Robotics & Medical, a medical entry also competes against robotics entries (39+ repos). The category prize ($4K) is a more realistic target than the grand prize.

### Gaps
- No access to the Devpost gallery, the Discord, or LinkedIn/Reddit/YouTube posts by other teams. I did not search LinkedIn or Reddit specifically. Private repos and late entries are invisible, so the true number of medical entries is likely higher.

## 3. Prior QNX-sponsored hackathons: what won

### Takeaway
At student hackathons, QNX judges rewarded **working, complete, end-to-end systems** on real Pi hardware. They valued the team pushing through integration pain, real-time OS features used effectively, documentation, and fun or polish. No prior QNX-prize winner found was a medical device.

### Cited Findings
- **cuHacking 6 (2026):**
  - Hardware track: QNXFighter, a game using the QNX Screen API with GPIO buttons on a Pi 4B, won for "technical skill and resilience in pivoting" and its craft. Plantr (sensor plus AI back end) was runner-up for completeness, including a commercialisation plan.
  - Software track: QNXtainer (build/deploy/run containers on a QNX target) won for an end-to-end complete system and detailed architecture docs. RPM (a remote process monitor) was runner-up for polish.
  - Judges were not named. — [QNX blog: cuHacking 6](https://qnx.software/en/blog/2026/qnx-at-cuhacking-6)
- **Hack the 6ix 2025:** Best Use of QNX went to Beats By Air, an I2C-motion-sensor air drum kit in C with multithreading and thread priorities. It was praised for handling complex build environments with little help and for "effective use of QNX real-time OS features". Other QNX-challenge prize winners: Fridge Mind (camera + Gemini), IntelliDrive (LLM rover), and 6ixenality. — [QNX blog: Hack the 6ix 2025](https://qnx.software/en/blog/2026/hack-the-6ix-2025)
- **CMU Hackberry Pi:** criteria were creativity/originality, "functionality (does it work?)", use of QNX Developer Desktop, **embedded market alignment**, and use of technical embedded concepts. Hardware was a Pi 5 with QNX 8.0. — [QNX devblog: CMU](https://devblog.qnx.com/cmu/)
- **First QNX Everywhere hackathon in India:** all teams used a Raspberry Pi 5 with QNX 8 and motors, servos and sensors. Some teams used microcontrollers to build a multi-zonal architecture. Team Agnisense (Anurag University) won. The blog says pre-trained teams showed more depth. No medical projects were mentioned. — [QNX blog: judging India hackathon](https://qnx.software/en/blog/2026/judging-the-first-qnx-everywhere-hackathon-in-india)

### Inferences
- Prior QNX winners were mostly "it really works on hardware" or "complete, well-documented dev tooling". Physical demos of real-time behaviour, such as Beats By Air, resonate. The QNX blogs repeatedly mention resilience and completeness. Fancy scope that does not work end-to-end is unlikely to win.
- Many winners also used LLMs or AI (Fridge Mind, IntelliDrive, Plantr), which matches the "AI Creativity" criterion.

### Gaps
- No public list of grand-prize-level QNX winners for a global, Devpost-scale event exists, because this is the first one. The judges at the student events were not named.

## 4. Patterns from Devpost/Hackster embedded contest winners; do medical devices win?

### Takeaway
I found no evidence of an infusion-pump project winning a grand prize at a major embedded-vendor contest. Medical hardware does win general and health hackathons. Across embedded contests, judges reward solid hardware *and* software together, working demos, and strong presentation and visuals.

### Cited Findings
- Medical device winners at general and health hackathons:
  - NHS Hack Day 2015 was won by an infusion-pump QR-code rate-setting tool prototyped on a Raspberry Pi. It drove a Pi app, not a real pump, because pumps are closed. — [Digital Health](https://digitalhealth.net/?p=39611)
  - The HackMIT 2026 grand prize went to an optical pill dissolution tester. — [RIT news](https://www.rit.edu/news/rit-student-wins-hackmit-low-cost-medicine-testing-device)
  - The YHack 2018 winner was an artificial pancreas design. — [WPI](https://www.wpi.edu/news/announcements/benjamin-logan-ward-wins-yhack-2018-hackathon-artificial-pancreas-design)
- Nordic "Make it Matter": judges singled out the winner for combining good hardware *and* software development. — [Hackster news](https://www.hackster.io/news/meet-the-winners-of-nordic-semiconductor-s-make-it-matter-contest-9289d00c04d4)
- Hackster Machine Builder: the write-up stresses that presentation and strong visuals matter as much as execution. — [Hackster news](https://www.hackster.io/news/the-art-and-science-of-building-a-machine-3ba43270ae88) (search-snippet summary; not read in full)
- Vendor contest judges are usually the sponsor's product, marketing and engineering staff (e.g. Infineon's contests). — [Hackster/Infineon](https://www.hackster.io/news/congratulations-to-the-winners-of-infineon-s-build-ai-for-the-iot-contest-1a103bcc9627) (snippet)

### Inferences
- Medical is a high-impact category that judges like for "Potential Impact". The winners, though, are usually distinguished by a tangible working prototype and a crisp story, not by medical ambition alone.

### Gaps
- I could not do a systematic count of medical vs non-medical grand-prize winners across Arm, NXP, Nordic, Zephyr and AWS IoT contests within the tool budget. Treat the claim that medical projects rarely win vendor RTOS contests as UNVERIFIED.

## 5. Sponsor messaging alignment (2025–2026)

### Takeaway
Medical safety-critical work aligns strongly with QNX's 2026 messaging. QNX is actively pushing "physical AI" plus safety in robotics and medical, so a medical project with an AI component sits directly on-message.

### Cited Findings
- On 20 Apr 2026, QNX and NVIDIA deepened their collaboration: QNX OS for Safety 8.0 on NVIDIA IGX Thor with the Halos safety stack. The targets are surgical robotics, medical imaging, AMRs and humanoids. — [AccessNewswire](https://www.accessnewswire.com/newsroom/en/electronics-and-engineering/qnx-and-nvidia-deepen-collaboration-to-advance-safety-critical-edge-ai-1158205)
- QNX Hypervisor 8.0 for Safety reached GA on 10 Mar 2026, framed around "physical AI". The search summary says a European healthcare company committed to deploy it. — [QNX press release](https://qnx.software/en/press-release/2026/qnx-hypervisor-8-0-for-safety-powers-the-industry-shift-toward-physical-ai-through-deterministic-safety-certified-virtualization) (snippet)
- The Kinova KIMA medical robotic arm is built on QNX. Kinova says QNX OS for Safety 8.0 is pre-certified for IEC 62304 Class C. — [Kinova blog](https://www.kinovarobotics.com/medical/resources/building-the-future-of-medical-robotics-together-how-kinova-kima-and-qnx-are-accelerating-medical-robotics-time-to-market) (vendor claim)
- QNX technology is said to be used by 9 of the top 10 medical device makers. — search summary of BlackBerry materials (UNVERIFIED; not traced to a primary page)
- The hackathon press release itself names "safety-critical medical devices" and mission-critical systems. — [Newswire](https://www.newswire.com/news/qnx-launches-global-developer-hackathon-with-50-000-in-prizes-to-accelerate)

### Inferences
- The alignment is good, but every medical entrant shares it, so alignment alone is not a differentiator. Referencing IEC 62304 and IEC 60601-2-24 (the infusion pump standard), plus a lightweight safety case such as GSN or a hazard table, would read as "production-grade thinking", which matches Courville's framing.

### Gaps
- There is no direct QNX statement on how they view hobbyist medical devices.

## 6. Risks: DIY medical devices, disclaimers, feasibility

### Takeaway
Every serious competitor carries a "not a medical device / simulation only" disclaimer, so Lifeline must too. The bigger risks are scope versus the 6 days left, and being lumped in with the crowded pump field.

### Cited Findings
- Competitors state "Simulation only. This is not a medical device" (Pulsekeeper), "Not a medical device… drug limits illustrative only" (VitalGuard), and "Engineering simulation, not a medical device" (SafeDose). — [Pulsekeeper](https://github.com/shineyrbl-byte/pulsekeeper); [VitalGuard](https://github.com/sagarrana217/vitalguard); [SafeDose](https://github.com/bano1397/SafeDose)
- Video rules forbid third-party trademarks and copyrighted music. The video must show the project on its target. — [GitHub issue #87](https://github.com/JannetEkka/DSProjects/issues/87)
- A possible licence restriction on publishing performance evaluations without approval (clause 4.6(i)) is reported by a participant. — [GitHub issue #87](https://github.com/JannetEkka/DSProjects/issues/87) (UNVERIFIED)

### Inferences
- **Competitiveness estimate** (judgement, not sourced):
  - Grand prize: about 1 winner from roughly 800+ registrants, realistically 150–400 valid submissions (UNVERIFIED guess). Even a top-decile entry has a low single-digit-percent chance at the grand prize.
  - A **Robotics & Medical** winner or runner-up is plausible if Lifeline delivers on real hardware with the power-cut reboot and multi-infusion AI clearly shown.
  - **Best use of QNX-specific tech** (HAM + secpol + custom IFS + resmgr + message passing) is a strong, separately winnable bonus, because most medical competitors skip HAM, secpol and IFS.
- **Main failure modes:**
  1. Overscoping with 6 days left and shipping half-working features. Judges and the prior QNX recaps heavily reward "does it work, end-to-end".
  2. RPi 4 hardware bring-up eating the remaining time. A QEMU fallback must exist because QEMU is allowed.
  3. A video that looks like the other ten pump entries.
  4. The NICU framing inviting clinical scrutiny. Use only conservative, cited neonatal numbers, and state that no clinical validation was done.
  5. Dose-interaction "prediction" making pharmacological claims. Frame it as rule- or model-based interaction screening on an illustrative drug library.
- Recommended emphasis order for the video:
  1. Physical pump on the Pi.
  2. Power yank, then reboot to resumed infusion with time and volume shown.
  3. `kill -9` and HAM restart.
  4. Occlusion detection versus a threshold, as a chart.
  5. Multi-infusion interaction alert (the AI).
  6. secpol denying a rogue process.
  7. Why QNX: the latency numbers.

### Gaps
- No public judge commentary exists on medical or DIY projects for this event. I could not check whether QNX has an official stance on medical disclaimers or require one in the rules.
