/*
  EUCLIDEAN RHYTHM GENERATOR — Continuo edition — for Logic Pro's Scripter (MIDI FX)
  -------------------------------------------------------------------
  Put it BEFORE Continuo:   this script -> Continuo -> instrument

  This is your Euclidean Rhythm Generator with ONE change: a note keeper, so it can never leave a note hanging.
  The four voices, the polymeter, the mutation, the parameters and their order are exactly as before.

  What the note keeper does
    - Every note it sends is remembered with the beat it is due to end. The note-off is sent from that record,
      inside the block where it falls due (never queued far ahead, so nothing is lost when the transport changes).
    - Transport stop, a loop wrap, jumping the playhead, and "Run Script" all end every note that is still sounding.
    - If a pitch is asked for while it is still sounding (long Gate, or two voices on one note), the old note is
      ended first, so there are never two note-ons in a row for one pitch.
    - Tip for Continuo: give each voice its own note, as in the defaults. Continuo makes a chord from each note.

  --- original notes ---
  Four independent voices, each generating a Euclidean rhythm (Bjorklund's algorithm), each with its OWN step count,
  hit count, rotation and clock rate, so voices drift in and out of phase (polymeter). MUTATION: at the end of every
  full cycle there is a chance (Mutation %) that one hit and one rest swap places. "Reset Mutations" (or any MIDI
  note played into this slot) snaps every voice back to its pure Euclidean shape.
  Defaults: V1 note 36, V2 note 38, V3 note 42, V4 note 39.
*/

var NeedsTimingInfo = true;

var NUM_VOICES = 4;
var VOICE_DEFAULT_NOTE       = [36, 38, 42, 39];
var VOICE_DEFAULT_STEPS      = [16, 16, 16, 12];
var VOICE_DEFAULT_HITS       = [ 4,  3,  7,  5];
var VOICE_DEFAULT_ROTATION   = [ 0,  4,  0,  2];
var VOICE_DEFAULT_MUTATION   = [15, 15, 20, 25];
var VOICE_DEFAULT_VELOCITY   = [100, 95, 80, 85];
var VOICE_DEFAULT_GATE       = [40, 40, 30, 35];

var RATE_LABELS = ["1/4","1/8","1/8T","1/16","1/16T","1/32"];
var RATE_BEATS = {
    0: 1,        // 1/4
    1: 0.5,      // 1/8
    2: (1/3),    // 1/8 triplet
    3: 0.25,     // 1/16
    4: (1/6),    // 1/16 triplet
    5: 0.125     // 1/32
};

// ---- Per-voice runtime state ----
var basePattern     = [[],[],[],[]];  // pure Euclidean shape, post-rotation
var currentPattern  = [[],[],[],[]];  // basePattern plus accumulated mutations
var stepIndex        = [0,0,0,0];
var lastStepBeat      = [-1,-1,-1,-1];
var cachedSteps       = [-1,-1,-1,-1];
var cachedHits        = [-1,-1,-1,-1];
var cachedRotation    = [-1,-1,-1,-1];
var prevBlockEndBeat  = null;

// ---- NOTE KEEPER (the only addition) ----
var kept = {};               // pitch -> beat at which the note is due to end
var wasPlaying = false;

function keeperEndAll() {
    for (var p in kept) {
        var o = new NoteOff();
        o.pitch = +p;
        o.velocity = 0;
        o.send();
    }
    kept = {};
}

// Send every kept note that ends by `upTo` (inclusive), or strictly before it.
function keeperFlush(upTo, strictlyBefore) {
    var info = GetTimingInfo();
    for (var p in kept) {
        var due = strictlyBefore ? (kept[p] < upTo - 1e-9) : (kept[p] <= upTo + 1e-9);
        if (!due) continue;
        var o = new NoteOff();
        o.pitch = +p;
        o.velocity = 0;
        o.sendAtBeat(Math.max(Math.min(kept[p], upTo), info.blockStartBeat));
        delete kept[p];
    }
}

function keeperPlay(pitch, velocity, beat, endBeat) {
    if (kept[pitch] !== undefined) {              // still sounding: end it first, never two on at once
        var o = new NoteOff();
        o.pitch = pitch;
        o.velocity = 0;
        o.sendAtBeat(beat);
        delete kept[pitch];
    }
    var n = new NoteOn();
    n.pitch = pitch;
    n.velocity = velocity;
    n.sendAtBeat(beat);
    kept[pitch] = endBeat;
}

function Reset() {
    keeperEndAll();
    prevBlockEndBeat = null;
    for (var v = 0; v < NUM_VOICES; v++) lastStepBeat[v] = -1;
}

