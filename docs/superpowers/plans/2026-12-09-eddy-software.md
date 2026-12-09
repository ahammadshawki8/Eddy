# Eddy Software Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build all Eddy software (control core, rig simulator, QNX processes, dashboard, tools, Arduino supervisor) so that on Sat 12 Dec only hardware integration remains.

**Architecture:** All control logic lives in portable C11 (`src/core/`) with no OS headers, unit-tested on the Windows laptop with MSYS2 gcc and driven by a deterministic rig simulator, so hours of 0.5 mL/h trials run in milliseconds. Thin QNX 8 processes (`src/qnx/`) wrap the core with resource managers, message passing, timers, HAM and secpol, and talk to real BCM2711 GPIO or to the simulator. A laptop dashboard speaks one JSON-lines protocol to either the host simulator (stdio) or the Pi bridge (TCP).

**Tech Stack:** C11 (gcc 15 on host, qcc for QNX 8.0 aarch64le and x86_64), GNU Make, QNX SDP 8.0 + QNX Everywhere QEMU or VMware target, Node 24 (no frameworks) for the dashboard, Python 3.14 + matplotlib for analysis, Arduino (arduino-cli) for the supervisor.

**Spec:** `Plan.md` (sections 0, 4, 6, 7, 8, 9, 10) and `eddy-deep-dive.md`.

## Global Constraints

- No emojis and no em dashes anywhere: code, comments, UI strings, docs, commit messages.
- Commits only as `ahammadshawki8 <ahammadshawki8@users.noreply.github.com>`; never add an AI co-author or trailer.
- Do not create summary or report docs per task; update `Plan.md` checkboxes and progress log instead.
- QNX 8.0 has no APS: use `SCHED_SPORADIC` for non-critical processes. Doser threads use `SCHED_FIFO`.
- The Pi 4 has no Wi-Fi under QNX: the bridge listens on Ethernet, TCP port 7070.
- A fixed hard pressure limit always runs underneath every detector; learned models may only make alarms earlier, never later.
- Eddy (the avatar) never replaces an alarm: alarm colours, tones and text stay standard; the avatar only explains.
- After any power loss or restart, channels restore as PAUSED and need one RESUME command.
- Only the guardian may command STOP or RESUME to a doser; the bridge sends requests to the guardian, never to a doser.
- Every number shown in the UI or charts comes from a measurement, the simulator (labelled "simulated"), or a cited source.
- Units in code: pressure mmHg (float), volume mL (double), rate mL/h (double), time ms (uint64_t) unless a name says otherwise.

## Review Focus

1. Stale or corrupt pressure samples (sensor unplugged, HX710B powered down): no valid sample for 500 ms must raise a SENSOR_FAULT alarm and stop that channel. Test in Task 10.
2. A rate change requested while a channel is in ALARM or PAUSED must be rejected, not queued. Test in Task 10.
3. End of syringe travel (volume remaining reaches 0): channel must stop with an EMPTY alarm, never step past the limit. Test in Task 5.
4. Power restored in the middle of an active alarm: the restored state keeps the alarm latched and the channel PAUSED. Test in Task 9.
5. Dashboard or bridge disconnect or crash must not change dosing: no command is synthesised on disconnect. Test in Task 11.

---

## File Structure

```
Makefile                      host build + tests (gcc)
src/core/eddy_types.h         shared enums and structs (channel state, alarms, samples)
src/core/config.c/.h          syringe table, mechanics constants, pin map, default parameters
src/core/rig_sim.c/.h         physics simulator of two syringe channels + shared line + sensors
src/core/hx710b.c/.h          frame decode, validity, counts-to-mmHg calibration
src/core/doser.c/.h           rate-to-step accumulator, prime, back-off, travel limits
src/core/line_model.c/.h      RLS first-order pressure model (C2)
src/core/detect.c/.h          hard limit, threshold, 2xSD, residual CUSUM, co-occlusion (C3)
src/core/transport.c/.h       shared-line transport model and Interaction Guard (C1)
src/core/journal.c/.h         journal record format, CRC32, recovery (C5)
src/core/guardian.c/.h        per-tick orchestration and channel state machine
src/core/proto.c/.h           JSON-lines encode/decode for telemetry and commands
src/hostsim/hostsim.c         host program: guardian + rig_sim, protocol on stdio
src/qnx/...                   QNX processes (Tasks 14 to 18)
tests/unit.h                  minimal assert/test-runner macros
tests/test_*.c                one test file per core module
dashboard/                    Node server + static UI
tools/trials/, tools/analysis/, tools/narrative/
firmware/supervisor/supervisor.ino
qnx/                          qcc Makefile, HAM config, secpol policy, buildfile, scripts
docs/pi-setup.md              flashing guide and T1 checks (for the Discord sessions)
```

