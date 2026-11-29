// Continuo Guard  (Logic Pro Scripter, MIDI FX)
//
// Put it in a MIDI FX slot BETWEEN a generator script (Markov, Euclidean ...) and Continuo:
//     generator  ->  Continuo Guard  ->  Continuo  ->  instrument
//
// What it does: it remembers every note it has let through and makes sure each one is ended exactly once.
//   - A note-on for a note that is still on first ends the old one, then starts the new one.
//   - A note-off for a note that is not on is dropped (it can never end the wrong thing downstream).
//   - Optional: every note goes out on one MIDI channel (a note-on and its note-off on different channels is a
//     common way for a script to leave a note hanging in a chord plug-in).
//   - Optional: a note that has been on longer than "Max note length" is ended for you.
//   - Transport stop, a script reset and "all notes off" end everything it let through.
// Nothing else is changed: velocity, timing and every other message pass straight through.

var NeedsTimingInfo = true;

var PluginParameters = [
    { name: "Channel", type: "menu",
      valueStrings: ["Keep", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"],
      defaultValue: 0 },
    { name: "Max note length", type: "menu",
      valueStrings: ["Off", "1 s", "2 s", "4 s", "8 s", "16 s", "32 s"],
      defaultValue: 0 }
];

var MAX_MS = [0, 1000, 2000, 4000, 8000, 16000, 32000];
var sounding = {};          // key (channel * 128 + pitch) -> time the note went on
var wasPlaying = false;

function chanOf (e)
{
    var c = GetParameter ("Channel");
    return c === 0 ? e.channel : c;
}

function keyOf (ch, pitch) { return ch * 128 + pitch; }

function sendOff (ch, pitch)
{
    var o = new NoteOff;
    o.channel = ch;
    o.pitch = pitch;
    o.send();
}

function endAll ()
{
    for (var k in sounding)
        sendOff (Math.floor (k / 128), k % 128);
    sounding = {};
}

function HandleMIDI (e)
{
    if (e instanceof NoteOn && e.velocity > 0)
    {
        var ch = chanOf (e);
        var k = keyOf (ch, e.pitch);
        if (sounding[k] !== undefined) sendOff (ch, e.pitch);      // same note again: end the old one first
        sounding[k] = Date.now();
        e.channel = ch;
        e.send();
    }
    else if (e instanceof NoteOff || e instanceof NoteOn)           // a note-on with velocity 0 is a note-off
    {
        var ch2 = chanOf (e);
        var k2 = keyOf (ch2, e.pitch);
        if (sounding[k2] === undefined) return;                      // not on: drop it
        delete sounding[k2];
        sendOff (ch2, e.pitch);
    }
    else
    {
        if (e instanceof PolyPressure) e.channel = chanOf (e);
        e.send();
        // "all sound off" / "all notes off" from upstream: everything we let through ends now
        if (e instanceof ControlChange && (e.number === 120 || e.number === 123)) endAll();
    }
}

function watchdog ()
{
    var limit = MAX_MS[GetParameter ("Max note length")];
    if (limit === 0) return;
    var now = Date.now();
    for (var k in sounding)
        if (now - sounding[k] > limit)
        {
            sendOff (Math.floor (k / 128), k % 128);
            delete sounding[k];
        }
}

function ProcessMIDI ()
{
    var playing = GetTimingInfo().playing;
    if (wasPlaying && ! playing) endAll();                           // transport stop
    wasPlaying = playing;
    watchdog();
}

function Idle () { watchdog(); }

function Reset () { endAll(); }
