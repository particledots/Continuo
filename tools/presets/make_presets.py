#!/usr/bin/env python3
"""Writes the Continuo presets (presets/<folder>/<name>.aupreset) and tools/presets/expected.json.

Plain Logic/AU preset files: they load into Continuo 0.3.0 as it is, nothing is rebuilt. Each holds all 34 controls,
in the same form the plugin saves them in a project. Run from anywhere: python3 tools/presets/make_presets.py
"""
import json, pathlib, plistlib, re, shutil, struct

ROOT = pathlib.Path(__file__).resolve().parents[2]
theory = (ROOT / "engine/src/Theory.cpp").read_text()
SCALES = re.findall(r'\{\s*"([^"]+)",\s*\{', theory)

KEYS = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
MODES = ["Ionian", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Locrian", "Aeolian #7", "Locrian #6",
         "Ionian #5", "Dorian #4", "Phrygian #3", "Lydian #2", "Ultralocrian"]
QUALITY = ["mMaj7", "dim7", "m7b5", "m7", "7", "maj7", "maj7#5", "7#5", "User 1", "User 2", "User 3", "User 4"]
INVERSION = ["Root", "1st", "2nd", "3rd"]
VOICING = ["Close", "Drop 2", "Drop 3", "Spread"]
STEP = ["Off", "Up", "Down", "Up-Down", "Random"]

# id -> (name Logic shows, lowest, highest, default)
CONTROLS = {
    "key": ("Key", 0, 11, 0), "mode": ("Mode", 0, 13, 0), "chord": ("Chord", 0, 1, 0),
    "quality": ("Quality", 0, 11, 5), "inversion": ("Inversion", 0, 3, 0), "voicing": ("Voicing", 0, 3, 0),
    "scaleSteps": ("Scale Steps", -14, 14, 0), "chordShift": ("Chord Shift", -24, 24, 0),
    "playMode": ("Play Mode", 0, 1, 0), "scale": ("Scale", 0, 28, 0),
    "voiceR": ("Voice R", 0, 1, 1), "voice3": ("Voice 3", 0, 1, 1), "voice5": ("Voice 5", 0, 1, 1),
    "voice7": ("Voice 7", 0, 1, 1),
}
for u, notes in enumerate([(5, 7, 10), (2, 7, 10), (4, 7, 9), (3, 7, 9)], 1):
    for letter, ordinal, v in zip("abc", ("2nd", "3rd", "4th"), notes):
        CONTROLS[f"user{u}{letter}"] = (f"User {u} {ordinal} note", 0, 11, v)
CONTROLS.update({
    "voiceStep": ("Voice Step", 0, 4, 0), "voiceLeading": ("Voice Leading", 0, 1, 0),
    "randomInversion": ("Random Inversion", 0, 1, 0), "randomVoicing": ("Random Voicing", 0, 1, 0),
    "chanceR": ("Chance Root", 0, 100, 100), "chance3": ("Chance 3rd", 0, 100, 100),
    "chance5": ("Chance 5th", 0, 100, 100), "chance7": ("Chance 7th", 0, 100, 100),
})

def key(k):   return {"key": KEYS.index(k)}
def mode(m):  return {"mode": MODES.index(m)}
def voicing(v): return {"voicing": VOICING.index(v)}
def step(s):  return {"voiceStep": STEP.index(s)}
def manual(q): return {"chord": 1, "quality": QUALITY.index(q)}
def scale(name): return {"scale": SCALES.index(name) + 1}
SMOOTH = {"voiceLeading": 1}

def P(*parts):
    d = {}
    for part in parts:
        d.update(part)
    return d

