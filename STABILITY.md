# PlainOldSynth stability

Which parts of PlainOldSynth can run away (output growing without limit, or turning into NaN), under what
conditions, and what is planned about it. Reviewed 2026-12-27 at `cd8ea4d`. The open work is in
[MILESTONES.md](MILESTONES.md), section "Stability".

## Summary

- **Fixed: the low-pass could run away.** A fast, deep LFO on the cutoff drove it to NaN, and closing the cutoff quickly made a loud burst. Both were in 0.9.5 and are gone with the filter that replaced it on 2026-12-27.
- No other runaway was found.
- A NaN, if one ever arose, would stay until the host reactivates the plugin.

"Unstable" here means a pole outside the unit circle, a feedback loop with gain above 1, or state that
grows although every fixed setting is stable. "Measured" means the project's own source was compiled and run;
"by reading" means it was not.

## The low-pass while its cutoff moves (fixed)

Until 2026-12-27 `src/Module/ButterLow4.hpp` was two direct-form biquads. At any fixed cutoff a control can reach they
were stable; the trouble was what their state meant. It held past outputs, so a new cutoff read it as something else:

- **Closing the cutoff quickly** turned it into a large, slow ramp, and the DC blocker turned that into a long offset.
- **Moving the cutoff fast and deep**, over and over, pumped energy in until the output was NaN. Every fixed setting was
  stable, so checking the poles couldn't show it.

Through the real modulation route (LFO 1 on the cutoff), the released 0.9.5 reached NaN at 8 of 270 combinations of rate,
depth, cutoff and resonance, the fastest in 0.55 s. It took an LFO of 32 Hz or more and a resonance of 10 or more, at depths
from ±2 octaves.

A 20 Hz lower limit on the cutoff shortened the burst and ended the long offsets, but didn't stop the runaway.

### The replacement

`ButterLow4` is now two state-variable stages, whose state is each stage's own band-pass and low-pass value. At a fixed
cutoff it sounds the same: its response matches the biquads' to within `float` rounding. While the cutoff moves fast at high
resonance it sounds different, usually quieter. It costs about 1 ns more per sample per channel. The 20 Hz limit stays, a
NaN cutoff becomes 20 Hz, and the knob's range is unchanged, so its bottom 1.5 octaves sound the same.

Measured through the whole voice at 48 and 192 kHz, moving the engine's cutoff parameter. "Fast sweeps" are 16 to 128 Hz, 4
and 8 octaves deep, at Q 2, 5 and 20:

| Closing, worst case at Q 20, as a multiple of the note | 0.9.5's filter | With a 20 Hz floor | Now |
|---|---|---|---|
| Knob, one step | 14.3 | 8.7 | 0.50 |
| Knob, over 100 ms | 5.8 | 4.3 | 0.76 |
| Cutoff to -14 in 10 ms | 10.3 | 8.3 | 0.50 |
| Knob, one step: left after 1 s | 5.9 | 0.64 | 0.02 |
| Fast sweeps that reached NaN, of 144 | 13 | 13 | 0 |

`test/pos_lpf_test.cpp` checks all of this, and fails on both older versions. `pos-clap` runs the real LFO route through the built plugin: 0 of 36 settings run away, against 5 in 0.9.5.

The low-pass's state still survives a voice reset.

## The effect's delay loop

`src/Effects/ModDelay.hpp` limits feedback to ±0.95 and clamps what enters the line to ±4, so it can't run away. The real
class was run in all four modes with feedback at ±0.95, three delay times, LFO rates of 0.5, 10 and 40 Hz, and Depth at 0
and 1: it died away every time. The clamp limits infinities but not NaN; a NaN in the line would
keep circulating until the mode changes or the effect is reset.

## NaN stays in the output stage

`src/Module/FinalModule.cpp` has a DC blocker (stable, pole about 10 Hz) and a limiter. The limiter bounds
large values, but NaN passes through it. The DC blocker comes first and keeps what it is given: an infinity turns
into NaN there one sample later, and a NaN never leaves. The module has
no reset procedure. One bad voice therefore silences or corrupts the whole instrument until the host
deactivates and reactivates the plugin, which rebuilds the voices. By reading; with the new
low-pass, no setting was found that produces a NaN here.

## Every recursive part

| Part | Verdict | Why |
|---|---|---|
| Low-pass (`LPFilterModule`) | Stable since 2026-12-27 | See above |
| Effect delay loop (`ModDelay`) | Stable | See above |
| Triangle/saw self-modulation | Bounded | Feeds a bounded waveform's phase (by reading) |
| Final DC blocker and limiter | Stable, but keeps NaN | See above |
| Slew limiters | Stable | Bounded steps toward the target. They recover after a NaN input |

## Fixes proposed

1. `LPFilterModule`: add a reset procedure that clears the state, as ModicumFM has.
2. `FinalModule`: treat a non-finite input as 0 and clear the DC blocker's state; add a reset procedure that clears it too.
3. `ModDelay`: discard a non-finite sample before it enters the line.

## Unit tests proposed

1. Effect: all modes, feedback ±0.95, Depth 1, dies away after the input stops.
2. Effect: one NaN at the input doesn't outlast the block it came in.
3. Non-finite input: feed `FinalModule` NaN and infinity, then a sine; the output is finite throughout and the sine comes back.

## Limits of this review

- Sweeps sample the settings; they don't prove every combination safe.
- The builds were Apple clang on arm64. Rounding, and so the exact notes that fail, can differ with another
  compiler, with fused multiply-add, or on x86.
- Chords weren't measured.
