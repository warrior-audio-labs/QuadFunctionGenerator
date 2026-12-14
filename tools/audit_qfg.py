#!/usr/bin/env python3
"""Panel/dead-control audit for QuadFunctionGenerator. Exit 1 on any hit."""
import json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
cpp = (ROOT / "src" / "QuadFunctionGenerator.cpp").read_text()
svg = (ROOT / "res" / "QuadFunctionGenerator.svg").read_text()
fail = []

pat = re.compile(r"add(Param|Input|Output)\(create(?:Param|Input|Output)Centered<([A-Za-z0-9]+)>\(Vec\(([\d.]+)f,\s*([\d.]+)f\), module, QuadFunctionGenerator::([A-Z0-9_]+)\)\)")
creations = []
for m in pat.finditer(cpp):
    kind, widget, x, y, ident = m.group(1), m.group(2), float(m.group(3)), float(m.group(4)), m.group(5)
    r = 14 if "Knob" in widget else 11
    creations.append((ident, x, y, r, kind))

if len(creations) != 43:
    fail.append(f"widget count {len(creations)} != 43 (3 header + 40 channel)")
ids = [c[0] for c in creations]
if len(set(ids)) != len(ids):
    fail.append("duplicate widget IDs")
for ident, x, y, r, _k in creations:
    if x - r < 0 or x + r > 630 or y - r < 0 or y + r > 380:
        fail.append(f"out of bounds {ident} at ({x},{y}) r{r}")
for i in range(len(creations)):
    for j in range(i + 1, len(creations)):
        n1, x1, y1, r1, _ = creations[i]
        n2, x2, y2, r2, _ = creations[j]
        if abs(y1 - y2) < r1 + r2 and abs(x1 - x2) < r1 + r2:
            fail.append(f"overlap {n1} / {n2}")
keys = [(y, x) for _n, x, y, _r, _k in creations]
if keys != sorted(keys):
    fail.append("creation order is not monotonic by (y,x)")

for lab in ["Clock Source", "BPM", "Clock In", "Gate", "Mode", "Rise", "Rise CV", "Fall", "Fall CV", "Shape", "Level", "CV Out", "EOC Out"]:
    if lab not in svg:
        fail.append(f"SVG label missing: {lab}")

all_ids = ["CLOCK_SOURCE_PARAM", "BPM_PARAM", "CLOCK_INPUT"]
for c in range(1, 5):
    for suf in ["MODE_PARAM", "RISE_PARAM", "FALL_PARAM", "SHAPE_PARAM", "LEVEL_PARAM", "GATE_INPUT", "RISE_CV_INPUT", "FALL_CV_INPUT", "CV_OUTPUT", "EOC_OUTPUT"]:
        all_ids.append(f"CH{c}_{suf}")
for ident in all_ids:
    n = len(re.findall(rf"\b{ident}\b", cpp))
    if n < 3:
        fail.append(f"possibly dead control {ident}: only {n} references")

for tok in ["modeIds[c]", "riseIds[c]", "fallIds[c]", "shapeIds[c]", "levelIds[c]", "gateIds[c]", "riseCvIds[c]", "fallCvIds[c]", "cvOutIds[c]", "eocOutIds[c]"]:
    if tok not in cpp:
        fail.append(f"process token missing: {tok}")

man = json.loads((ROOT / "plugin.json").read_text())
if man.get("version") != "2.0.0" or man.get("slug") != "QuadFunctionGenerator" or man["modules"][0]["slug"] != "QuadFunctionGenerator":
    fail.append(f"manifest wrong: {man.get('slug')} {man.get('version')}")

if fail:
    print("AUDIT FAIL:")
    for f in fail:
        print(" -", f)
    sys.exit(1)
print(f"AUDIT CLEAN: {len(creations)} widgets (22 params, 13 inputs, 8 outputs), bounds/overlaps/order/labels/dead-controls/manifest OK")
