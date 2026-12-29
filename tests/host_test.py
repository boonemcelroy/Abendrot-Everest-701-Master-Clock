#!/usr/bin/env python3
"""Loads the built VST3 in a real host (pedalboard) and checks it end to end.   python3 host_test.py "Japan Time.vst3" """
import sys, time
import numpy as np
from pedalboard import load_plugin
sys.path.insert(0, __file__.rsplit("/", 1)[0])

p = load_plugin(sys.argv[1]); print(p.name, list(p.parameters))
defaults = dict(bypass=False, w_c_distribution=True, word_clock="Follow Session", depth=100, weight=100, focus=100, air=100,
                l_r_lock=100, clock_noise_db=0, output_db=0, delta_listen=False, clock_delta_listen=False, voicing="1.1")
wrong = {k: getattr(p, k) for k, v in defaults.items() if str(getattr(p, k)) not in (str(v), str(float(v)) if not isinstance(v, str) else v)}
assert set(defaults) == set(p.parameters); print("PASS defaults" if not wrong else f"FAIL defaults {wrong}")
g = np.random.default_rng(1); bad = bool(wrong)
def check(n, ok, i):
    global bad; bad |= not ok; print(("PASS " if ok else "FAIL ") + n + ": " + i)
for fs in (44100, 96000, 192000, 352800):
    x = (g.standard_normal((2, fs * 2)) * .1).astype(np.float32)
    p.bypass = True;  y = p(x, fs, reset=True)
    n = min(x.shape[1], y.shape[1])
    check(f"bypass {fs}", np.array_equal(x[:, :n], y[:, :n]), "bit-exact and aligned, so the 32-sample latency is reported")
    p.bypass = False; p.depth = 0.0; y = p(x, fs, reset=True)
    e = np.abs(x[:, fs // 4:] - y[:, fs // 4:]).max()
    check(f"clock only {fs}", e < 1e-6, f"largest difference {20 * np.log10(max(e, 1e-12)):.0f} dBFS")
    p.depth = 100.0; t = time.time(); y = p(x, fs, reset=True); dt = time.time() - t
    d = np.sqrt(np.mean((x - y) ** 2) / np.mean(x ** 2))
    check(f"active {fs}", np.isfinite(y).all() and -45 < 20 * np.log10(d) < -10, f"change {20 * np.log10(d):.1f} dB, CPU {100 * dt / 2:.1f}% of one core")
sys.exit(int(bad))
