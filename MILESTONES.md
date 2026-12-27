# PlainOldSynth milestones

## Tests
- all: cmake --build build && ctest --test-dir build --output-on-failure

## M1: Core subtractive synth
- [x] Stereo-detuned Tri/Saw/Pulse oscillator, 24 dB/oct LPF, VCA
- [x] Two ADSRs, two LFOs, glide, poly/mono with legato note stack
- [x] Three modulation sections (CVMixer): LFO/ADSR/CC1/Pressure/Timbre/Velocity sources, six destinations
- [x] Flanger / Chorus / Delay / Sync Delay effect
- [x] Factory presets baked in at build time; DPF/NanoVG UI

## M2: MIDI 2.0 and MPE
- [x] Raw CLAP entry point (DPF as GUI only, MIDI 2.0 dialect available)
- [x] Per-note UMP decode; note matching on note + channel + group; RC 7 bend range; Pitch 7.25
- [x] CLAP note ids; note expressions (tuning as Pitch 7.25; pressure/brightness decoded)
- [x] `CLAP_EVENT_NOTE_END`; voice-info extension
- [x] MPE lower zone: RPN 0 bend range, released-note control freeze, MPE on/off switch
- [x] Pressure and Timbre as per-note modulation sources
- [x] MIDI 1.0→2.0 Min-Center-Max upscale; velocity loudness dropdown
- [x] All Notes Off (CC 123) and All Sound Off (CC 120), per channel

## M3: Plugin formats
- [x] VST3 via clap-wrapper (note expressions: Tuning + Brightness exposed via CLAP_PLUGIN_AS_VST3)
- [x] AUv2 via clap-wrapper (macOS); auval passes; clap-wrapper AUv2 GUI patch carried in patches/
- [x] Linux CI (ubuntu-24.04, CLAP and VST3 builds)

## Save and Load (2026-10-27)
- [x] Save / Load in the header write the patch as the factory presets' JSON ({"name", "params": {symbol: number}}, plus
      a schema) and read it back (src/UI/PresetFile.hpp), through DPF's file dialog. Load works as a factory preset does:
      every param back to its default, then the file's values, clamped; MPE left alone and left out. Floats are written
      so they read back exactly. pos-presetfile checks the round trip, every factory preset, and non-presets
- [x] AUv2: clap-wrapper gives no timers and (unpatched) never calls gui show(), so the UI's idle never ran and DPF would never
      collect the dialog's result. The GUI now runs its own main-run-loop timer when the host has none, started at
      set_parent; the home folder comes from the account, not the sandboxed $HOME; failures show in the Preset menu
      (StruckGaussian 3f0c97c)
- [x] By hand on Linux (2026-11-01): Save and Load (DPF's own dialog)
- [x] By hand on the Mac (2026-11-01): Save and Load in Logic Pro (AUv2) and StageHand (CLAP)

## M4: Later
- [x] Pitch 7.25 as persistent per-key tuning table (CLAP tuning stays per-note) (2026-11-19, for
      Umpire's chase on a jump: VoiceManager::keyTuning)
- [ ] Modulating the modulators: LFO rate, section output level as modulation destinations
- [ ] More effects (reverb)
- [ ] CLAP preset discovery factory
- [ ] MPE upper zone
- [x] Move onto the DPF fork (erickampman/DPF) with own DGL_NAMESPACE (2026-10-23)

## Stability (2026-12-27)
The review, its evidence and its limits: [STABILITY.md](STABILITY.md).

### Fixes
- [x] Low-pass (`ButterLow4`): replaced the direct-form biquads with a state-variable filter, which can't burst when the cutoff closes or run away when it moves fast. Same sound at a fixed cutoff
- [x] Low-pass: the cutoff never goes below 20 Hz; the knob's range is unchanged
- [ ] `LPFilterModule`: add a reset procedure that clears the state, as ModicumFM has
- [ ] `FinalModule`: treat a non-finite input as 0 and clear the DC blocker's state; add a reset procedure that clears it too
- [ ] `ModDelay`: discard a non-finite sample before it enters the line

### Unit tests
- [x] Closing cutoff (`pos_lpf_test`): in one step, over 100 ms, and to -14 octaves in 10 ms, at Q 1 and Q 20, 48 and 192 kHz; never much louder than the note, and nearly gone after 1 s
- [x] Fast cutoff sweeps (`pos_lpf_test`): 16 to 128 Hz, 4 and 8 octaves deep, Q 2 to 20, stay finite and below full scale
- [x] Low-pass response (`pos_lpf_test`): matches the textbook biquads at fixed cutoffs
- [x] `pos-clap`: a fast LFO on the cutoff, by the real modulation route, stays finite at 36 settings
- [x] Low-pass poles (`pos_lpf_test`): inside the circle for any requested cutoff, zero and NaN included, Q 1 to 20, at 44.1 to 192 kHz
- [ ] Effect: all modes, feedback ±0.95, Depth 1, dies away after the input stops
- [ ] Effect: one NaN at the input doesn't outlast the block it came in
- [ ] Non-finite input: feed `FinalModule` NaN and infinity, then a sine; the output is finite throughout and the sine comes back
