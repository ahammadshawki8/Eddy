# Eddy open dataset

Time-to-occlusion-alarm trials for low-flow syringe infusion, recorded by Eddy's trial runner ([`tools/trials/run_trials.mjs`](../tools/trials/run_trials.mjs)) and plotted by [`tools/analysis/plot_trials.py`](../tools/analysis/plot_trials.py). Released under the repository's MIT licence.

> Research prototype data. Not clinical data and not from a medical device.

## Files

| File | Source | What it contains |
|---|---|---|
| `sim_trials.csv` | Simulator (`source` = `sim`) | 10 trials each at 0.25, 0.5 and 1 mL/h with a 20 mL syringe, on the rig simulator in [`src/core/rig_sim.c`](../src/core/rig_sim.c) |
| `rig_trials.csv` | Physical rig (`source` = `rig`) | Same protocol on the Raspberry Pi rig; added after the bench runs |

## Protocol

For each trial the channel primes (180 s at 10 mL/h), runs at the set rate for a 10 min baseline, and then line A is blocked (simulator command, or the gear-motor clamp cam on the rig). Every detector runs on the same blockage in measurement mode (`trial_mode`: alarms are logged, only the hard limit, a sensor fault or an empty syringe stop the pump), so the times are directly comparable. A trial ends once every detector has alarmed or after 120 min, whichever comes first.

## Columns

| Column | Unit | Meaning |
|---|---|---|
| `trial` | | Trial number within its rate |
| `rate_mlh` | mL/h | Set infusion rate |
| `syringe_ml` | mL | Syringe size |
| `occlusion_ms` | ms | Time the line was blocked, since the channel started |
| `threshold_ms` | ms | Time of the fixed-threshold alarm (empty if none in the window) |
| `sd2_ms` | ms | Time of the 2xSD baseline alarm (Doesburg 2021 style) |
| `residual_ms` | ms | Time of Eddy's line-model residual alarm |
| `hard_ms` | ms | Time of the fixed hard-limit alarm (300 mmHg) |
| `source` | | `sim` (simulator) or `rig` (physical rig) |

Time to alarm for a detector = its column minus `occlusion_ms`.

## Simulated results (median of 10)

| Rate | Eddy (residual) | 2xSD baseline | Fixed threshold |
|---|---|---|---|
| 0.25 mL/h | 40 s | 60 s | no alarm in the trial window |
| 0.5 mL/h | 23 s | 43 s | no alarm in the trial window |
| 1 mL/h | 14 s | 38 s | 62 min |

These are simulator numbers and are labelled as such everywhere they appear.

## Reproduce

```sh
make hostsim
node tools/trials/run_trials.mjs --sim --rate 1 --syringe 20 --n 10 --out data/sim_trials.csv
python tools/analysis/plot_trials.py data/sim_trials.csv docs/results/
```

On the rig: `node tools/trials/run_trials.mjs --pi <pi-ip> --rate 1 --n 5 --out data/rig_trials.csv` (start Eddy with `EDDY_TRIALS=1 sh eddy-start.sh` so the guardian accepts trial mode).
