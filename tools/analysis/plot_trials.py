"""Charts for Eddy's measurements.

  python tools/analysis/plot_trials.py data/trials.csv out/ [--ig data/ig.csv]

trials.csv columns: trial,rate_mlh,syringe_ml,occlusion_ms,threshold_ms,sd2_ms,residual_ms,hard_ms,source
ig.csv columns:     change,predicted_pct,measured_pct,source
A missing alarm (empty cell) or one later than CENSOR_MIN counts as censored at CENSOR_MIN.
"""
import csv
import statistics
import sys
from pathlib import Path

CENSOR_MIN = 120.0
DETECTORS = [  # order and colours are fixed (validated palette)
    ("threshold", "Fixed threshold (conventional)", "#B5651D"),
    ("sd2", "2xSD (Doesburg 2021)", "#6C5CE7"),
    ("residual", "Eddy line model", "#0B8FC2"),
]
INK = "#0E2A5C"
MUTED = "#5B6B82"
GRID = "#D6E3EE"


def read_trials(fh):
    rows = []
    for r in csv.DictReader(fh):
        row = {"rate": float(r["rate_mlh"]), "syringe": int(r["syringe_ml"]), "source": r["source"]}
        occl = float(r["occlusion_ms"])
        for key, _, _ in DETECTORS:
            v = r.get(f"{key}_ms", "")
            minutes = (float(v) - occl) / 60000.0 if v else None
            row[key] = minutes
        rows.append(row)
    return rows


def summarise(rows):
    out = {}
    for rate in sorted({r["rate"] for r in rows}):
        for key, _, _ in DETECTORS:
            vals, censored = [], 0
            for r in rows:
                if r["rate"] != rate:
                    continue
                v = r[key]
                if v is None or v >= CENSOR_MIN:
                    vals.append(CENSOR_MIN)
                    censored += 1
                else:
                    vals.append(v)
            out[(rate, key)] = {"median": statistics.median(vals), "n": len(vals),
                                "censored": censored, "values": vals}
    return out


def _style(ax):
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    for side in ("left", "bottom"):
        ax.spines[side].set_color(GRID)
    ax.tick_params(colors=MUTED)
    ax.yaxis.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)


def plot_time_to_alarm(rows, out_png):
    """Dot plot: one dot per trial, a median bar per detector, log minutes."""
    import random

    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import FixedLocator, FuncFormatter

    s = summarise(rows)
    rates = sorted({r["rate"] for r in rows})
    simulated = all(r["source"] == "sim" for r in rows)
    rnd = random.Random(1)
    fig, ax = plt.subplots(figsize=(9, 5.6), dpi=160)
    fig.subplots_adjust(top=0.78, bottom=0.11, left=0.12, right=0.98)
    step = 0.27
    for d, (key, label, color) in enumerate(DETECTORS):
        for i, rate in enumerate(rates):
            x0 = i + (d - 1) * step
            m = s[(rate, key)]
            xs = [x0 + rnd.uniform(-0.06, 0.06) for _ in m["values"]]
            ax.scatter(xs, m["values"], s=34, color=color, edgecolor="white", linewidth=1.2, zorder=3)
            ax.plot([x0 - 0.1, x0 + 0.1], [m["median"], m["median"]], color=INK, linewidth=2.2, zorder=4)
            txt = "no alarm" if m["censored"] == m["n"] else (f"{m['median']*60:.0f} s" if m["median"] < 1 else f"{m['median']:.1f} min")
            ax.annotate(txt, (x0, m["median"]), xytext=(0, 10), textcoords="offset points",
                        ha="center", color=INK, fontsize=9)
        ax.scatter([], [], s=60, color=color, label=label)
    ax.set_yscale("log")
    ax.set_ylim(0.08, CENSOR_MIN * 2.2)
    ax.yaxis.set_major_locator(FixedLocator([0.1, 0.5, 1, 5, 10, 60, 120]))
    ax.yaxis.set_minor_locator(FixedLocator([]))
    ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v*60:.0f} s" if v < 1 else f"{v:g} min"))
    ax.axhline(CENSOR_MIN, color=MUTED, linewidth=1, linestyle=(0, (4, 3)), zorder=1)
    ax.text(len(rates) - 0.52, CENSOR_MIN * 1.12, "limit: 120 min without an alarm", color=MUTED, fontsize=9, ha="right")
    ax.set_xlim(-0.5, len(rates) - 0.5)
    ax.set_xticks(range(len(rates)))
    ax.set_xticklabels([f"{r:g} mL/h" for r in rates], color=INK, fontsize=11)
    ax.set_ylabel("Time from blockage to alarm", color=INK)
    n = s[(rates[0], DETECTORS[0][0])]["n"]
    fig.text(0.09, 0.95, "Time to detect a blocked line at neonatal flow rates", color=INK,
             fontsize=14, fontweight="bold")
    sub = f"{n} trials per rate, 20 mL syringe, one dot per trial, bar = median."
    if simulated:
        sub += "\nSimulated data from the rig simulator, not bench measurements."
    fig.text(0.09, 0.865, sub, color=MUTED, fontsize=9.5)
    _style(ax)
    ax.legend(frameon=False, loc="lower left", bbox_to_anchor=(0, 1.0), ncol=3, labelcolor=INK,
              fontsize=9.5, handletextpad=0.3, columnspacing=1.4)
    fig.savefig(out_png)
    plt.close(fig)


