#!/usr/bin/env python3
"""Standalone replicas of QuadFunctionGenerator frozen maths (Control Spec + Swift)."""
import math

fails = []
def chk(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond: fails.append(name)

# Shape laws + endpoints/means.
def shape(idx, x):
    x = max(0.0, min(1.0, x))
    return math.sqrt(x) if idx == 0 else (x * x if idx == 2 else x)
def inv_shape(idx, y):
    y = max(0.0, min(1.0, y))
    return y * y if idx == 0 else (math.sqrt(y) if idx == 2 else y)

for idx, nm in [(0, "Log"), (1, "Linear"), (2, "Exp")]:
    chk(f"{nm} endpoints shape(0)=0 shape(1)=1", shape(idx, 0.0) == 0.0 and shape(idx, 1.0) == 1.0)
    chk(f"{nm} inverse round-trips", all(abs(inv_shape(idx, shape(idx, x/10)) - x/10) < 1e-9 for x in range(11)))
chk("Log mean > Linear mean > Exp mean", shape(0, .25) > shape(1, .25) > shape(2, .25))

# AHR fall-from-value: fall phase = inverseShape(1 - value).
for idx in range(3):
    for val in (0.2, 0.5, 0.8, 1.0):
        ph = inv_shape(idx, 1 - val)
        chk(f"AHR fall-from-value idx{idx} v{val} starts at value", abs((1 - shape(idx, ph)) - val) < 1e-9)

# CV time law: t = max(0.001, knob * 2^cv).
def eff_t(knob, cv): return max(0.001, knob * (2.0 ** cv))
chk("CV law table", eff_t(0.1, 0) == 0.1 and abs(eff_t(0.1, 1) - 0.2) < 1e-12
    and abs(eff_t(0.1, -1) - 0.05) < 1e-12 and eff_t(0.001, -3) == 0.001)

# Output laws.
def uni(v, lvl): return max(0.0, min(1.0, v)) * lvl * 10.0
def bip(v, lvl):
    u = max(0.0, min(1.0, v)) * lvl
    return max(-10.0, min(10.0, (u * 2 - lvl) * 5.0))
chk("unipolar endpoints", uni(1, 1) == 10.0 and uni(0, 1) == 0.0 and uni(1, 0.5) == 5.0)
chk("bipolar endpoints/centre", bip(1, 1) == 5.0 and bip(0, 1) == -5.0 and bip(0.5, 1) == 0.0)

# EOC pulse length in samples at common rates (2 ms).
for sr in (44100, 48000, 96000):
    n = max(1, round(sr * 0.002))
    chk(f"EOC {sr}Hz -> {n} samples ({n/sr*1000:.2f}ms)", abs(n / sr - 0.002) < 0.00002)

# Mode state traces (replica, linear shape, sr=1000 for speed).
sr = 1000.0
class FG:
    def __init__(self): self.stage, self.phase, self.value, self.last = 0, 0.0, 0.0, False
    def step(self, mode, gate, clock_rise=False, riseT=0.01, fallT=0.02, shape_idx=1):
        high, rise, fall = gate, gate and not self.last, (not gate) and self.last
        self.last = gate
        rs, fs = 1/(riseT*sr), 1/(fallT*sr)
        eoc = False
        if mode == 0:
            if rise: self.stage, self.phase = 1, 0.0
            if self.stage == 1:
                self.phase += rs
                if self.phase >= 1: self.value, self.stage, self.phase = 1.0, 3, 0.0
                else: self.value = shape(shape_idx, self.phase)
            elif self.stage == 3:
                self.phase += fs
                if self.phase >= 1: self.phase, self.value, self.stage, eoc = 0.0, 0.0, 0, True
                else: self.value = 1 - shape(shape_idx, self.phase)
            else: self.value = 0.0
        elif mode == 1:
            if rise: self.stage, self.phase = 1, 0.0
            if fall and self.stage not in (0, 3):
                self.phase, self.stage = inv_shape(shape_idx, 1 - self.value), 3
            if self.stage == 1:
                self.phase += rs
                if self.phase >= 1:
                    self.value = 1.0
                    self.stage = 2 if high else 3
                    if self.stage == 3: self.phase = 0.0
                else: self.value = shape(shape_idx, self.phase)
            elif self.stage == 2:
                self.value = 1.0
                if not high: self.stage, self.phase = 3, 0.0
            elif self.stage == 3:
                self.phase += fs
                if self.phase >= 1: self.phase, self.value, self.stage, eoc = 0.0, 0.0, 0, True
                else: self.value = 1 - shape(shape_idx, self.phase)
            else: self.value = 0.0
        else:
            if rise or clock_rise: self.stage, self.phase = 1, 0.0
            if self.stage == 0: self.stage, self.phase = 1, 0.0
            if self.stage == 1:
                self.phase += rs
                if self.phase >= 1: self.value, self.stage, self.phase = 1.0, 3, 0.0
                else: self.value = shape(shape_idx, self.phase)
            elif self.stage == 3:
                self.phase += fs
                if self.phase >= 1: self.value, self.stage, self.phase, eoc = 0.0, 1, 0.0, True
                else: self.value = 1 - shape(shape_idx, self.phase)
        return eoc

f = FG(); eocs = 0
for i in range(200): eocs += f.step(0, i < 15)
chk("AD one-shot: single EOC, ends idle at 0", eocs == 1 and f.stage == 0 and f.value == 0.0)

f = FG(); peak_hold = False
for i in range(50): f.step(1, True)
peak_hold = f.stage == 2 and f.value == 1.0
chk("AHR holds at peak while gate high", peak_hold)
eoc_done = False
for i in range(100): eoc_done = f.step(1, False) or eoc_done
chk("AHR falls on gate fall, ends idle with EOC", eoc_done and f.stage == 0)

f = FG(); eocs = sum(f.step(2, False) for _ in range(500))
chk(f"Cycle loops with repeated EOCs ({eocs})", eocs >= 10)

print("FAILURES:", fails if fails else "none")
raise SystemExit(1 if fails else 0)
