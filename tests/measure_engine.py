#!/usr/bin/env python3
"""Measures the engine: transparency, clock noise against the published figures, and the size of the voicing."""
import ctypes, os, subprocess, sys
import numpy as np
from scipy import signal

HERE = os.path.dirname(os.path.abspath(__file__))
LIB = "/tmp/libjtengine.so"
subprocess.check_call(["g++", "-O2", "-std=c++17", "-shared", "-fPIC", os.path.join(HERE, "engine_c_api.cpp"), "-o", LIB])
lib = ctypes.CDLL(LIB)
dp = ctypes.POINTER(ctypes.c_double)
P = lambda a: a.ctypes.data_as(dp)
LAT = 32

def run(l, r=None, fs=48000., power=1, dist=1, rate=1, depth=1., noise=1., trim=1., delta=0,
        focus=1., weight=1., air=1., share=1., original=0):
    l = np.array(l, float); r = None if r is None else np.array(r, float)
    lib.jt_process(P(l), None if r is None else P(r), len(l), ctypes.c_double(fs), power, dist, rate,
                   ctypes.c_double(depth), ctypes.c_double(noise), ctypes.c_double(trim), delta,
                   *(ctypes.c_double(v) for v in (focus, weight, air, share)), original)
    return l, r

db = lambda x: 20 * np.log10(np.maximum(np.abs(x), 1e-30))
rms = lambda x: np.sqrt(np.mean(np.square(x)))
fails = []
def check(name, ok, info):
    print(("PASS " if ok else "FAIL ") + name + ": " + info)
    if not ok: fails.append(name)

