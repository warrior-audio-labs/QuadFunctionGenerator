# Quad Function Generator Acceptance Checklist (owner ear tests, VoiceOver + Rack)

Restart Rack after install. All tests with a fresh module unless noted.

## Modes

- [ ] AD: gate rise produces one shaped rise then fall to zero, EOC
      pulse at the end; retriggerable.
- [ ] AHR: rises, holds at peak while gate high, falls from the current
      value when the gate drops (fall from mid-rise starts at the right
      level); EOC at end.
- [ ] Cycle: loops Rise/Fall continuously without any gate; gate/clock
      edges restart the cycle; EOC each cycle.
- [ ] Bipolar LFO: output swings ±5 V × level around 0 V, same cycling.

## Shapes and times

- [ ] Log / Linear / Exp shapes audibly distinct on both rise and fall.
- [ ] Rise/Fall knobs speak ms/s across 1 ms–20 s; defaults 100 ms /
      200 ms.
- [ ] Rise CV +1 V doubles rise time, −1 V halves (log law), clamped at
      1 ms minimum; same for Fall CV; unpatched CV = knob times.

## Clock and level

- [ ] Internal clock at the BPM knob restarts Cycle/Bipolar channels;
      External clock input does the same from incoming pulses.
- [ ] Level scales output 0–100% in all modes (bipolar centred on 0 V).

## Polyphony, independence, tab order

- [ ] Polyphonic gate/CV produce per-channel envelopes on the outputs;
      mono cables broadcast to all channels.
- [ ] Four channels fully independent (different modes/times at once
      do not interfere).
- [ ] Full tab walk in grid order (Clock Source, BPM, Clock In, then per
      channel: Gate, Mode, Rise, Rise CV, Fall, Fall CV, Shape, Level,
      CV Out, EOC Out), every name specific, no dead controls.
