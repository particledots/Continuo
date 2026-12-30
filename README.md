# Continuo

An original AU MIDI effect for Logic Pro: one note in, a chord of up to four notes out (root, 3rd, 5th, 7th),
inspired by the Instruō harmonàig four-voice diatonic harmonic quantiser. It is not a copy, contains no Instruō code or
artwork, and is not affiliated with Instruō. The harmonàig is an analog module with no published firmware; its manual
was used only to understand what the controls do. The mode and chord tables were built from music theory.

Status: **version 0.3.0 (2026-11-29, voice motion; tested in Logic on the Intel Mac on 2026-11-29) is finished** (see "Voice motion (0.3.0)"). Before it: **milestone 2 of 2 done (version 0.2.0, tested in Logic on 2026-11-21 on the Intel Mac).** Version 0.2.1
(2026-11-29) is a look-only restyle of the panel (see "The panel (0.2.1)"), tested in Logic on the Intel Mac on 2026-11-29.

0.3.0 test result (Bryn, Intel Mac with macOS 12.7.8 and Logic 10.7.8): all seven test steps worked: new panel row and header,
Voice Step up and down in the right order, Smooth voice leading (Inversion dims; chords sit close together, with common notes kept
as one chord moves to the next), Chance on the 5th never sounding it, Random Inversion varying, nothing ringing after changes while
held and a stop, and the settings kept after save and reopen. Bryn's verdict: "what a great set of enhancements". CI (run
46291880396): engine test 7,623,349 checks, plugin-layer check 551 checks, auval succeeded (aumi), pluginval level 5 passed (AU and VST3).

0.2.1 test result (Bryn, Intel Mac with macOS 12.7.8 and Logic 10.7.8): all six test steps passed and the panel "looks great":
installs and loads, new look as in the approved mock-up, Em7 from E3 with the lit chord row and its line, Quality and Scale
dimming, long mode names readable in the open list, resizing, and settings kept after save and reopen. CI (run 46281240129):
engine test 7,570,047 checks, plugin-layer check 336 checks, auval succeeded (aumi), pluginval level 5 passed (AU and VST3).
Milestone 1 (0.1.0) was tested in Logic on 2026-11-21 on both Macs.

Milestone 2 test result (Bryn, Intel Mac with macOS 12.7.8 and Logic 10.7.8): every step worked perfectly: version
0.2.0 loads with the bottom block live and no tag; Perform gives Dbmaj7 from C#3 with the Scale menu dimmed; Quantise
with Blues snaps E3 to Ebmaj7; voice switches drop voices, and switching R off while a chord is held leaves nothing
ringing; the user chord editor (User 1 edited to C7) plays what the strip shows; changes while a chord is held
(strip key, Perform, voice switch) leave nothing ringing; settings and the user chord survive save and reopen. Also
reported: automating Inversion and Voicing in Logic works very well, and resizing the panel keeps everything in
proportion. CI (run 44978885031): engine test 7,570,047 checks, plugin-layer check 325 checks, auval succeeded (aumi),
pluginval level 5 passed (AU and VST3).

Milestone 1 test result (Bryn, M4 Mac mini with Logic 11.2.2 and Intel Mac with Logic 10.7.8): every step worked as
described on both Macs: installs and loads in a MIDI FX slot, panel as drawn; C3 gives Cmaj7 and C#3 the same chord;
Mode, Inversion, Voicing, Manual Quality, Scale steps and Chord shift each change the next chord; changing settings
while a chord is held leaves it unchanged and nothing rings on after release; Stop during a held chord silences it;
bypass while held, then release, silences it, and a note played while bypassed passes through alone; removing the
plugin while a chord is held left nothing sounding; settings survive save and reopen.

## Presets

24 ready-made settings for Logic, in `presets/`. They are ordinary preset files, so they load into the 0.3.0 you already
have; nothing is rebuilt. **Status: checked by machine, and tried in Logic by Bryn on 2026-12-29: "they work perfectly".**

