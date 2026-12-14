"""Train and evaluate Eddy's ML blockage detector.

Input:  build/ml/{train1,train2,test}_{rows,episodes}.csv from tools/ml/gen_dataset.c
Output: build/ml/model_hgb.pkl, build/ml/results.json, build/ml/per_episode.csv

Features are causal (only the past), computed once a second from the 1 s mean
pressure, and are mirrored in C by src/core/ml_detect.c (see FEATURES).
An alarm is raised when the model's probability stays >= tau for K seconds.
"""
import json
import pickle
import sys
from pathlib import Path

import numpy as np
import pandas as pd
from sklearn.ensemble import HistGradientBoostingClassifier
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import roc_auc_score
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler

D = Path("build/ml")
K = 5  # consecutive seconds above tau
FEATURES = ["s10", "s30", "s60", "s120", "rate", "rise120", "resid", "since",
            "sd10", "s30n", "s60n", "curv", "p"]
AL_HARD, AL_THR, AL_SD2, AL_RES = 1, 2, 4, 8


def slope(p, w):
    """Least-squares slope (per sample) over the last w samples, edge-padded."""
    pad = np.concatenate([np.full(w - 1, p[0]), p])
    j = np.arange(w) - (w - 1) / 2.0
    k = j / np.sum(j * j)
    return np.convolve(pad, k[::-1], mode="valid")


def roll_min(p, w):
    pad = np.concatenate([np.full(w - 1, p[0]), p])
    from numpy.lib.stride_tricks import sliding_window_view
    return sliding_window_view(pad, w).min(axis=1)


def roll_sd_diff(p, w):
    d = np.diff(p, prepend=p[0])
    pad = np.concatenate([np.zeros(w - 1), d])
    from numpy.lib.stride_tricks import sliding_window_view
    v = sliding_window_view(pad, w)
    return v.std(axis=1) / np.sqrt(2.0)


def features(df):
    out = []
    for ep, g in df.groupby("ep", sort=False):
        p = g["p"].to_numpy()
        rate = g["rate"].to_numpy()
        f = pd.DataFrame(index=g.index)
        f["s10"] = slope(p, 10) * 60
        f["s30"] = slope(p, 30) * 60
        f["s60"] = slope(p, 60) * 60
        f["s120"] = slope(p, 120) * 60
        f["rate"] = rate
        f["rise120"] = p - roll_min(p, 120)
        f["resid"] = np.where(g["lmready"].to_numpy() == 1, p - g["expect"].to_numpy(), 0.0)
        f["since"] = np.minimum(g["since"].to_numpy(), 600.0)
        f["sd10"] = roll_sd_diff(p, 10)
        r = np.maximum(rate, 0.25)
        f["s30n"] = f["s30"] / r
        f["s60n"] = f["s60"] / r
        f["curv"] = f["s10"] - f["s60"]
        f["p"] = p
        out.append(f)
    return pd.concat(out)


def load(name):
    rows = pd.read_csv(D / f"{name}_rows.csv")
    eps = pd.read_csv(D / f"{name}_episodes.csv")
    return rows, eps


def alarm_times(df, flag):
    """First t (s) where flag holds, per episode, split at the blockage onset."""
    res = {}
    for ep, g in df.groupby("ep", sort=False):
        t = g["t"].to_numpy()
        m = flag.loc[g.index].to_numpy() & (t >= 0)
        res[ep] = t[m] if m.any() else np.array([])
    return res


def sustained(prob, df, tau, k=K):
    out = pd.Series(False, index=df.index)
    for ep, g in df.groupby("ep", sort=False):
        a = (prob.loc[g.index].to_numpy() >= tau).astype(int)
        c = np.convolve(a, np.ones(k, dtype=int), mode="full")[: len(a)]
        out.loc[g.index] = c >= k
    return out


def score(df, eps, flag, name):
    """Per-episode outcome: false alarm before onset; latency after onset."""
    times = alarm_times(df, flag)
    rec = []
    for _, e in eps.iterrows():
        t = times.get(e.ep, np.array([]))
        onset = e.occ_onset_s if e.occ_kind > 0 else np.inf
        fa = bool(np.any(t < onset))
        after = t[t >= onset] if np.isfinite(onset) else np.array([])
        lat = float(after[0] - onset) if (len(after) and not fa) else np.nan
        rec.append(dict(ep=e.ep, detector=name, fa=fa, latency=lat))
    return pd.DataFrame(rec)