# folder, name, what it is, guide patches that use it, settings that differ from the defaults
PRESETS = [
    ("Chords", "Open Sevenths", "The starting settings: C major, one key gives a seventh chord.", "1, 4, 17", P()),
    ("Chords", "Smooth C Major", "Chords that move as little as possible from one to the next.", "2, 11, 13, 16", P(SMOOTH)),
    ("Chords", "Wide Dorian Wash", "D Dorian with wide, open chords.", "3", P(key("D"), mode("Dorian"), voicing("Spread"))),
    ("Chords", "Open Fifths Bass", "Root and fifth only. Play low.", "6", P({"voice3": 0, "voice7": 0})),
    ("Chords", "Rootless Keys", "3rd, 5th and 7th: leave the root to a bass.", "7", P({"voiceR": 0})),
    ("Chords", "Borrowed Colours", "Notes as played; notes outside the key bring borrowed chords.", "8", P({"playMode": 1})),
    ("Chords", "Lydian Lift", "F Lydian, drop 2, smooth: bright and floating.", "",
        P(key("F"), mode("Lydian"), voicing("Drop 2"), SMOOTH)),
    ("Chords", "Harmonic Minor Drama", "A harmonic minor, drop 2, smooth.", "",
        P(key("A"), mode("Aeolian #7"), voicing("Drop 2"), SMOOTH)),
    ("Chords", "Phrygian Dusk", "E Phrygian, drop 3: dark and broad.", "",
        P(key("E"), mode("Phrygian"), voicing("Drop 3"))),
    ("Chords", "Blues Colours", "C Mixolydian; your playing snaps to the blues scale.", "",
        P(mode("Mixolydian"), scale("Blues"))),
    ("Chords", "Jazz Shells", "Root, 3rd and 7th, smooth. Room for a melody.", "", P({"voice5": 0}, SMOOTH)),
    ("Chords", "Suspended Clouds", "A 7sus4 on every note, spread wide.", "", P(manual("User 1"), voicing("Spread"))),
    ("Chords", "Glass Add Nine", "An add9 chord on every note, spread wide (uses user chord 3).", "",
        P(manual("User 3"), voicing("Spread"), {"user3a": 2, "user3b": 4, "user3c": 7})),

    ("Motion", "Up And Down Line", "One chord note per key press, up and back.", "5", P(step("Up-Down"))),
    ("Motion", "Falling Line", "One chord note per key press, from the top down.", "", P(step("Down"), voicing("Drop 2"))),
    ("Motion", "Wandering Notes", "One random chord note per key press, smooth.", "", P(step("Random"), SMOOTH)),
    ("Motion", "Never The Same Twice", "New inversion and voicing every press; 5th and 7th come and go.", "9",
        P({"randomInversion": 1, "randomVoicing": 1, "chance5": 60, "chance7": 40})),
    ("Motion", "Raindrops", "Sparse single notes with rests. Feed it repeated notes.", "",
        P(step("Random"), voicing("Spread"), {"chanceR": 55, "chance3": 55, "chance5": 55, "chance7": 55})),
    ("Motion", "Breathing Chords", "Smooth chords whose upper notes come and go.", "",
        P(SMOOTH, {"chance3": 85, "chance5": 60, "chance7": 70})),

    ("With particledots", "Canopy Chords for Clocked Tone", "A minor, smooth. Clocked Tone preset Slow Canopy first.", "10",
        P(key("A"), mode("Aeolian"), SMOOTH)),
    ("With particledots", "Cipher Changes for 8 Bit Cyfucked", "Drop 2, an octave up. 8-Bit Cyfucked preset Bass Cipher first.", "12",
        P(voicing("Drop 2"), {"chordShift": 12})),
    ("With particledots", "Folded Steps for COMPLICATOR", "One note at a time, upwards. COMPLICATOR preset Fold Pluck.", "14",
        P(step("Up"))),
    ("With particledots", "Choir Chords for Fourarea", "Drop 2. Fourarea preset Two Clocks, Voices 8.", "15",
        P(voicing("Drop 2"))),
    ("With particledots", "Swept Sevenths for DUAL APF", "Spread chords. DUAL-APF preset Bar Sweep after the instrument.", "18",
        P(voicing("Spread"))),
]

def state_blob(values):
    """The plugin's own saved-state form (JUCE copyXmlToBinary)."""
    rows = "".join(f'<PARAM id="{i}" value="{float(values[i])}"/>' for i in sorted(values))
    xml = ('<?xml version="1.0" encoding="UTF-8"?> '
           f'<Continuo pluginVersion="0.3.0">{rows}</Continuo>').encode()
    return struct.pack("<II", 0x21324356, len(xml)) + xml + b"\0"

def code(four):
    return struct.unpack(">i", four.encode())[0]

def main():
    out = ROOT / "presets"
    shutil.rmtree(out, ignore_errors=True)
    expected = []
    for folder, name, about, patches, changes in PRESETS:
        values = {i: c[3] for i, c in CONTROLS.items()}
        assert set(changes) <= set(values), name
        values.update(changes)
        for i, v in values.items():
            assert CONTROLS[i][1] <= v <= CONTROLS[i][2], (name, i, v)
        path = out / folder / f"{name}.aupreset"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(plistlib.dumps({
            "data": b"", "jucePluginState": state_blob(values), "manufacturer": code("Pdot"),
            "name": name, "subtype": code("Cnto"), "type": code("aumi"), "version": 0,
        }))
        expected.append({"file": f"{folder}/{name}.aupreset", "about": about, "patches": patches,
                         "ids": values,
                         "normalised": {CONTROLS[i][0]: (v - CONTROLS[i][1]) / (CONTROLS[i][2] - CONTROLS[i][1])
                                        for i, v in values.items()}})
    assert len({tuple(sorted(e["ids"].items())) for e in expected}) == len(expected), "two presets are identical"
    (ROOT / "tools/presets/expected.json").write_text(json.dumps(expected, indent=1) + "\n")
    print(len(expected), "presets written")

main()
