#!/usr/bin/env python3
"""Dependency-free offline FFT check of a waveguide geometric frequency shift."""
import cmath
import math
import subprocess
import sys

def fft(samples):
    a = [complex(x) for x in samples]
    n = len(a)
    j = 0
    for i in range(1, n):
        b = n >> 1
        while j & b:
            j ^= b
            b >>= 1
        j ^= b
        if i < j:
            a[i], a[j] = a[j], a[i]
    size = 2
    while size <= n:
        half = size // 2
        step = cmath.exp(-2j * math.pi / size)
        for k in range(0, n, size):
            w = 1
            for i in range(half):
                x, y = a[k+i], w*a[k+i+half]
                a[k+i], a[k+i+half] = x+y, x-y
                w *= step
        size *= 2
    return [abs(x) for x in a[:n//2]]

def peak(samples, lo, hi):
    mag = fft(samples)
    hz = 48000 / len(samples)
    k = max(range(math.ceil(lo/hz), math.floor(hi/hz)+1), key=mag.__getitem__)
    a,b,c = (math.log(max(mag[i],1e-12)) for i in (k-1,k,k+1))
    d = 0.5*(a-c)/(a-2*b+c)
    return (k+d)*hz

def main():
    data = subprocess.check_output([sys.argv[1], "--spectrum"], text=True)
    a,b,c = list(zip(*(tuple(map(int,line.split(","))) for line in data.splitlines())))
    f0, f1, f2 = peak(a,180,270),peak(b,280,380),peak(c,90,135)
    ratio=f1/f0
    print(f"Offline 16384-point FFT: base {f0:.2f} Hz -> shifted {f1:.2f} Hz, ratio {ratio:.5f}")
    print(f"Inverted reflection without changing length: {f2:.2f} Hz (half-frequency resonance)")
    assert abs(f0-220)<2 and abs(f1-330)<2 and abs(ratio-1.5)<.01 and abs(f2-110)<2

if __name__ == "__main__":
    main()