**Pin map (BCM numbering, `config.h`):** power-fail in 4; doser A STEP 5, DIR 6; doser B STEP 16, DIR 20; motor-enable request to Arduino 21; heartbeat to Arduino 26; HX710B A CLK 23, DATA 24; HX710B B CLK 17, DATA 27; clamp A IN1 22, IN2 25; clamp B IN1 12, IN2 13; buzzer 18; LED red 19, yellow 7, green 8; button RESUME 9, STOP 10 (pull-ups); spare 11. SPI0 and UART pins are used as plain GPIO; I2C (2, 3) untouched.

---

### Task 0: QNX account and SDP install (user action, start of 10 Dec)

Not code. Shawki creates a myQNX account, obtains the free QNX Everywhere licence, installs QNX Software Center with SDP 8.0, the Raspberry Pi 4 Quick Start Target Image, and the QEMU or VMware quick-start target (on Windows, QEMU is documented for Ubuntu hosts, so use VMware Workstation Player or WSL2 + QEMU). Tasks 14 to 18 need this; Tasks 1 to 13 do not.

- [ ] **Step 1:** Install; run `qnxsdp-env.bat`, then `qcc -V` lists `gcc_ntoaarch64le` and `gcc_ntox86_64`.
- [ ] **Step 2:** Boot the virtual target; `ssh qnxuser@<ip> uname -a` prints `QNX ... 8.0`.

### Task 1: Pi setup guide and T1 check script (needed for the 10 Dec Discord session)

**Files:** Create `docs/pi-setup.md`, `qnx/scripts/t1_check.sh`

**Interfaces:** Produces `t1_check.sh` printing one line per check: `PASS|FAIL <name> <detail>`.

- [ ] **Step 1:** Write `docs/pi-setup.md`: flash the Pi 4 quick-start image to the 64 GB card (QNX docs procedure, Raspberry Pi Imager or `dd`), boot, connect Ethernet direct to the laptop or router, find the IP, SSH in. Link the official QNX page for each step; record the RAM size question (quick-start guide asks for 8 GB).
- [ ] **Step 2:** Write `t1_check.sh` (POSIX sh, runs on the Pi) checking: `uname -r` starts with 8; `which ham` or `/proc/boot/ham`; `which secpolcompile` and `/proc/boot/secpol` or a loaded policy; `getconf` / `pidin info` RAM; sporadic support by running `on -p 10r ls` then a tiny `chrt`-style check via `pidin -p` (record output, do not fail on absence of `chrt`); `pidin -p rpi_gpio` running; `ifconfig` has an inet address.
- [ ] **Step 3:** Run it on the virtual target; every check prints PASS or FAIL with detail, script exits 0.
- [ ] **Step 4:** Commit `docs: Pi setup guide and T1 check script`.

### Task 2: Host build, test harness, shared types and config

**Files:** Create `Makefile`, `tests/unit.h`, `src/core/eddy_types.h`, `src/core/config.c/.h`, `tests/test_config.c`

**Interfaces:**
- Produces in `eddy_types.h`: `typedef enum { CH_IDLE, CH_PRIMING, CH_RUNNING, CH_PAUSED, CH_ALARM, CH_EMPTY } ch_state_t;` `typedef enum { AL_NONE=0, AL_HARD_LIMIT=1, AL_THRESHOLD=2, AL_SD2=4, AL_RESIDUAL=8, AL_CO_OCCLUSION=16, AL_SENSOR_FAULT=32, AL_EMPTY=64, AL_HEARTBEAT=128, AL_POWER=256 } alarm_bits_t;` `typedef struct { uint64_t t_ms; float mmhg; uint8_t valid; } press_sample_t;`
- Produces in `config.h`: `typedef struct { const char *name; double nominal_ml; double inner_d_mm; double compliance_ul_per_mmhg; } syringe_t;` `const syringe_t *syringe_by_ml(int ml);` `double steps_per_ml(const syringe_t *s);` constants `LEAD_MM_PER_REV 1.25`, `STEPS_PER_REV 200`, `MICROSTEPS 16`, `HARD_LIMIT_MMHG 300.0`, `SAMPLE_HZ 10`, all pins from the pin map as `PIN_*` macros.
- Syringe table (inner diameters, editable after calibration): 10 mL 14.5 mm, 20 mL 19.1 mm, 50 mL 26.6 mm; compliance defaults 2.0, 3.5, 6.0 uL/mmHg.

- [ ] **Step 1:** `tests/unit.h`: `TEST(name)`, `ASSERT(cond)`, `ASSERT_NEAR(a,b,tol)`, `RUN(name)`, failure count returned from `main`.
- [ ] **Step 2:** Failing test `test_steps_per_ml_20ml`: `ASSERT_NEAR(steps_per_ml(syringe_by_ml(20)), 8907.0, 5.0)`; `test_unknown_syringe` returns NULL for 30.
- [ ] **Step 3:** `make test` fails (undefined). Implement `config.c`: steps/mL = `STEPS_PER_REV*MICROSTEPS/LEAD_MM_PER_REV * 1000/(pi*(d/2)^2)`.
- [ ] **Step 4:** `make test` prints `ALL PASS`. Makefile: `CFLAGS=-std=c11 -Wall -Wextra -Werror -O2`, builds `build/test_<module>.exe` per `tests/test_*.c`, `make test` runs all.
- [ ] **Step 5:** Commit `feat(core): build, test harness, types and config`.

