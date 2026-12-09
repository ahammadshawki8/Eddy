# Lifeline: Hardware and QNX Feasibility (two-channel syringe pump, QNX 8.0 on Raspberry Pi 4 B, ~6,000 BDT)

Research date: 2026-12-09. About 25 search and fetch calls. Numbers marked **[UNVERIFIED]** are engineering estimates or recollections that were not confirmed by a source in this session. Numbers marked **[CALC]** are my own calculations, with the working shown.

---

## Q1. QNX 8.0 on Raspberry Pi 4: what the free licence and image include, and their limits

### Takeaway
QNX 8.0 on the Pi 4 is a supported, documented path. The free non-commercial QNX Everywhere licence explicitly allows hobby, academic and demo prototypes. It provides a prebuilt quick-start image (QSTI), a GPIO resource manager (`rpi_gpio`, with hardware PWM, I2C and SPI), Python bindings, SSH, an open-source custom-image build (so mkifs works), and HAM is still documented in 8.0. Not confirmed in this session: Wi-Fi status, whether `secpol` or `SCHED_SPORADIC` are excluded from the free licence, and whether any medical-specific clauses apply.

### Cited Findings
- **Licence scope:** the free non-commercial licence covers learning and academic or classroom projects, hobby and maker projects "provided they don't become commercial products or enter production use", and building "a product or prototype to demonstrate to current or potential customers". Production use or distribution needs a separate licence. The page says "certain portions" of the portfolio are commercial-only but does not list them. QNX OS for Safety and Hypervisor for Safety are named as commercial. - [QNX Developer License Options](https://qnx.software/en/developers/get-started/qnx-everywhere/licensing)
- Do not deploy commercial and non-commercial licences to the same user account. For edge cases, contact licensing@qnx.com. - [QNX licensing](https://qnx.software/en/developers/get-started/qnx-everywhere/licensing); [Get QNX](https://qnx.com/getqnx)
- **Pi 4 image:** installed as package `com.qnx.qnx800.quickstart.rpi4` from the QNX Software Center after installing SDP 8.0. The latest Pi 4 QSTI was upgraded to SDP 8.0.3 and enables qconn by default. An open-source custom-image build lives on GitLab (`custom-target-image-builds/raspberry-pi-4-qnx-8.0`). - [QNX Everywhere release notes / search summary](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.qnxeverywhere/topic/rel_notes.html); [DevBlog: refreshed quick start, custom image builds](https://devblog.qnx.com/refreshed-quick-start-custom-image-builds-and-more-samples); [GitLab QSTI](https://gitlab.com/qnx/quick-start-images/raspberry-pi-qnx-8.0-quick-start-image)
- **QSTI hardware requirements:** Raspberry Pi 4 or 5 "with 8GB of RAM or more", a microSD card of at least 32 GB, and a USB keyboard (Bluetooth keyboards are not supported). The samples include OpenGL ES 2 (gles2-gears) and Vulkan (vkcubepp), so the GPU and display stack works for demos. - [QSTI for Raspberry Pi guide](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/intro.html)
  - Conflict: the "QNX OS on the Raspberry Pi" page says RAM "depends on the model you chose: 2GB, 4GB, or 8GB" and shows 4032 MB in its example. That suggests 4 GB boards boot, but the official requirement says 8 GB. - [QNX OS on the Raspberry Pi](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/qnxos_on_rpi.html)
- **GPIO:** the `rpi_gpio` resource manager memory-maps the 40-pin header. It registers `/dev/gpio` with one file per GPIO 0–27 plus a `msg` file for binary messages, which avoids text parsing. "Only this one process accesses the registers" so clients don't interfere with each other. Shell `echo`/`cat` works. - [QNX OS on the Raspberry Pi](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/qnxos_on_rpi.html)
- **Python:** `import rpi_gpio as GPIO`, an RPi.GPIO-like API. **Hardware PWM** is supported, unlike Linux RPi.GPIO. GPIO12 and GPIO18 share PWM channel 1, and GPIO13 and GPIO19 share channel 2. MS mode is the default. I2C uses SDA GPIO2 and SCL GPIO3 via `smbus` and `/dev/i2c1`, as root. Only SPI0 is exposed (CE0/CE1, GPIO 7–11). SPI clock = 500 MHz / clkdiv, with a maximum of 256 bytes per transfer. The required resource managers are `rpi_gpio`, `i2c-bcm2711` and `spi-bcm2711`. - [GPIO and Python on QNX](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.interfacing/topic/rpi/rpi_GPIO_python_qnx.html); [QNX rpi_gpio APIs](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.interfacing/topic/rpi/rpi_GPIO-apis.html)
- Differences from the Linux API: `setup()` takes no channel lists, `cleanup()` only closes the resource-manager fd, and `event_detected()` has no bouncetime. - [QNX rpi_gpio APIs](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.interfacing/topic/rpi/rpi_GPIO-apis.html)
- **Official BSP 8.0 for Pi 4 (BCM2711)** drivers: `devc-serminiuart`, `devc-serpl011` (UARTs), `devs-genet.so` (Ethernet), `devu-hcd-bcm2711-xhci.so` (USB), `i2c-bcm2711`, `spi-bcm2711`, `io-gpio`, `gpio-bcm2711`, `mbox-bcm2711`. **Wi-Fi is not listed** on the BSP utilities page. - [BSP 8.0 RPi4 utilities](https://www.qnx.com/developers/docs/BSP8.0/com.qnx.doc.bsp_raspberrypi.bcm2711.rpi4_8.0/topic/bsp_utilities.html)
- **Known issue QNXE-421:** adding overclock settings (`over_voltage`, `arm_freq`, `gpu_freq`) to `config.txt` breaks GPIO serial connections. - [QNX Everywhere release notes (search summary)](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.qnxeverywhere/topic/rel_notes.html)
- **HAM is still in 8.0:** it has 8.0 documentation (High Availability Framework guide, `ham` utility, HAM API). SDP 8.0.1 removed only the deprecated `ham_action_control()`, `ham_condition_control()` and `ham_entity_control()` functions and added `ham_action_fail_remove()`. - [HAM in 8.0 sys arch](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.sys_arch/topic/ham_HAM.html); [ham utility](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/h/ham.html); [8.0.1 Documentation Update](https://support.qnx.com/developers/docs/relnotes8.0/com.qnx.doc.release_notes/topic/8.0.1_prod_release_notes/8.0.1_doc_rn.html)
- A community thread has a sample GPIO-interrupt resource manager for the RPi4 BSP. - [QNX community forum](https://community.qnx.com/sf/go/projects.core_os/discussion.newcode.topc28030)
- Raspberry Pi 5 support for `rpi-gpio` was added via merge request, with RPi4/RPi5 auto-detection. - [GitLab rpi-gpio MR 3](https://gitlab.com/qnx/projects/rpi-gpio/-/merge_requests/3/commits)

### Inferences
- The licence fits a student or hackathon prototype that is demoed and not sold or deployed clinically. Lifeline must be presented as a non-clinical demonstrator.
- mkifs and custom IFS: the published custom-image build system means SDP host tools (mkifs) are usable with the free licence for building a Pi 4 image. This is strong circumstantial evidence, but I found no explicit licence text.
- HAM is available in the 8.0 OS docs. Whether the free SDP package actually ships the `ham` binary was not confirmed: check `ls $QNX_TARGET/aarch64le/usr/sbin/ham` after install.
- Hardware PWM on GPIO12/13/18/19 can generate A4988 STEP pulses at a fixed frequency. However, a step count is needed for dosing, so a high-priority timer thread toggling STEP (at 1–1,300 Hz, see Q4) is simpler and enough.
- Use Ethernet (`devs-genet.so`) for any dashboard. Do not plan on Wi-Fi.

### Gaps
- **Wi-Fi** on Pi 4 under QNX 8 is neither in the BSP driver list nor confirmed elsewhere in this session. Treat it as unsupported until tested.
- **secpol** and **SCHED_SPORADIC**: no source checked in this session confirms they are present in, or excluded from, the free licence. My recollection is that both are standard QNX 8.0 OS features (`secpolgenerate` and the security policy tools; `SCHED_SPORADIC` in `sched_setscheduler`) **[UNVERIFIED]**.
- The 8.0 Component Discontinuation notice was not read.
- I found no web server or VS Code extension details in the pages fetched. The QNX Toolkit for VS Code is advertised for QNX Everywhere **[UNVERIFIED]**.
- I found no 2024–2026 Reddit or forum reports on Pi 4 USB or GPU problems.

---

## Q2. GPIO bit-bang timing on QNX on the Pi 4, and clocking the HX710B

### Takeaway
The HX710B needs 25–27 PD_SCK pulses per reading, and each high phase must stay well under 50–60 µs, or the chip powers down and corrupts the frame. This is easily met with direct register writes from a top-priority QNX thread that briefly masks interrupts, and plausibly met via `rpi_gpio` messages. No published QNX-on-Pi toggle or jitter benchmarks exist, so this must be measured with a scope or logic analyser in week 1. The Linux/HX711 "garbage readings" problem is documented and caused by exactly this pulse-stretching.

### Cited Findings
- **HX710B power-down:** "When PD_SCK pin changes from low to high and stays at high for longer than 60µs, HX710 enters power down mode". When PD_SCK goes low, the chip resets to normal operation. - [HX710B datasheet (components101 copy)](https://components101.com/sites/default/files/component_datasheet/hx710b_datasheet.pdf); [hubtronics copy](https://hubtronics.in/docs/HX710B.pdf)
- **Pulse count to mode:** 25 pulses = differential input at 10 Hz. 26 pulses = DVDD–AVDD measurement at 40 Hz (HX710B). 27 pulses = differential input at 40 Hz. Keep between 25 and 27 per conversion. After reset or power-down the default is differential input at 10 Hz. Some third-party listings say 10/80 SPS, which appears to be confused with the HX711. - [HX710B datasheet](https://components101.com/sites/default/files/component_datasheet/hx710b_datasheet.pdf)
- **Linux on Pi:** library authors report invalid data because "pd_sck is high for 60 micro seconds or longer". Linux "is not a realtime operating system", and one library's Linux example "does not work reliably due to timing issues". A busy-wait loop "seems to have eliminated all or almost all of the garbage readings". - [gandalf15/HX711](https://github.com/gandalf15/HX711); [google/periph #439](https://github.com/google/periph/issues/439); [endail/hx711](https://github.com/endail/hx711)
- **Too fast is also a problem:** RobTillaart's library added delays because the default shift-in was too fast for the HX711 on fast MCUs (about 50–55 µs extra per read). - [RobTillaart/HX711](https://github.com/RobTillaart/HX711)
- **QNX register access:** in 8.0, `mmap_device_io()` is a backward-compatibility wrapper, and `mmap()` is recommended. - [mmap_device_io (8.0)](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/m/mmap_device_io.html). On ARM, memory-mapped I/O doesn't need privileged mode; I/O privilege is mainly needed to mask interrupts (forum answer, not official). - [QNX forum](https://community.qnx.com/sf/go/projects.core_os/discussion.newcode.topc21771)
- **Reference only:** QNX on i.MX6 toggled a GPIO at about 1.6 MHz full cycle (not a Pi). Linux mmap on a BeagleBone reached about 2.78 MHz. - [NXP community](https://community.nxp.com/t5/i-MX-Processors/imx6-How-to-make-GPIO-toggle-faster/m-p/309322); [BeagleBoard forum](https://forum.beagleboard.org/t/gpio-mmap-toggle-speed-explanation/20794)
- **Single-writer design:** the `rpi_gpio` resource manager is meant to be the only process touching the GPIO registers. - [QNX OS on the Raspberry Pi](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/qnxos_on_rpi.html)

### Inferences
- **Timing budget [CALC]:** one 25-pulse frame at a 1 µs high / 1 µs low clock is about 50 µs of bit-banging. At 10 Hz that is 0.05% CPU, so throughput is irrelevant. Only the *worst-case* high-phase stretch matters: it must stay under 50 µs.
- **Option A, recommended:** `mmap()` the BCM2711 GPIO block (peripheral base `0xFE200000` on Pi 4 **[UNVERIFIED address]**) and write the atomic GPSET0/GPCLR0 registers. Each write takes tens of ns. Wrap each *high phase* in `InterruptLock()`/`InterruptUnlock()` (needs I/O privilege, via `ThreadCtl(_NTO_TCTL_IO)` / procmgr ability) so that no ISR can stretch it. Run the thread at `SCHED_FIFO` priority about 250. Because GPSET/GPCLR are write-only atomic registers, this does not race `rpi_gpio` provided the pin direction (GPFSEL) is set once at start-up via `rpi_gpio`. This bypasses the "single process" design, so document it.
- **Option B:** use `rpi_gpio` `msg` writes. Each set/clear is a QNX message pass, likely a few µs on the Cortex-A72 **[UNVERIFIED]**. That is below 50 µs in the typical case, but the high phase is not protected from preemption. Acceptable only with validation and retry logic.
- **Frame validation (both options):** check that DOUT went low (ready) before clocking. Read 24 bits, reject the code 0x7FFFFF/0x800000 (saturation), and reject any frame whose measured high-phase duration (from `ClockCycles()` stamps) exceeded about 40 µs. Median-of-3 filter.
- **Fallback:** the Arduino (already in the design as watchdog) bit-bangs both HX710Bs and streams timestamped frames over UART to `devc-serpl011`. This makes timing trivial. The trade-off is that QNX is then no longer the sensor's real-time owner, which weakens the "QNX does hard real-time" story. A second fallback is the known HX711 trick of using the SPI peripheral as clock generator; the 8-bit framing has to be worked around because 32 clocks exceed the 27-pulse limit **[UNVERIFIED workaround]**.
- **QNX vs Linux:** the Linux corruption is caused by scheduler preemption during the high phase. On QNX, with interrupt masking for under 2 µs per bit, it is structurally avoidable. That is a legitimate demo point ("same sensor, Linux corrupts, QNX doesn't"), but only once it has been measured.

### Gaps
- I found no published toggle-rate, latency or jitter numbers for QNX 8 on a Pi 4, either via `rpi_gpio` or via mmap. This must be measured.
- The maximum PD_SCK high time (T3) for normal bit reads was not seen in the HX710B copies fetched. The HX711 datasheet gives 50 µs max **[UNVERIFIED for HX710B]**.

---

## Q3. Does the MPS20N0040D + HX710B work for an IV line, and can it detect occlusion at 1 mL/h?

### Takeaway
It can work only with an **air column (or isolation dome) between liquid and sensor**: it is a gauge air-pressure die. At 1 mL/h, an occluded 50 mL syringe line raises pressure only about 3–4 mmHg per minute **[CALC]**. A fixed 300 mmHg threshold would therefore take more than an hour, but a *rate-of-rise* detector at 10 Hz could flag occlusion within about 2–5 minutes. Before relying on it, verify the critical unknown: whether the HX710B's fixed gain of 128 saturates before the sensor's 40 kPa full scale.

### Cited Findings
- **Bangladeshi listings:** the BDTronics HX710B module is described as an "air pressure sensor / barometer 0–40 kPa". ElectronicsBD lists the bare MPS20N0040D-D as a "sphygmomanometer pressure sensor 0–40 kPa". - [BDTronics HX710B](https://www.bdtronics.com/hx710b-air-pressure-sensor-barometer-0-40kpa.html); [ElectronicsBD MPS20N0040D](https://electronics.com.bd/components-price-in-Bangladesh/mps20n0040d-d-sphygmomanometer-pressure-sensor-0-40kpa-dip-6-for-arduino)
- **HX710B rates:** 10 Hz (25 pulses) or 40 Hz (27 pulses) differential. - [HX710B datasheet](https://components101.com/sites/default/files/component_datasheet/hx710b_datasheet.pdf)
- **Compliance in syringe pump systems:** the syringe is "the main source of mechanical compliance", and occlusion alarms can be delayed by up to about 117 min. - [Biomed Tech review (de Gruyter)](https://www.degruyterbrill.com/document/doi/10.1515/bmt-2014-0148/html?lang=en)
- **Measured alarm delay:** at 2 mL/h with a 50 mL syringe and a 560 cm line, the occlusion alarm was delayed by about 69.8 ± 4.0 min. - [Springer Medicine 2023 study](https://www.springermedicine.com/effects-of-infusion-tubing-line-lengths-and-syringe-sizes-on-inf/23930070)
- **Start-up delay:** at 0.5 mL/h, the zero-delivery (start-up) time was about 29.7 min for a 50 mL syringe versus about 5.5 min for 10 mL, roughly inversely proportional to rate. - [Springer, Can J Anaesth](https://link.springer.com/content/pdf/10.1007/BF03024878.pdf)
- BD recommends the smallest compatible syringe for low-rate infusions because of start-up delay with 50 mL syringes. - [BD Plastipak pump compatibility](https://www.bd.com/documents/international/brochures/syringes-and-needles/MDS_BD-Plastipak-infusion-pump-compatibility_BR_EN_EU.pdf)
- Commercial pumps detect occlusion by plunger force, translated to pressure via a syringe-size-dependent factor. - [US5242408A](https://patents.google.com/patent/US5242408)

### Inferences and calculations
- **Range [CALC]:** 40 kPa × 7.50 mmHg/kPa = 300 mmHg. That covers typical syringe-pump occlusion settings (commonly about 50–900 mmHg **[UNVERIFIED]**), but not the high settings.
- **Saturation risk [UNVERIFIED, must test]:** at gain 128 with about 5 V AVDD, the HX71x differential input range is about ±0.5·AVDD/128 ≈ ±19.5 mV. MPS20N0040D full-scale span is often quoted as about 50–100 mV at 5 V excitation **[UNVERIFIED]**. If both hold, the ADC clips at roughly 8–16 kPa (60–120 mmHg), well below 300 mmHg. Test: apply a known head (e.g. a 1 m water column = 73.6 mmHg) or a BP-cuff bulb plus a reference gauge, and check for raw-code clipping. Fixes: lower the bridge excitation, or swap to an HX711 (gain 64 on channel A) or an ADS1115 with an analogue-output sensor (e.g. XGZP6847-class **[UNVERIFIED availability]**).
- **Resolution:** raw ADC noise is not the limit. HX711-class input noise is about 50 nV rms at 10 Hz **[UNVERIFIED for HX710B]**, which is about 0.001–0.002 of a mmHg at a 2 mV/kPa sensitivity. Practical limits come from bridge temperature drift, offset and hydrostatic height. A realistic usable resolution is about 0.5–1 mmHg **[estimate]**.
- **Hydrostatic offset [CALC]:** 1 cm H₂O = 98 Pa = 0.74 mmHg. Moving the sensor 10 cm in height shifts the reading by about 7 mmHg. Mount the T-connector and sensor rigidly and zero at start.
- **Liquid isolation:** the die and gel are for dry, non-corrosive gas, so water or saline on the die risks corrosion and bond damage. Use a vertical air-filled stub of tubing from the T to the sensor. **Air compression [CALC]:** at 300 mmHg (40 kPa) gauge, Boyle's law gives V2/V1 = 101.3/(101.3+40) = 0.717. Liquid therefore rises about 28% up the air stub: with a 10 cm stub, about 2.8 cm. Keep the stub at least 10 cm, sensor above the line, and re-prime between tests.
- **Compliance added by the air stub [CALC]:** for a 1.5 mm ID tube 10 cm long, V = π(0.075 cm)²×10 cm ≈ 0.18 mL. Isothermal compliance ≈ V/P_atm = 0.18 mL / 760 mmHg ≈ 0.23 µL/mmHg. That is small versus the syringe (below).
- **Occlusion pressure rise rate [CALC]:** back-calculated from the 2023 study, 2 mL/h × 69.8 min = 2.33 mL delivered into the compliant system before the alarm. If the alarm threshold was about 300–500 mmHg **[UNVERIFIED; the study's threshold was not seen]**, the system compliance C ≈ 2.33 mL / 300–500 mmHg ≈ **4.7–7.8 µL/mmHg** (this includes 560 cm of tubing and mechanical slack).
  - At 1 mL/h = 16.7 µL/min: dP/dt = 16.7 / (4.7–7.8) ≈ **2.1–3.5 mmHg/min**.
  - Time to a +300 mmHg threshold ≈ 85–140 min. Time to a +50 mmHg rise ≈ 14–24 min.
  - **Slope detector:** with 10 Hz samples and about 1 mmHg noise, a linear fit over a 2-minute window (1,200 samples) gives a slope standard error of roughly σ/(√N · T/√12) ≈ 1/(34.6 × 34.6 s) ≈ 0.0008 mmHg/s ≈ 0.05 mmHg/min. A sustained 2–3.5 mmHg/min rise is therefore detectable statistically in about 2 minutes (about 4–7 mmHg absolute rise). In practice, false positives from movement and temperature will force longer windows, so expect **detection in about 3–10 minutes [estimate]**. That is far faster than the 60–117 min fixed-threshold delays reported in the literature. With shorter lines (about 150 cm), compliance drops and the rise is faster.
- **Sample rate:** 10 Hz is sufficient. 40 Hz only helps for spike or bolus detection. Use 10 Hz for lower noise.
- A force sensor under the plunger (a load cell with HX711, as commercial pumps do) is a more robust alternative and avoids liquid contact entirely.

### Gaps
- No primary MPS20N0040D datasheet was retrieved. Its span, overpressure and media ratings are unverified.
- The 2023 study's alarm threshold, and direct compliance values (µL/mmHg) for 50 mL syringes, were not retrieved.
- No published study validates the MPS20N0040D for in-line liquid IV pressure.

---

## Q4. Mechanics: force, torque, smoothness and accuracy

### Takeaway
Pushing a 50 mL plunger against 300 mmHg needs about 35–60 N in total **[CALC + UNVERIFIED friction]**. A dry M8 rod with a steel nut and no thrust bearing converts that to about 6–12 N·cm. The 14 N·cm 17HS4023 is therefore **marginal (about 1.2–2× margin)**, and a 40–45 N·cm 17HS4401 (about 1,080 BDT) is the safer choice. Resolution is excellent (about 0.26 µL per microstep), but ±5% accuracy depends on per-syringe gravimetric calibration. Commercial ±2% is not a realistic target.

### Cited Findings
- **Wijnen et al. 2014 (open-source syringe pump library):** NEMA17 version accuracy ±5%, NEMA11 ±1%, precision about 3% CV or better (from the search snippet; the full text was blocked with HTTP 403). - [Academia.edu record](https://www.academia.edu/8369549/Open-Source_Syringe_Pump_Library)
- **Poseidon (Booeshaghi 2019):** measured carriage maximum speed deviated from set speed by about 5.5% (±1.5% s.d., n = 52). Finer microstepping gives smoother low-rate flow. - [Poseidon supplementary (core.ac.uk)](https://core.ac.uk/download/227196464.pdf); [bioRxiv preprint](https://www.biorxiv.org/content/biorxiv/early/2019/01/17/521096.full.pdf)
- **Plunger force:** ISO 7886-1 Annex E measures break-loose and glide force at 100 mm/min. - [ZwickRoell ISO 7886-1](https://www.zwickroell.com/industries/medicalpharmaceutical/therapy-systems/plunger-glide-force-iso-7886-1/). A patent example reports average break-loose forces of about 5–8 N (syringe volume not specified). - [USPTO 11857771](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/11857771). A PDA study measured Terumo 50 mL plunger forces rising with storage and reuse (values not in snippet). - [PDA J Pharm Sci Tech](https://journal.pda.org/node/3019)
- **17HS4023:** 23 mm body, 1.0 A, 14 N·cm. - [BDTronics listing](https://bdtronics.com/nema-17-17hs4023-stepper-motor-22mm-for-3d-printer-extruder.html). The 17HS4401 is rated 0.45 N·m. - [Othoba listing](https://othoba.com/045nm-nema17-nema-17-17hs4401-dc-12v-13a-045nm-18-degree-4-lead-cables-42bygh-l40mm-stepper-motor-for-cnc-machine-3d-printer-nema-17-stepper-motor-udvabony-bd-474803)

### Calculations [CALC]
**Pressure force on plunger**
- ID 29.0 mm: A = π(14.5 mm)² = 660.5 mm². ID 26.6 mm: A = 555.7 mm².
- At 40 kPa (300 mmHg): F = 0.040 N/mm² × 660.5 mm² = **26.4 N** (29 mm ID), or 22.2 N (26.6 mm ID).
- Plus plunger friction. The task brief assumes 10–30 N **[UNVERIFIED for 50 mL; the patent suggests a 5–8 N break-loose for some barrels]**.
- **Design load: 35–60 N.** To reach 600 mmHg occlusion tests: 52.8 N + friction, about 65–85 N.

**M8×1.25 power-screw torque (dry steel on steel or brass)**
- Pitch diameter d_m ≈ 7.19 mm. Lead l = 1.25 mm. 60° thread, so μ' = μ/cos30°.
- With μ = 0.20 **[UNVERIFIED textbook value; lubricated about 0.10–0.15]**, μ' = 0.231.
- Formula: T = F·(d_m/2)·(l + π·μ'·d_m)/(π·d_m − μ'·l) = F × 3.595 × (1.25 + 5.22)/(22.59 − 0.29) = F × 3.595 × 0.290 = **F × 1.04 mm**.
  - F = 35 N: 3.6 N·cm. F = 60 N: 6.2 N·cm. F = 85 N: 8.9 N·cm.
- Screw efficiency η = F·l/(2πT) = 1.25/(2π × 1.04) ≈ **19%**.
- Lead angle = atan(1.25/22.59) = 3.2°, which is below the friction angle of atan(0.231) = 13°. The screw is therefore **self-locking**: disabling the A4988 (watchdog cut) will not let line pressure back-drive the plunger. This is a safety plus.
- **Collar/thrust friction** if the rod end bears on a printed face with no bearing: T_c = F·μ_c·r_c ≈ F × 0.2 × 5 mm = F × 1.0 mm, adding another 3.5–6 N·cm. **Total without a thrust bearing: about 7–12 N·cm at 35–60 N.** With a 608 or 8 mm thrust bearing, this drops to about 4–6.5 N·cm.
- **Available torque:** 14 N·cm is holding torque at 1 A. The A4988 must be set to about 1 A (Vref ≈ 8·I·Rs; Rs depends on the board, 0.05–0.1 Ω **[UNVERIFIED]**, so Vref ≈ 0.4–0.8 V). Because speed is near zero, pull-out torque ≈ holding torque.
  - Margin ≈ 14/12 ≈ 1.2× (worst case) to 14/4 ≈ 3.5× (with a bearing and lubrication). **Verdict: works with a thrust bearing and grease. Marginal for dry operation or high-pressure occlusion tests. Upgrade path: 17HS4401 (about 40–45 N·cm).**
- **Microstep load error:** a static load shifts the rotor by θ_e = asin(T_load/T_hold). At 50% load that is 30° electrical, or 1/3 of a full step (0.6° mechanical, or 1.25 mm/600 ≈ 2 µm of plunger travel), equivalent to about 1.4 µL. This is negligible as a volume error, but it is a small *bolus* when an occlusion releases.

**Resolution and smoothness**
- Microsteps per revolution = 200 × 16 = 3,200, so travel per microstep = 1.25/3,200 = **0.39 µm**.
- Volume per microstep = 660.5 mm² × 0.000391 mm = 0.258 mm³ = **0.258 µL** (29 mm ID). For 26.6 mm ID it is 0.217 µL.
- At 1 mL/h = 0.278 µL/s, that is **about 1.08 microsteps/s** (0.93 s between steps). Plunger speed = 1000 mm³/h / 660.5 mm² = **1.51 mm/h** (0.42 µm/s).
- A4988 microstep current tables are non-ideal, so individual microsteps are uneven **[general stepper behaviour, UNVERIFIED magnitude]**. The error averages out over one electrical cycle: 4 full steps = 64 microsteps = 16.5 µL, about 59 s at 1 mL/h. **Short-term (under 1 min) flow ripple can be tens of percent, but flow averaged over 1 minute or more is smooth.** Stick-slip of the plunger at 0.42 µm/s, plus compliance, will dominate the short-term flow pattern anyway.
- Maximum rate for priming: at, say, 2,000 microsteps/s, 0.516 mL/s ≈ 1,860 mL/h. That is easily achievable, so there is no speed problem.

**Accuracy budget [estimate]**
- Syringe ID uncertainty: 26.6 vs 29 mm is a 19% area difference, so **per-brand calibration is mandatory**. After gravimetric calibration (weigh output on a 0.01 g scale over 1 h), the residual depends on rod lead error. Rolled threaded rod is not a precision lead screw (lead error unknown, possibly about 0.1% to over 0.5% **[UNVERIFIED]**), which is calibrated out if consistent.
- Other contributors: compliance (start-up delay of tens of minutes at 1 mL/h, see Q3), and rod wobble or misalignment (rigid couplers transmit motor-shaft runout; use a flexible or "jaw" coupler or a floating nut).
- **Expected: ±5% over a 1-hour average after calibration**, which matches Wijnen's NEMA17 figure and Poseidon's 5.5%. Commercial ±2% is not credible without a precision lead screw, anti-backlash nut and validated syringe library.

### Gaps
- No measured 50 mL plunger glide force (N) was retrieved. The 10–30 N assumption is unverified, so measure it with a luggage or kitchen scale pushing the plunger.
- No M8 threaded-rod lead-accuracy data was found.

---

## Q5. Bangladeshi prices and the ~6,000 BDT budget

### Takeaway
The core electronics (2 steppers, 2 drivers, 2 pressure modules, DFPlayer) cost about **3,260–3,700 BDT** at listed prices. Adding the Arduino, couplers, rod, gear motors, syringes and lines, battery/PSU, about 150 g of printing and one rental day brings a lean build to about **7,000–7,500 BDT** **[partly UNVERIFIED]**. 6,000 BDT is only realistic if the Pi, the Arduino, a 12 V PSU and the battery are already owned. The Pi 4 itself is excluded.

### Cited Findings (listed prices; dates of indexing unknown)
| Item | Price (BDT) | Source |
|---|---|---|
| NEMA17 17HS4023 (14 N·cm, 1 A) | 717 sale (831 regular) | [BDTronics](https://bdtronics.com/nema-17-17hs4023-stepper-motor-22mm-for-3d-printer-extruder.html) |
| NEMA17 17HS4401 (upgrade) | 1,080 | [ElectronicsBD](https://electronics.com.bd/3d-printer-components/nema-17hs4401-bipolar-stepper-motor) |
| NEMA17 17HS4401 0.45 N·m | 1,436 | [Othoba](https://othoba.com/045nm-nema17-nema-17-17hs4401-dc-12v-13a-045nm-18-degree-4-lead-cables-42bygh-l40mm-stepper-motor-for-cnc-machine-3d-printer-nema-17-stepper-motor-udvabony-bd-474803) |
| A4988 driver | 140.06 | [TechShopBD](https://techshopbd.com/detail/3641/A4988_Stepper_Motor_Driver_techshop_bangladesh) |
| A4988 driver | 186 | [BDTronics](https://www.bdtronics.com/a4988-stepper-motor-driver-module-for-pololu-reprap-3d-printer-stepstick.html) |
| CNC shield + 4× A4988 | 895 (BDTronics) / 699 (ElectronicsBD) | [BDTronics](https://bdtronics.com/a4988-driver-cnc-shield-expansion-board-v3-engraver-3d-printer.html); [ElectronicsBD](https://electronics.com.bd/3d-printer-components/cnc-shield-board-4pcs-a4988-stepper-motor-driver-for-arduino-3d-printer) |
| HX710B + 0–40 kPa sensor module | 650 special (850 regular) | [BDTronics](https://www.bdtronics.com/hx710b-air-pressure-sensor-barometer-0-40kpa.html) |
| MPS20N0040D-D bare sensor | 699 | [ElectronicsBD](https://electronics.com.bd/components-price-in-Bangladesh/mps20n0040d-d-sphygmomanometer-pressure-sensor-0-40kpa-dip-6-for-arduino) |
| DFPlayer Mini | 249 / 350 (MP3-TF-16P) / 450 | [ElectronicsBD](https://electronics.com.bd/microcontroller/dfplayer-mini-mp3-player-module); [BDTronics](https://www.bdtronics.com/mp3-tf-16p-mp3-sd-card-module-serial-port-audio-player-for-arduino.html); [Othoba](https://othoba.com/dfplayer-mini-mp3-player-module-mp3-music-player-for-arduino-microcontrollers-black-robotronicsbd-970783) |

RoboticsBD was not accessed. No CAPTCHAs were attempted.

### Budget estimate [CALC; items without a source are UNVERIFIED estimates]
| Line | Qty | BDT |
|---|---|---|
| 17HS4023 | 2 × 717 | 1,434 (sourced) |
| A4988 | 2 × 140 | 280 (sourced) |
| HX710B sensor module | 2 × 650 | 1,300 (sourced) |
| DFPlayer Mini | 1 | 249 (sourced) |
| Small speaker 8 Ω | 1 | ~100 [UNVERIFIED] |
| Arduino Nano clone | 1 | ~450 [UNVERIFIED] |
| Couplers 5→8 mm | 2 | ~240 [UNVERIFIED] |
| M8 rod (1 m) + nuts + 608 bearings | - | ~250 [UNVERIFIED] |
| Gear motors (N20/TT) for cams | 2 | ~400 [UNVERIFIED] |
| 50 mL Luer-lock syringes ×4, extension lines, 3-way/T connectors | - | ~400 [UNVERIFIED] |
| 18650 cells + BMS/UPS board, or 12 V adaptor | - | ~800 [UNVERIFIED] |
| 3D printing (2 carriages + mounts + cams), ~150 g × 6 BDT/g | - | 900 |
| **Subtotal, parts** | | **~6,800** |
| Commercial pump rental (comparison), 1 day | 1 × 600 | 600 |
| **Total** | | **~7,400** |

Swapping to 17HS4401 motors adds 2 × (1,080 − 717) = +726. Printing 300 g instead of 150 g adds +900.

### Inferences
- Savings to hit 6,000: an Arduino already owned (−450), a battery or adaptor already owned (−800), printing kept to ≤120 g, and the rental skipped or shared. Hitting 6,000 then looks feasible.
- Buying the 4-driver CNC shield (699) gives spares, which is valuable since A4988s die from hot-plugging motors.

### Gaps
- Prices were not checked live for couplers, M8 rod, gear motors, Arduino Nano, 18650/UPS, syringes, or the Pi 4 itself.
- Listing dates are unknown, so prices may have drifted by December 2026.

---

## Q6. Top 5 failure risks and fallbacks

### Takeaway
The biggest technical risks are in the sensing chain (ADC saturation, liquid ingress, timing) and mechanical torque margin, not in QNX itself. Each has a cheap fallback.

### Cited Findings (supporting the risks)
- HX710B power-down if the clock is held high for more than 60 µs. - [HX710B datasheet](https://components101.com/sites/default/files/component_datasheet/hx710b_datasheet.pdf)
- Linux HX711 corruption from pulse stretching. - [gandalf15/HX711](https://github.com/gandalf15/HX711)
- 50 mL syringe compliance delays occlusion alarms by 60–117 min. - [Springer Medicine 2023](https://www.springermedicine.com/effects-of-infusion-tubing-line-lengths-and-syringe-sizes-on-inf/23930070); [BMT review](https://www.degruyterbrill.com/document/doi/10.1515/bmt-2014-0148/html?lang=en)
- Wi-Fi absent from the Pi 4 BSP driver list. - [BSP 8.0 utilities](https://www.qnx.com/developers/docs/BSP8.0/com.qnx.doc.bsp_raspberrypi.bcm2711.rpi4_8.0/topic/bsp_utilities.html)
- QSTI states an 8 GB Pi requirement. - [QSTI guide](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/intro.html)

### Inferences: ranked risks
1. **Pressure chain does not read the 0–300 mmHg range, or fails when wet.** Possible HX710B gain-128 saturation **[UNVERIFIED]**, plus a gas-only sensor exposed to saline.
   - *Fallback:* air-stub isolation (≥10 cm), early calibration against a water column. If clipping occurs, use an analogue-output sensor with an ADS1115 on I2C, or measure plunger force with a load cell and HX711 (as commercial pumps do).
2. **HX710B frames corrupted by timing.** No QNX-on-Pi jitter data exists.
   - *Fallback:* mmap GPSET/GPCLR plus `InterruptLock` around high phases, with frame validation. If that fails, let the Arduino own the ADC and send it over UART.
3. **Stepper stalls or skips under occlusion load.** About 1.2× margin when dry with no thrust bearing **[CALC]**. A silent stall equals under-infusion with no alarm.
   - *Fallback:* thrust bearings and grease, 17HS4401 motors, set A4988 Vref correctly, and add stall detection (the pressure plateau stops rising while steps continue; or an optical encoder disk on the rod, a cheap slotted opto).
4. **Low-flow accuracy and start-up delay look bad in the demo.** 50 mL at 1 mL/h shows tens of minutes of start-up and compliance lag, syringe ID varies by 19%, and threaded-rod lead error.
   - *Fallback:* gravimetric calibration per syringe brand; demo at 5–10 mL/h or with 10/20 mL syringes; pre-load the plunger (take up slack) before starting the timer; claim ±5% (1 h average), not ±2%.
5. **Platform and integration gaps on QNX/Pi 4.** No Wi-Fi, possible 8 GB RAM requirement, overclock breaking UART (QNXE-421), uncertainty whether `ham`/`secpol` ship in the free package, and power-fail/battery design (the Pi 4 needs about 3 A at 5 V **[UNVERIFIED typical]**; GPIO is 3.3 V and not 5 V tolerant, so the divider must output ≤3.3 V).
   - *Fallback:* Ethernet for the dashboard; verify the `ham` binary on day 1 (otherwise a custom supervisor using `procmgr_event`/pulses); use a 5 V UPS HAT or 18650 board with a divider sized for ≤3.0 V at full input.
   - Make the A4988 **ENABLE default to disabled**: a 10 kΩ pull-up to VDD (ENABLE is active-low). Then motors run only while *both* the Arduino watchdog and the Pi actively hold it low, for example through a series AND or open-drain arrangement. The self-locking screw (3.2° lead vs 13° friction angle) keeps the plunger in place when disabled.

### Gaps
- None of the ranked risks has been bench-tested. All are derived from datasheets, literature and calculation.
- Gear-motor and cam pinch force needed to fully occlude IV tubing was not researched **[UNVERIFIED]**. Plan for a strong TT/N20 gear motor and a cam lever with mechanical advantage, and verify with the pressure sensor itself.
