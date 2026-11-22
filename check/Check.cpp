// ContinuoCheck: runs the plugin layer without a host. The build workflow runs it on every push and fails if any
// check fails.
//
//   1. The control list is exactly what 0.1.0 shipped (ids, order, ranges, defaults, menu lists): golden file.
//   2. A project saved by 0.1.0 (golden saved state, every control away from its default) loads unchanged.
//   3. It is a MIDI effect: no audio buses, MIDI in and out, no latency, no tail.
//   4. The MIDI path: default chord, channel / velocity / sample position kept, everything else passed on unchanged
//      and in order, note-offs from the record.
//   5. Automation: moving every control through every value, with and without held notes, sends no notes at all.
//   6. Transport stop, reset / releaseResources / prepareToPlay, All Notes Off and bypass while notes are held all end
//      with every sent note switched off, and no stray note-off follows.
//   7. Stuck-note fuzz through the real plugin: random notes, controllers, block sizes (including 0 and 1), control
//      changes, transport stops, resets (and, in a second run, bypass). After every key is released nothing sounds.
//   8. The panel opens at its design size and draws. --snapshot <folder> writes pictures of it.

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Parameters.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <random>
#include <vector>

static int checks = 0, failures = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static std::vector<juce::RangedAudioParameter*> allParams (ContinuoAudioProcessor& proc)
{
    std::vector<juce::RangedAudioParameter*> v;
    for (auto* base : proc.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base)) v.push_back (p);
    return v;
}

static int steps (juce::RangedAudioParameter* p)
{
    const auto& r = p->getNormalisableRange();
    return juce::roundToInt ((r.end - r.start) / juce::jmax (1.0f, r.interval)) + 1;
}
static void setIndex (juce::RangedAudioParameter* p, int i)
{
    p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().start + (float) i));
}
static int getIndex (juce::RangedAudioParameter* p)
{
    return juce::roundToInt (p->convertFrom0to1 (p->getValue()) - p->getNormalisableRange().start);
}

// A play head we can start and stop.
struct FakePlayHead final : juce::AudioPlayHead
{
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (playing);
        return info;
    }
};

struct Out { int pos; juce::MidiMessage m; };

static std::vector<Out> run (ContinuoAudioProcessor& proc, juce::MidiBuffer midi, int numSamples, bool bypassed = false)
{
    juce::AudioBuffer<float> audio (0, numSamples);
    if (bypassed) proc.processBlockBypassed (audio, midi);
    else          proc.processBlock (audio, midi);
    std::vector<Out> v;
    for (const auto meta : midi) v.push_back ({ meta.samplePosition, meta.getMessage() });
    return v;
}

static std::vector<Out> notesOnly (const std::vector<Out>& v)
{
    std::vector<Out> r;
    for (auto& o : v) if (o.m.isNoteOnOrOff() || o.m.isAftertouch()) r.push_back (o);
    return r;
}

static void prepare (ContinuoAudioProcessor& proc)
{
    proc.setRateAndBufferSizeDetails (48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    run (proc, {}, 512);   // the first block after prepare switches off nothing (nothing sounds yet)
}

// ------------------------------------------------------------------------------------------------ 1. control list

static juce::StringArray dumpLayout (ContinuoAudioProcessor& proc)
{
    juce::StringArray lines;
    int i = 0;
    for (auto* p : allParams (proc))
    {
        const auto& r = p->getNormalisableRange();
        juce::String line;
        line << i++ << " " << p->paramID << " v" << p->getVersionHint() << " | " << p->getName (100)
             << " | range " << juce::String (r.start, 4) << ".." << juce::String (r.end, 4) << " step " << juce::String (r.interval, 4)
             << " | default " << juce::String (p->convertFrom0to1 (p->getDefaultValue()), 4);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p)) line << " | choices " << c->choices.joinIntoString (";");
        if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr) line << " | switch";
        lines.add (line);
    }
    return lines;
}

// The value every control gets in the golden 0.1.0 project: away from its default.
static int goldenIndex (juce::RangedAudioParameter* p, int i)
{
    const int n = steps (p), def = juce::roundToInt (p->convertFrom0to1 (p->getDefaultValue()) - p->getNormalisableRange().start);
    int v = (i * 7 + 3) % n;
    if (v == def) v = (v + 1) % n;
    return v;
}

