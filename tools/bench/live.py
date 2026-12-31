# SPDX-License-Identifier: GPL-3.0-only
# How far apart the models stay while they are played. Usage: see run.sh
import glob, re, sys
import numpy as np
names = "Stentor Worm Jelly Anemone Diatom Xylem Paramecium Tadpoles Lamprey Folds Fern Neuron TreeRings Roots Cochlea Feather Moth Amoeba Mitosis Mycelium Heart Fishbone Tortoise Flytrap Dandelion Toadstool Sunflower Manta Beetle Tendril".split()
files = sorted(glob.glob(sys.argv[1] + "_*"), key=lambda f: int(re.search(r"(\d+)$", f)[1]))
x = np.concatenate([np.fromfile(f, "<i2") for f in files]).reshape(30, 7, 67200).astype(float)
W, STEP = 2048, 1024
cuts = 62.5 * 2 ** (np.arange(26) / 3)
frames = np.lib.stride_tricks.sliding_window_view(x, W, -1)[:, :, ::STEP] * np.hanning(W)
f = np.arange(W // 2 + 1) * 48000 / W
power = np.empty(frames.shape[:3] + (25,))
for m in range(30):
    s = abs(np.fft.rfft(frames[m])) ** 2
    power[m] = np.stack([s[..., (f >= a) & (f < max(b, a + 24))].sum(-1) for a, b in zip(cuts, cuts[1:])], -1)
level = 10 * np.log10(power.sum(-1) + 1e3)
level = np.maximum(level - level.max(-1, keepdims=True), -40)
shape = 10 * np.log10(power / (power.sum(-1, keepdims=True) + 1e3) + 10 ** -4.5)
heard = level > -39
def apart(a, b):          # rms over time and bands of colour, and of the loudness curve
    both = (heard[a] | heard[b])[..., None]
    d = ((shape[a] - shape[b]) ** 2 * both).sum((-1, -2)) / (both.sum((-1, -2)) * 25 + 1e-9)
    return np.sqrt(d + ((level[a] - level[b]) ** 2).mean(-1) / 2)
D = np.array([[apart(a, b) for b in range(30)] for a in range(30)])       # model, model, gesture
near = D.mean(-1) + 99 * np.eye(30)
def pitch(y, f0):         # cents from f0: where the first three partials fit best together
    n = 1 << 20
    s = abs(np.fft.rfft(y * np.hanning(len(y)), n)) ** 2
    cents = np.arange(-60, 60.5, .5)
    fit = sum(np.interp(k * f0 * 2 ** (cents / 1200) * n / 48000, np.arange(len(s)), s) for k in (1, 2, 3))
    return cents[fit.argmax()]
env = np.sqrt(np.maximum((x ** 2).reshape(30, 7, 700, 96).mean(-1), 1e-9))
print("closest pair while playing %.1f dB, mean nearest %.1f dB" % (near.min(), near.min(1).mean()))
for m in range(30):
    e = env[m, 0]
    top = np.convolve(e, np.ones(5) / 5, "same").max()
    attack = 2 * np.argmax(e > .9 * top)
    tail = env[m, 0, 450:]
    below = np.nonzero(tail > tail[:10].mean() * .1)[0]
    solo = np.sqrt(((shape[m, 0] - shape[m, 1]) ** 2)[heard[m, 0]].mean())
    print("%-11s nearest %-10s %4.1f  attack %3d ms  after release -20 dB in %3d ms  pitch %s  from own solo %4.1f" % (
        names[m], names[near[m].argmin()], near[m].min(), attack, 2 * (below[-1] + 1) if len(below) else 0,
        "%+5.1f ct" % pitch(x[m, 1, 9600:40800], 220.) if m < 20 and m != 18 else "       -", solo))
