// Continuo Markov  (Logic Pro Scripter, MIDI FX)
//
// A melody generator made to sit BEFORE Continuo:   Continuo Markov -> Continuo -> instrument
// It plays one note per step, where each note depends on the one before (a Markov chain over the scale steps):
//   Repeat / Step / Skip / Leap set how likely the next note is the same, a neighbour, two away, or a jump.
// Notes come from the Root and Scale you pick here; Continuo then makes the chords from them.
//
// Made to be stuck-note-proof: every note-off is for exactly the pitch that was sent, a note never starts while the
// same pitch is still sounding, and transport stop, jumping back, looping and "reset" end everything at once.

var NeedsTimingInfo = true;

var SCALES = [[0,2,4,5,7,9,11], [0,2,3,5,7,8,10], [0,2,3,5,7,8,11], [0,2,4,7,9], [0,3,5,7,10]];
var RATES = [0.25, 1/3, 0.5, 2/3, 1, 2];

var PluginParameters = [
    { name: "Rate", type: "menu", valueStrings: ["1/16", "1/8 triplet", "1/8", "1/4 triplet", "1/4", "1/2"], defaultValue: 2 },
    { name: "Scale", type: "menu", valueStrings: ["Major", "Natural minor", "Harmonic minor", "Major pentatonic", "Minor pentatonic"], defaultValue: 0 },
    { name: "Root note", type: "lin", minValue: 36, maxValue: 84, numberOfSteps: 48, defaultValue: 60 },
    { name: "Octaves", type: "lin", minValue: 1, maxValue: 4, numberOfSteps: 3, defaultValue: 2 },
    { name: "Repeat", type: "lin", minValue: 0, maxValue: 100, numberOfSteps: 100, defaultValue: 10, unit: "%" },
    { name: "Step", type: "lin", minValue: 0, maxValue: 100, numberOfSteps: 100, defaultValue: 60, unit: "%" },
    { name: "Skip", type: "lin", minValue: 0, maxValue: 100, numberOfSteps: 100, defaultValue: 20, unit: "%" },
    { name: "Leap", type: "lin", minValue: 0, maxValue: 100, numberOfSteps: 100, defaultValue: 10, unit: "%" },
    { name: "Rests", type: "lin", minValue: 0, maxValue: 100, numberOfSteps: 100, defaultValue: 15, unit: "%" },
    { name: "Gate", type: "lin", minValue: 10, maxValue: 100, numberOfSteps: 90, defaultValue: 70, unit: "%" },
    { name: "Velocity", type: "lin", minValue: 1, maxValue: 127, numberOfSteps: 126, defaultValue: 100 },
    { name: "Channel", type: "lin", minValue: 1, maxValue: 16, numberOfSteps: 15, defaultValue: 1 }
];

var sounding = {};          // pitch -> beat at which it is to end
var degree = 0, lastEnd = -1;
var wasPlaying = false;

function pitchOf (deg)
{
    var s = SCALES[GetParameter ("Scale")];
    var oct = Math.floor (deg / s.length);
    var p = GetParameter ("Root note") + oct * 12 + s[deg - oct * s.length];
    while (p > 127) p -= 12;
    return p;
}

function pick ()
{
    var span = GetParameter ("Octaves") * SCALES[GetParameter ("Scale")].length;
    var w = [GetParameter ("Repeat"), GetParameter ("Step"), GetParameter ("Skip"), GetParameter ("Leap")];
    var total = w[0] + w[1] + w[2] + w[3];
    if (total <= 0) return degree;
    var r = Math.random() * total, kind = 0;
    while (kind < 3 && r >= w[kind]) { r -= w[kind]; kind++; }
    var dist = kind === 0 ? 0 : kind === 1 ? 1 : kind === 2 ? 2 : 3 + Math.floor (Math.random() * 4);
    var dir = Math.random() < 0.5 ? -1 : 1;
    var d = degree + dir * dist;
    if (d < 0 || d >= span) d = degree - dir * dist;                // bounce off the ends
    if (d < 0 || d >= span) d = degree;
    return d;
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
    if (! t.playing) { if (wasPlaying) { endAll(); lastEnd = -1; } wasPlaying = false; return; }
    wasPlaying = true;
    if (lastEnd >= 0 && Math.abs (t.blockStartBeat - lastEnd) > 0.001) endAll();   // a jump or a loop
    lastEnd = t.blockEndBeat;

    var len = RATES[GetParameter ("Rate")];
    var step = Math.ceil (t.blockStartBeat / len - 1e-9) * len;
    for (; step < t.blockEndBeat - 1e-9; step += len)
    {
        flushOffs (step, false);
        if (Math.random() * 100 < GetParameter ("Rests")) continue;
        degree = pick();
        var pitch = pitchOf (degree);
        if (sounding[pitch] !== undefined) { sendOff (pitch, step); delete sounding[pitch]; }   // never two on at once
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

function Reset () { endAll(); lastEnd = -1; degree = 0; }