Install: unzip, open Terminal, type `bash` and a space, drag `Install-Continuo-Presets.command` into the window, press Return,
then quit and reopen Logic. The presets go to `~/Library/Audio/Presets/particledots/Continuo`. Choose one from the preset menu
at the top of Continuo's plugin window (not on the panel itself). A preset sets all 34 controls, user chords included.

### Chords

| Preset | What it does |
|---|---|
| Open Sevenths | The starting settings: C major, one key gives a seventh chord. |
| Smooth C Major | Chords that move as little as possible from one to the next. |
| Wide Dorian Wash | D Dorian with wide, open chords. |
| Open Fifths Bass | Root and fifth only. Play low. |
| Rootless Keys | 3rd, 5th and 7th: leave the root to a bass. |
| Borrowed Colours | Notes as played; notes outside the key bring borrowed chords. |
| Lydian Lift | F Lydian, drop 2, smooth: bright and floating. |
| Harmonic Minor Drama | A harmonic minor, drop 2, smooth. |
| Phrygian Dusk | E Phrygian, drop 3: dark and broad. |
| Blues Colours | C Mixolydian; your playing snaps to the blues scale. |
| Jazz Shells | Root, 3rd and 7th, smooth. Room for a melody. |
| Suspended Clouds | A 7sus4 on every note, spread wide. |
| Glass Add Nine | An add9 chord on every note, spread wide (uses user chord 3). |

### Motion

| Preset | What it does |
|---|---|
| Up And Down Line | One chord note per key press, up and back. |
| Falling Line | One chord note per key press, from the top down. |
| Wandering Notes | One random chord note per key press, smooth. |
| Never The Same Twice | New inversion and voicing every press; 5th and 7th come and go. |
| Raindrops | Sparse single notes with rests. Feed it repeated notes. |
| Breathing Chords | Smooth chords whose upper notes come and go. |

### With particledots

| Preset | What it does |
|---|---|
| Canopy Chords for Clocked Tone | A minor, smooth. Clocked Tone preset Slow Canopy first. |
| Cipher Changes for 8 Bit Cyfucked | Drop 2, an octave up. 8-Bit Cyfucked preset Bass Cipher first. |
| Folded Steps for COMPLICATOR | One note at a time, upwards. COMPLICATOR preset Fold Pluck. |
| Choir Chords for Fourarea | Drop 2. Fourarea preset Two Clocks, Voices 8. |
| Swept Sevenths for DUAL APF | Spread chords. DUAL-APF preset Bar Sweep after the instrument. |

`tools/presets/make_presets.py` writes the files; the build loads each one into the Audio Unit and reads every control back
(`tools/presets/check_presets.swift`).

## Voice motion (0.3.0)

Four additions, all off (or at 100 %) by default, so a new Continuo behaves exactly like 0.2.1 until you use them. They sit in a new
bottom row of the panel, **Voice motion** and **Chance**; the window is 740 x 596 at 100 % (it was 740 x 460) and nothing above the
new row moved.

- **Voice Step** (Off, Up, Down, Up-Down, Random): one chord note per key press, moving to the next voice with each new note.
  *Up* goes from the lowest sounding note to the highest, then starts again; *Down* the other way; *Up-Down* goes up and back
  without repeating the ends; *Random* picks any. The Voice R / 3 / 5 / 7 switches choose which voices take part. It has no clock of
  its own: use a repeating note from Logic's Step Sequencer or a Scripter generator (see `tools/scripter/`).
- **Voice Leading** (Off, Smooth): each chord uses the inversion, and the octave (one down or up), that moves least from the last
  chord, so Cmaj7 then Em7 only moves the C up to D. The first chord after a stop is in root position. While Smooth is on, the
  Inversion list and Random Inversion are dimmed: Smooth decides the inversion. Voicing still applies.
- **Chance** (four knobs, Root / 3rd / 5th / 7th, 0 to 100 %, all 100 %): the probability that each voice sounds.
- **Random Inversion** and **Random Voicing** (two lamps): a fresh inversion or voicing is picked for every key press.

