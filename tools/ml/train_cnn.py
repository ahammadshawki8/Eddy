"""GPU comparison model: a small dilated 1D CNN on the raw last 120 s of pressure.

Same data, splits and alarm rule (probability >= tau for K s, tau chosen on the
validation episodes for <= 1% false-alarm episodes) as tools/ml/train.py, so the
result says whether learning features end to end beats the 13 hand-made ones.

Run with the CUDA env:  D:/eddy-ml/venv/Scripts/python tools/ml/train_cnn.py
Output: build/ml/results_cnn.json
"""
import json
import sys
import time
from pathlib import Path

import numpy as np
import pandas as pd
import torch
import torch.nn as nn

sys.path.insert(0, str(Path(__file__).parent))
import train as T  # noqa: E402

W = 120
dev = torch.device("cuda" if torch.cuda.is_available() else "cpu")
torch.manual_seed(0)


def pack(df):
    """Edge-padded pressure per episode on the GPU; position of each row in it."""
    parts, pos, off = [], np.empty(len(df), dtype=np.int64), 0
    for _, g in df.groupby("ep", sort=False):
        p = g["p"].to_numpy(np.float32)
        parts.append(np.concatenate([np.full(W - 1, p[0], np.float32), p]))
        pos[g.index.to_numpy() - df.index[0]] = off + W - 1 + np.arange(len(p))
        off += len(p) + W - 1
    P = torch.tensor(np.concatenate(parts), device=dev)
    sc = torch.tensor(np.stack([df["rate"].to_numpy(np.float32),
                                np.minimum(df["since"].to_numpy(np.float32), 600) / 600]), device=dev).T
    return P, torch.tensor(pos, device=dev), sc


class Net(nn.Module):
    def __init__(self):
        super().__init__()
        c = 32
        self.conv = nn.Sequential(
            nn.Conv1d(2, c, 5, padding=2), nn.ReLU(),
            nn.Conv1d(c, c, 5, padding=4, dilation=2), nn.ReLU(),
            nn.Conv1d(c, c, 5, padding=8, dilation=4), nn.ReLU(),
            nn.Conv1d(c, c, 5, padding=16, dilation=8), nn.ReLU(),
        )
        self.head = nn.Sequential(nn.Linear(2 * c + 4, 64), nn.ReLU(), nn.Linear(64, 1))

    def forward(self, x, s):
        h = self.conv(x)
        z = torch.cat([h.mean(-1), h[..., -10:].mean(-1), s], 1)
        return self.head(z).squeeze(1)


AR = None


def batch(P, pos, sc, idx):
    w = P[pos[idx, None] + AR[None, :]]          # (n, W), oldest first
    last = w[:, -1:]
    x = torch.stack([(w - last) / 20.0, (w - w[:, :1]) / 20.0], 1)
    rate = sc[idx, 0:1]
    s = torch.cat([torch.log1p(rate), sc[idx, 1:2], last / 100.0, (rate > 0).float()], 1)
    return x, s


def predict(net, P, pos, sc):
    net.eval()
    out = []
    with torch.no_grad():
        for i in range(0, len(pos), 65536):
            idx = torch.arange(i, min(i + 65536, len(pos)), device=dev)
            out.append(torch.sigmoid(net(*batch(P, pos, sc, idx))).cpu())
    return torch.cat(out).numpy()


def main():
    global AR
    AR = torch.arange(-W + 1, 1, device=dev)
    print("device", dev, torch.cuda.get_device_name(0) if dev.type == "cuda" else "")
    tr = pd.concat([T.load("train1")[0], T.load("train2")[0]], ignore_index=True)
    tr_eps = pd.concat([T.load("train1")[1], T.load("train2")[1]], ignore_index=True)
    te, te_eps = T.load("test")
    P, pos, sc = pack(tr)
    y = torch.tensor(tr["occ"].to_numpy(np.float32), device=dev)
    use = ((tr["ep"] < 3200) & (tr["t"] >= -60) & (tr["rate"] > 0) & (tr["state"] != 4)).to_numpy()
    fit_idx = torch.tensor(np.flatnonzero(use), device=dev)
    net = Net().to(dev)
    opt = torch.optim.AdamW(net.parameters(), lr=2e-3, weight_decay=1e-4)
    epochs, bs = 6, 4096
    steps = epochs * (len(fit_idx) // bs)
    sched = torch.optim.lr_scheduler.OneCycleLR(opt, max_lr=3e-3, total_steps=steps)
    lossf = nn.BCEWithLogitsLoss()
    t0 = time.time()
    for ep in range(epochs):
        net.train()
        perm = fit_idx[torch.randperm(len(fit_idx), device=dev)]
        tot = 0.0
        for b in range(len(fit_idx) // bs):
            idx = perm[b * bs:(b + 1) * bs]
            loss = lossf(net(*batch(P, pos, sc, idx)), y[idx])
            opt.zero_grad()
            loss.backward()
            opt.step()
            sched.step()
            tot += loss.item()
        print(f"epoch {ep} loss {tot / (len(fit_idx) // bs):.4f} {time.time() - t0:.0f}s", flush=True)
    pv_all = predict(net, P, pos, sc)
    val = (tr["ep"] >= 3200).to_numpy()
    vdf, veps = tr[val], tr_eps[tr_eps.ep >= 3200]
    pv = pd.Series(pv_all[val], index=vdf.index)
    tau = 0.995
    for t in [0.5, 0.7, 0.8, 0.9, 0.95, 0.97, 0.98, 0.99, 0.995]:
        s = T.summarize(T.score(vdf, veps, T.sustained(pv, vdf, t), "cnn"), veps)
        print("cnn", t, s["false_alarm_any_pct"], s["detected_pct"], s["median_latency_s"], flush=True)
        if s["false_alarm_any_pct"] <= 1.0:
            tau = t
            break
    Pt, post, sct = pack(te)
    pt = pd.Series(predict(net, Pt, post, sct), index=te.index)
    from sklearn.metrics import roc_auc_score
    m = ((te["t"] >= 0) & (te["rate"] > 0)).to_numpy()
    res = dict(tau=tau, auc=round(float(roc_auc_score(te["occ"][m], pt[m])), 4),
               params=sum(p.numel() for p in net.parameters()), train_s=round(time.time() - t0),
               device=str(torch.cuda.get_device_name(0)) if dev.type == "cuda" else "cpu",
               **T.summarize(T.score(te, te_eps, T.sustained(pt, te, tau), "cnn"), te_eps))
    json.dump(res, open(T.D / "results_cnn.json", "w"), indent=1)
    torch.save(net.state_dict(), T.D / "cnn.pt")
    print(json.dumps(res, indent=1))


if __name__ == "__main__":
    main()