def summarize(res, eps):
    m = res.merge(eps, on="ep")
    out = {}
    normal = m[m.occ_kind == 0]
    occ = m[m.occ_kind > 0]
    out["false_alarm_normal_pct"] = round(100 * normal.fa.mean(), 2)
    out["false_alarm_any_pct"] = round(100 * m.fa.mean(), 2)
    clean = occ[~occ.fa]
    out["detected_pct"] = round(100 * clean.latency.notna().mean(), 1)
    out["median_latency_s"] = None if clean.latency.isna().all() else round(float(clean.latency.median()), 1)
    bands = [(0, 1.0001, "rate<=1"), (1.0001, 5.0001, "1<rate<=5"), (5.0001, 99, "rate>5")]
    for lo, hi, lab in bands:
        b = clean[(clean.rate >= lo) & (clean.rate < hi)]
        out[f"{lab}_detected_pct"] = round(100 * b.latency.notna().mean(), 1) if len(b) else None
        out[f"{lab}_median_latency_s"] = None if b.latency.isna().all() else round(float(b.latency.median()), 1)
        out[f"{lab}_n"] = int(len(b))
    for kind, lab in [(1, "full"), (2, "partial")]:
        b = clean[clean.occ_kind == kind]
        out[f"{lab}_detected_pct"] = round(100 * b.latency.notna().mean(), 1) if len(b) else None
        out[f"{lab}_median_latency_s"] = None if b.latency.isna().all() else round(float(b.latency.median()), 1)
    return out


def main():
    tr = pd.concat([load("train1")[0], load("train2")[0]], ignore_index=True)
    tr_eps = pd.concat([load("train1")[1], load("train2")[1]], ignore_index=True)
    te, te_eps = load("test")
    print("rows", len(tr), len(te), flush=True)
    Ftr, Fte = features(tr), features(te)
    # train on episodes < 3200, pick tau on 3200..3999
    is_fit = tr["ep"] < 3200
    use = (tr["t"] >= -60) & (tr["rate"] > 0) & (tr["state"] != 4)
    X, y = Ftr[FEATURES], tr["occ"]
    fit = is_fit & use
    rng = np.random.default_rng(0)
    idx = np.flatnonzero(fit.to_numpy())
    idx = rng.choice(idx, size=min(len(idx), 1_500_000), replace=False)
    hgb = HistGradientBoostingClassifier(max_depth=4, max_iter=200, learning_rate=0.1,
                                         l2_regularization=1.0, random_state=0)
    hgb.fit(X.iloc[idx], y.iloc[idx])
    lr = make_pipeline(StandardScaler(), LogisticRegression(max_iter=500, C=1.0))
    lr.fit(X.iloc[idx], y.iloc[idx])
    val = ~is_fit
    vdf, veps = tr[val], tr_eps[tr_eps.ep >= 3200]
    results = {}
    chosen = {}
    for name, mdl in [("ml_hgb", hgb), ("ml_logreg", lr)]:
        pv = pd.Series(mdl.predict_proba(X[val])[:, 1], index=vdf.index)
        best = None
        for tau in [0.5, 0.6, 0.7, 0.8, 0.85, 0.9, 0.93, 0.95, 0.97, 0.98, 0.99, 0.995]:
            s = summarize(score(vdf, veps, sustained(pv, vdf, tau), name), veps)
            print(name, tau, s["false_alarm_any_pct"], s["detected_pct"], s["median_latency_s"], flush=True)
            if s["false_alarm_any_pct"] <= 1.0:
                best = tau
                break
        chosen[name] = best if best is not None else 0.995
        pt = pd.Series(mdl.predict_proba(Fte[FEATURES])[:, 1], index=te.index)
        use_te = (te["t"] >= 0) & (te["rate"] > 0)
        auc = roc_auc_score(te["occ"][use_te], pt[use_te])
        r = score(te, te_eps, sustained(pt, te, chosen[name]), name)
        results[name] = dict(tau=chosen[name], auc=round(float(auc), 4), **summarize(r, te_eps))
        results[name]["_per"] = r
    # classical detectors from the guardian log
    al = te["alarms"].astype(int)
    classical = {
        "threshold_300": te["p"] >= 300,
        "threshold_50": te["p"] >= 50,
        "sd2": (al & AL_SD2) > 0,
        "residual": (al & AL_RES) > 0,
    }
    for name, flag in classical.items():
        r = score(te, te_eps, flag, name)
        results[name] = summarize(r, te_eps)
        results[name]["_per"] = r
    per = pd.concat([v.pop("_per") for v in results.values()])
    per.merge(te_eps, on="ep").to_csv(D / "per_episode.csv", index=False)
    imp = dict(zip(FEATURES, [0.0] * len(FEATURES)))
    json.dump(results, open(D / "results.json", "w"), indent=1)
    pickle.dump(dict(hgb=hgb, lr=lr, tau=chosen, features=FEATURES, k=K), open(D / "models.pkl", "wb"))
    print(json.dumps(results, indent=1))


if __name__ == "__main__":
    sys.exit(main())
