#!/usr/bin/env python3
"""Test through the wall.

Usage: wifi_waves_wall.py FILE.npz [get-ready s] [phase length s] [number of phases]

A person alternates the phases: walk, stand still, walk, stand still... The motors are not involved.
"""

import sys
import time

import numpy as np
import wifi_waves

out = sys.argv[1]
READY = float(sys.argv[2]) if len(sys.argv) > 2 else 60
PHASE = float(sys.argv[3]) if len(sys.argv) > 3 else 30
PHASES = int(sys.argv[4]) if len(sys.argv) > 4 else 6


def score(a, s, t, window=1.5, step=0.25):
    """How much the shape of the signal changes in 1.5 s, minus the noise of single packets."""
    means = []
    noise = []
    for k in range(6):
        m = (s > t - window + k * step) & (s <= t - window + (k + 1) * step)
        if m.sum() > 4:
            means.append(a[m].mean(0))
            noise.append(a[m].var(0) / m.sum())
    if len(means) < 4:
        return np.nan
    return float(np.sqrt(max((np.var(means, 0, ddof=1) - np.mean(noise, 0)).mean(), 0)) * 100)


listener = wifi_waves.Listener(wifi_waves.IP)
parts = []
t0 = last = time.time()  # last: when the newest samples came
print("start", time.strftime("%T"), flush=True)
try:
    while time.time() - t0 < READY + PHASE * PHASES + 2:
        time.sleep(0.5)
        try:
            parts.append(listener.new_packets())
            if len(parts[-1]):
                last = time.time()
        except Exception as e:
            print("the robot does not answer:", str(e)[:60], flush=True)
            time.sleep(1)
            try:
                listener.turn_on_again()
            except Exception:
                pass
finally:
    listener.close()
if not any(map(len, parts)):
    sys.exit("no samples")
b = np.concatenate(parts)
s = (b["ms"] - float(b["ms"][-1])) / 1000 + (last - t0)
np.savez_compressed(out, b=b, s=s, ready=READY, phase=PHASE, phases=PHASES)
a = wifi_waves.amplitudes(b)
print("packets", len(b), "signal", round(float(b["dbm"].mean())), "dBm")
walking = []
still = []
for k in range(PHASES):
    seconds = np.arange(READY + k * PHASE + 4, READY + (k + 1) * PHASE - 1, 1.0)
    v = np.array([score(a, s, x) for x in seconds])
    (still if k % 2 else walking).extend(v[~np.isnan(v)])
    label = "still  " if k % 2 else "walking"
    print(
        label,
        "phase",
        k + 1,
        "median",
        round(float(np.nanmedian(v)), 2),
        "max",
        round(float(np.nanmax(v)), 2),
    )
walking, still = np.array(walking), np.array(still)
p = float((walking[:, None] > still).mean() + 0.5 * (walking[:, None] == still).mean())
print(
    "probability that 'walking' is above 'still':", round(p, 2), "(0.5 = feels nothing, 1 = always)"
)