### Task 3: Rig simulator

**Files:** Create `src/core/rig_sim.c/.h`, `tests/test_rig_sim.c`

**Interfaces:**
- Produces: `typedef struct { double compliance_ul_per_mmhg, resistance_mmhg_per_mlh, noise_mmhg, stiction_mmhg; double own_line_ml; } sim_channel_params_t;` `typedef struct { double shared_line_ml; uint32_t seed; sim_channel_params_t ch[2]; } sim_params_t;` `void sim_init(rig_sim_t *s, const sim_params_t *p);` `void sim_step_motor(rig_sim_t *s, int ch, int steps, double steps_per_ml);` `void sim_set_occlusion(rig_sim_t *s, int ch, int on);` (on = downstream of that channel's own line blocked) `void sim_advance(rig_sim_t *s, uint64_t dt_ms);` `float sim_pressure(const rig_sim_t *s, int ch);` (with noise) `double sim_outlet_drug_ml_per_h(const rig_sim_t *s, int ch);` (true drug delivery at the patient end) `void sim_set_concentration(rig_sim_t *s, int ch, double c);`
- Physics: per channel, volume pushed into a compliant chamber; outflow `q = P / R` when open, 0 when occluded; `dP/dt = (q_in - q_out) / C`. Each channel's own line is plug flow into a shared plug-flow line (cells of 0.01 mL); outlet drug rate per channel = concentration fraction at the last cell times total outlet flow. Seeded PRNG for noise.

- [ ] **Step 1:** Failing tests: `test_occluded_pressure_slope`: 20 mL params (C 3.5 uL/mmHg), 1 mL/h via steps, occlusion on, advance 60 s: pressure rise `ASSERT_NEAR(dp, 1000.0/3600*60/3.5, 1.0)` (about 4.8 mmHg). `test_open_steady_state`: 1 mL/h, R 3: after 30 min pressure near 3.0 mmHg. `test_transport_delay`: shared 1.0 mL, total 2 mL/h, step change in B concentration reaches the outlet after about 30 min (+-2 min). `test_seed_repeatable`: same seed gives identical pressure sequence.
- [ ] **Step 2:** Run, fail; implement; run, pass.
- [ ] **Step 3:** Commit `feat(core): rig simulator`.

### Task 4: HX710B decode and calibration

**Files:** Create `src/core/hx710b.c/.h`, `tests/test_hx710b.c`

**Interfaces:** Produces `int32_t hx710b_decode(uint32_t raw24);` (sign-extend 24-bit two's complement) `int hx710b_frame_ok(uint32_t max_high_ns);` (true when `max_high_ns <= 40000`) `typedef struct { int32_t zero_counts; double counts_per_mmhg; } hx_cal_t;` `void hx_cal_two_point(hx_cal_t *c, int32_t c0, int32_t c1, double mmhg1);` `float hx_to_mmhg(const hx_cal_t *c, int32_t counts);` `uint32_t hx710b_sim_encode(float mmhg, const hx_cal_t *c);` (inverse, for the simulator backend)

- [ ] **Step 1:** Failing tests: `0x800000 -> -8388608`, `0x7FFFFF -> 8388607`, `0x000001 -> 1`; frame ok at 40000 ns, not at 40001; two-point cal with (1000, 0 mmHg) and (74600, 73.6 mmHg) maps 37800 to 36.8 +- 0.01; encode/decode round trip within 0.01 mmHg.
- [ ] **Step 2:** Fail, implement, pass. **Step 3:** Commit `feat(core): HX710B decode and calibration`.

### Task 5: Doser core

**Files:** Create `src/core/doser.c/.h`, `tests/test_doser.c`

**Interfaces:** Produces `void doser_init(doser_t *d, const syringe_t *s, double fill_ml);` `void doser_set_rate(doser_t *d, double ml_per_h);` `int doser_tick(doser_t *d, uint32_t dt_ms);` (returns signed steps to emit this tick: positive forward, negative during back-off; 0 when not running) `void doser_start(doser_t *d); void doser_pause(doser_t *d);` `void doser_backoff(doser_t *d, double ml);` (queue a retraction) `void doser_prime(doser_t *d, double ml_per_h);` (fast forward until `doser_contact(d)` is called) `void doser_contact(doser_t *d);` `double doser_delivered_ml(const doser_t *d); double doser_remaining_ml(const doser_t *d); int doser_empty(const doser_t *d);`

- [ ] **Step 1:** Failing tests: `test_rate_accuracy`: 20 mL, 1 mL/h, 3600 ticks of 1000 ms: total steps within 1 of 8907. `test_fractional_accumulation`: no step is lost or duplicated over 10,000 ticks of 1 ms. `test_backoff_negative_steps`: backoff 0.05 mL gives -445 +-1 steps, then forward resumes only after the backoff completes. `test_empty_stops` (Review Focus 3): fill 0.01 mL at 60 mL/h never emits more than `0.01*steps_per_ml` steps and `doser_empty` becomes 1. `test_paused_emits_nothing`.
- [ ] **Step 2:** Fail, implement (fractional accumulator in double), pass. **Step 3:** Commit `feat(core): doser`.

### Task 6: Line model (C2)

**Files:** Create `src/core/line_model.c/.h`, `tests/test_line_model.c`

**Interfaces:** Produces `void lm_init(line_model_t *m, double forgetting);` (default 0.995) `void lm_update(line_model_t *m, double p_mmhg, double q_mlh, double dt_s);` fits `P[k+1] = a P[k] + b q[k]` by 2-parameter RLS; `int lm_ready(const line_model_t *m);` (after 60 updates and a > 0) `double lm_predict(const line_model_t *m, double p_mmhg, double q_mlh);` `double lm_compliance_ul_per_mmhg(const line_model_t *m, double dt_s);` (C = -dt/(R ln a), R = b/(1-a), converted to uL/mmHg) `double lm_tau_s(const line_model_t *m, double dt_s);`

- [ ] **Step 1:** Failing test `test_learns_compliance`: drive `rig_sim` (C 3.5, R 3) through a 0 to 5 mL/h start at 10 Hz for 10 min with noise 0.3 mmHg: learned compliance within 20% of 3.5. `test_prediction_residual_small`: after learning, mean absolute residual under 1 mmHg while open.
- [ ] **Step 2:** Fail, implement, pass. **Step 3:** Commit `feat(core): RLS line model`.

### Task 7: Occlusion detectors (C3)

**Files:** Create `src/core/detect.c/.h`, `tests/test_detect.c`

**Interfaces:** Produces `typedef struct { double threshold_mmhg; double sd2_baseline_s; double sd2_window_s; double cusum_k; double cusum_h; } detect_params_t;` defaults (threshold 300, baseline 120 s, window 10 s, k 0.5, h 25) in `detect_defaults()`. `void det_init(detector_t *d, const detect_params_t *p);` `uint32_t det_update(detector_t *d, uint64_t t_ms, float p_mmhg, double residual_mmhg);` returns alarm bits from {AL_HARD_LIMIT, AL_THRESHOLD, AL_SD2, AL_RESIDUAL}; each latches with its first trigger time available via `uint64_t det_first_ms(const detector_t *d, uint32_t bit);` `int co_occlusion(const float *pa, const float *pb, int n);` returns 1 when the last n samples of both channels rise with Pearson r > 0.8 and both slopes > 0.5 mmHg/min.
- Algorithms: hard limit `p >= HARD_LIMIT_MMHG`; threshold `p >= threshold_mmhg`; 2xSD (after Doesburg 2021): alarm when the mean of the last window exceeds baseline mean + 2 SD of the baseline period for 3 consecutive windows; residual: one-sided CUSUM on `residual - k`, alarm at `h`.

- [ ] **Step 1:** Failing scenario tests using `rig_sim` + `line_model`, occlusion at t = 20 min, 20 mL syringe: at 1 mL/h, residual alarm time minus occlusion time under 10 min and threshold-300 alarm over 60 min; at 0.5 mL/h residual under 20 min; no detector fires in 2 h of open flow at 1 mL/h with noise 0.5 mmHg (false-alarm test); `test_hard_limit_always`: hard limit fires even when other detectors are disabled; co-occlusion true for two rising correlated series, false when only one rises.
- [ ] **Step 2:** Fail, implement, pass (tune k and h only within the defaults' file, record final values). **Step 3:** Commit `feat(core): occlusion detectors`.

### Task 8: Transport model and Interaction Guard (C1)

**Files:** Create `src/core/transport.c/.h`, `tests/test_transport.c`

**Interfaces:** Produces `typedef struct { double own_line_ml[2]; double shared_line_ml; double tau_s[2]; } line_geom_t;` `typedef struct { double peak_dev_pct; double t_peak_s; double extra_ml; } ig_effect_t;` `void ig_predict(const line_geom_t *g, const double rate_before[2], const double rate_after[2], int target_ch, double horizon_s, ig_effect_t *out);` (effect on `target_ch` drug delivery when rates change at t=0; plug flow plus first-order lag `tau_s` per channel from the line model) `int ig_stage(const line_geom_t *g, const double rate_before[2], const double rate_after[2], int target_ch, double max_dev_pct, int max_steps, double *interval_s_out, ig_effect_t *out);` returns the smallest number of equal rate steps (1 to max_steps) whose predicted peak deviation is at most `max_dev_pct` (default 10), else max_steps; interval chosen as shared-line volume divided by the new total rate, divided by steps.

- [ ] **Step 1:** Failing tests: `test_predict_matches_sim`: geometry 0.5 mL own lines, 1.0 mL shared; A 1 mL/h, B 1 to 3 mL/h; predicted peak deviation of A within 5 percentage points of `rig_sim` truth and sign positive (rate increase pushes drug A out faster). `test_decrease_negative`: B 3 to 1 gives negative deviation. `test_stage_reduces_peak`: staged result peak at most 10% while the single-step peak is above 30%. `test_no_change_zero`: identical rates give 0 deviation.
- [ ] **Step 2:** Fail, implement, pass. **Step 3:** Commit `feat(core): transport model and Interaction Guard`.

### Task 9: Journal and recovery (C5)

**Files:** Create `src/core/journal.c/.h`, `tests/test_journal.c`

**Interfaces:** Produces fixed 64-byte records: `typedef struct { uint32_t seq; uint32_t type; uint64_t t_ms; uint8_t payload[44]; uint32_t crc; } jrec_t;` types `J_STATE`, `J_EVENT`, `J_SAMPLE`. `typedef struct { uint8_t state[2]; double rate[2]; double delivered_ml[2]; double remaining_ml[2]; uint32_t alarms[2]; int syringe_ml[2]; } eddy_state_t;` (packed into payload; split across two records if needed) `uint32_t crc32(const void *p, size_t n);` `size_t j_encode_state(const eddy_state_t *s, uint32_t seq, uint64_t t, jrec_t *out, size_t max);` `int j_recover(const jrec_t *recs, size_t n, eddy_state_t *out);` returns 1 when a complete valid STATE was found, sets every RUNNING channel to PAUSED and keeps alarms latched.

- [ ] **Step 1:** Failing tests: round trip of a state; a corrupt CRC in the last record falls back to the previous valid state; a torn write (half record) is ignored; `test_recover_keeps_alarm_paused` (Review Focus 4): state RUNNING with AL_RESIDUAL recovers as PAUSED with AL_RESIDUAL still set.
- [ ] **Step 2:** Fail, implement, pass. **Step 3:** Commit `feat(core): journal and recovery`.

### Task 10: Guardian core and channel state machine

**Files:** Create `src/core/guardian.c/.h`, `tests/test_guardian.c`

**Interfaces:**
- Consumes: Tasks 4 to 9.
- Produces: `void g_init(guardian_t *g, const syringe_t *s[2], double fill_ml[2], const line_geom_t *geom);` `typedef struct { int steps[2]; int motor_enable; int heartbeat_level; uint32_t new_alarms[2]; int ig_pending; } g_out_t;` `void g_tick(guardian_t *g, uint64_t t_ms, const press_sample_t in[2], g_out_t *out);` (called at 100 Hz; consumes the newest sample per channel) `int g_cmd_start(guardian_t*, int ch); int g_cmd_pause(guardian_t*, int ch); int g_cmd_resume(guardian_t*, int ch); int g_cmd_stop_all(guardian_t*);` `int g_cmd_set_rate(guardian_t*, int ch, double rate, int mode);` mode 0 apply now, 1 preview only (fills `g->ig_last`), 2 staged; returns 0 or `-EBUSY` when the channel is ALARM or PAUSED (Review Focus 2). `void g_state(const guardian_t*, eddy_state_t *out); void g_restore(guardian_t*, const eddy_state_t *s);` `void g_power_event(guardian_t*, int mains_ok);` (sets or clears AL_POWER; dosing continues on battery)
- Behaviour: any hard-limit, detector or sensor-fault alarm stops that channel (state ALARM) and queues a 0.05 mL back-off; co-occlusion raises AL_CO_OCCLUSION on both; heartbeat toggles every tick only while the guardian is healthy; `motor_enable` is 1 only if at least one channel is RUNNING or PRIMING.

- [ ] **Step 1:** Failing tests: `test_alarm_stops_channel`; `test_rate_change_rejected_in_alarm` (Review Focus 2); `test_sensor_fault_500ms` (Review Focus 1): samples invalid for 500 ms give AL_SENSOR_FAULT and steps 0; `test_staged_change_applies_over_time`: mode 2 reaches the target rate after the planned steps; `test_restore_paused`.
- [ ] **Step 2:** Fail, implement, pass. **Step 3:** Commit `feat(core): guardian state machine`.

### Task 11: Protocol and host simulator

**Files:** Create `src/core/proto.c/.h`, `src/hostsim/hostsim.c`, `tests/test_proto.c`

**Interfaces:**
- Produces JSON lines (one object per line, UTF-8):
  - telemetry every 250 ms: `{"t":"tel","ts":<ms>,"sim":true|false,"ch":[{"id":"A","state":"RUNNING","rate":1.0,"delivered":0.123,"remaining":19.877,"p":4.2,"alarms":["RESIDUAL"],"syringe":20},{...}],"power":"MAINS"|"BATTERY"}`
  - events: `{"t":"evt","ts":..,"kind":"ALARM"|"CLEAR"|"CMD"|"RESTORE","ch":"A","detail":"..."}`
  - Interaction Guard: `{"t":"ig","ts":..,"ch":"B","from":1.0,"to":3.0,"target":"A","peak_dev_pct":38.2,"t_peak_s":240,"extra_ml":0.08,"staged":{"steps":4,"interval_s":60,"peak_dev_pct":9.5}}`
  - commands in: `{"c":"start"|"pause"|"resume"|"stop_all","ch":"A"}`, `{"c":"set_rate","ch":"B","rate":3.0,"mode":"apply"|"preview"|"staged"}`, `{"c":"syringe","ch":"A","ml":20}`, sim only: `{"c":"occlude","ch":"A","on":true}`, `{"c":"speed","x":60}`.
  - `int proto_parse_cmd(const char *line, cmd_t *out);` `int proto_tel(const guardian_t*, const rig_sim_t*, uint64_t t, char *buf, size_t n);`
- `hostsim.exe`: reads commands on stdin, writes protocol on stdout, runs guardian + rig_sim with time acceleration `speed` (default 1).

- [ ] **Step 1:** Failing tests: parse every command shape; reject malformed JSON with -1; telemetry for a known state matches an expected string; `test_eof_no_command` (Review Focus 5): closing stdin does not change channel states (hostsim keeps running until killed).
- [ ] **Step 2:** Fail, implement (small hand-written parser, no library), pass.
- [ ] **Step 3:** Manual check: `printf '{"c":"start","ch":"A"}\n{"c":"occlude","ch":"A","on":true}\n{"c":"speed","x":600}\n' | build/hostsim.exe | head -200` shows a RESIDUAL alarm event.
- [ ] **Step 4:** Commit `feat: protocol and host simulator`.

### Task 12: Dashboard

**Files:** Create `dashboard/server.mjs`, `dashboard/public/index.html`, `dashboard/public/app.js`, `dashboard/public/style.css`, `dashboard/public/avatar/*.png`, `dashboard/test/server.test.mjs`

**Interfaces:** `node dashboard/server.mjs --sim` spawns `build/hostsim.exe`; `--pi <ip>` connects TCP 7070. Serves UI on http://localhost:8080, telemetry as Server-Sent Events at `/events`, commands via `POST /cmd` (JSON body forwarded as one line).

- [ ] **Step 0:** Invoke `frontend-design` before writing UI code. Crop avatar states (idle, processing, explaining, alert, success) from `avatar-desing-board.png` with Python PIL into `dashboard/public/avatar/`.
- [ ] **Step 1:** Failing test (node:test): `/cmd` with a valid start command writes exactly one line to the child; invalid JSON returns 400; child exit does not crash the server and `/events` sends `{"t":"link","up":false}`.
- [ ] **Step 2:** Implement server with node built-ins only (`http`, `child_process`, `net`); pass.
- [ ] **Step 3:** UI: two channel cards (rate, delivered, remaining, live pressure sparkline, state), standard alarm banner (red high-priority, yellow medium, text + tone) independent of the avatar, Interaction Guard dialog (preview, numbers, "Stage it" / "Apply now"), simulated-data label when `sim` is true, Eddy avatar mapped: idle (all RUNNING, no alarms), processing (PRIMING), explaining (IG dialog open), alert (beside any alarm), success (alarm cleared or restore complete). Brand: cyan/blue on white, navy text; no emojis.
- [ ] **Step 4:** Verify in a browser (Claude in Chrome) against `--sim`: start A and B, open IG preview, trigger occlusion, see banner + alert avatar. Screenshot to `dashboard/screenshot.png`.
- [ ] **Step 5:** Commit `feat(dashboard): live dashboard with Eddy avatar`.

### Task 13: Trial runner and analysis

**Files:** Create `tools/trials/run_trials.mjs`, `tools/analysis/plot_trials.py`, `tools/analysis/test_plot_trials.py`

**Interfaces:** `node tools/trials/run_trials.mjs --sim|--pi <ip> --rate 0.5 --syringe 20 --n 10 --out data/trials.csv` drives the protocol: prime, 10 min baseline, occlude, wait for the first alarm per detector or 120 min, release, back-off, repeat. CSV columns: `trial,rate_mlh,syringe_ml,occlusion_ms,threshold_ms,sd2_ms,residual_ms,hard_ms,source` (`source` = `sim` or `rig`). `plot_trials.py data/trials.csv out/` writes `time_to_alarm.png` (box plot per rate and detector, minutes) and `ig_pred_vs_measured.png` (from `data/ig.csv`: `change,predicted_pct,measured_pct`).

- [ ] **Step 0:** Invoke `dataviz` before writing chart code.
- [ ] **Step 1:** Failing pytest: given a 4-row fixture CSV, `summarise()` returns median minutes per (rate, detector) and treats a missing alarm as censored at 120.
- [ ] **Step 2:** Implement, pass; run the sim sweep at 0.25, 0.5, 1 mL/h (n = 10 each) and generate charts labelled "simulated".
- [ ] **Step 3:** Commit `feat(tools): trial runner and analysis`.

### Task 14: QNX build and HX710B bench tool (needed for the 11 Dec Discord session)

**Files:** Create `qnx/Makefile`, `src/qnx/gpio_bcm2711.c/.h`, `src/qnx/hxbench.c`

**Interfaces:** Produces `int gpio_open(void);` (maps BCM2711 GPIO at physical 0xFE200000, length 0x1000, via `mmap_device_memory`; needs `ThreadCtl(_NTO_TCTL_IO, 0)` and the `PROCMGR_AID_MEM_PHYS` and `PROCMGR_AID_IO` abilities) `void gpio_mode(int pin, int out); void gpio_pull(int pin, int up_down);` (GPIO_PUP_PDN_CNTRL_REG0 at 0xE4) `void gpio_set(int pin); void gpio_clr(int pin); int gpio_get(int pin);` `int hx_read_frame(int clk, int data, int pulses, uint32_t *raw, uint32_t *max_high_ns);` (bit-bang with `InterruptDisable()` only around each high phase; measure with `ClockCycles()`/`SYSPAGE_ENTRY(qtime)->cycles_per_sec`). `hxbench` prints one line per frame: `ms,raw,counts,mmhg,max_high_ns,ok` and summary `frames,bad,max_high_ns` at exit; `-s` runs a CPU-stress thread pool meanwhile (T3).

- [ ] **Step 1:** `make -C qnx hxbench` with `qcc -Vgcc_ntoaarch64le` builds without warnings.
- [ ] **Step 2:** On the virtual target `hxbench -n 5 --dry` runs the timing loop against a dummy pin set (no GPIO map) and reports `max_high_ns` (proves the timing path works).
- [ ] **Step 3:** Commit `feat(qnx): GPIO access and HX710B bench tool`. Copy the aarch64 binary to Ashfaq for the Friday session (T2/T3).

### Task 15: Pressure resource manager and dosers

**Files:** Create `src/qnx/press_rm.c`, `src/qnx/doser_proc.c`, `src/qnx/simrig_proc.c`, `src/qnx/ipc.h`

**Interfaces:**
- `press_rm [-sim]` registers `/dev/press0` and `/dev/press1` with `resmgr_attach` and `secpol_resmgr_attach`; a sampler thread (SCHED_FIFO 30) reads both HX710B at 10 Hz (or the simulator); `read()` returns the latest `press_sample_t`.
- `doser_proc -c A|B [-sim]` (SCHED_FIFO 40) attaches name `eddy/doserA|B` (`name_attach`), receives `ipc_doser_msg_t { int cmd; double rate; double ml; }` (cmd: RATE, START, PAUSE, BACKOFF, PRIME, CONTACT) via `MsgReceive`, emits steps from a 1 kHz timer pulse using `doser_tick`, drives STEP/DIR (or `simrig`), replies with `ipc_doser_status_t`.
- `simrig_proc` owns a `rig_sim_t`, attaches `eddy/simrig`, accepts step counts and occlusion commands, serves pressures to `press_rm -sim`.

- [ ] **Step 1:** On the virtual target with `-sim`: start simrig, press_rm, both dosers; a small test client sends RATE 1.0 and START to A and reads `/dev/press0`; after 60 s simulated, delivered volume within 1% of 1/60 mL.
- [ ] **Step 2:** `slay doser_proc` then restart: pressure manager keeps serving (crash isolation).
- [ ] **Step 3:** Commit `feat(qnx): pressure resource manager and dosers`.

### Task 16: Guardian process, journal manager, power-fail, bridge

**Files:** Create `src/qnx/guardian_proc.c`, `src/qnx/journal_rm.c`, `src/qnx/bridge_proc.c`

**Interfaces:**
- `guardian_proc` (SCHED_FIFO 35) runs `g_tick` at 100 Hz, reads `/dev/press*`, commands dosers by `MsgSend`, toggles the heartbeat pin, polls the power-fail pin at 1 kHz in its own thread, writes journal records to `/dev/journal`, restores state on start with `j_recover` (all channels PAUSED), attaches `eddy/guardian` for bridge requests.
- `journal_rm` registers `/dev/journal`; `write()` appends 64-byte records to `/data/eddy.journal` with `fsync` per STATE record; `read()` streams all records.
- `bridge_proc` (SCHED_SPORADIC, low priority) listens on TCP 7070, emits the Task 11 protocol, forwards commands only to `eddy/guardian`.

- [ ] **Step 1:** Virtual target end to end: dashboard `--pi <vm-ip>` shows live sim telemetry; IG preview works; occlusion alarm appears.
- [ ] **Step 2:** Power-loss test: kill all Eddy processes mid-run (simulates power loss), restart guardian: state restored, channels PAUSED, RESUME continues the delivered total.
- [ ] **Step 3:** Commit `feat(qnx): guardian, journal and bridge`.

### Task 17: HAM, secpol, startup and boot image

**Files:** Create `qnx/ham/eddy_ham.c`, `qnx/secpol/eddy.secpol`, `qnx/startup/eddy-start.sh`, `qnx/ifs/eddy.build` (notes on how it extends the quick-start buildfile)

**Interfaces:** `eddy_ham` registers each Eddy process with HAM (`ham_attach`, `ham_condition` DEATH, `ham_action_restart`) with multistage recovery for `press_rm` (restart, then re-zero by command). `eddy.secpol` gives each process its own type; `bridge_t` may connect only to `eddy/guardian`; only `guardian_t` may connect to `eddy/doser*`; dosers and press_rm get `PROCMGR_AID_IO`/`MEM_PHYS`, nobody else does. Read the QNX 8 security-policy docs for exact syntax before writing.

- [ ] **Step 1:** `slay press_rm` during a sim run: HAM restarts it within 1 s; guardian records a recovery event; no dose error beyond 1 step.
- [ ] **Step 2:** A test client running as `bridge_t` that tries `name_open("eddy/doserA")` fails with `EACCES`, logged for the demo.
- [ ] **Step 3:** Boot-to-ready time measured on the virtual target with the startup script; record the number.
- [ ] **Step 4:** If T1 shows no `ham`, replace Step 1 with a `procmgr_event`-based supervisor and say so in the README. Commit `feat(qnx): HAM recovery, security policy, startup`.

### Task 18: Arduino supervisor firmware

**Files:** Create `firmware/supervisor/supervisor.ino`

**Interfaces:** Pins: D2 heartbeat in (from Pi GPIO 26), D3 enable request in (Pi GPIO 21), D8 A4988 EN out (active low; 10 kOhm pull-up to 5 V on the board so the default is disabled), D9 buzzer, D13 LED. Logic: EN driven LOW only when the enable request is HIGH and a heartbeat edge was seen within the last 300 ms; otherwise EN HIGH and buzzer on (2 kHz, 500 ms on/off).

- [ ] **Step 1:** `arduino-cli compile --fqbn arduino:avr:uno firmware/supervisor` succeeds.
- [ ] **Step 2:** Bench check on Saturday: stop the guardian (heartbeat stops): motors disable within 300 ms and the buzzer sounds.
- [ ] **Step 3:** Commit `feat(firmware): independent safety supervisor`.

### Task 19: Safety-case runner and fault injection (C7)

**Files:** Create `safety/hazards.json`, `safety/run_safety.mjs`, `dashboard/public/safety.html`

**Interfaces:** `hazards.json`: list of `{ "id": "H1", "gip_ref": "...", "hazard": "...", "mitigation": "...", "code": "src/core/detect.c:det_update", "test": "occlusion_low_flow" }` for at least: occlusion undetected, over-infusion after occlusion release, sensor failure, controller hang, process crash, power loss, unauthorised motor command, syringe empty. `run_safety.mjs --sim|--pi <ip>` runs one automated test per hazard (occlusion, kill each process, CPU hog, heartbeat stop, power-loss restart, secpol violation, empty syringe), writes `safety/results.json` `{id, pass, measured, ts}`; the dashboard page shows each hazard with "verified N min ago".

- [ ] **Step 1:** All tests pass against the sim on the virtual target; results page renders.
- [ ] **Step 2:** Commit `feat(safety): live safety case and fault injection`.

### Task 20: Incident narrative (C8)

**Files:** Create `tools/narrative/narrate.mjs`

**Interfaces:** `node tools/narrative/narrate.mjs data/eddy.journal --out incident.md` decodes the journal, builds a fact table (times, rates, pressures, alarms), and asks the Claude API to write a plain-English report in Eddy's voice using only those facts; the report ends with the fact table verbatim. Never on the control path.

- [ ] **Step 0:** Invoke `claude-api` before writing the API call (model choice, SDK usage).
- [ ] **Step 1:** Test with a fixture journal: every number in the output appears in the fact table.
- [ ] **Step 2:** Commit `feat(tools): incident narrative`.

---

**Order of execution against the schedule:** Task 1 before the 10 Dec night session; Tasks 2 to 11 on 10 Dec; Task 14 before the 11 Dec night session (needs Task 0); Tasks 12, 13, 15, 16 on 11 Dec; Tasks 17 to 20 on 11 Dec night and 12 to 14 Dec as integration allows.