static void testControlList (const juce::File& goldenDir, bool writeGolden)
{
    ContinuoAudioProcessor proc;
    const auto now = dumpLayout (proc);
    const juce::File golden = goldenDir.getChildFile ("layout-0.1.0.txt");
    const juce::File state  = goldenDir.getChildFile ("state-0.1.0.xml");
    if (writeGolden)
    {
        golden.replaceWithText (now.joinIntoString ("\n") + "\n");
        auto params = allParams (proc);
        for (int i = 0; i < (int) params.size(); ++i) setIndex (params[(size_t) i], goldenIndex (params[(size_t) i], i));
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        state.replaceWithText (xml->toString());
        std::printf ("wrote %s (%d controls) and %s\n", golden.getFullPathName().toRawUTF8(), now.size(), state.getFullPathName().toRawUTF8());
        return;
    }
    juce::StringArray old;
    old.addLines (golden.loadFileAsString());
    old.removeEmptyStrings();
    CHECK (old.size() == 26, "reference list has %d controls", old.size());
    CHECK (now.size() >= old.size(), "control count %d is smaller than the shipped %d", now.size(), old.size());
    int same = 0;
    for (int i = 0; i < old.size() && i < now.size(); ++i)
    {
        if (old[i] == now[i]) ++same;
        else std::printf ("control %d differs:\n   shipped: %s\n   now:     %s\n", i, old[i].toRawUTF8(), now[i].toRawUTF8());
    }
    CHECK (same == old.size(), "%d of %d controls identical to 0.1.0", same, old.size());
    for (int i = old.size(); i < now.size(); ++i)
        CHECK (now[i].contains (" v2 "), "control added after 0.1.0 must be version 2: %s", now[i].toRawUTF8());
    std::printf ("control list: %d controls, first %d identical to 0.1.0\n", now.size(), same);
}

// ------------------------------------------------------------------------------------------------ 2. old projects

static void testOldProjects (const juce::File& goldenDir)
{
    for (const char* version : { "0.1.0" })
    {
        const auto xml = juce::parseXML (goldenDir.getChildFile (juce::String ("state-") + version + ".xml"));
        CHECK (xml != nullptr, "golden state %s readable", version);
        if (xml == nullptr) continue;
        CHECK (xml->getStringAttribute ("pluginVersion") == version, "golden state is from %s", version);
        juce::MemoryBlock mb;
        juce::AudioProcessor::copyXmlToBinary (*xml, mb);
        ContinuoAudioProcessor proc;
        proc.setStateInformation (mb.getData(), (int) mb.getSize());
        auto params = allParams (proc);
        int same = 0;
        for (int i = 0; i < (int) params.size() && i < 26; ++i)
            same += getIndex (params[(size_t) i]) == goldenIndex (params[(size_t) i], i) ? 1 : 0;
        CHECK (same == 26, "project saved by %s: %d of 26 controls restored", version, same);
        // Saving again and loading gives the same.
        juce::MemoryBlock again;
        proc.getStateInformation (again);
        ContinuoAudioProcessor proc2;
        proc2.setStateInformation (again.getData(), (int) again.getSize());
        auto p2 = allParams (proc2);
        int same2 = 0;
        for (int i = 0; i < 26; ++i) same2 += getIndex (p2[(size_t) i]) == getIndex (params[(size_t) i]) ? 1 : 0;
        CHECK (same2 == 26, "save and reopen: %d of 26", same2);
        std::printf ("old projects: %s restored (%d controls)\n", version, same);
    }
    // Garbage and an unknown tag leave everything at its defaults.
    ContinuoAudioProcessor proc;
    const char junk[] = "not a saved state";
    proc.setStateInformation (junk, (int) sizeof (junk));
    for (auto* p : allParams (proc)) CHECK (juce::approximatelyEqual (p->getValue(), p->getDefaultValue()), "junk state ignored (%s)", p->paramID.toRawUTF8());
}

// ------------------------------------------------------------------------------------------------ 3. flags

static void testFlags()
{
    ContinuoAudioProcessor proc;
    CHECK (proc.isMidiEffect() && proc.acceptsMidi() && proc.producesMidi(), "MIDI effect, MIDI in and out");
    CHECK (proc.getBusCount (true) == 0 && proc.getBusCount (false) == 0, "no audio buses (%d in, %d out)", proc.getBusCount (true), proc.getBusCount (false));
    CHECK (proc.getLatencySamples() == 0 && proc.getTailLengthSeconds() <= 0.0, "no latency, no tail");
    CHECK (proc.getName() == "Continuo", "name");
    CHECK (allParams (proc).size() == 26, "26 controls");
}

