// Continuo Mirror / Scale  (Logic Pro Scripter, MIDI FX)
//
// Put it in a MIDI FX slot BEFORE Continuo (the hardware's CV attenuverter): it moves every note you play (or a
// generator plays) around a pivot note, and Continuo then snaps the result to the key and mode.
//
//     new pitch = pivot + (pitch - pivot) x amount
//
//   amount -100%  = a mirror: notes above the pivot go the same distance below it, and the other way round (default)
//   amount +100%  = nothing changes
//   amount  +50%  = the playing is squeezed to half its width around the pivot (an attenuator)
//   amount -200%  = a mirror twice as wide
//
// Every note-off uses the pitch that its note-on was sent with, so changing a setting while notes are held never
// leaves a note hanging. A result outside 0-127 is moved by whole octaves into range.

var PluginParameters = [
    { name: "Amount", type: "lin", minValue: -200, maxValue: 200, numberOfSteps: 400, defaultValue: -100, unit: "%" },
    { name: "Pivot note", type: "lin", minValue: 0, maxValue: 127, numberOfSteps: 127, defaultValue: 60 },
    { name: "Pivot between two notes", type: "checkbox", defaultValue: 0 }
];

var sent = {};              // key (channel * 128 + pitch played) -> pitch sent
var count = {};             // key (channel * 128 + pitch sent) -> how many played notes are using it

function keyOf (ch, pitch) { return ch * 128 + pitch; }

function mapPitch (p)
{
    var amount = GetParameter ("Amount") / 100;
    var pivot = GetParameter ("Pivot note") + (GetParameter ("Pivot between two notes") ? 0.5 : 0);
    var q = Math.round (pivot + (p - pivot) * amount);
    while (q < 0) q += 12;
    while (q > 127) q -= 12;
    return q;
}

function endOne (ch, outPitch, template)
{
    var ko = keyOf (ch, outPitch);
    if (count[ko] === undefined) return;
    if (--count[ko] > 0) return;                                     // another held note still uses this pitch
    delete count[ko];
    var o = new NoteOff;
    o.channel = ch;
    o.pitch = outPitch;
    o.send();
}

function HandleMIDI (e)
{
    if (e instanceof NoteOn && e.velocity > 0)
    {
        var k = keyOf (e.channel, e.pitch);
        if (sent[k] !== undefined) endOne (e.channel, sent[k]);      // same key again without a release
        var q = mapPitch (e.pitch);
        sent[k] = q;
        var ko = keyOf (e.channel, q);
        if (count[ko] === undefined) { count[ko] = 1; e.pitch = q; e.send(); }
        else { count[ko]++; }                                        // pitch already sounding: share it
    }
    else if (e instanceof NoteOff || e instanceof NoteOn)            // velocity-0 note-on = note-off
    {
        var k2 = keyOf (e.channel, e.pitch);
        if (sent[k2] === undefined) return;                          // we never sent it: drop
        var q2 = sent[k2];
        delete sent[k2];
        endOne (e.channel, q2);
    }
    else if (e instanceof PolyPressure)
    {
        var k3 = keyOf (e.channel, e.pitch);
        if (sent[k3] === undefined) return;
        e.pitch = sent[k3];
        e.send();
    }
    else
        e.send();
}

function Reset ()
{
    for (var k in count)
    {
        var o = new NoteOff;
        o.channel = Math.floor (k / 128);
        o.pitch = k % 128;
        o.send();
    }
    sent = {};
    count = {};
}
