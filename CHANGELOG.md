# Changelog

## 0.1.0 — milestone 1 (built and tested in Logic 2026-11-21)

- Logic test result (Bryn, both Macs: M4 Mac mini, macOS Tahoe, Logic 11.2.2; Intel Mac, macOS 12.7.8, Logic 10.7.8):
  every step worked as described: install and load as a MIDI effect, panel, default Cmaj7 and C#3 snapping, every
  control changing the next chord, changes while held, transport stop, bypass while held, removal while held (nothing
  left sounding), save and reopen. CI (run 44973357003): engine test 6,052,038 checks, plugin-layer check 209 checks,
  auval succeeded (aumi), pluginval level 5 passed (AU and VST3).

- First build: repo layout, build workflow (engine self-test, plugin-layer check with panel pictures, universal AU +
  VST3, ad-hoc signing, auval as a MIDI effect, pluginval, package with installer and INSTALL.txt, private draft
  release), same installer as the other particledots plugins.
- AU MIDI effect (type `aumi`), no audio buses, zero latency. Codes `Cnto` / `Pdot`.
- The real panel, matching the approved draft: Key, Mode and the mode's seven chords; the live chord (note in, degree,
  chord name, three-octave keyboard strip coloured R / 3 / 5 / 7, note names); Chord Auto / Manual, Quality,
  Inversion, Voicing; Transpose (Scale steps, Chord shift). Milestone 2's controls are shown dimmed and tagged.
- Full control list fixed (26 controls, all version 1), including Play mode, Scale, the four voice switches and the
  twelve user-chord notes for milestone 2. Golden control list and a 0.1.0 saved state in `check/golden/`.
- Engine (plain C++): 14 modes, 8 qualities, stacked-thirds chords, borrowed chords for notes outside the mode,
  snapping (nearest, ties down), scale steps, chord shift, inversions, voicings (Spread = drop 2 and 4), octave
  folding into 0-127, spelling for the key and mode.
- Note handling: offs from the record; shared pitches counted; changes apply from the next note; transport stop,
  reset, All Notes Off and bypass handled; no stray note-offs after an all-off.
- Engine self-test 6,052,038 checks; plugin-layer check 209 checks; both include stuck-note fuzzing.