// ------------------------------------------------------------------------------------------------ 4. MIDI path

static void testMidiPath()
{
    ContinuoAudioProcessor proc;
    prepare (proc);
    juce::MidiBuffer in;
    in.addEvent (juce::MidiMessage::controllerEvent (3, 1, 64), 10);
    in.addEvent (juce::MidiMessage::pitchWheel (3, 9000), 20);
    in.addEvent (juce::MidiMessage::channelPressureChange (3, 50), 30);
    in.addEvent (juce::MidiMessage::programChange (3, 7), 40);
    in.addEvent (juce::MidiMessage::noteOn (3, 60, (juce::uint8) 90), 100);
    in.addEvent (juce::MidiMessage::controllerEvent (3, 64, 127), 100);   // sustain pedal, after the note at the same sample
    auto out = run (proc, in, 512);
    CHECK (out.size() == 9, "4 passed on + 4 notes + pedal: %d", (int) out.size());
    if (out.size() == 9)
    {
        CHECK (out[0].pos == 10 && out[0].m.isController() && out[0].m.getControllerValue() == 64, "CC 1 unchanged");
        CHECK (out[1].pos == 20 && out[1].m.isPitchWheel() && out[1].m.getPitchWheelValue() == 9000, "pitch bend unchanged");
        CHECK (out[2].pos == 30 && out[2].m.isChannelPressure() && out[2].m.getChannelPressureValue() == 50, "channel pressure unchanged");
        CHECK (out[3].pos == 40 && out[3].m.isProgramChange() && out[3].m.getProgramChangeNumber() == 7, "program change unchanged");
        const int expect[4] = { 60, 64, 67, 71 };
        for (int i = 0; i < 4; ++i)
            CHECK (out[(size_t) i + 4].pos == 100 && out[(size_t) i + 4].m.isNoteOn() && out[(size_t) i + 4].m.getNoteNumber() == expect[i]
                   && out[(size_t) i + 4].m.getChannel() == 3 && out[(size_t) i + 4].m.getVelocity() == 90, "default chord: C3 E3 G3 B3, channel 3, velocity 90, sample 100");
        CHECK (out[8].pos == 100 && out[8].m.isSustainPedalOn(), "pedal after the chord, same sample");
    }
    // Change settings while held, then release: the offs are the notes that were sent.
    setIndex (dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (CoParams::mode)), 4);
    setIndex (dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (CoParams::chordShift)), 30);
    juce::MidiBuffer off;
    off.addEvent (juce::MidiMessage::noteOff (3, 60, (juce::uint8) 33), 7);
    out = run (proc, off, 512);
    CHECK (out.size() == 4, "4 note-offs");
    for (int i = 0; i < (int) out.size(); ++i)
        CHECK (out[(size_t) i].m.isNoteOff() && out[(size_t) i].pos == 7 && out[(size_t) i].m.getChannel() == 3
               && out[(size_t) i].m.getNoteNumber() == (i == 0 ? 60 : i == 1 ? 64 : i == 2 ? 67 : 71), "offs from the record");
    // A note-off for a key that has no chord passes on unchanged.
    juce::MidiBuffer stray;
    stray.addEvent (juce::MidiMessage::noteOff (5, 40), 3);
    out = run (proc, stray, 64);
    CHECK (out.size() == 1 && out[0].m.isNoteOff() && out[0].m.getNoteNumber() == 40 && out[0].m.getChannel() == 5, "unknown note-off passed on");
    // Velocity-0 note-on counts as a note-off.
    juce::MidiBuffer a, b;
    a.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100), 0);
    CHECK (notesOnly (run (proc, a, 64)).size() == 4, "chord on");
    b.addEvent (juce::MidiMessage (0x90, 62, 0), 0);
    out = run (proc, b, 64);
    CHECK (out.size() == 4 && out[0].m.isNoteOff(), "velocity 0 = note-off");
    // Poly aftertouch for a held key goes to its chord notes.
    juce::MidiBuffer c, d, e;
    c.addEvent (juce::MidiMessage::noteOn (2, 60, (juce::uint8) 100), 0);
    run (proc, c, 64);
    d.addEvent (juce::MidiMessage::aftertouchChange (2, 60, 77), 5);
    out = run (proc, d, 64);
    CHECK (out.size() == 4 && out[0].m.isAftertouch() && out[0].m.getAfterTouchValue() == 77 && out[0].pos == 5, "poly aftertouch to the chord");
    e.addEvent (juce::MidiMessage::noteOff (2, 60), 0);
    run (proc, e, 64);
    // Block of 0 samples and of 1 sample.
    juce::MidiBuffer z;
    z.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    out = run (proc, z, 0);
    CHECK (out.size() == 4 && out[0].pos == 0, "0-sample block");
    juce::MidiBuffer z2;
    z2.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
    out = run (proc, z2, 1);
    CHECK (out.size() == 4 && out[0].pos == 0, "1-sample block");
}

