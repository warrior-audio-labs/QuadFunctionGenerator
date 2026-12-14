# Quad Function Generator — project notes

Accessible four-channel function generator (AD / AHR / Cycle / Bipolar
LFO modes, per-stage Rise/Fall CV, shaped segments, EOC outputs),
Warrior Audio Labs, slug `QuadFunctionGenerator`. Design contract:
`QuadFunctionGenerator_Design_Spec.md`; frozen controls:
`QuadFunctionGenerator_Control_Spec.md`; build phases:
`QuadFunctionGenerator_Implementation_Plan.md`; owner ear tests:
`QuadFunctionGenerator_Acceptance_Checklist.md`. Source of truth: the
owner's Music Software Modular Swift module
(`QuadFunctionGenerator.swift`, `processQuadFunctionGenerator`).

Suite rules in the workspace root AGENTS.md apply in full (RackAccess
first, standard widgets only, creation order = panel order, real-unit
spoken values, append-only enums, manifest ABI-major packaging gate,
completion sweeps before done).

Key decisions (2026-12-14, port order Quad LFO → Quad Function Generator
→ Quad VCO): faithful mode/state behaviour from Swift (AD auto-fall,
AHR hold-at-peak with fall-from-value via inverse shape, Cycle/Bipolar
looping, 2 ms EOC pulses); clock sources Internal BPM + External only
(MIDI Clock/Link not carried into v1, documented deviation); Rise/Fall
CV law time×2^cv clamped ≥1 ms; poly per-channel state with channel-0
fallback; full-live grid panel (channels as rows); no factory presets
(params-only portable state).

## Mandatory build completion cycle
After every build of this module, without exception: complete bug sweep of the whole build and fix every issue found; behaviour-preserving code cleanup (tidy code, re-verify by rebuilding so the build is not broken); complete accessibility/stability/reliability sweep; then safe refinements checked to introduce no new bugs. Only when all sweeps pass: confirm the `plugin.json` MAJOR version matches the Rack ABI major, publish to GitHub, clean-install hash-verified into `~/Library/Application Support/Rack2/plugins-mac-arm64/<Slug>/`, and copy the plain-named package to `/Users/studiomac/Desktop/test builds/mac/vcv rack plugins/<Project>/` and `/Users/studiomac/Desktop/vcv rack live machine/vcv plugins/warrior audio labs/<Plugin>/`. Full rule: suite AGENTS.md `## Mandatory per-build completion cycle`. Never mark the build complete or publish before the sweeps pass; if any step cannot be completed, say so plainly in the report.