How they combine (the order at each note-on): chord, then inversion (Smooth beats Random Inversion beats the Inversion list), then
voicing (random if on), then the voice switches, then Voice Step picks the voice, then Chance rolls. With Voice Step off, if every
voice misses its chance, the voice with the highest chance sounds (a key press is never silent). With Voice Step on, a miss is a rest.

**Held notes:** every choice is made once, at note-on, and written into that key's record. A chord keeps sounding until its key is
released and the note-offs come from the record. A setting changed while a key is held applies from the next note. Voice Step's
counter and Smooth's memory start again on transport stop and when their own setting is changed. The random numbers come from a
small generator with a fixed start, so the checks repeat exactly (the plugin starts the same way every time it is loaded).

Checks (on every push): the engine test covers each rule above (voice step in all four orders, with voices switched off and with
nothing taking part; chance with 0, 50 and 100 %; random inversion and voicing reach every value and keep the chord tones; same
seed, same run; Smooth against a brute-force search of all 12 candidates over 3,000 random settings, and ignoring the Inversion
list; a rest holds the key but sends nothing) and the stuck-note fuzz now changes the new settings too. The plugin-layer check does
the same through the plugin, adds a fuzz of only the new controls (with and without bypass), and keeps loading the saved projects
of 0.1.0, 0.2.0 and 0.3.0.

## The panel (0.2.1)

The same controls in the "gold sections" look of Anamnesis 0.3.1: black panel, gold hairline frames with their titles set into
the top line, cream knob caps in gold range arcs, blue lamps as the only colour (lit = on or chosen), spaced capitals, the title
in Marcellus between two ornament lines. Nothing but the look changed: no control was renamed, reordered, re-ranged or removed
(the golden control lists and saved projects of 0.1.0 and 0.2.0 still load), and the plugin and manufacturer codes are the same.

Sections: **Key & Mode** (with the seven chords of the mode), **Now playing** (the note in, the chord name, the keyboard strip,
the four notes), **Chord** (Auto / Manual, Quality), **Shape** (Inversion, Voicing), **Transpose** (Scale steps, Chord shift),
**Notes in** (Play mode, Scale), **Voices** and **User chords**.

Gold flow lines show how it works: the chord being played is lit in the mode's list and a line runs from it to the live view;
a dotted line joins Manual to Quality and another Quantise to Scale (they only count then, so Quality is dimmed in Auto and Scale
in Perform).

Other changes you can see: the window is 740 x 460 at 100% (it was 720 x 440), still resizable with the same proportions. The
four chord colours are gone (blue is the only colour): the chord's keys light blue and carry the letters R / 3 / 5 / 7. A closed
menu shows a name without its bracket ("Ultralocrian", not "Ultralocrian (Super Locrian bb7)"); the open list keeps the full names.

**Drawing**: the fixed artwork is drawn once into a stored picture (again when the window opens or is resized); only what changed
(the live view, the chord list and its line, the knob values) is redrawn, at most 30 times a second. **Checked on every push**
(`check/Check.cpp`): the title fits its area in the drawn pixels at 75, 100, 125, 150 and 200 %; every fixed text, every menu entry,
every chord name, note name and list row fits its room; the live update is much lighter than drawing the whole panel.

## What it does (milestone 1)

Put Continuo in a **MIDI FX slot** above any instrument and play: every note becomes a seventh chord of the chosen key
and mode. Defaults: Key C, Ionian, Chord Auto, Root position, Close voicing. C3 plays Cmaj7 (C3 E3 G3 B3).