def plot_ig(ig_rows, out_png):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    simulated = all(r["source"] == "sim" for r in ig_rows)
    fig, ax = plt.subplots(figsize=(6, 5.5), dpi=160)
    xs = [r["predicted"] for r in ig_rows]
    ys = [r["measured"] for r in ig_rows]
    lo, hi = min(xs + ys + [0]) - 10, max(xs + ys) + 10
    ax.plot([lo, hi], [lo, hi], color=MUTED, linewidth=1, linestyle=(0, (4, 3)))
    ax.text(hi, hi, "perfect prediction", color=MUTED, ha="right", va="bottom", fontsize=9)
    ax.scatter(xs, ys, s=70, color="#0B8FC2", edgecolor="white", linewidth=1.5, zorder=3)
    for r in ig_rows:
        ax.annotate(r["change"], (r["predicted"], r["measured"]), xytext=(6, -12),
                    textcoords="offset points", color=INK, fontsize=8)
    ax.set_xlabel("Predicted peak change in the other drug (%)", color=INK)
    ax.set_ylabel("Measured peak change (%)", color=INK)
    ax.set_title("Interaction Guard: predicted vs measured", color=INK, loc="left",
                 fontsize=13, fontweight="bold")
    if simulated:
        ax.text(0, 1.02, "Simulated data (rig simulator), not bench measurements.", transform=ax.transAxes,
                color=MUTED, fontsize=9)
    _style(ax)
    ax.xaxis.grid(True, color=GRID, linewidth=0.8)
    fig.tight_layout()
    fig.savefig(out_png)
    plt.close(fig)


def read_ig(fh):
    return [{"change": r["change"], "predicted": float(r["predicted_pct"]),
             "measured": float(r["measured_pct"]), "source": r.get("source", "rig")}
            for r in csv.DictReader(fh)]


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    out = Path(argv[2])
    out.mkdir(parents=True, exist_ok=True)
    with open(argv[1], newline="") as fh:
        rows = read_trials(fh)
    plot_time_to_alarm(rows, out / "time_to_alarm.png")
    for (rate, key), m in sorted(summarise(rows).items()):
        print(f"{rate:g} mL/h  {key:9s} median {m['median']:6.2f} min  n={m['n']}  censored={m['censored']}")
    if "--ig" in argv:
        with open(argv[argv.index("--ig") + 1], newline="") as fh:
            plot_ig(read_ig(fh), out / "ig_pred_vs_measured.png")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