def lufs(l, r, fs):
    f0, G, Q = 1681.974, 3.99984, 0.70718
    K = np.tan(np.pi * f0 / fs); Vh = 10 ** (G / 20); Vb = Vh ** 0.49967; a0 = 1 + K / Q + K * K
    b1 = [(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0]
    a1 = [1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0]
    K = np.tan(np.pi * 38.1355 / fs); Q = 0.50033; a0 = 1 + K / Q + K * K
    b2, a2 = [1, -2, 1], [1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0]
    z = sum(np.mean(signal.lfilter(b2, a2, signal.lfilter(b1, a1, c)) ** 2) for c in (l, r))
    return -0.691 + 10 * np.log10(z)

def programme(fs, seconds=16, seed=3):
    """A synthetic mix: centred kick, snare, bass and voice-like tone, wide pads, hats and a decorrelated reverb tail."""
    g = np.random.default_rng(seed); n = int(fs * seconds); t = np.arange(n) / fs
    L = np.zeros(n); R = np.zeros(n)
    def hit(at, s, pl, pr):
        i = int(at * fs); m = min(len(s), n - i)
        if m > 0: L[i:i + m] += pl * s[:m]; R[i:i + m] += pr * s[:m]
    k = np.arange(int(.35 * fs)) / fs
    kick = np.sin(2 * np.pi * (48 * k + 60 * .03 * (1 - np.exp(-k / .03)))) * np.exp(-k / .11)
    hp = signal.butter(2, 6000, "high", fs=fs); bp = signal.butter(2, [900, 7000], "band", fs=fs)
    for b in range(int(seconds * 2)):
        hit(b * .5, kick, .55, .55)
        if b % 2: hit(b * .5, signal.lfilter(*bp, g.standard_normal(len(k))) * np.exp(-k / .07), .33, .33)
        for q in range(2):
            pan = .35 if q else .65
            hit(b * .5 + q * .25, signal.lfilter(*hp, g.standard_normal(len(k))) * np.exp(-k / .025), .16 * pan, .16 * (1 - pan))
    env = .5 + .5 * np.sin(2 * np.pi * .4 * t)
    v = sum(np.sin(2 * np.pi * 220 * h * t + .3 * np.sin(2 * np.pi * 5 * t)) / h for h in range(1, 12)) * .10 * env
    bass = .2 * np.sin(2 * np.pi * 55 * t)
    L += v + bass; R += v + bass
    ir_n = int(1.2 * fs); d = np.exp(-np.arange(ir_n) / (.35 * fs))
    src = signal.lfilter(*signal.butter(1, 4000, fs=fs), L + R)
    for ch, s in ((L, 1), (R, 2)):
        ch += .0045 * np.sqrt(48000 / fs) * signal.fftconvolve(src, np.random.default_rng(s).standard_normal(ir_n) * d)[:n]
    pad = lambda ph: .05 * sum(np.sin(2 * np.pi * f * t + ph * f) for f in (330, 415.3, 493.9, 659.3))
    L += pad(.1); R += pad(1.7)
    k = .7 / max(np.abs(L).max(), np.abs(R).max())
    return L * k, R * k

# 1. Power off is a bit-exact delay
g = np.random.default_rng(0); x = g.uniform(-1, 1, 48000); y = g.uniform(-1, 1, 48000)
a, b = run(x, y, power=0)
check("power off null", np.array_equal(a[LAT:], x[:-LAT]) and np.array_equal(b[LAT:], y[:-LAT]), "bit-exact after 32 samples")

# 2. The reference against the published 701 figures, then the interface locked to it
fs = 48000; n = fs * 60; out = np.zeros(n); spectra = {}
for which, name in ((0, "701 reference"), (1, "interface crystal"), (2, "interface locked")):
    lib.jt_noise(P(out), n, ctypes.c_double(fs), which)
    f, S = signal.welch(out, fs, nperseg=fs * 6)
    got = {q: 10 * np.log10(np.mean(S[(f > q * .85) & (f < q * 1.15) & ((f < 50) | (np.abs(f % 70) > 1))]) * (2 * np.pi * 1e7) ** 2 / 2)
           for q in (1, 10, 100, 1000, 10000)}
    spectra[name] = got
    band = signal.sosfilt(signal.butter(2, 20, "high", fs=fs, output="sos"), out)[fs:]
    print(f"     {name:18s}" + "  ".join(f"{k} Hz {v:.1f}" for k, v in got.items()) + f" dBc/Hz, {rms(band) * 1e15:.0f} fs above 20 Hz")
got = spectra["701 reference"]
check("phase noise", -142 < got[100] < -139.5 and got[10000] < -150, "matches the published 701 limits")
check("loop", spectra["interface locked"][1] < spectra["interface crystal"][1] - 10
      and abs(spectra["interface locked"][1000] - spectra["interface crystal"][1000]) < 1, "follows the 701 at 1 Hz, own crystal at 1 kHz")

# 3. What the literal clock does to a full-scale 10 kHz tone, and the scaled version against theory
t = np.arange(fs * 4) / fs; tone = np.sin(2 * np.pi * 10000 * t)
for scale, name in ((1, "0 dB"), (1e4, "80 dB"), (1e5, "100 dB")):
    o, _ = run(tone, tone, depth=0, noise=scale)
    e = signal.sosfilt(signal.butter(2, 20, "high", fs=fs, output="sos"), (o[LAT:] - tone[:-LAT]))[fs:]
    print(f"     clock noise {name}: residual on a 0 dBFS 10 kHz tone {db(rms(e)) + 3.01:.1f} dB")
e0, _ = run(tone, tone, depth=0, noise=1)
check("literal clock residual", db(np.abs(e0[LAT:] - tone[:-LAT]).max()) < -120, f"peak {db(np.abs(e0[LAT:] - tone[:-LAT]).max()):.1f} dBFS")

# 4. Voicing on programme material, at every rate including DXD
for fs, idx in ((44100, 0), (48000, 1), (96000, 3), (192000, 5), (352800, 4)):
    if fs < 100000:
        L, R = programme(fs, 12)
    else:                                   # the same mix, upsampled, so only the engine's rate changes
        base = 44100 if fs % 44100 == 0 else 48000
        L, R = (signal.resample_poly(c, fs // base, 1) for c in programme(base, 8))
    ref = lufs(L, R, fs)
    sk = int(fs); s0, s1 = L[sk:-LAT], R[sk:-LAT]
    def measure(**k):
        l, r = run(L, R, fs=fs, rate=idx, **k)
        o0, o1 = l[sk + LAT:], r[sk + LAT:]
        return (lufs(l, r, fs) - ref, db(max(abs(l).max(), abs(r).max())) - db(max(abs(L).max(), abs(R).max())),
                db(rms(np.r_[o0 - s0, o1 - s1]) / rms(np.r_[s0, s1])),
                db(rms(o0 - o1) / rms(s0 - s1)), db(rms(o0 + o1) / rms(s0 + s1)))
    show = "loudness %+.2f LU, peak %+.2f dB, change %.1f dB, side %+.2f dB, mono %+.2f dB"
    d = measure()
    check(f"voicing {fs} Hz", np.isfinite(d).all() and abs(d[0]) < .15 and d[1] < 1.2, show % d)
    if fs == 48000:
        hp = signal.butter(4, 200, "high", fs=fs, output="sos")
        for o, name in ((1, "1.0"), (0, "1.1")):
            l, r = run(L, R, fs=fs, rate=idx, original=o)
            mud = signal.butter(3, [180, 450], "band", fs=fs, output="sos"); low = signal.butter(4, 110, fs=fs, output="sos")
            m = [db(rms(signal.sosfilt(mud, l - r)) / rms(signal.sosfilt(mud, L - R))), db(rms(signal.sosfilt(low, l + r)) / rms(signal.sosfilt(low, L + R))),
                 db(np.abs(signal.sosfilt(low, l + r)).max() / np.abs(signal.sosfilt(low, L + R)).max())]
            print(f"     {name} side 180-450 Hz {m[0]:+.2f} dB; centre under 110 Hz {m[1]:+.2f} dB, on kick peaks {m[2]:+.2f} dB")
            e = [rms(signal.sosfilt(hp, v)[sk:]) for v in (l - r, L - R)]
            q = np.abs(signal.sosfilt(hp, L + R)); quiet = signal.sosfilt(signal.butter(1, 8, fs=fs, output="sos"), q) < np.percentile(q, 40)
            tail = [rms(signal.sosfilt(hp, v)[LAT * k:][quiet[:len(quiet) - LAT * k]]) for v, k in ((l - r, 1), (L - R, 0))]
            print(f"     {name} side above 200 Hz {db(e[0] / e[1]):+.2f} dB overall, {db(tail[0] / tail[1]):+.2f} dB in the quiet moments")
        print("     1.0 voicing:  " + show % measure(original=1)); print("     200 % depth:  " + show % measure(depth=2.))
        for only in ("focus", "weight", "air"):
            print(f"     {only:6s} only:  " + show % measure(**{k: float(k == only) for k in ("focus", "weight", "air")}))
        for dist in (1, 0):
            a, b = L.copy(), R.copy()
            lib.jt_process_1_0(P(a), P(b), len(a), ctypes.c_double(fs), dist, idx, ctypes.c_double(1.), ctypes.c_double(0.))
            l, r = run(L, R, fs=fs, rate=idx, noise=0., dist=dist, original=1)
            e = max(np.abs(l - a).max(), np.abs(r - b).max())
            check(f"1.0 voicing, W/C {'on' if dist else 'off'}", e < 1e-12, f"largest difference from the 1.0 engine {db(e):.0f} dBFS")

# 5. Clock sharing: one clock leaves the centre untouched, separate clocks do not
fs = 48000; t = np.arange(fs * 4) / fs; tone = .5 * np.sin(2 * np.pi * 8000 * t)
for sh in (1., .992, .5, 0.):
    l, r = run(tone, tone, depth=0, noise=1e5, share=sh)
    print(f"     L/R lock {100 * sh:.1f} %: L-R error on a centred tone at +100 dB clock noise {db(rms(l - r)[None] / rms(tone))[0]:.1f} dB")
    if sh == 1: check("one clock keeps the centre", np.array_equal(l, r), "L and R identical")
a, b = run(tone, tone, noise=1e4, delta=2); c, d = run(tone, tone, noise=1e4, depth=0)
check("clock delta", np.allclose(a[LAT:], c[LAT:] - tone[:-LAT], atol=1e-12), "equals the re-timed signal minus the input")

# 6. Early in a chain: does the change survive a bus compressor, a saturator and a limiter?
fs = 48000; L, R = programme(fs, 12)
def follow(x, attack, release):
    out = np.empty_like(x); y = 0.; a, b = 1 - np.exp(-1 / (attack * fs)), 1 - np.exp(-1 / (release * fs))
    for i, v in enumerate(x):
        y += (a if v > y else b) * (v - y); out[i] = y
    return out
def chain(l, r):
    lev = db(follow(np.maximum(abs(l), abs(r)), .010, .150)); g = 10 ** (-np.maximum(lev + 14, 0) * .5 / 20)      # 2:1 bus compressor
    l, r = (np.tanh(1.4 * c * g) / 1.4 for c in (l, r))                                                       # saturation
    g = np.minimum(1, .6 / follow(np.maximum(np.maximum(abs(l), abs(r)), 1e-9), 1e-5, .08))                  # limiter
    return l * g, r * g
low = signal.butter(4, 110, fs=fs, output="sos"); mud = signal.butter(3, [180, 450], "band", fs=fs, output="sos"); direct = signal.butter(4, 1500, "high", fs=fs, output="sos")
def features(l, r):
    m, sd = l + r, l - r
    f = lambda q, v: db(rms(signal.sosfilt(q, v)[fs:]))
    return np.array([db(np.percentile(np.abs(signal.sosfilt(low, m)[fs:]), 99.5)), f(mud, sd), f(direct, sd)]) - f(mud, m)
a, b = run(L, R)
before = features(a[LAT:], b[LAT:]) - features(L[:-LAT], R[:-LAT])
wet, dry = chain(a, b), chain(L, R)
after = features(wet[0][LAT:], wet[1][LAT:]) - features(dry[0][:-LAT], dry[1][:-LAT])
show = "kick %+.2f dB, side mud %+.2f dB, side above 1.5 kHz %+.2f dB"
print("     change going into the chain: " + show % tuple(before)); print("     change left after the chain:  " + show % tuple(after))
check("survives the chain", after[0] > .5 * before[0] and after[2] > .5 * before[2], f"{100 * after[0] / before[0]:.0f} % of the kick and {100 * after[2] / before[2]:.0f} % of the side detail is left")

# 7. Silence, tiny signals and steps stay finite and quiet
z = np.zeros(48000); l, r = run(z, z); check("silence", np.abs(l).max() == 0, "output is exactly zero")
hot = np.sign(np.sin(2 * np.pi * 50 * np.arange(96000) / 48000)); l, r = run(hot, -hot, depth=2., noise=1e5)
check("stress", np.isfinite(l).all() and np.abs(l).max() < 5, f"peak {np.abs(l).max():.2f}")
sys.exit(bool(fails))