// ---- UI ----
var PluginParameters = [
    {name:"Reset Mutations", type:"momentary", defaultValue:0}
];
for (var vi = 0; vi < NUM_VOICES; vi++) {
    var n = vi + 1;
    PluginParameters.push({name:"V"+n+" Enabled", type:"checkbox", defaultValue: 1});
    PluginParameters.push({name:"V"+n+" Note", type:"lin", minValue:0, maxValue:127, numberOfSteps:127, defaultValue: VOICE_DEFAULT_NOTE[vi]});
    PluginParameters.push({name:"V"+n+" Steps", type:"lin", minValue:1, maxValue:32, numberOfSteps:31, defaultValue: VOICE_DEFAULT_STEPS[vi]});
    PluginParameters.push({name:"V"+n+" Hits", type:"lin", minValue:0, maxValue:32, numberOfSteps:32, defaultValue: VOICE_DEFAULT_HITS[vi]});
    PluginParameters.push({name:"V"+n+" Rotation", type:"lin", minValue:0, maxValue:31, numberOfSteps:31, defaultValue: VOICE_DEFAULT_ROTATION[vi]});
    PluginParameters.push({name:"V"+n+" Rate", type:"menu", valueStrings: RATE_LABELS.slice(), defaultValue: 3});
    PluginParameters.push({name:"V"+n+" Mutation %", type:"lin", minValue:0, maxValue:100, numberOfSteps:100, defaultValue: VOICE_DEFAULT_MUTATION[vi]});
    PluginParameters.push({name:"V"+n+" Velocity", type:"lin", minValue:1, maxValue:127, numberOfSteps:126, defaultValue: VOICE_DEFAULT_VELOCITY[vi]});
    PluginParameters.push({name:"V"+n+" Gate %", type:"lin", minValue:5, maxValue:100, numberOfSteps:95, defaultValue: VOICE_DEFAULT_GATE[vi]});
}

function ParameterChanged(param, value) {
    if (param === 0 && value > 0) {
        resetAllMutations();
    }
}

// Any incoming note also snaps every voice back to its pure
// Euclidean shape — a quick way to "reset the groove" from your
// controller without reaching for the plugin window.
function HandleMIDI(event) {
    if (event instanceof NoteOn) {
        resetAllMutations();
    }
}

function resetAllMutations() {
    for (var v = 0; v < NUM_VOICES; v++) {
        if (basePattern[v] && basePattern[v].length > 0) {
            currentPattern[v] = basePattern[v].slice();
        }
    }
}

// Bjorklund's algorithm: distributes `hits` as evenly as possible
// across `steps`. Returns an array of booleans, hit-aligned to
// start at index 0.
function euclideanRhythm(steps, hits) {
    steps = Math.max(0, steps);
    hits = Math.max(0, Math.min(hits, steps));
    if (steps === 0) return [];
    if (hits === 0) return new Array(steps).fill(false);
    if (hits >= steps) return new Array(steps).fill(true);

    var counts = [];
    var remainders = [hits];
    var divisor = steps - hits;
    var level = 0;
    while (true) {
        counts.push(Math.floor(divisor / remainders[level]));
        remainders.push(divisor % remainders[level]);
        divisor = remainders[level];
        level++;
        if (remainders[level] <= 1) break;
    }
    counts.push(divisor);

    var pattern = [];
    function build(lvl) {
        if (lvl === -1) {
            pattern.push(false);
        } else if (lvl === -2) {
            pattern.push(true);
        } else {
            for (var i = 0; i < counts[lvl]; i++) build(lvl - 1);
            if (remainders[lvl] !== 0) build(lvl - 2);
        }
    }
    build(level);

    var firstHit = pattern.indexOf(true);
    if (firstHit > 0) {
        pattern = pattern.slice(firstHit).concat(pattern.slice(0, firstHit));
    }
    return pattern;
}

function rotateArray(arr, rotation) {
    var n = arr.length;
    if (n === 0) return arr;
    var r = ((rotation % n) + n) % n;
    return arr.slice(r).concat(arr.slice(0, r));
}

// Swap one random hit and one random rest — hit count stays the
// same, but the groove shifts slightly.
function mutatePattern(pattern) {
    var hitIdx = [], restIdx = [];
    for (var i = 0; i < pattern.length; i++) {
        if (pattern[i]) hitIdx.push(i); else restIdx.push(i);
    }
    if (hitIdx.length === 0 || restIdx.length === 0) return pattern;
    var hi = hitIdx[Math.floor(Math.random() * hitIdx.length)];
    var ri = restIdx[Math.floor(Math.random() * restIdx.length)];
    var next = pattern.slice();
    next[hi] = false;
    next[ri] = true;
    return next;
}