// ------------------------------------------------------------------------------------------------ 5. automation

static void testAutomation()
{
    ContinuoAudioProcessor proc;
    prepare (proc);
    auto params = allParams (proc);
    int events = 0;
    for (auto* p : params)   // no notes held: moving any control sends nothing
        for (int i = 0; i < steps (p); ++i) { setIndex (p, i); events += (int) run (proc, {}, 64).size(); }
    CHECK (events == 0, "moving controls with no notes sends %d events", events);
    for (auto* p : params) p->setValueNotifyingHost (p->getDefaultValue());

    juce::MidiBuffer on;
    on.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    on.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100), 0);
    const auto sent = notesOnly (run (proc, on, 64));
    std::random_device rd;
    std::mt19937 rng (42);
    int noteEvents = 0;
    for (int k = 0; k < 3000; ++k)   // automate everything hard while two chords are held
    {
        auto* p = params[rng() % params.size()];
        setIndex (p, (int) (rng() % (unsigned) steps (p)));
        noteEvents += (int) notesOnly (run (proc, {}, 1 + (int) (rng() % 256))).size();
    }
    CHECK (noteEvents == 0, "automating every control while chords are held sends %d notes", noteEvents);
    juce::MidiBuffer off;
    off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
    off.addEvent (juce::MidiMessage::noteOff (1, 67), 0);
    const auto offs = notesOnly (run (proc, off, 64));
    std::map<int, int> balance;
    for (auto& o : sent) if (o.m.isNoteOn()) balance[o.m.getNoteNumber()]++;
    for (auto& o : offs) if (o.m.isNoteOff()) balance[o.m.getNoteNumber()]--;
    int bad = 0;
    for (auto& kv : balance) bad += kv.second != 0 ? 1 : 0;
    CHECK (bad == 0 && ! sent.empty(), "every note sent is switched off exactly once after automation (%d unbalanced)", bad);
}

// ------------------------------------------------------------------------------------------------ 6. stops etc.

static int countOffs (const std::vector<Out>& v) { int n = 0; for (auto& o : v) n += o.m.isNoteOff() ? 1 : 0; return n; }

static void testStops()
{
    auto holdChord = [] (ContinuoAudioProcessor& proc) {
        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        return notesOnly (run (proc, on, 64)).size();
    };
    auto releaseKey = [] (ContinuoAudioProcessor& proc) {
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        return run (proc, off, 64);
    };
    {   // transport stop
        ContinuoAudioProcessor proc; FakePlayHead ph; proc.setPlayHead (&ph); prepare (proc);
        ph.playing = true; run (proc, {}, 64);
        CHECK (holdChord (proc) == 4, "chord on");
        ph.playing = false;
        auto out = run (proc, {}, 64);
        CHECK (countOffs (out) == 4 && out[0].pos == 0, "transport stop: 4 offs at the start of the block");
        CHECK (releaseKey (proc).empty(), "releasing the key afterwards sends nothing");
        proc.setPlayHead (nullptr);
    }
    for (int which = 0; which < 3; ++which)
    {   // reset, releaseResources, prepareToPlay
        ContinuoAudioProcessor proc; prepare (proc);
        CHECK (holdChord (proc) == 4, "chord on");
        if (which == 0) proc.reset();
        if (which == 1) proc.releaseResources();
        if (which == 2) proc.prepareToPlay (44100.0, 256);
        auto out = run (proc, {}, 64);
        CHECK (countOffs (out) == 4, "after %s: 4 offs", which == 0 ? "reset" : which == 1 ? "releaseResources" : "prepareToPlay");
        CHECK (releaseKey (proc).empty(), "releasing the key afterwards sends nothing");
    }
    {   // All Notes Off from the host
        ContinuoAudioProcessor proc; prepare (proc);
        holdChord (proc);
        juce::MidiBuffer ano;
        ano.addEvent (juce::MidiMessage::allNotesOff (1), 9);
        auto out = run (proc, ano, 64);
        CHECK (out.size() == 5 && countOffs (out) == 4 && out[4].m.isAllNotesOff(), "All Notes Off: our 4 offs, then the message itself");
        CHECK (releaseKey (proc).empty(), "releasing the key afterwards sends nothing");
    }
    {   // bypass while held: the release still ends the chord; notes played while bypassed pass straight through
        ContinuoAudioProcessor proc; prepare (proc);
        holdChord (proc);
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        CHECK (countOffs (run (proc, off, 64, true)) == 4, "bypassed: release ends the chord");
        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100), 0);
        auto out = run (proc, on, 64, true);
        CHECK (out.size() == 1 && out[0].m.isNoteOn() && out[0].m.getNoteNumber() == 62, "bypassed: a new note passes unchanged");
        juce::MidiBuffer off2;
        off2.addEvent (juce::MidiMessage::noteOff (1, 62), 0);
        out = run (proc, off2, 64, false);   // bypass switched off before the key comes up
        CHECK (out.size() == 1 && out[0].m.isNoteOff() && out[0].m.getNoteNumber() == 62, "its release passes unchanged too");
    }
}

