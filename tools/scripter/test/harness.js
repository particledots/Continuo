// A small stand-in for Logic's Scripter: just enough of the API to run the three scripts and fuzz them.
const fs = require ('fs'), vm = require ('vm');

function makeHost (file, opts = {})
{
    let clock = 1000000, seq = 0, playing = false, dropOnStop = !!opts.dropOnStop;
    let rngState = opts.seed || 1;
    const rnd = () => { rngState = (rngState * 1664525 + 1013904223) >>> 0; return rngState / 4294967296; };
    const queue = [];            // {t, seq, ev}
    const out = [];              // delivered downstream, in order
    class Event { constructor (o) { this.channel = o ? o.channel : 1; }
        send () { queue.push ({ t: clock, seq: seq++, ev: this.clone() }); }
        sendAfterMilliseconds (ms) { queue.push ({ t: clock + ms, seq: seq++, ev: this.clone() }); }
        clone () { return Object.assign (Object.create (Object.getPrototypeOf (this)), this); } }
    class NoteOn  extends Event { constructor (o) { super (o); this.pitch = o ? o.pitch : 60; this.velocity = o ? o.velocity : 100; } }
    class NoteOff extends Event { constructor (o) { super (o); this.pitch = o ? o.pitch : 60; this.velocity = o ? o.velocity : 0; } }
    class PolyPressure extends Event { constructor (o) { super (o); this.pitch = o ? o.pitch : 60; this.value = o ? o.value : 0; } }
    class ControlChange extends Event { constructor (o) { super (o); this.number = o ? o.number : 1; this.value = o ? o.value : 0; } }
    const ctx = { Event, NoteOn, NoteOff, PolyPressure, ControlChange, Math: Object.create (Math), console, Trace: () => {},
                  Date: { now: () => clock }, GetTimingInfo: () => ({ playing }) };
    ctx.Math.random = rnd;
    vm.createContext (ctx);
    vm.runInContext (fs.readFileSync (file, 'utf8'), ctx);
    const params = {};
    for (const p of ctx.PluginParameters) params[p.name] = p.defaultValue;
    ctx.GetParameter = (n) => params[n];
    const deliver = () => {
        queue.sort ((a, b) => a.t - b.t || a.seq - b.seq);
        while (queue.length && queue[0].t <= clock) { const q = queue.shift(); out.push ({ t: q.t, ev: q.ev }); }
    };
    const host = {
        ctx, out, params, rnd,
        now: () => clock,
        set (n, v) { params[n] = v; },
        send (ev) { ctx.HandleMIDI (ev); deliver(); },
        tick (ms) { clock += ms; deliver(); if (ctx.ProcessMIDI) ctx.ProcessMIDI(); deliver(); },
        play (p) { playing = p; if (! p && dropOnStop) queue.length = 0; if (ctx.ProcessMIDI) ctx.ProcessMIDI(); deliver(); },
        reset () { if (dropOnStop) queue.length = 0; if (ctx.Reset) ctx.Reset(); deliver(); },
        on (ch, p, v = 100) { const e = new NoteOn(); e.channel = ch; e.pitch = p; e.velocity = v; host.send (e); },
        off (ch, p) { const e = new NoteOff(); e.channel = ch; e.pitch = p; host.send (e); },
        cc (ch, n, v) { const e = new ControlChange(); e.channel = ch; e.number = n; e.value = v; host.send (e); },
        pending: () => queue.length,
    };
    return host;
}

// What an instrument would be doing after a stream of messages: a note is on from its note-on until its note-off.
function instrument (out)
{
    const on = {}, problems = [];
    for (const { ev } of out)
    {
        const isOn = ev instanceof Object && ev.constructor.name === 'NoteOn' && ev.velocity > 0;
        const isOff = ev.constructor.name === 'NoteOff' || (ev.constructor.name === 'NoteOn' && ev.velocity === 0);
        if (! isOn && ! isOff) continue;
        const k = ev.channel * 128 + ev.pitch;
        if (isOn) { if (on[k]) problems.push ('on twice ' + k); on[k] = true; }
        else { if (! on[k]) problems.push ('off without on ' + k); delete on[k]; }
    }
    return { stillOn: Object.keys (on).length, problems };
}
module.exports = { makeHost, instrument };
