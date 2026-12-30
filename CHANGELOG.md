# Changelog

## Presets for 0.3.0 (2026-12-26; tried in Logic 2026-12-29: they work perfectly)

- 24 preset files in `presets/` (Chords, Motion, With particledots) with their own installer. No change to the plugin,
  its version or its controls.
- The build now loads every preset into the Audio Unit and reads every control back, and puts the presets in the download.

## 0.3.0 — voice motion (built and tested in Logic 2026-11-29)

- Logic test result (Bryn, Intel Mac, macOS 12.7.8, Logic 10.7.8): every step worked: panel and header, Voice Step up and down,
  Smooth voice leading (common notes kept as chords change), Chance, Random Inversion, nothing ringing after changes while held
  and a stop, settings kept after save and reopen. CI (run 46291880396): engine test 7,623,349 checks, plugin-layer check 551
  checks, auval succeeded (aumi), pluginval level 5 passed (AU and VST3).

- New controls, added at the end of the list (ParameterID version 2; the first 26 are unchanged): Voice Step (Off, Up, Down,
  Up-Down, Random), Voice Leading (Off, Smooth), Random Inversion, Random Voicing, Chance Root / 3rd / 5th / 7th (0-100 %).
  All off or at 100 % by default: a new Continuo plays exactly like 0.2.1 until they are used.
- Voice Step: one chord note per key press, up, down, up-and-down or random through the voices that are switched on.
- Smooth voice leading: the inversion and octave (12 candidates) that moves least from the last chord; ignores the Inversion list.
- Chance: each voice sounds with its own probability; if all miss, the likeliest voice sounds (a rest in Voice Step mode).
- Every choice is made at note-on and recorded; changes while held apply from the next note; note-offs come from the record.
- Panel: a new bottom row (Voice motion, Chance); window 740 x 596 (was 740 x 460). The panel shows the notes actually sent.
- Checks: engine test extended (voice step, chance, random inversion and voicing, same seed same run, smooth against brute force,
  stuck-note fuzz with the new settings); plugin-layer check: golden list and saved project of 0.3.0, fuzz of the new controls
  with and without bypass, directed tests, panel texts and the drawing cost for the new row, panel picture with the new controls.
- Scripter scripts added in `tools/scripter/` (no plugin change): Mirror, Strum, Guard and stuck-note-proof versions of the Markov
  melody and Euclidean rhythm generators.

## 0.2.1 — new panel look (look only; built and tested in Logic 2026-11-29)

- Logic test result (Bryn, Intel Mac, macOS 12.7.8, Logic 10.7.8): all six steps passed, "looks great". CI (run 46281240129):
  engine test 7,570,047 checks, plugin-layer check 336 checks, auval succeeded (aumi), pluginval level 5 passed (AU and VST3).

- The panel is restyled in the gold "sections" look of Anamnesis 0.3.1: black, gold hairline frames with titles, cream knobs in
  gold arcs, blue lamps as the only colour, Marcellus title. Sections: Key & Mode, Now playing, Chord, Shape, Transpose, Notes in,
  Voices, User chords. Flow lines: the lit chord to the live view; Manual to Quality and Quantise to Scale (dotted).
- Window 740 x 460 (was 720 x 440), still resizable. The four chord colours became blue keys with the letters R / 3 / 5 / 7.
  Closed menus show names without their bracket.
- No control, id, order, range, menu list, plugin code or manufacturer code changed; saved projects of 0.1.0 and 0.2.0 load.
- Fixed artwork is a stored picture; only changed areas are redrawn.
- Checks added: the title fits its area in the drawn pixels at five window sizes; every text and menu entry fits; the live update is
  lighter than drawing the whole panel; panel pictures at 75 % and 200 % join the run's pictures. Plugin-layer check: 336 checks.

## 0.2.0 — milestone 2 (built and tested in Logic 2026-11-21)

- Logic test result (Bryn, Intel Mac, macOS 12.7.8, Logic 10.7.8): every step worked perfectly: panel live at 0.2.0,
  Perform (C#3 gives Dbmaj7, Scale dimmed), Quantise with Blues (E3 gives Ebmaj7), voice switches, voice switched off
  while held (nothing ringing), user chord editor (C7 from User 1), changes while held (nothing ringing), save and
  reopen. Also reported: automating Inversion and Voicing works very well; resizing keeps the panel in proportion.
  CI (run 44978885031): engine test 7,570,047 checks, plugin-layer check 325 checks, auval succeeded (aumi),
  pluginval level 5 passed (AU and VST3).

- Milestone 2's controls are live; the bottom block of the panel is no longer dimmed or tagged. Nothing else on the
  panel changed, and no control was renamed, reordered, re-ranged or removed (golden list identical to 0.1.0).
- Play mode: Quantise / Perform. Perform uses the notes as played; notes outside the mode get the borrowed chord.
- Scale (Off + 28 scales): what Quantise snaps to and Scale steps count; chords still come from the 14 modes. No
  effect in Perform (dimmed there, labelled "used in Quantise"); in Perform, Scale steps count notes of the mode.
- Voices R / 3 / 5 / 7: switched-off voices are left out after inversion and voicing. All four off: a key plays
  nothing and its release sends nothing.
- User chord editor: tabs 1-4 and a 12-key strip; up to three notes above the root, kept low to high (voices 3, 5, 7).
  Choosing User 1-4 in the Quality menu opens that slot.
- Engine: a user-chord note of 0 is an empty slot (in 0.1.0 it doubled the root; only reachable by automation then);
  chords of fewer than four notes are inverted and voiced (drops with no note to move are left out).
- Checks: golden control list and saved state for 0.2.0 added; 0.1.0's still restore. Engine test 7,570,047 checks;
  plugin-layer check 325 checks, including milestone 2 through the plugin, the editor rule, clicks on the panel and a
  third stuck-note fuzz that mostly moves milestone 2's controls.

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