// ------------------------------------------------------------------------------------------------ 7. fuzz

static void fuzz (bool withBypass, unsigned seed)
{
    ContinuoAudioProcessor proc;
    FakePlayHead ph;
    proc.setPlayHead (&ph);
    prepare (proc);
    auto params = allParams (proc);
    std::mt19937 rng (seed);
    int sounding[16][128] {};
    bool down[16][128] {};
    int errors = 0, orderErrors = 0;
    long ons = 0, offs = 0, blocks = 0;

    auto account = [&] (const std::vector<Out>& out, int n) {
        int lastPos = 0;
        for (auto& o : out)
        {
            if (o.pos < 0 || o.pos > juce::jmax (0, n - 1) || o.pos < lastPos) ++orderErrors;
            lastPos = o.pos;
            const int ch = o.m.getChannel() - 1, p = o.m.getNoteNumber();
            if (o.m.isNoteOn())
            {
                ++ons;
                if (! withBypass && sounding[ch][p] > 0) ++errors;   // strict: never switched on twice
                sounding[ch][p]++;
            }
            else if (o.m.isNoteOff())
            {
                ++offs;
                if (sounding[ch][p] <= 0) ++errors;                  // never switched off when not on
                else sounding[ch][p]--;
            }
        }
    };

    for (int round = 0; round < 60; ++round)
    {
        for (int blk = 0; blk < 300; ++blk)
        {
            const int r = (int) (rng() % 20);
            const int n = r == 0 ? 0 : r == 1 ? 1 : 1 + (int) (rng() % 1024);
            juce::MidiBuffer in;
            const int count = (int) (rng() % 6);
            std::vector<int> positions;   // in time order, as a host sends them (a key's off never before its on)
            for (int i = 0; i < count; ++i) positions.push_back (n > 0 ? (int) (rng() % (unsigned) n) : 0);
            std::sort (positions.begin(), positions.end());
            for (int i = 0; i < count; ++i)
            {
                const int ch = (int) (rng() % 2);
                const int note = 36 + (int) (rng() % 48);
                const int pos = positions[(size_t) i];
                const int kind = (int) (rng() % 10);
                if (kind < 4 && ! down[ch][note])   { in.addEvent (juce::MidiMessage::noteOn (ch + 1, note, (juce::uint8) (1 + rng() % 127)), pos); down[ch][note] = true; }
                else if (kind < 8 && down[ch][note]) { in.addEvent (juce::MidiMessage::noteOff (ch + 1, note), pos); down[ch][note] = false; }
                else if (kind == 8)                  in.addEvent (juce::MidiMessage::controllerEvent (ch + 1, 1, (int) (rng() % 128)), pos);
                else                                 in.addEvent (juce::MidiMessage::pitchWheel (ch + 1, (int) (rng() % 16384)), pos);
            }
            if (rng() % 3 == 0) { auto* p = params[rng() % params.size()]; setIndex (p, (int) (rng() % (unsigned) steps (p))); }
            if (rng() % 40 == 0) ph.playing = ! ph.playing;
            if (rng() % 200 == 0) proc.reset();
            if (rng() % 400 == 0) in.addEvent (juce::MidiMessage::allNotesOff (1 + (int) (rng() % 2)), 0);
            const bool byp = withBypass && (rng() % 4 == 0);
            account (run (proc, in, n, byp), n);
            ++blocks;
        }
        // Release every key still down (not bypassed), then check nothing sounds.
        juce::MidiBuffer in;
        for (int ch = 0; ch < 16; ++ch)
            for (int k = 0; k < 128; ++k)
                if (down[ch][k]) { in.addEvent (juce::MidiMessage::noteOff (ch + 1, k), 0); down[ch][k] = false; }
        account (run (proc, in, 64), 64);
        int left = 0;
        for (auto& c : sounding) for (int s : c) left += s;
        CHECK (left == 0, "%s round %d: %d notes still sounding after every key was released", withBypass ? "bypass" : "plain", round, left);
    }
    CHECK (errors == 0, "%s fuzz: %d note-on / note-off errors", withBypass ? "bypass" : "plain", errors);
    CHECK (orderErrors == 0, "%s fuzz: %d events out of the block or out of order", withBypass ? "bypass" : "plain", orderErrors);
    CHECK (ons == offs, "%s fuzz: %ld ons, %ld offs", withBypass ? "bypass" : "plain", ons, offs);
    std::printf ("stuck-note fuzz through the plugin (%s): %ld blocks, %ld note-ons, %ld note-offs, %d errors\n",
                 withBypass ? "with bypass" : "no bypass", blocks, ons, offs, errors + orderErrors);
    proc.setPlayHead (nullptr);
}

