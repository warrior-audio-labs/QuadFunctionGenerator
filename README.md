# Quad Function Generator

This is the quad function generator by Warrior Audio Labs, a plugin module for VCV Rack. It is a quad function generator with two rise and fall stages per generator. They each have their own knob and CV input to control them. They behave differently in each mode. In AD mode, a gate rise triggers Rise, followed automatically by Fall back to zero. In AHR mode, Rise climbs to the peak and holds there while the gate is high, then Falls from wherever it is when the gate drops. In Cycle and Bipolar LFO modes, Rise and Fall loop continuously, with Bipolar LFO swinging the output around zero volts. The quad function generator is fully compatible with the Rack Access accessibility solution and should be 100% usable by those blind users using screen readers. It was vibe coded with AI, OpenCode specifically. I am not a software developer and I do not claim to be one. If you are a user, then feel free to enjoy this plugin and report any bugs or errors that you may find. If you are a developer and feel that you can make a meaningful contribution to this plugin's development, then feel free to submit your contributions for review.

An accessible four-channel function generator for VCV Rack, built
RackAccess-first with a full-live grid panel: channels as rows, parameters as
columns. Each channel is an independent two-stage envelope (Rise and Fall)
with its own knob and CV input per stage, a Shape selector (Log, Linear, Exp),
a Level knob, a CV output and an End-of-Cycle output, running in AD, AHR,
Cycle or Bipolar LFO mode.

## Using Quad Function Generator with VoiceOver and RackAccess

Tab order follows the panel: Clock Source, BPM and Clock Input first, then
per channel — Gate Input, Mode, Rise, Rise CV Input, Fall, Fall CV Input,
Shape, Level, CV Output and EOC Output.

- **Modes:** AD runs Rise then automatically Falls to zero on a gate rise.
  AHR rises, holds at the peak while the gate is high, then Falls from the
  current value when the gate drops. Cycle loops Rise/Fall continuously, and
  Bipolar LFO loops the same way with the output swinging around zero volts.
  Cycle and Bipolar LFO start on their own and restart on gate or clock
  rising edges; AD and AHR ignore the clock.
- **Stage times:** Rise and Fall knobs are log-mapped from 1 ms to 20 s,
  spoken in ms/s (defaults 100 ms and 200 ms). Each stage's CV input scales
  its time exponentially at 1 V/octave — +1 V doubles the stage time, −1 V
  halves it — clamped at a 1 ms minimum. Unpatched CV leaves the knob times
  untouched.
- **Shape:** Log, Linear or Exp curves both the rise and the fall segments.
- **Clock:** with Clock Source Internal, the BPM knob (20–330) generates
  sixteenth-note pulses; with External, pulses on the Clock Input drive the
  restarts instead. Only Cycle and Bipolar LFO channels respond to the clock.
- **Outputs:** CV outputs are 0–10 V × Level in the unipolar modes, and
  ±5 V × Level around zero in Bipolar LFO mode. The EOC output pulses at
  10 V for 2 ms when a Fall completes — once per cycle in AD/AHR, at every
  cycle end in Cycle/Bipolar LFO.
- Outputs are polyphonic, following the channel count of the gate and stage
  CV cables; mono cables broadcast to every channel.

No factory presets ship: the panel defaults are the starting point, and Rack
patch/preset saving carries every setting between machines unchanged.

## Controls reference

Global:

| Control | Range | Default | Spoken value |
|---|---|---|---|
| Clock Source | Internal / External | Internal | position name |
| BPM | 20–330 | 120 | BPM |

Per channel (×4):

| Control | Range | Default | Spoken value |
|---|---|---|---|
| Mode | AD / AHR / Cycle / Bipolar LFO | AD | mode name |
| Rise | 1 ms–20 s (log) | 100 ms | ms/s, effective with CV |
| Fall | 1 ms–20 s (log) | 200 ms | ms/s, effective with CV |
| Shape | Log / Linear / Exp | Linear | shape name |
| Level | 0–100% | 100% | percent |

## Ports

| Port | Type | Notes |
|---|---|---|
| Clock Input | CV in | external clock pulses (Clock Source = External); restarts Cycle/Bipolar LFO channels |
| Channel N Gate Input (×4) | CV in (polyphonic) | triggers/holds each channel |
| Channel N Rise CV Input (×4) | CV in (polyphonic) | scales Rise time, 1 V/octave |
| Channel N Fall CV Input (×4) | CV in (polyphonic) | scales Fall time, 1 V/octave |
| Channel N CV Output (×4) | CV out (polyphonic) | 0–10 V × Level, or ±5 V × Level in Bipolar LFO mode |
| Channel N EOC Output (×4) | CV out (polyphonic) | 10 V, 2 ms pulse at Fall completion |

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin has no extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/QuadFunctionGenerator-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v2.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json` — the MAJOR
version must match the Rack ABI major, currently 2).

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source.

## Licence

Quad Function Generator is free software under the **GNU General Public
License v3.0 or later** (see the `LICENSE` file).
