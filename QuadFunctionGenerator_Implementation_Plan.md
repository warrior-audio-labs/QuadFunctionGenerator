# Quad Function Generator — Implementation Plan

Build plan for `QuadFunctionGenerator_Design_Spec.md` +
`QuadFunctionGenerator_Control_Spec.md` (frozen 2026-12-14). Sources:
Swift `QuadFunctionGenerator.swift` + `processQuadFunctionGenerator`
(Music Software Modular session, read-only reference).
Single-file C++ module, suite scaffold pattern. Build only on owner
go-ahead; compile per phase; sweeps, packaging, hash-verified install,
GitHub publish, Battlestation refresh, and owner ear tests at the end.

## Phase 1 — Scaffold and frozen enums

- Folder `Quad Function Generator/` with `src/`, `res/`, suite Makefile,
  `plugin.json` (Warrior Audio Labs, slug `QuadFunctionGenerator`,
  version 2.0.0 per ABI-major gate, Utility/Envelope generator tags),
  `plugin.hpp/cpp` registering `modelQuadFunctionGenerator`.
- Param/Input/Output enums frozen per Control Spec (22 params: global
  Clock Source/BPM + five per channel; 13 inputs; 8 outputs; no lights).
- Every configured control read in `process()` (dead-control gate).

## Phase 2 — Function-generator engine

- Per-channel-per-poly-channel state machine (idle/rising/holding/
  falling) implementing the four modes exactly per Control Spec,
  including AHR fall-from-current-value via inverse shape.
- Shape laws (Log √x, Linear x, Exp x²), CV time law
  (time × 2^cv, ≥1 ms), level scaling, bipolar output law, EOC 2 ms
  pulses at fall completion.
- Clock: internal BPM pulse accumulator (16ths) and external edge
  detection; only Cycle/Bipolar restarts respond (source behaviour).
- Sanitise all inputs, clamp times/outputs, state reset in onReset.

## Phase 3 — Panel, artwork, audit

- Panel 630 × 380 px per Control Spec coordinates; SVG generated from
  final coordinates (mm units, Distortion pattern), label above every
  widget plus channel headers.
- Audit gate: bounds/duplicates/overlaps/monotonic creation/label
  correspondence/dead-control scan. Any hit blocks packaging.

## Phase 4 — Verification and packaging

- Clean build; Rack Scanner source mode (expect no findings on new
  controls).
- Logic spot-checks (python replicas): shape endpoints/means, AD/AHR/
  Cycle state traces, AHR fall-from-value inverse-shape values,
  CV time law table, EOC pulse length at 44.1/48/96 kHz.
- Completion sweeps per suite AGENTS.md (incl. manifest ABI-major gate);
  plain-named test package, clean-install SHA-256 verified; GitHub
  release + Battlestation refresh when the owner supplies the
  description text.
