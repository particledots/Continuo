// Continuo Strum  (Logic Pro Scripter, MIDI FX)
//
// Put it in a MIDI FX slot AFTER Continuo: it spreads the chord's notes out in time, like a strummed chord.
//
//     generator or keys  ->  Continuo  ->  Continuo Strum  ->  instrument
//
//   Spread:     milliseconds between one chord note and the next (0 = no strum)
//   Direction:  Up (low to high), Down (high to low), Up and down (alternates with every chord) or Random
//
// The first note of an Up strum sounds at once. Down and Random start the strum at once too when the chord has four
// notes; with fewer notes (voices switched off in Continuo) they start up to three spreads late.
// A note-off is held back until after its note has started, so letting go mid-strum ends every note.
// Transport stop and a script reset end every note this script has started or has waiting to start.

var NeedsTimingInfo = true;

var PluginParameters = [
    { name: "Spread", type: "lin", minValue: 0, maxValue: 200, numberOfSteps: 200, defaultValue: 40, unit: "ms" },
    { name: "Direction", type: "menu", valueStrings: ["Up", "Down", "Up and down", "Random"], defaultValue: 0 }
];

var due = {};               // key (channel * 128 + pitch) -> time its note-on is (or was) due
var burstTime = -1000, burstIndex = 0, burstOrder = [0, 1, 2, 3], flip = false;
var wasPlaying = false;

function keyOf (ch, pitch) { return ch * 128 + pitch; }

function newOrder ()
{
    var d = GetParameter ("Direction");
    if (d === 3)
    {
        var a = [0, 1, 2, 3];
        for (var i = 3; i > 0; --i)
        {
            var j = Math.floor (Math.random() * (i + 1));
            var t = a[i]; a[i] = a[j]; a[j] = t;
        }
        return a;
    }
    var down = d === 1 || (d === 2 && flip);
    if (d === 2) flip = ! flip;
    return down ? [3, 2, 1, 0] : [0, 1, 2, 3];
}

function HandleMIDI (e)
{
    var spread = GetParameter ("Spread");
    if (e instanceof NoteOn && e.velocity > 0)
    {
        var now = Date.now();
        var k = keyOf (e.channel, e.pitch);
        if (now - burstTime > 5 || burstIndex > 3) { burstIndex = 0; burstOrder = newOrder(); }
        burstTime = now;
        var delay = spread > 0 ? burstOrder[burstIndex] * spread : 0;
        burstIndex++;
        due[k] = now + delay;
        if (delay > 0) e.sendAfterMilliseconds (delay);
        else e.send();
    }
    else if (e instanceof NoteOff || e instanceof NoteOn)            // velocity-0 note-on = note-off
    {
        var k2 = keyOf (e.channel, e.pitch);
        var wait = due[k2] !== undefined ? due[k2] - Date.now() : 0;
        delete due[k2];
        if (wait > 0) e.sendAfterMilliseconds (wait + 1);            // after its note has started
        else e.send();
    }
    else
        e.send();
}

function endAll ()
{
    var now = Date.now();
    for (var k in due)
    {
        var ch = Math.floor (k / 128), pitch = k % 128;
        var o = new NoteOff;
        o.channel = ch;
        o.pitch = pitch;
        o.send();
        if (due[k] > now)                                            // its note-on may still be on its way
        {
            var o2 = new NoteOff;
            o2.channel = ch;
            o2.pitch = pitch;
            o2.sendAfterMilliseconds (due[k] - now + 2);
        }
    }
    due = {};
}

function ProcessMIDI ()
{
    var playing = GetTimingInfo().playing;
    if (wasPlaying && ! playing) endAll();
    wasPlaying = playing;
}

function Reset () { endAll(); }
