// Beat-clock simulator for the two generators (transport, loop, stop, reset, parameter changes, and "Guard" after them)
const fs = require ('fs'), vm = require ('vm');
const S = require('path').join(__dirname, '..') + '/';
let checks = 0, fails = 0;
const CHECK = (c, m) => { ++checks; if (! c) { ++fails; if (fails < 15) console.log ('FAIL', m); } };

function run (file, seed, dropPendingOnStop)
{
    let rs = seed; const rnd = () => { rs = (rs * 1664525 + 1013904223) >>> 0; return rs / 4294967296; };
    let playing = false, bs = 0, be = 0;
    const q = []; const out = []; let sq = 0;
    class Ev { constructor (o) { this.channel = o ? o.channel : 1; }
        send () { q.push ({ b: bs, s: sq++, e: Object.assign (Object.create (Object.getPrototypeOf (this)), this) }); }
        sendAtBeat (b) { q.push ({ b, s: sq++, e: Object.assign (Object.create (Object.getPrototypeOf (this)), this) }); } }
    class NoteOn extends Ev { constructor (o) { super (o); this.pitch = 60; this.velocity = 100; } }
    class NoteOff extends Ev { constructor (o) { super (o); this.pitch = 60; this.velocity = 0; } }
    const ctx = { NoteOn, NoteOff, Math: Object.create (Math), GetTimingInfo: () => ({ playing, blockStartBeat: bs, blockEndBeat: be, tempo: 120 }) };
    ctx.Math.random = rnd;
    vm.createContext (ctx); vm.runInContext (fs.readFileSync (file, 'utf8'), ctx);
    const P = {}; for (const p of ctx.PluginParameters) P[p.name] = p.defaultValue; ctx.GetParameter = n => P[n];
    const flush = (upTo) => { q.sort ((a, b) => a.b - b.b || a.s - b.s);
        while (q.length && q[0].b < upTo) { const x = q.shift(); x.e.beat = x.b; out.push (x.e); } };
    return { ctx, P, out, q, rnd,
        block (ms = 10) { const beats = ms / 1000 * 2; be = bs + beats; ctx.ProcessMIDI(); flush (be); bs = be; },
        play (p) { playing = p; if (! p) { be = bs; ctx.ProcessMIDI(); flush (bs + 1e-9); if (dropPendingOnStop) q.length = 0; else flush (1e9); } },
        jump (b) { bs = b; }, reset () { ctx.Reset(); flush (bs + 1e-9); if (dropPendingOnStop) q.length = 0; },
        beat: () => bs };
}
function state (out) { const on = {}, bad = []; for (const e of out) { const k = e.channel * 128 + e.pitch;
    if (e.constructor.name === 'NoteOn') { if (on[k]) bad.push ('on twice'); on[k] = 1; } else { if (! on[k]) bad.push ('off w/o on'); delete on[k]; } }
    return { n: Object.keys (on).length, bad }; }

for (const file of ['Continuo-Markov-Melody.js', 'Continuo-Euclid-Rhythm.js'])
for (const drop of [false, true])
for (const shareNote of [false, true])
for (let seed = 1; seed <= 40; ++seed)
{
    const h = run (S + file, seed, drop);
    const randomise = () => { for (const p of h.ctx.PluginParameters) {
        if (p.type === 'momentary') continue;
        if (shareNote && /Note$/.test (p.name)) { h.P[p.name] = 40; continue; }
        if (p.type === 'menu') h.P[p.name] = Math.floor (h.rnd() * p.valueStrings.length);
        else if (p.type === 'checkbox') h.P[p.name] = h.rnd() < 0.8 ? 1 : 0;
        else h.P[p.name] = Math.round (p.minValue + h.rnd() * (p.maxValue - p.minValue)); } };
    randomise();
    h.play (true);
    for (let i = 0; i < 1500; ++i)
    {
        const r = h.rnd();
        if (r < 0.004) { h.play (false); for (let j = 0; j < 20; ++j) h.block(); h.play (true); }
        else if (r < 0.008) h.jump (Math.floor (h.rnd() * 16));              // loop / locate
        else if (r < 0.010) h.reset();
        else if (r < 0.04) randomise();
        h.block (5 + Math.floor (h.rnd() * 40));
        const st = state (h.out);
        CHECK (st.bad.length === 0, file + ' seed ' + seed + (shareNote ? ' shared note' : '') + ': ' + st.bad[0]);
        if (st.bad.length) break;
    }
    h.play (false);
    CHECK (state (h.out).n === 0, file + ' seed ' + seed + (drop ? ' (drop)' : '') + ': notes left on after stop');
    CHECK (h.out.some (e => e.constructor.name === 'NoteOn'), file + ' plays something');
    CHECK (h.out.every (e => e.pitch >= 0 && e.pitch <= 127), file + ' range');
}
// Euclid shape
{ const h = run (S + 'Continuo-Euclid-Rhythm.js', 1, false); for (const k of ['V2 Enabled','V3 Enabled','V4 Enabled']) h.P[k] = 0; h.P['V1 Hits'] = 5; h.P['V1 Steps'] = 16; h.P['V1 Rate'] = 3; h.play (true);
  for (let i = 0; i < 800; ++i) h.block (10);                                       // 8 s = 16 beats = 64 sixteenths
  const ons = h.out.filter (e => e.constructor.name === 'NoteOn').length;
  CHECK (ons === 20, 'Euclid 5 hits in 16 steps over 4 bars = 20, got ' + ons); }
console.log ('generator checks:', checks, 'failed:', fails); process.exit (fails ? 1 : 0);