- **Key** (C to B) and **Mode**: the seven modes of the major scale (Ionian, Dorian, Phrygian, Lydian, Mixolydian,
  Aeolian, Locrian) and the seven modes of the harmonic minor scale (Aeolian #7, Locrian #6, Ionian #5, Dorian #4,
  Phrygian #3, Lydian #2, Ultralocrian). The hardware is always in C; Key picks the tonal centre.
- **Quantise** (the hardware's default global mode): every note you play is moved to the nearest note of the mode
  (a note exactly between two goes down), so every key gives a chord of the mode. C#3 in C Ionian plays Cmaj7.
- **Chord: Auto** builds the chord by stacking thirds on that scale degree (C Ionian: Cmaj7, Dm7, Em7, Fmaj7, G7, Am7,
  Bm7b5). **Chord: Manual** uses the **Quality** menu instead, in the hardware knob's order: mMaj7, dim7, m7b5, m7, 7,
  maj7, maj7#5, 7#5, User 1 to User 4 (defaults: User 1 = 7sus4, User 2 = 7sus2, User 3 = 6, User 4 = m6; edit them
  on the panel, see milestone 2 below).
- **Inversion** (Root, 1st, 2nd, 3rd): each step moves the lowest note up an octave. In root position the note played
  is the lowest note.
- **Voicing** (Close, Drop 2, Drop 3, Spread): Drop 2 moves the second note from the top down an octave, Drop 3 the
  third from the top. **Spread** = drop 2 and 4 (the second and the fourth from the top down an octave). This is my
  reading of the manual's "Open voicing" (a variation on Drop 2 with one more tone moved by an octave).
- **Transpose**, two knobs, both available all the time (0 = off). They replace the hardware's three-way Transpose
  button:
  - **Scale steps** (-14 to +14, the hardware's Quantised Offset): moves the played note up or down by that many notes
    of the scale before the chord is built, so the chord changes with it. +7 is one octave in a seven-note mode.
  - **Chord shift** (-24 to +24 semitones, the hardware's Global Quantised Offset): moves the finished chord.
  - The hardware's Global Fine Tune is left out: MIDI notes have no fine pitch. Pitch bend passes on to the instrument.
- **The panel** shows, live: the note coming in, the scale degree, the chord name, a three-octave keyboard strip with
  the chord's notes coloured R / 3 / 5 / 7 (the note played is marked with a dot), and the four note names. On the
  left, the seven chords of the current key and mode, with the one being played lit. When all keys are up the last
  chord stays, dimmed. Note names follow Logic (C3 = middle C) and are spelled for the key and mode (G harmonic minor
  shows F#, not Gb). In 0.1.0 milestone 2's controls were shown dimmed; from 0.2.0 they all work.

## What milestone 2 adds (0.2.0)

The bottom block of the panel, now live:

- **Play mode: Quantise / Perform.** Quantise (default) moves every note to the nearest note of the Scale menu (or of
  the mode when Scale is Off). **Perform** uses the notes exactly as played: a note outside the mode gets the borrowed
  chord (see "Notes outside the mode" below), so C#3 in C Ionian plays Dbmaj7. In Perform the Scale menu has no effect
  (it is dimmed and labelled "used in Quantise"); Scale steps then count notes of the mode.
- **Scale** (Off + the same 28 scales as the other particledots plugins; the hardware's 12 keyboard buttons). In
  Quantise, your playing snaps to that scale and Scale steps count its notes. The chords still come from the 14 modes:
  a scale note that is in the mode gets its own chord, one outside the mode gets the borrowed chord (C Ionian with
  Blues: Eb plays Ebmaj7). In Manual the chord is the Quality menu's, as always.
- **Voices R / 3 / 5 / 7** on or off (the hardware's "not patching an output"). The chord is built with all four
  notes, inverted and voiced, then the switched-off voices are left out. With all four off a key plays nothing (and
  its release sends nothing).
- **User chord editor.** Tabs 1 to 4 pick the slot (choosing User 1-4 in the Quality menu also opens that slot). On the
  12-key strip the first key is the root (always on); click any of the other eleven to switch that note on or off.
  Up to three notes: with three on, switch one off before picking another (a fourth click does nothing; the caption
  shows "3 of 3"). The notes are kept low to high and are the chord's voices 3, 5 and 7 for the voice switches, so a
  two-note user chord has no "7". A user chord plays when Chord is Manual and Quality is User 1-4.
  - A user chord with fewer notes is inverted the same way (each inversion step moves the lowest note up an octave),
    and a voicing drop with no note to move is left out (Drop 3 of a two-note chord is the close chord).
  - Change from 0.1.0: a user-chord note of 0 semitones now means "empty" (no note). In 0.1.0 it was the root a second
    time; 0.1.0 had no editor, so it could only be set by automation.
- Changes while notes are held follow the usual rule: the held chord keeps sounding; the change applies from the next
  note.

## Note handling (no stuck notes)

- Every note-off comes from a record of the notes actually sent at note-on, never from the current settings.
- **Changes while notes are held:** a held chord keeps sounding until its key is released; the new setting applies
  from the next note. Changing or automating any control never sends a note.
- Two keys that give the same pitch on the same channel share one counted note: one note-on, and the note-off only
  when the last of them is released (C3 and C#3 in Quantise play the same chord once).
- The same key pressed again without a release first ends its previous chord (note-offs first, then the new
  note-ons, at the same sample).
- **Transport stop**, the plugin being **reset** by Logic, and an incoming **All Notes Off / All Sound Off** switch off
  every note the plugin has sent. The key's later release is then swallowed, so no stray note-off follows.
- **Bypass:** if Logic runs the plugin's bypass path, releasing a held key still ends its chord, and notes played while
  bypassed pass straight through (and their releases too, even after bypass is switched off).
- **Every voice switched off:** a key sends nothing and its release sends nothing. Switching voices on again applies
  from the next note.
- **Removed while notes are held:** once removed, Logic no longer runs the plugin, so it cannot send anything; in the
  milestone 1 test Logic left nothing sounding (both Macs).
- Zero latency, sample-accurate: every note keeps the sample position, channel and velocity of the note played
  (note-offs carry the release velocity). Controllers, pitch bend, channel pressure, program changes and everything
  else pass on unchanged, in order. Poly aftertouch on a held key is copied to each of its chord notes.
- Output notes outside 0 to 127 are moved by whole octaves into range, never wrapped round.

## Where the manual and music theory disagree

1. **The harmonic-minor chord charts (manual pages 39-40):** four of the seven are copies of Ionian-mode charts:
   Dorian #4 repeats Lydian's, Phrygian #3 repeats Mixolydian's, Lydian #2 repeats Aeolian's, Super Locrian repeats
   Locrian's. Continuo uses the theory. In C:
   - Dorian #4: Cm7, D7, Ebmaj7, F#dim7, GmMaj7, Am7b5, Bbmaj7#5
   - Phrygian #3: C7, Dbmaj7, Edim7, FmMaj7, Gm7b5, Abmaj7#5, Bbm7
   - Lydian #2: Cmaj7, D#dim7, EmMaj7, F#m7b5, Gmaj7#5, Am7, B7
   - Ultralocrian: Cdim7, DbmMaj7, Ebm7b5, Fbmaj7#5, Gbm7, Ab7, Amaj7
2. **The name of the 7th harmonic-minor mode:** theory calls it Ultralocrian (Super Locrian bb7). "Super Locrian"
   usually means the 7th mode of the melodic minor, a different scale. The menu says "Ultralocrian (Super Locrian bb7)".
3. Smaller slips: the Lydian chart labels its 7th chord m7b5 although the notes drawn are Bm7 (which is right); the
   Ionian #5 chart has a leftover "bIIIΔ7???" label.
4. The Ionian-modes table (page 36) and the charts of Aeolian #7, Locrian #6 and Ionian #5 agree with the theory for
   the notes of each mode.
5. **Notes outside the mode** (used from milestone 2, in Perform mode or with a Scale that has notes outside the mode):
   the manual says these chords were partly chosen by "what sounded best". Continuo's rule from theory: the chord the
   note has in the nearest mode on the same key that contains it (fewest notes different; on a tie the earlier mode in
   the menu). It agrees with the manual for 35 of the 50 such chords that could be checked. Example, C Ionian: Db =
   Dbmaj7, Eb = Ebmaj7, F# = F#m7b5, Ab = Abdim7, Bb = Bbmaj7.

## The controls (fixed from 0.1.0)

Ids, order, ranges and menus never change; anything new is added at the end. `check/golden/` holds the list as shipped
by 0.1.0 and 0.2.0 (identical) and 0.3.0 (the same 26, then 8 more) and a project saved by each; every build checks they all load.

| # | Control | Range | Default | Works from |
|---|---|---|---|---|
| 1 | Key | C to B | C | 0.1.0 |
| 2 | Mode | 14 modes | Ionian | 0.1.0 |
| 3 | Chord | Auto / Manual | Auto | 0.1.0 |
| 4 | Quality | 8 qualities, User 1-4 | Major 7th | 0.1.0 |
| 5 | Inversion | Root, 1st, 2nd, 3rd | Root | 0.1.0 |
| 6 | Voicing | Close, Drop 2, Drop 3, Spread | Close | 0.1.0 |
| 7 | Scale Steps | -14 to +14 | 0 | 0.1.0 |
| 8 | Chord Shift | -24 to +24 semitones | 0 | 0.1.0 |
| 9 | Play Mode | Quantise / Perform | Quantise | 0.2.0 |
| 10 | Scale | Off (mode notes) + the 28 scales | Off | 0.2.0 |
| 11-14 | Voice R, 3, 5, 7 | on / off | on | 0.2.0 |
| 15-26 | User 1-4, 2nd / 3rd / 4th note | 0 (empty) to 11 semitones above the root | 7sus4, 7sus2, 6, m6 | sound from 0.1.0, editor from 0.2.0 |
| 27 | Voice Step | Off, Up, Down, Up-Down, Random | Off | 0.3.0 |
| 28 | Voice Leading | Off, Smooth | Off | 0.3.0 |
| 29 | Random Inversion | on / off | off | 0.3.0 |
| 30 | Random Voicing | on / off | off | 0.3.0 |
| 31-34 | Chance Root, 3rd, 5th, 7th | 0 to 100 % | 100 % | 0.3.0 |

## Later (not planned; only built if asked)

- Strum: the chord notes start a few milliseconds apart. Done outside the plugin for now with `tools/scripter/Continuo-Strum.js`
  (a Scripter script placed after Continuo); a built-in version would need its own stuck-note testing.
- Input scaling / mirror (the hardware's attenuverter): done outside the plugin with `tools/scripter/Continuo-Mirror.js`.

## Ruled out (decided 2026-11-29; not to be built)

Live re-voice of held chords, each voice on its own MIDI channel, fuller chords (9ths, 11ths, 13ths), a built-in arpeggiator (use Logic's
own Arpeggiator after Continuo, which works well) and a mirror inside the plugin.

## Scripter scripts

`tools/scripter/` holds Logic Scripter scripts that work with Continuo (Mirror, Strum, Guard, and stuck-note-proof versions of the
Markov melody and Euclidean rhythm generators). See `tools/scripter/README.md`.

## Left out

Slew (MIDI notes can't glide; use the instrument's glide), the gate output (chord notes start and stop with the key),
Global Fine Tune, Unison mode and the calibration trimmers.

## Folders

| Folder | What it is |
|---|---|
| `engine/` | The engine. Plain C++, no plugin code: modes, chords, voicings, note spelling, and the note handling (what was sent, shared notes, all-off). Reusable for later plugins. |
| `plugin/` | The plugin wrapper: what Logic sees (an AU MIDI effect), the list of controls (`Parameters`), and the panel (`PluginEditor`, `Style`). |
| `check/` | `ContinuoCheck`: a console program that tests the plugin layer without a host; `golden/` holds the control list and a saved state of 0.1.0 and of 0.2.0. |
| `tools/install/` | The same installer as the other particledots plugins (unchanged), and the preset installer. |
| `presets/`, `tools/presets/` | The preset files, the script that writes them and the check that loads them. |
| `.github/workflows/` | The automatic build. |

## Checks run on every push

- **Engine self-test** (7,570,047 checks): the 14 modes and their 98 chords against lists typed in from theory; the
  harmonic-minor modes by chord name; spelling in every key and mode; borrowed chords; snapping and scale steps for
  every note, key and scale; Play mode and Scale (Quantise snaps to the Scale; Perform plays every note as played with
  every Scale, and equals Quantise with Chromatic); all 16 inversion / voicing combinations of Cmaj7 against written
  examples, and every quality keeps its notes; user chords with empty slots, fewer notes, every voicing; voice
  switches after inversion and voicing; every note 0-127 with thousands of random settings stays in range and never
  sounds a switched-off voice; shared pitches (also across play modes), changes while held, the same key twice,
  velocity 0, channels, poly aftertouch, all-off, every voice off; and a stuck-note fuzz of about 500,000 random events
  including milestone 2's controls (every note-on matched by exactly one note-off, nothing left sounding).
- **Plugin-layer check** (`ContinuoCheck`, 325 checks): golden control lists of 0.1.0 and 0.2.0; projects saved by
  0.1.0 and 0.2.0 restore every control and play without stuck notes; MIDI-effect flags, no audio buses, no latency;
  the MIDI path (default chord, channel / velocity / sample position, pass-through and order, offs from the record, 0-
  and 1-sample blocks); automating every control through every value, with and without held chords, sends no notes;
  transport stop, reset, releaseResources, prepareToPlay, All Notes Off and bypass while held; milestone 2 through the
  plugin (Perform, Scale, voice switches, user chords, switching while held); the user chord editor's rule (every case)
  and clicks on the panel's strip while a chord is held; three stuck-note fuzzes through the real plugin (plain, with
  bypass, and one that mostly moves milestone 2's controls; 18,000 blocks each); the panel opens, draws and resizes.
  The run also uploads pictures of the panel.
- **macOS build**: universal binary (Apple Silicon + Intel), ad-hoc signing, Apple's `auval -v aumi Cnto Pdot`,
  pluginval at strictness 5 (AU and VST3), and the package.

## Getting the plugin

1. Open the **Actions** tab of this repo and click the latest **Build Continuo** run.
2. At the bottom, under **Artifacts**, download **Continuo-macOS** and unzip it (twice: the download is a zip
   containing `Continuo-macOS.zip`).
3. Inside the `Continuo-macOS` folder are `Continuo.component`, `Continuo.vst3`, `INSTALL.txt`, `auval.log`, the
   pluginval logs and `Install-Unofficial-Plugin.command`.
4. In Terminal, once, clear the download block: `xattr -dr com.apple.quarantine ~/Downloads/Continuo-macOS/*`
   (adjust the path if you unzipped elsewhere).
5. **Easy install (Logic, Audio Unit):** double-click `Install-Unofficial-Plugin.command`. It asks for your Mac
   password once, installs the AU for all users and restarts the AU registrar.
6. Restart Logic. If it was already scanned, Logic Pro > Settings > Plug-In Manager > Reset & Rescan Selection.

Continuo is a MIDI effect: on a Software Instrument track, click an empty **MIDI FX** slot (above the instrument) >
**Audio Units > particledots > Continuo**. The same package also sits in a private draft release of this repo.

## Notes

- Built as a universal binary (Apple Silicon and Intel), macOS 11 or newer. Test machines: M4 Mac mini (macOS Tahoe,
  Logic Pro 11.2.2) and an Intel Mac (macOS 12.7.8, Logic Pro 10.7.8).
- Signed ad-hoc only (no Apple Developer account), hence the quarantine step above.
- Fixed identifiers (never to be changed): name Continuo, bundle id `com.particledots.continuo`, manufacturer code
  `Pdot`, plugin code `Cnto`, AU type MIDI effect (`aumi`). Internal name `Continuo`. Declared as a MIDI effect the same
  way as dotriaconta-tone (CHOMPI repo, `wt8-plugin` branch).
- The VST3 is built too; Logic uses only the AU, and the installer installs only the AU.
- Double-click a knob to return it to its default; drag the bottom-right corner to resize the window.
