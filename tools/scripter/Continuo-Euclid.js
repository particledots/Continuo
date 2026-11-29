// Continuo Euclid  (Logic Pro Scripter, MIDI FX)
//
// A rhythm generator made to sit BEFORE Continuo:   Continuo Euclid -> Continuo -> instrument
// It spreads "Hits" as evenly as possible over "Steps" (the Euclidean rhythm), then turns each hit into a note.
//   Rotate    slides the pattern along.
//   Pitch     walks up and down the notes of the Scale from the Root: Fixed, Up, Down, Up and down or Random.
//
// Made to be stuck-note-proof: every note-off is for exactly the pitch that was sent, a note never starts while the
// same pitch is still sounding, and transport stop, jumping back, looping and "reset" end everything at once.

var NeedsTimingInfo = true;

var SCALES = [[0,2,4,5,7,9,11], [0,2,3,5,7,8,10], [0,2,3,5,7,8,11], [0,2,4,7,9], [0,3,5,7,10]];
var RATES = [0.25, 1/3, 0.5, 2/3, 1, 2];

var PluginParameters = [
    { name: "Rate", type: "menu", valueStrings: ["1/16", "1/8 triplet", "1/8", "1/4 triplet", "1/4", "1/2"], defaultValue: 0 },
    { name: "Steps", type: "lin", minValue: 1, maxValue: 32, numberOfSteps: 31, defaultValue: 16 },
    { name: "Hits", type: "lin", minValue: 0, maxValue: 32, numberOfSteps: 32, defaultValue: 5 },
    { name: "Rotate", type: "lin", minValue: 0, maxValue: 31, numberOfSteps: 31, defaultValue: 0 },
    { name: "Scale", type: "menu", valueStrings: ["Major", "Natural minor", "Harmonic minor", "Major pentatonic", "Minor pentatonic"], defaultValue: 0 },
    { name: "Root note", type: "lin", minValue: 36, maxValue: 84, numberOfSteps: 48, defaultValue: 60 },
    { name: "Pitch", type: "menu", valueStrings: ["Fixed", "Up", "Down", "Up and down", "Random"], defaultValue: 1 },
    { name: "Pitch range", type: "lin", minValue: 1, maxValue: 14, numberOfSteps: 13, defaultValue: 4, unit: "steps" },
    { name: "Gate", type: "lin", minValue: 10, maxValue: 100, numberOfSteps: 90, defaultValue: 60, unit: "%" },
    { name: "Velocity", type: "lin", minValue: 1, maxValue: 127, numberOfSteps: 126, defaultValue: 100 },
    { name: "Channel", type: "lin", minValue: 1, maxValue: 16, numberOfSteps: 15, defaultValue: 1 }
];

var sounding = {};
var hitCount = 0, lastEnd = -1;
var wasPlaying = false;

function isHit (index)
{
    var steps = GetParameter ("Steps");
    var hits = Math.min (GetParameter ("Hits"), steps);
    var i = ((index + GetParameter ("Rotate")) % steps + steps) % steps;
    return hits > 0 && (i * hits) % steps < hits;                    // Bresenham: hits spread evenly
}

function pitchOf (n)
{
    var s = SCALES[GetParameter ("Scale")];
    var oct = Math.floor (n / s.length);
    var p = GetParameter ("Root note") + oct * 12 + s[n - oct * s.length];
    while (p > 127) p -= 12;
    return p;
}

function nextDegree ()
{
    var range = GetParameter ("Pitch range"), mode = GetParameter ("Pitch"), c = hitCount++;
    if (mode === 0) return 0;
    if (mode === 1) return c % range;
    if (mode === 2) return range - 1 - (c % range);
    if (mode === 3) { var m = c % (range * 2 - (range > 1 ? 2 : 1)); return m < range ? m : range * 2 - 2 - m; }
    return Math.floor (Math.random() * range);
}

function sendOff (pitch, beat)
{
    var o = new NoteOff;
    o.channel = GetParameter ("Channel");
    o.pitch = pitch;
    if (beat === undefined) o.send(); else o.sendAtBeat (beat);
}

function flushOffs (upTo, strict)
{
    // end every note whose end falls before upTo; they are sent now, inside this block, never ahead of time
    var t = GetTimingInfo();
    for (var p in sounding)
        if (strict ? sounding[p] < upTo - 1e-9 : sounding[p] <= upTo + 1e-9)
        {
            sendOff (+p, Math.max (Math.min (sounding[p], upTo), t.blockStartBeat));
            delete sounding[p];
        }
}

function endAll ()
{
    for (var p in sounding) sendOff (+p);
    sounding = {};
}

function ProcessMIDI ()
{
    var t = GetTimingInfo();
    if (! t.playing) { if (wasPlaying) { endAll(); lastEnd = -1; hitCount = 0; } wasPlaying = false; return; }
    wasPlaying = true;
    if (lastEnd >= 0 && Math.abs (t.blockStartBeat - lastEnd) > 0.001) { endAll(); hitCount = 0; }
    lastEnd = t.blockEndBeat;

    var len = RATES[GetParameter ("Rate")];
    var first = Math.ceil (t.blockStartBeat / len - 1e-9);
    for (var idx = first; idx * len < t.blockEndBeat - 1e-9; ++idx)
    {
        var step = idx * len;
        flushOffs (step, false);
        if (! isHit (idx)) continue;
        var pitch = pitchOf (nextDegree());
        if (sounding[pitch] !== undefined) { sendOff (pitch, step); delete sounding[pitch]; }
        var n = new NoteOn;
        n.channel = GetParameter ("Channel");
        n.pitch = pitch;
        n.velocity = GetParameter ("Velocity");
        n.sendAtBeat (step);
        var end = step + len * GetParameter ("Gate") / 100;
        sounding[pitch] = end;
    }
    flushOffs (t.blockEndBeat, true);
}

function Reset () { endAll(); lastEnd = -1; hitCount = 0; }