// ------------------------------------------------------------------------------------------------ 8. panel

static void testPanel()
{
    ContinuoAudioProcessor proc;
    prepare (proc);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    CHECK (ed != nullptr, "panel opens");
    if (ed == nullptr) return;
    CHECK (ed->getWidth() == ContinuoPanel::W && ed->getHeight() == ContinuoPanel::H, "design size %dx%d", ed->getWidth(), ed->getHeight());
    const auto image = ed->createComponentSnapshot (ed->getLocalBounds());
    CHECK (image.isValid() && image.getWidth() == ContinuoPanel::W, "panel draws");
    ed->setSize (ContinuoPanel::W * 3 / 2, ContinuoPanel::H * 3 / 2);
    CHECK (ed->getWidth() == ContinuoPanel::W * 3 / 2, "panel resizes");
    proc.editorBeingDeleted (ed.get());
}

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto shoot = [&] (const char* name, std::function<void (ContinuoAudioProcessor&)> setup) {
        ContinuoAudioProcessor proc;
        prepare (proc);
        setup (proc);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
        const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream os (dir.getChildFile (name));
        os.setPosition (0); os.truncate();
        png.writeImageToStream (image, os);
        proc.editorBeingDeleted (ed.get());
        std::printf ("wrote %s\n", dir.getChildFile (name).getFullPathName().toRawUTF8());
    };
    auto hold = [] (ContinuoAudioProcessor& p, int note) {
        juce::MidiBuffer in;
        in.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        run (p, in, 64);
    };
    shoot ("panel-1-default.png", [] (ContinuoAudioProcessor&) {});
    shoot ("panel-2-E3-held.png", [&] (ContinuoAudioProcessor& p) { hold (p, 64); });
    shoot ("panel-3-manual-drop2.png", [&] (ContinuoAudioProcessor& p) {
        auto& a = p.getValueTreeState();
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (CoParams::key)), 7);
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (CoParams::mode)), 10);
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (CoParams::chord)), 1);
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (CoParams::quality)), 4);
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (CoParams::voicing)), 1);
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (CoParams::inversion)), 2);
        hold (p, 57);
        juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 57), 0); run (p, off, 64);
    });
    shoot ("panel-4-spread.png", [&] (ContinuoAudioProcessor& p) {
        auto& a = p.getValueTreeState();
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (CoParams::voicing)), 3);
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (CoParams::inversion)), 3);
        hold (p, 60);
    });
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    bool writeGolden = false;
    juce::File goldenDir (CONTINUO_GOLDEN_DIR);
    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--write-golden") writeGolden = true;
        if (juce::String (argv[i]) == "--snapshot" && i + 1 < argc) { writeSnapshots (juce::File (argv[i + 1])); return 0; }
    }
    testControlList (goldenDir, writeGolden);
    if (writeGolden) return 0;
    testOldProjects (goldenDir);
    testFlags();
    testMidiPath();
    testAutomation();
    testStops();
    fuzz (false, 777);
    fuzz (true, 4242);
    testPanel();
    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
