# Quad Function Generator — Design Spec

Version 1 design, co-designed with the owner on 2026-12-14 (port order:
Quad LFO → Quad Function Generator → Quad VCO). Build contract. Ported
from the owner's Music Software Modular Swift module
(`QuadFunctionGenerator.swift` + `processQuadFunctionGenerator`);
Rack deviations recorded in the Control Spec.

## Identity

- Module name (spoken): **Quad Function Generator** (source name kept)
- Plugin slug: `QuadFunctionGenerator` (no spaces)
- Brand: **Warrior Audio Labs**
- Tags: Utility, Envelope generator
- Four independent function-generator channels (AD, AHR, Cycle, and
  Bipolar LFO modes) with per-channel Rise/Fall CV, shaped segments,
  level, CV + End-of-Cycle outputs — a full-live grid panel,
  RackAccess-first.

## Core behaviour (from the Swift source, frozen)

- **Per channel:** Gate/Trigger input, Rise knob + Rise CV input,
  Fall knob + Fall CV input, Shape selector (Log / Linear / Exp),
  Level knob, CV output, EOC output.
- **Modes:**
  - **AD**: gate rise starts Rise; at peak automatically Falls; ends
    idle at 0 with an EOC pulse.
  - **AHR**: Rise on gate rise; holds at peak while gate is high;
    gate fall drops to Fall from the current value (inverse-shape
    phase), EOC at fall end.
  - **Cycle**: Rise/Fall loop forever (auto-starts; gate or clock rise
    restarts the cycle); EOC pulse at each cycle end.
  - **Bipolar LFO**: like Cycle, output bipolar ±5 V × level.
- **Shapes:** Log = √phase rise (concave), Linear = phase, Exp =
  phase² — applied to both rise and fall (fall outputs 1−shape(phase)).
- **CV time law:** effective time = clamp(knobTime × 2^cv, ≥1 ms) per
  stage from its CV jack (1 V/octave), per poly channel.
- **Outputs:** unipolar modes 0–10 V × level; Bipolar LFO ±5 V × level;
  EOC = 10 V pulse, 2 ms, at fall completion (AD/AHR once per cycle,
  Cycle/Bipolar at each cycle end).
- **Poly:** per-channel state per poly channel (channel count = max of
  gate/rise-CV/fall-CV channels, channel-0 fallback, Swift behaviour);
  outputs polyphonic matching.

## Clock (deviation from Swift, documented)

Swift clock sources are Internal Master / External / MIDI Clock /
Ableton Link. The Rack port carries **Internal BPM knob (20–330) and
External Clock input only** (suite pattern; MIDI Clock/Link deferred).
The clock signal only restarts Cycle/Bipolar-LFO cycles (gate edges do
too); AD/AHR ignore the clock, exactly as in the source.

## Panel (owner-approved pattern)

- Full-live grid, channels as rows (like Quad LFO): header row with
  Clock Source switch, BPM knob, Clock Input jack; per row: Gate jack,
  Mode selector, Rise knob, Rise CV jack, Fall knob, Fall CV jack,
  Shape selector, Level knob, CV Output jack, EOC Output jack.
- Wide panel (630 × 380 px class), standard height. Creation order
  equals panel order; scripted audit gate before packaging; artwork
  generated from final coordinates with a label above every control.

## Persistence and presets

- All state is panel parameters (Rack patch/preset persistence,
  cross-machine safe; no paths or device state exist in v1).
- No factory presets (defaults only), per utility-module pattern.

## Out of scope for v1

MIDI Clock/Link sources, sustain-level stage (AHR holds at peak per the
source design), inverted outputs, touch/gesture editing (none exists in
the source module).

## Acceptance (by ear, RackAccess)

1. AD: gate rise produces one shaped rise then fall, EOC pulse at end.
2. AHR: holds at peak while gate high, falls from current value on gate
   fall, EOC at end.
3. Cycle: loops Rise/Fall forever, restarts on gate/clock edges, EOC
   each cycle.
4. Bipolar LFO: output swings ±5 V × level around 0 V.
5. Shapes: Log/Linear/Exp audibly distinct on both rise and fall.
6. Rise/Fall CV: +1 V doubles stage time, −1 V halves (log law);
   unpatched CV leaves knob times untouched.
7. Level scales output; polyphonic gate/CV produce per-channel envelopes.
8. Full tab walk in grid order, every name specific (“Channel 3 Rise
   CV Input” etc.), no dead controls; panel audit clean.
