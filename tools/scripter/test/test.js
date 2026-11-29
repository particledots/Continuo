const path = require ('path'), { makeHost, instrument } = require ('./harness.js');
const S = require('path').join(__dirname, '..') + '/';
let checks = 0, fails = 0;
const CHECK = (c, m) => { ++checks; if (! c) { ++fails; console.log ('FAIL', m); } };

// ---------------------------------------------------------------- Guard
{
    for (const forced of [0, 1])
    for (let seed = 1; seed <= 60; ++seed)
    {
        const h = makeHost (S + 'Continuo-Guard.js', { seed });
        h.set ('Channel', forced ? 1 : 0);
        if (seed % 3 === 0) h.set ('Max note length', 2);
        h.play (true);
        for (let i = 0; i < 400; ++i)
        {
            const r = h.rnd(), ch = 1 + Math.floor (h.rnd() * 3), p = 48 + Math.floor (h.rnd() * 6);
            if (r < 0.30) h.on (ch, p);
            else if (r < 0.55) h.off (ch, p);                                    // often without a note-on, or on another channel
            else if (r < 0.60) h.on (ch, p, 0);                                  // velocity 0 = off
            else if (r < 0.62) h.cc (ch, 123, 0);
            else if (r < 0.63) h.reset();
            else if (r < 0.65) { h.play (false); h.play (true); }
            h.tick (Math.floor (h.rnd() * 900));
            const st = instrument (h.out);
            CHECK (st.problems.length === 0, 'Guard: ' + st.problems[0]);
            if (st.problems.length) break;
        }
        h.play (false);
        h.tick (10);
        CHECK (instrument (h.out).stillOn === 0, 'Guard: notes left on after stop (seed ' + seed + ')');
        if (forced) CHECK (h.out.every (o => o.ev.channel === 1 || ! ('pitch' in o.ev)), 'Guard: forced channel');
    }
    // plain behaviour
    const h = makeHost (S + 'Continuo-Guard.js');
    h.on (1, 60, 90); h.on (1, 60, 90);
    CHECK (h.out.map (o => o.ev.constructor.name).join() === 'NoteOn,NoteOff,NoteOn', 'Guard: same note again = off then on');
    h.off (1, 60); h.off (1, 60);
    CHECK (instrument (h.out).stillOn === 0 && h.out.length === 4, 'Guard: second off dropped');
    h.on (2, 61); h.off (3, 61);
    CHECK (instrument (h.out).stillOn === 1, 'Guard: an off on another channel does not end it');
    h.cc (1, 7, 100);
    CHECK (h.out[h.out.length - 1].ev.constructor.name === 'ControlChange', 'Guard: controllers pass');
}

// ---------------------------------------------------------------- Mirror
{
    const m = (amount, pivot, between, p) => { const h = makeHost (S + 'Continuo-Mirror.js'); h.set ('Amount', amount); h.set ('Pivot note', pivot);
        h.set ('Pivot between two notes', between ? 1 : 0); h.on (1, p); return h.out[0].ev.pitch; };
    CHECK (m (-100, 60, 0, 64) === 56, 'Mirror: 64 -> 56');
    CHECK (m (-100, 60, 0, 60) === 60, 'Mirror: pivot stays');
    CHECK (m (100, 60, 0, 71) === 71, 'Mirror: +100% changes nothing');
    CHECK (m (50, 60, 0, 72) === 66, 'Mirror: 50%');
    CHECK (m (-200, 60, 0, 62) === 56, 'Mirror: -200%');
    CHECK (m (-100, 60, 1, 60) === 61 || m (-100, 60, 1, 60) === 60, 'Mirror: between notes');
    CHECK (m (-100, 60, 1, 61) + m (-100, 60, 1, 60) === 121, 'Mirror: between notes mirrors about 60.5');
    CHECK (m (-100, 120, 0, 10) >= 0 && m (-100, 120, 0, 10) <= 127, 'Mirror: folded into range');
    for (let seed = 1; seed <= 80; ++seed)
    {
        const h = makeHost (S + 'Continuo-Mirror.js', { seed });
        const down = {};
        for (let i = 0; i < 400; ++i)
        {
            const r = h.rnd(), ch = 1 + Math.floor (h.rnd() * 2), p = 20 + Math.floor (h.rnd() * 100), k = ch * 128 + p;
            if (h.rnd() < 0.2) { h.set ('Amount', Math.floor (h.rnd() * 400) - 200); h.set ('Pivot note', Math.floor (h.rnd() * 128)); h.set ('Pivot between two notes', h.rnd() < 0.5 ? 1 : 0); }
            if (r < 0.5 && ! down[k]) { h.on (ch, p); down[k] = true; }
            else if (r < 0.9 && down[k]) { h.off (ch, p); delete down[k]; }
            else if (r < 0.92) h.reset(), Object.keys (down).forEach (x => delete down[x]);
            const st = instrument (h.out);
            CHECK (st.problems.length === 0, 'Mirror: ' + st.problems[0]);
            if (st.problems.length) break;
        }
        for (const k of Object.keys (down)) h.off (Math.floor (k / 128), k % 128);
        CHECK (instrument (h.out).stillOn === 0, 'Mirror: stuck note (seed ' + seed + ')');
        CHECK (h.out.every (o => ! ('pitch' in o.ev) || (o.ev.pitch >= 0 && o.ev.pitch <= 127)), 'Mirror: out of range');
    }
}

