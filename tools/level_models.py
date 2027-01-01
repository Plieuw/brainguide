#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Measure and equalize model loudness: prints the spread, or with --write
updates the LOUDNESS and FORCED lines in core/models.h. Needs numpy and a C compiler."""
import math, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
MODELS = "core/models.h"
SOURCES = "core/wind.c core/organism.c core/critter.c core/sine.c core/allpass.c dsp/vector_waveguide.c dsp/resonator.c dsp/string_tail.c dsp/solid.c dsp/space.c dsp/choir.c dsp/warp.c dsp/twist.c dsp/knots.c dsp/cross.c dsp/sympathy.c dsp/fold.c".split()
TARGET = 73.0                      # dB re 1 LSB, loudest 200 ms
f = np.fft.rfftfreq(48000, 1 / 48000)
z = np.exp(-2j * np.pi * f / 48000)
biquad = lambda b, a: abs((b[0] + b[1] * z + b[2] * z * z) / (1 + a[0] * z + a[1] * z * z))
WEIGHT = biquad([1.53512485958697, -2.69169618940638, 1.19839281085285], [-1.69065929318241, 0.73248077421585]) \
    * biquad([1, -2, 1], [-1.99004745483398, 0.99007225036621])
def loudness(x):
    y = np.fft.irfft(np.fft.rfft(x) * WEIGHT, 48000)
    sums = np.cumsum(np.concatenate(([0.0], y * y)))
    return 10 * math.log10((sums[9600:] - sums[:-9600]).max() / 9600 + 1)
def render(*what):                     # models in parallel, a few at a time
    part = lambda m: subprocess.run(["build/level_models", str(m), str(m + 1), *what], capture_output=True, check=True).stdout
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        return b"".join(pool.map(part, range(30)))
def measure():
    subprocess.check_call(["cc", "-O2", "-std=c99", "tools/level_models.c", *SOURCES, "-o", "build/level_models"])
    raw = render()
    x = np.frombuffer(raw, "<i2").reshape(30, 7, 48000).astype(float)
    return np.array([[loudness(v) if v.any() else np.nan for v in m] for m in x]), abs(x).max(-1)
def measure_past():
    raw = render("past")
    x = np.frombuffer(raw, "<i2").reshape(30, 2, 3, 48000).astype(float)
    l = np.array([[[loudness(v) if v.any() else np.nan for v in n] for n in m] for m in x])
    return np.nanmean(l[:, :, 1:] - l[:, :, :1], 1)     # louder than natural by, dB
def table(kind):                         # lines LOUDNESS(...) or FORCED(...), one for each model
    return np.array([[int(v) for v in row.split(",")] for row in re.findall(r"^%s\((.*)\)$" % kind, open(MODELS).read(), re.M)])
def write(kind, new):
    rows = iter(new); text = open(MODELS).read()
    text = re.sub(r"^%s\(.*\)$" % kind, lambda _: "%s(%s)" % (kind, ",".join(map(str, next(rows)))), text, flags=re.M)
    open(MODELS, "w").write(text)
def show(l):
    m = np.nanmean(l, 1)
    print(f"model means {m.min():.1f} to {m.max():.1f} dB, all notes {np.nanmin(l):.1f} to {np.nanmax(l):.1f} dB")
if __name__ == "__main__":
    subprocess.check_call(["mkdir", "-p", "build"])
    l, _ = measure(); show(l)
    for _ in range(4 if "--write" in sys.argv else 0):
        old = table("LOUDNESS")
        new = old + np.where(np.isnan(l), 0, (TARGET - l) * 8)
        for m in range(30):                  # notes out of range copy their neighbour
            good = np.flatnonzero(~np.isnan(l[m]))
            new[m] = [new[m][good[abs(good - k).argmin()]] for k in range(7)]
        new = np.clip(np.rint(new), -120, 120).astype(int)
        write("LOUDNESS", new)
        l, _ = measure(); show(l)
    past = measure_past()
    for _ in range(4 if "--write" in sys.argv else 0):   # louder when forced, but only a little
        old = table("FORCED")
        new = np.clip(np.rint(old + (np.array([1.0, 2.0]) - past) * 8), -120, 60).astype(int)
        write("FORCED", new)
        measure(); past = measure_past()
    print("forced, against natural:", *(f"{a:+.1f}/{b:+.1f}" for a, b in past), "dB")
