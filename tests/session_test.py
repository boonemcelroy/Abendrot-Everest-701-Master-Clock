#!/usr/bin/env python3
"""Checks that a session saved by 1.0 keeps its sound.   python3 session_test.py OLD.vst3 NEW.vst3"""
import subprocess, sys
import numpy as np

CHILD = '''
import sys, numpy as np
from pedalboard import load_plugin
p = load_plugin(sys.argv[1]); mode = sys.argv[2]
if mode == "save":
    p.depth = 140.0; p.output_db = -1.5
    open("/tmp/jt.state", "wb").write(p.raw_state)
elif mode == "load":
    p.raw_state = open("/tmp/jt.state", "rb").read()
g = np.random.default_rng(1); t = np.arange(96000) / 48000
x = (np.stack([np.sin(2 * np.pi * 60 * t) * (t % .5 < .1), np.sin(2 * np.pi * 440 * t)]) * .3 + g.standard_normal((2, 96000)) * .05).astype(np.float32)
np.save(sys.argv[3], p(x, 48000, reset=True)); print(mode, getattr(p, "voicing", "-"), p.depth, p.output_db)
'''
def go(plugin, mode, out):
    print(subprocess.check_output([sys.executable, "-c", CHILD, plugin, mode, out], text=True).strip())
    return np.load(out)
old, new = go(sys.argv[1], "save", "/tmp/a.npy"), go(sys.argv[2], "load", "/tmp/b.npy")
fresh = go(sys.argv[2], "fresh", "/tmp/c.npy")
d = np.abs(old - new).max()
print(("PASS" if d < 1e-6 else "FAIL"), f"1.0 session in 1.1: largest difference {20 * np.log10(d + 1e-12):.0f} dBFS; a fresh 1.1 differs by {20 * np.log10(np.abs(old - fresh).max()):.0f} dBFS")
sys.exit(int(d >= 1e-6))
