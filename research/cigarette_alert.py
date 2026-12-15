"""Feature extraction, deterministic tree fitting and episode replay."""
import csv
import hashlib
from collections import Counter, defaultdict
from datetime import datetime
from pathlib import Path

import numpy as np


ROOT = Path(__file__).resolve().parents[1]
CSV = ROOT / "research/vapesense_pms.csv"
HASH = "c4f451f7527468ef57e4b1b3e6d012184f46e2f16c8cc7411168b643a544932c"
LABELS = ("smoke", "vape", "spray", "normal")
TREES = 11


def load():
    assert hashlib.sha256(CSV.read_bytes()).hexdigest() == HASH
    with CSV.open(encoding="utf-8-sig", newline="") as stream:
        rows = list(csv.DictReader(stream))
    pm = np.array([[int(float(r[k])) for k in ("pm1", "pm2_5", "pm10")] for r in rows])
    times = np.array([datetime.fromisoformat(r["timestamp"]) for r in rows])
    assert all(b > a for a, b in zip(times, times[1:]))
    rooms = np.array([1 if t < datetime(2026, 6, 29) else 2 for t in times])
    labels = np.array([r["true_label"] for r in rows])
    assert set(labels) == set(LABELS)
    return pm, times, rooms, labels


def features(pm):
    fine, middle, coarse = pm.T
    return np.column_stack((fine, middle, coarse, 1000*fine//np.maximum(middle, 1),
                            1000*middle//np.maximum(coarse, 1)))


def valid(pm):
    a, b, c = pm.T
    return (a >= 0) & (a <= b) & (b <= c) & (c < 5000) & (b > 0)


def fit(pm, labels, x, ready):
    keep = valid(pm) & ready
    pm, y = pm[keep], (labels[keep] == "smoke").astype(int)
    x = x[keep]
    rng = np.random.default_rng(1010)
    nodes, roots = [], []

    def grow(ids, depth):
        here = len(nodes)
        pos = int(y[ids].sum())
        nodes.append((-1, (1000*pos + len(ids)//2)//len(ids), 0, 0))
        if depth >= 5 or len(ids) < 24 or pos in (0, len(ids)):
            return here
        # Maximize reduction in binary Gini impurity with at least 12 samples per leaf.
        best_gain, split = 0., None
        for j in sorted(rng.choice(x.shape[1], 3, replace=False)):
            order = ids[np.argsort(x[ids, j], kind="stable")]
            vals = x[order, j]
            n = np.arange(12, len(ids)-11)
            n = n[vals[n-1] != vals[n]]
            if not len(n):
                continue
            p = np.cumsum(y[order])[n-1]
            gain = p*p/n + (pos-p)**2/(len(ids)-n) - pos*pos/len(ids)
            i = int(np.argmax(gain))
            if gain[i] > best_gain + 1e-9:
                best_gain = gain[i]
                cut = int(n[i])
                split = int(j), int(vals[cut-1]), order[:cut], order[cut:]
        if split:
            j, value, left, right = split
            nodes[here] = (j, value, grow(left, depth+1), grow(right, depth+1))
        return here

    for _ in range(TREES):
        roots.append(grow(rng.choice(len(y), size=len(y), replace=True), 0))
    pos_pm = pm[y == 1]
    return nodes, roots, (int(pos_pm[:, 1].min()), int(pos_pm[:, 1].max()))


def score(model, pm, x, ready):
    nodes, roots, (low, high) = model
    result = []
    for f, middle, good in zip(x, pm[:, 1], valid(pm) & ready):
        if not good or not low <= middle <= high:
            result.append(-1)
            continue
        total = 0
        for idx in roots:
            while nodes[idx][0] >= 0:
                j, cut, left, right = nodes[idx]
                idx = left if f[j] <= cut else right
            total += nodes[idx][1]
        result.append(total//len(roots))
    return result


def replay(times, labels, scores, cutoff):
    segments = defaultdict(list)
    row_alerts = Counter()
    prev_time = prev_label = None
    prev_hit = False
    for t, label, s in zip(times, labels, scores):
        dt = (t-prev_time).total_seconds() if prev_time else 0
        linked = 6 <= dt <= 30 and label == prev_label
        if not linked:
            start = t
            segments[label].append(None)
        hit = s >= cutoff
        alarm = hit and prev_hit and linked
        if alarm:
            row_alerts[label] += 1
            if segments[label][-1] is None:
                segments[label][-1] = (t-start).total_seconds()
        prev_hit, prev_time, prev_label = hit, t, label
    return segments, row_alerts