function ensurePatternCurrent(v) {
    var steps = Math.round(GetParameter("V" + (v + 1) + " Steps"));
    var hits = Math.round(GetParameter("V" + (v + 1) + " Hits"));
    var rotation = Math.round(GetParameter("V" + (v + 1) + " Rotation"));

    if (steps !== cachedSteps[v] || hits !== cachedHits[v] || rotation !== cachedRotation[v]) {
        var raw = euclideanRhythm(steps, hits);
        var rotated = rotateArray(raw, rotation);
        basePattern[v] = rotated;
        currentPattern[v] = rotated.slice();
        cachedSteps[v] = steps;
        cachedHits[v] = hits;
        cachedRotation[v] = rotation;
        stepIndex[v] = stepIndex[v] % Math.max(1, rotated.length);
    }
}

function scheduleVoiceStep(v, beat) {
    ensurePatternCurrent(v);
    var pattern = currentPattern[v];
    var len = pattern.length;
    if (len === 0) return;

    var idx = stepIndex[v] % len;
    if (pattern[idx]) {
        var note = Math.round(GetParameter("V" + (v + 1) + " Note"));
        var velocity = Math.round(GetParameter("V" + (v + 1) + " Velocity"));
        var gatePct = GetParameter("V" + (v + 1) + " Gate %");
        var stepLength = RATE_BEATS[GetParameter("V" + (v + 1) + " Rate")];

        keeperPlay(note, velocity, beat, beat + stepLength * (gatePct / 100));   // note-off comes from the record
    }

    stepIndex[v] = idx + 1;
    if (stepIndex[v] >= len) {
        stepIndex[v] = 0;
        var mutationAmt = GetParameter("V" + (v + 1) + " Mutation %");
        if (Math.random() * 100 < mutationAmt) {
            currentPattern[v] = mutatePattern(currentPattern[v]);
        }
    }
}

function ProcessMIDI() {
    var timingInfo = GetTimingInfo();
    if (!timingInfo.playing) {
        if (wasPlaying) keeperEndAll();                       // transport stopped: end everything now
        wasPlaying = false;
        for (var v = 0; v < NUM_VOICES; v++) lastStepBeat[v] = -1;
        prevBlockEndBeat = null;
        return;
    }
    wasPlaying = true;

    // Discontinuity = cycle wrap (playhead jumps back) or a manual
    // relocate. On either, realign every voice's grid AND restart
    // it at step 0, so a cycle-mode loop retriggers cleanly instead
    // of resuming mid-pattern.
    var discontinuity = (prevBlockEndBeat === null) ||
        (timingInfo.blockStartBeat < prevBlockEndBeat - 0.001) ||
        (timingInfo.blockStartBeat - prevBlockEndBeat > 1.0);

    if (discontinuity) keeperEndAll();                        // loop wrap / locate: end everything now

    // Collect every voice's steps for this block, then play them in time order, so a note that ends
    // is always ended before a later note on the same pitch begins, even when voices share a note.
    var steps = [];
    for (var v2 = 0; v2 < NUM_VOICES; v2++) {
        if (GetParameter("V" + (v2 + 1) + " Enabled") < 0.5) continue;

        var stepLength = RATE_BEATS[GetParameter("V" + (v2 + 1) + " Rate")];

        if (lastStepBeat[v2] < 0 || discontinuity) {
            lastStepBeat[v2] = Math.floor(timingInfo.blockStartBeat / stepLength) * stepLength;
            if (discontinuity) stepIndex[v2] = 0;
        }

        var nextStep = lastStepBeat[v2] + stepLength;
        while (nextStep < timingInfo.blockEndBeat) {
            if (nextStep >= timingInfo.blockStartBeat) steps.push({beat: nextStep, voice: v2});
            lastStepBeat[v2] = nextStep;
            nextStep += stepLength;
        }
    }
    steps.sort(function (a, b) { return a.beat - b.beat || a.voice - b.voice; });
    for (var i = 0; i < steps.length; i++) {
        keeperFlush(steps[i].beat, false);                    // notes that end before this step
        scheduleVoiceStep(steps[i].voice, steps[i].beat);
    }
    keeperFlush(timingInfo.blockEndBeat, true);               // notes that end inside this block

    prevBlockEndBeat = timingInfo.blockEndBeat;
}
