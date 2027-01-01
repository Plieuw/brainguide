#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Measure and equalize model loudness: prints the spread, or with --write
updates the LOUDNESS, FORCED and TRIM lines in core/models.h, or with --trim only the last. Needs numpy and a C compiler."""
import math, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
MODELS = "core/models.h"
SOURCES = "core/wind.c core/organism.c core/critter.c core/sine.c core/allpass.c dsp/vector_waveguide.c dsp/resonator.c dsp/string_tail.c dsp/solid.c dsp/space.c dsp/choir.c dsp/warp.c dsp/twist.c dsp/knots.c dsp/cross.c dsp/sympathy.c dsp/fold.c".split()
TARGET = 73.0                      # dB re 1 LSB, loudest 200 ms
PLAY_TARGET = 72.5                 # the same for what is played, halfway the mean and the loudest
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
    subprocess.check_call(["cc", "-O2", "-std=c99", "-DBG_UNTRIMMED", "tools/level_models.c", *SOURCES, "-o", "build/level_models"])
    raw = render()
    x = np.frombuffer(raw, "<i2").reshape(30, 7, 48000).astype(float)
    return np.array([[loudness(v) if v.any() else np.nan for v in m] for m in x]), abs(x).max(-1)
def measure_past():
    raw = render("past")
    x = np.frombuffer(raw, "<i2").reshape(30, 2, 3, 48000).astype(float)
    l = np.array([[[loudness(v) if v.any() else np.nan for v in n] for n in m] for m in x])
    return np.nanmean(l[:, :, 1:] - l[:, :, :1], 1)     # louder than natural by, dB
# As it is played on the module: its own life, the reverb, notes up and down. At noon struck twice a second, at noon
# with nothing plugged in, and struck with the knobs in four other places. See level_play.c.
SCENES = ((0, .4), (1, .3), (2, .075), (3, .075), (4, .075), (5, .075))
def played(scenes):
    subprocess.check_call(["cc", "-O2", "-std=c99", "-I.", "tools/level_play.c", "ui/controls.c", *SOURCES, "-o", "build/level_play"])
    def one(what):
        raw = subprocess.run(["build/level_play", *map(str, what)], capture_output=True, check=True).stdout
        x = np.frombuffer(raw, "<i2").reshape(-1, 2).astype(float)
        weight = np.interp(np.fft.rfftfreq(len(x), 1 / 48000), np.arange(len(WEIGHT)), WEIGHT)
        sums = np.cumsum(np.r_[0, sum(np.fft.irfft(np.fft.rfft(c) * weight, len(x)) ** 2 for c in x.T) / 2])
        long_ = (sums[19200::4800] - sums[:-19200:4800]) / 19200; short = (sums[9600::2400] - sums[:-9600:2400]) / 9600
        long_ = long_[long_ > 1]; long_ = long_[long_ > long_.mean() * .1]      # silence between notes does not count
        return 5 * math.log10(long_.mean() + 1) + 5 * math.log10(short.max() + 1)  # halfway the mean and the loudest moment
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        l = np.array(list(pool.map(one, [(m, s) for m in range(30) for s in scenes]))).reshape(30, -1)
    return l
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
    plays = "--write" in sys.argv or "--trim" in sys.argv
    used = ~np.isnan(l)                      # notes a model has
    for n in range(4 if plays else 1):       # first every octave as loud as the others of the same model
        o = np.where(used, played(range(10, 17)), np.nan); off = o - np.nanmean(o, 1)[:, None]
        print(f"played, octaves of one model: up to {np.nanmax(np.ptp(np.nan_to_num(off), 1)):.1f} dB apart, {np.nanstd(off):.1f} on average")
        if n == 3 or not plays: break
        new = table("TRIM") - np.nan_to_num(off) * 8 * .8
        for m in range(30):
            good = np.flatnonzero(used[m]); new[m] = [new[m][good[abs(good - k).argmin()]] for k in range(7)]
        write("TRIM", np.clip(np.rint(new), -120, 120).astype(int))
    for n in range(4 if plays else 1):       # and then the models
        all_ = played([s for s, _ in SCENES]) @ [w for _, w in SCENES]
        print(f"played: {all_.min():.1f} to {all_.max():.1f} dB")
        if n == 3 or not plays: break
        write("TRIM", np.clip(np.rint(table("TRIM") + (PLAY_TARGET - all_)[:, None] * 8), -120, 120).astype(int))
    print("forced, against natural:", *(f"{a:+.1f}/{b:+.1f}" for a, b in past), "dB")
