# Continuo Scripter scripts

Logic Pro Scripter (MIDI FX) scripts that work with Continuo. No build, no install: open a Scripter in a MIDI FX slot,
choose "Open Script in Editor", paste the file in, press "Run Script". Each one was run through a simulated Logic
(`test/`, run with `node test.js` and `node gen-test.js`) with random notes, releases, stops, loops and setting changes.

| Script | Slot | What it does |
|---|---|---|
| Continuo-Mirror.js | before Continuo | Mirrors or squeezes the notes around a pivot note |
| Continuo-Strum.js | after Continuo | Spreads the chord notes out in time (up, down, up and down, random) |
| Continuo-Guard.js | between a generator and Continuo | Fixes stuck notes from other scripts: every note-off is matched to a note-on |
| Continuo-Markov-Melody.js | before Continuo | Your Markov Melodic Generator v2 with a note keeper added (no stuck notes) |
| Continuo-Euclid-Rhythm.js | before Continuo | Your Euclidean Rhythm Generator with a note keeper added (no stuck notes) |

Order for a full chain: generator, Mirror, Continuo, Strum, instrument.
