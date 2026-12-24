# how far apart do scans sound? measure.py probe.f32 planets spots [seconds]
# The same yardstick as the 0.5.0 audit: the shape of the spectrum, how full of holes it is, and how it pulses.
import sys, numpy as np
P, S = int(sys.argv[2]), int(sys.argv[3]); N = int((float(sys.argv[4]) if len(sys.argv) > 4 else 2) * 48000)
f = np.fft.rfftfreq(N, 1 / 48000); g = np.geomspace(40, 14000, 28)
def feat(m2):
    m = m2.mean(1); spec = np.abs(np.fft.rfft(m)) ** 2; T = spec.sum() + 1e-12
    b = np.array([spec[(f >= lo) & (f < hi)].sum() for lo, hi in zip(g[:-1], g[1:])]) / T
    e = np.sqrt((m[:N // 200 * 200].reshape(200, -1) ** 2).mean(1)); e = e / (e.mean() + 1e-9); M = np.abs(np.fft.rfft(e - e.mean()))[:40] / 200
    return np.concatenate([np.sqrt(b) * 3, np.sort(e)[::8] * .35, M * 1.5])
a = np.fromfile(sys.argv[1], np.float32).reshape(P * S, N, 2)
F = np.array([feat(x) for x in a]); X = np.linalg.norm(F[:, None] - F[None], axis=2)
who = np.repeat(np.arange(P), S); same = who[:, None] == who[None]; off = ~np.eye(P * S, dtype=bool)
inside, across = X[same & off].mean(), X[~same].mean()
per = np.array([X[i * S:(i + 1) * S, i * S:(i + 1) * S][~np.eye(S, dtype=bool)].mean() for i in range(P)])
near = X[same & off].reshape(P * S, S - 1).min(1)
print("two spots on one planet %.2f   two planets %.2f   ratio %.2f" % (inside, across, across / inside))
print("per planet, spots apart: least %.2f, middle %.2f, most %.2f    spots with a near twin (<0.5): %.0f%%" % (per.min(), np.median(per), per.max(), 100 * (near < .5).mean()))
