# Quad Function Generator Control Spec (frozen build contract)

Frozen 2026-12-14. Implements `QuadFunctionGenerator_Design_Spec.md`.
Manifest version must meet the VCV Rack ABI major requirement
(currently major 2; use 2.0.0) — suite AGENTS.md packaging gate.

## Frozen parameter IDs (creation = panel order)

Global (2):
1. CLOCK_SOURCE_PARAM — CKSS "Clock Source" {Internal, External}, default 0.
2. BPM_PARAM — RoundBlackKnob "BPM", 20–330, default 120, unit " BPM".

Per channel c ∈ 1..4 (5 each, in this order):
3. CH{c}_MODE_PARAM — CKSSThree "Channel {c} Mode"
   {AD, AHR, Cycle, Bipolar LFO}, default 0 (AD).
4. CH{c}_RISE_PARAM — RoundBlackKnob log "Channel {c} Rise",
   1 ms–20 s (0–1 log fraction), default 100 ms, spoken ms/s.
5. CH{c}_FALL_PARAM — RoundBlackKnob log "Channel {c} Fall",
   1 ms–20 s, default 200 ms, spoken ms/s.
6. CH{c}_SHAPE_PARAM — CKSSThree "Channel {c} Shape"
   {Log, Linear, Exp}, default 1 (Linear).
7. CH{c}_LEVEL_PARAM — RoundBlackKnob "Channel {c} Level", 0–100%, default 100%.

PARAMS_LEN = 22.

## Frozen input/output IDs (creation = panel order)

Inputs: CLOCK_INPUT "Clock Input" (global, created after global params);
per channel c: CH{c}_GATE_INPUT "Channel {c} Gate Input",
CH{c}_RISE_CV_INPUT "Channel {c} Rise CV Input",
CH{c}_FALL_CV_INPUT "Channel {c} Fall CV Input". INPUTS_LEN = 13.
Outputs per channel: CH{c}_CV_OUTPUT "Channel {c} CV Output",
CH{c}_EOC_OUTPUT "Channel {c} EOC Output". OUTPUTS_LEN = 8.
LIGHTS_LEN = 0.

## Behaviour rules (exact, from Swift source with Rack deviations noted)

- Effective stage times: `riseT = max(0.001, riseKnob × 2^riseCV)`,
  same for fall (knob values are linear seconds in the source; Rack
  knobs are log-fraction params mapped 1 ms–20 s — equivalent ranges,
  spoken in ms/s).
- Shape laws: Log `sqrt(x)`, Linear `x`, Exp `x²` (x = phase 0–1);
  fall output = 1 − shape(phase); inverse shape for AHR fall-from-value
  (Log: v², Exp: √v).
- Mode state machines exactly per Design Spec (AD auto-fall with EOC at
  completion; AHR hold-at-peak while gate high, fall-from-current-value;
  Cycle/Bipolar loop with EOC at each fall completion; Cycle/Bipolar
  auto-start rising from idle; gate or clock rising edge restarts
  Cycle/Bipolar).
- Clock: Internal = BPM knob generating 16th pulses (phase accumulator
  in samples, always advancing); External = Clock Input edges. Clock
  only affects Cycle/Bipolar restarts. (Deviations: no MIDI Clock,
  no Ableton Link in v1.)
- Outputs: unipolar modes value × level × 10 V clamped [0,10];
  Bipolar mode `(value×level×2 − level) × 5` clamped [−10,10]
  (Swift: (unipolar×2 − level)×5). EOC = 10 V for 2 ms
  (sampleRate×0.002 samples) from fall completion.
- Poly: per-channel state arrays [4][16]; channel count = max(1, gateCh,
  riseCVCh, fallCVCh) clamped 16; fallback channel 0 (Swift rule);
  sanitise all inputs/outputs; state reset in onReset.

## Panel coordinates (px, panel 630 × 380; SVG 213.4 mm × 128.5 mm)

Header row y=42: Clock Source switch (90, 42), BPM knob (180, 42),
Clock Input jack (270, 42). Channel rows y = 110, 180, 250, 320.
Columns per row:

| Element | x |
|---|---|
| Gate jack | 35 |
| Mode selector | 95 |
| Rise knob | 160 |
| Rise CV jack | 215 |
| Fall knob | 275 |
| Fall CV jack | 330 |
| Shape selector | 395 |
| Level knob | 460 |
| CV Output jack | 530 |
| EOC Output jack | 590 |

Creation order: global params, Clock jack, then per channel: Gate jack,
Mode, Rise, Rise CV jack, Fall, Fall CV jack, Shape, Level, CV Output,
EOC Output (monotonic by (y,x) per row). Screws at box corners.

## Manifest

slug `QuadFunctionGenerator`, name `Quad Function Generator`,
version `2.0.0`, brand/author Warrior Audio Labs, licence
GPL-3.0-or-later, one module slug `QuadFunctionGenerator`,
tags ["Utility", "Envelope generator"].