// ---------------------------------------------------------------- Strum
{
    // timing: Up with 40 ms
    let h = makeHost (S + 'Continuo-Strum.js'); h.play (true);
    for (const p of [60, 64, 67, 71]) h.on (1, p);
    h.tick (500);
    const ons = h.out.filter (o => o.ev.constructor.name === 'NoteOn').map (o => [o.ev.pitch, o.t - 1000000]);
    CHECK (JSON.stringify (ons) === '[[60,0],[64,40],[67,80],[71,120]]', 'Strum up timing ' + JSON.stringify (ons));
    // down
    h = makeHost (S + 'Continuo-Strum.js'); h.set ('Direction', 1); h.play (true);
    for (const p of [60, 64, 67, 71]) h.on (1, p);
    h.tick (500);
    const dn = h.out.filter (o => o.ev.constructor.name === 'NoteOn').map (o => o.ev.pitch + '@' + (o.t - 1000000));
    CHECK (dn.join() === '71@0,67@40,64@80,60@120', 'Strum down ' + dn.join());
    // release mid-strum: every note ends, offs after ons
    h = makeHost (S + 'Continuo-Strum.js'); h.play (true);
    for (const p of [60, 64, 67, 71]) h.on (1, p);
    h.tick (50);
    for (const p of [60, 64, 67, 71]) h.off (1, p);
    h.tick (1000);
    const st0 = instrument (h.out);
    CHECK (st0.problems.length === 0 && st0.stillOn === 0, 'Strum: release mid-strum ' + st0.problems[0]);
    // spread 0 passes straight through
    h = makeHost (S + 'Continuo-Strum.js'); h.set ('Spread', 0);
    for (const p of [60, 64]) h.on (1, p);
    CHECK (h.out.length === 2 && h.out.every (o => o.t === 1000000), 'Strum: spread 0');

    for (const dropOnStop of [false, true])
    for (let seed = 1; seed <= 150; ++seed)
    {
        const h = makeHost (S + 'Continuo-Strum.js', { seed, dropOnStop });
        h.set ('Spread', 10 + Math.floor (h.rnd() * 150));
        h.set ('Direction', Math.floor (h.rnd() * 4));
        h.play (true);
        let held = [];
        for (let i = 0; i < 300; ++i)
        {
            const r = h.rnd();
            if (r < 0.35)
            {   // a Continuo-like burst: first the offs of a chord that is being replaced, then the new notes (all at one instant)
                for (const p of held) h.off (1, p);
                const n = 1 + Math.floor (h.rnd() * 4), base = 48 + Math.floor (h.rnd() * 20);
                held = []; for (let j = 0; j < n; ++j) held.push (base + j * 3 + (j > 1 ? 1 : 0));
                for (const p of held) h.on (1, p);
            }
            else if (r < 0.65) { for (const p of held) h.off (1, p); held = []; }
            else if (r < 0.68) { h.play (false); held = []; h.play (true); }       // stop: Continuo ends its notes itself
            else if (r < 0.70) { h.reset(); held = []; }
            h.tick (Math.floor (h.rnd() * 200));
        }
        for (const p of held) h.off (1, p);
        h.tick (2000);
        const st = instrument (h.out);
        CHECK (st.stillOn === 0, 'Strum: stuck notes, seed ' + seed + (dropOnStop ? ' (scheduler drops pending at stop)' : ''));
    }
}
console.log ('scripter checks:', checks, 'failed:', fails);
process.exit (fails ? 1 : 0);
