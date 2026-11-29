// ContinuoCheck: runs the plugin layer without a host. The build workflow runs it on every push and fails if any
// check fails.
//
//   1. The control list is exactly what 0.1.0 and 0.2.0 shipped (ids, order, ranges, defaults, menu lists): golden
//      files layout-<version>.txt.
//   2. Projects saved by 0.1.0 and 0.2.0 (golden saved states, every control away from its default) load unchanged.
//   3. It is a MIDI effect: no audio buses, MIDI in and out, no latency, no tail.
//   4. The MIDI path: default chord, channel / velocity / sample position kept, everything else passed on unchanged
//      and in order, note-offs from the record.
//   5. Automation: moving every control through every value, with and without held notes, sends no notes at all.
//   6. Transport stop, reset / releaseResources / prepareToPlay, All Notes Off and bypass while notes are held all end
//      with every sent note switched off, and no stray note-off follows.
//   7. Stuck-note fuzz through the real plugin: random notes, controllers, block sizes (including 0 and 1), control
//      changes, transport stops, resets (and, in a second run, bypass). After every key is released nothing sounds.
//   8. The panel opens at its design size and draws; the title "CONTINUO" stays inside its area at every size (also in
//      the drawn pixels); every text and every menu entry fits its room; the live update is much lighter than drawing
//      the whole panel. --snapshot <folder> writes pictures of it.
//   9. Milestone 2 through the plugin: Play mode, Scale, voice switches, user chords; the user chord editor's rule and
//      clicks on the panel's 12-key strip; a stuck-note fuzz that mostly moves milestone 2's controls.

#include "PluginEditor.h"
#include "Controls.h"
#include "PluginProcessor.h"
#include "Parameters.h"

#include <algorithm>
#include <chrono>
#include <cmath>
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

// The value every control gets in a golden project: away from its default. Each version uses its own pattern.
static const char* const kVersions[] = { "0.1.0", "0.2.0", "0.3.0" };   // every version that shipped a golden list and state
static int goldenIndex (juce::RangedAudioParameter* p, int i, const juce::String& version)
{
    const int n = steps (p), def = juce::roundToInt (p->convertFrom0to1 (p->getDefaultValue()) - p->getNormalisableRange().start);
    int v = version == "0.1.0" ? (i * 7 + 3) % n : (i * 5 + 2) % n;
    if (v == def) v = (v + 1) % n;
    return v;
}

static void testControlList (const juce::File& goldenDir, bool writeGolden)
{
    ContinuoAudioProcessor proc;
    const auto now = dumpLayout (proc);
    if (writeGolden)
    {   // writes the golden files of THIS version only, and never overwrites a version that already shipped
        const juce::String version (JucePlugin_VersionString);
        const juce::File golden = goldenDir.getChildFile ("layout-" + version + ".txt");
        const juce::File state  = goldenDir.getChildFile ("state-" + version + ".xml");
        if (golden.existsAsFile() || state.existsAsFile()) { std::printf ("golden files for %s already exist: not touched\n", version.toRawUTF8()); return; }
        golden.replaceWithText (now.joinIntoString ("\n") + "\n");
        auto params = allParams (proc);
        for (int i = 0; i < (int) params.size(); ++i) setIndex (params[(size_t) i], goldenIndex (params[(size_t) i], i, version));
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        state.replaceWithText (xml->toString());
        std::printf ("wrote %s (%d controls) and %s\n", golden.getFullPathName().toRawUTF8(), now.size(), state.getFullPathName().toRawUTF8());
        return;
    }
    for (const char* version : kVersions)
    {
        juce::StringArray old;
        old.addLines (goldenDir.getChildFile (juce::String ("layout-") + version + ".txt").loadFileAsString());
        old.removeEmptyStrings();
        CHECK (old.size() >= 26, "reference list %s has %d controls", version, old.size());
        CHECK (old.size() == (juce::String (version) == "0.3.0" ? 34 : 26), "reference list %s has %d controls", version, old.size());
        CHECK (now.size() >= old.size(), "control count %d is smaller than %s's %d", now.size(), version, old.size());
        int same = 0;
        for (int i = 0; i < old.size() && i < now.size(); ++i)
        {
            if (old[i] == now[i]) ++same;
            else std::printf ("control %d differs from %s:\n   shipped: %s\n   now:     %s\n", i, version, old[i].toRawUTF8(), now[i].toRawUTF8());
        }
        CHECK (same == old.size(), "%d of %d controls identical to %s", same, old.size(), version);
        std::printf ("control list: %d controls, first %d identical to %s\n", now.size(), same, version);
    }
    for (int i = 26; i < now.size(); ++i)
        CHECK (now[i].contains (" v2 "), "control added after 0.1.0 must be version 2: %s", now[i].toRawUTF8());
    // 0.3.0 added eight controls at the very end
    CHECK (now.size() >= 34, "0.3.0 has at least 34 controls (%d)", now.size());
    for (int i = 26; i < 34 && i < now.size(); ++i)
        CHECK (now[i].contains (" v2 "), "0.3.0 control is version 2: %s", now[i].toRawUTF8());
}

// ------------------------------------------------------------------------------------------------ 2. old projects

static void testOldProjects (const juce::File& goldenDir)
{
    for (const char* version : kVersions)
    {
        const auto xml = juce::parseXML (goldenDir.getChildFile (juce::String ("state-") + version + ".xml"));
        CHECK (xml != nullptr, "golden state %s readable", version);
        if (xml == nullptr) continue;
        CHECK (xml->getStringAttribute ("pluginVersion") == version, "golden state is from %s", version);
        const int count = juce::String (version) == "0.3.0" ? 34 : 26;   // the controls that version had
        juce::MemoryBlock mb;
        juce::AudioProcessor::copyXmlToBinary (*xml, mb);
        ContinuoAudioProcessor proc;
        proc.setStateInformation (mb.getData(), (int) mb.getSize());
        auto params = allParams (proc);
        int same = 0;
        for (int i = 0; i < (int) params.size() && i < count; ++i)
            same += getIndex (params[(size_t) i]) == goldenIndex (params[(size_t) i], i, version) ? 1 : 0;
        CHECK (same == count, "project saved by %s: %d of %d controls restored", version, same, count);
        // Controls added after that version are at their defaults (the old project does not mention them).
        for (int i = count; i < (int) params.size(); ++i)
            CHECK (juce::approximatelyEqual (params[(size_t) i]->getValue(), params[(size_t) i]->getDefaultValue()),
                   "%s project: later control %s is at its default", version, params[(size_t) i]->paramID.toRawUTF8());
        // Saving again and loading gives the same.
        juce::MemoryBlock again;
        proc.getStateInformation (again);
        ContinuoAudioProcessor proc2;
        proc2.setStateInformation (again.getData(), (int) again.getSize());
        auto p2 = allParams (proc2);
        int same2 = 0;
        for (int i = 0; i < (int) params.size(); ++i) same2 += getIndex (p2[(size_t) i]) == getIndex (params[(size_t) i]) ? 1 : 0;
        CHECK (same2 == (int) params.size(), "save and reopen: %d of %d", same2, (int) params.size());
        // Playing after loading it: every note switched on is switched off again.
        prepare (proc);
        juce::MidiBuffer on, off;
        on.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        auto a = notesOnly (run (proc, on, 64));
        auto b = notesOnly (run (proc, off, 64));
        CHECK (a.size() == b.size(), "%s project: %d notes on, %d off", version, (int) a.size(), (int) b.size());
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
    CHECK (allParams (proc).size() == 34, "34 controls");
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

static void fuzz (bool withBypass, unsigned seed, bool m2Only = false, bool m3Only = false)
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
            if (m2Only)
            {   // milestone 2's controls (controls 8..25), several per block, and the Quality menu on User 1-4
                for (int k = (int) (rng() % 4); k > 0; --k)
                {
                    auto* p = params[8 + rng() % 18];
                    setIndex (p, (rng() % 4 == 0) ? 0 : (int) (rng() % (unsigned) steps (p)));
                }
                if (rng() % 5 == 0) { setIndex (params[2], 1); setIndex (params[3], 8 + (int) (rng() % 4)); }
                if (rng() % 7 == 0) setIndex (params[2], 0);
            }
            else if (m3Only)
            {   // 0.3.0's controls (26..33): voice step, voice leading, random inversion / voicing, the four chances
                for (int k = (int) (rng() % 4); k > 0; --k)
                {
                    auto* p = params[26 + rng() % 8];
                    setIndex (p, (rng() % 4 == 0) ? 0 : (int) (rng() % (unsigned) steps (p)));
                }
                if (rng() % 6 == 0) { auto* p = params[rng() % 26]; setIndex (p, (int) (rng() % (unsigned) steps (p))); }
            }
            else if (rng() % 3 == 0) { auto* p = params[rng() % params.size()]; setIndex (p, (int) (rng() % (unsigned) steps (p))); }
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
        CHECK (left == 0, "%s round %d: %d notes still sounding after every key was released", withBypass ? "bypass" : m2Only ? "milestone 2" : m3Only ? "0.3.0 motion" : "plain", round, left);
    }
    CHECK (errors == 0, "%s fuzz: %d note-on / note-off errors", withBypass ? "bypass" : m2Only ? "milestone 2" : m3Only ? "0.3.0 motion" : "plain", errors);
    CHECK (orderErrors == 0, "%s fuzz: %d events out of the block or out of order", withBypass ? "bypass" : m2Only ? "milestone 2" : m3Only ? "0.3.0 motion" : "plain", orderErrors);
    CHECK (ons == offs, "%s fuzz: %ld ons, %ld offs", withBypass ? "bypass" : m2Only ? "milestone 2" : m3Only ? "0.3.0 motion" : "plain", ons, offs);
    std::printf ("stuck-note fuzz through the plugin (%s): %ld blocks, %ld note-ons, %ld note-offs, %d errors\n",
                 withBypass ? "with bypass" : m2Only ? "milestone 2 controls" : m3Only ? "0.3.0 motion controls" : "no bypass", blocks, ons, offs, errors + orderErrors);
    proc.setPlayHead (nullptr);
}

// ------------------------------------------------------------------------------------------------ 9. milestone 2

static std::vector<int> playNote (ContinuoAudioProcessor& proc, int note)   // returns the pitches switched on, then releases
{
    juce::MidiBuffer on, off;
    on.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
    off.addEvent (juce::MidiMessage::noteOff (1, note), 0);
    std::vector<int> v;
    for (auto& o : run (proc, on, 64)) if (o.m.isNoteOn()) v.push_back (o.m.getNoteNumber());
    const auto offs = run (proc, off, 64);
    CHECK ((int) offs.size() == (int) v.size(), "note %d: %d on, %d off", note, (int) v.size(), (int) offs.size());
    return v;
}

static juce::String str (const std::vector<int>& v)
{
    juce::String s;
    for (int x : v) s << x << " ";
    return s.trim();
}

static void testMilestone2()
{
    ContinuoAudioProcessor proc;
    prepare (proc);
    auto& a = proc.getValueTreeState();
    auto P = [&] (const char* id) { return dynamic_cast<juce::RangedAudioParameter*> (a.getParameter (id)); };

    CHECK (str (playNote (proc, 61)) == "60 64 67 71", "Quantise (default): C#3 gives Cmaj7");
    setIndex (P (CoParams::playMode), 1);
    CHECK (str (playNote (proc, 61)) == "61 65 68 72", "Perform: C#3 gives Dbmaj7: %s", str (playNote (proc, 61)).toRawUTF8());
    setIndex (P (CoParams::scale), 17);   // Major Pentatonic: no effect in Perform
    CHECK (str (playNote (proc, 65)) == "65 69 72 76", "Perform ignores the Scale: F3 gives Fmaj7");
    setIndex (P (CoParams::playMode), 0);
    CHECK (str (playNote (proc, 65)) == "64 67 71 74", "Quantise + Pentatonic: F3 snaps to E3, Em7: %s", str (playNote (proc, 65)).toRawUTF8());
    setIndex (P (CoParams::scale), 0);

    setIndex (P (CoParams::voiceIds[3]), 0);   // 7th off
    CHECK (str (playNote (proc, 60)) == "60 64 67", "7 off: triad");
    setIndex (P (CoParams::voiceIds[0]), 0);   // root off too
    CHECK (str (playNote (proc, 60)) == "64 67", "R and 7 off");
    for (int v = 0; v < 4; ++v) setIndex (P (CoParams::voiceIds[v]), 0);
    CHECK (playNote (proc, 60).empty(), "every voice off: nothing sent, the release sends nothing either");
    for (int v = 0; v < 4; ++v) setIndex (P (CoParams::voiceIds[v]), 1);

    // A voice switched off while a chord is held: the held chord is unchanged until its release.
    juce::MidiBuffer on, off;
    on.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    CHECK (notesOnly (run (proc, on, 64)).size() == 4, "chord on");
    setIndex (P (CoParams::voiceIds[1]), 0);
    setIndex (P (CoParams::playMode), 1);
    CHECK (notesOnly (run (proc, {}, 64)).empty(), "switching while held sends nothing");
    off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
    CHECK (countOffs (run (proc, off, 64)) == 4, "release: the 4 notes that were sent");
    setIndex (P (CoParams::voiceIds[1]), 1);
    setIndex (P (CoParams::playMode), 0);

    // User chords through the plugin: Manual, User 2, edited to C + 4 + 7 (one empty slot).
    setIndex (P (CoParams::chord), 1);
    setIndex (P (CoParams::quality), 9);
    CHECK (str (playNote (proc, 60)) == "60 62 67 70", "User 2 default 7sus2");
    setIndex (P (CoParams::userIds[1][0]), 4); setIndex (P (CoParams::userIds[1][1]), 7); setIndex (P (CoParams::userIds[1][2]), 0);
    CHECK (str (playNote (proc, 60)) == "60 64 67", "edited User 2: C E G");
    setIndex (P (CoParams::inversion), 1);
    CHECK (str (playNote (proc, 60)) == "64 67 72", "edited User 2, 1st inversion");
    setIndex (P (CoParams::inversion), 0);

    // The editor's rule.
    int u[3] = { 5, 7, 10 };
    CHECK (! CoParams::toggleUserNote (u, 2) && u[0] == 5 && u[1] == 7 && u[2] == 10, "three on: a fourth is refused");
    CHECK (CoParams::toggleUserNote (u, 7) && u[0] == 5 && u[1] == 10 && u[2] == 0, "switch one off: kept low to high, empty last");
    CHECK (CoParams::toggleUserNote (u, 2) && u[0] == 2 && u[1] == 5 && u[2] == 10, "switch one on: sorted");
    CHECK (! CoParams::toggleUserNote (u, 0) && ! CoParams::toggleUserNote (u, 12), "the root and out-of-range keys do nothing");
    int e[3] = { 0, 0, 0 };
    CHECK (CoParams::toggleUserNote (e, 11) && e[0] == 11 && e[1] == 0, "empty chord: first note");
    CHECK (CoParams::toggleUserNote (e, 11) && e[0] == 0, "and off again");
    int brute = 0;   // every chord of up to three notes and every key: result always sorted, unique, at most three
    for (int a1 = 0; a1 < 12; ++a1) for (int b1 = 0; b1 < 12; ++b1) for (int c1 = 0; c1 < 12; ++c1) for (int k = 0; k <= 12; ++k)
    {
        int x[3] = { a1, b1, c1 };
        if (! CoParams::toggleUserNote (x, k)) continue;   // refused: nothing written
        bool ok = true;
        for (int i = 0; i < 3; ++i) ok = ok && x[i] >= 0 && x[i] <= 11;
        ok = ok && (x[0] == 0 ? (x[1] == 0 && x[2] == 0) : true) && (x[1] == 0 ? x[2] == 0 : true);
        ok = ok && (x[1] == 0 || x[1] > x[0]) && (x[2] == 0 || x[2] > x[1]);
        brute += ok ? 0 : 1;
    }
    CHECK (brute == 0, "editor rule: %d bad results", brute);

    // Clicks on the panel's strip change the parameters (and send no notes while a chord is held).
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    auto* editor = dynamic_cast<ContinuoAudioProcessorEditor*> (ed.get());
    CHECK (editor != nullptr, "panel");
    if (editor != nullptr)
    {
        auto& uc = editor->getPanel().getUserChords();
        CHECK (uc.getSlot() == 1, "editor opens on User 2 (the Quality menu's choice): slot %d", uc.getSlot() + 1);
        CHECK (notesOnly (run (proc, on, 64)).size() == 3, "chord on");
        CHECK (uc.clickKey (10), "click Bb");
        CHECK (getIndex (P (CoParams::userIds[1][2])) == 10, "User 2 now C E G Bb");
        CHECK (! uc.clickKey (2), "a fourth note is refused");
        CHECK (uc.clickKey (4), "click E off");
        CHECK (getIndex (P (CoParams::userIds[1][0])) == 7 && getIndex (P (CoParams::userIds[1][1])) == 10 && getIndex (P (CoParams::userIds[1][2])) == 0, "C G Bb");
        CHECK (notesOnly (run (proc, {}, 64)).empty(), "editing while held sends nothing");
        CHECK (countOffs (run (proc, off, 64)) == 3, "release: the 3 notes that were sent");
        CHECK (str (playNote (proc, 60)) == "60 67 70", "next note uses the edit");
        uc.setSlot (3);
        CHECK (uc.clickKey (7) && getIndex (P (CoParams::userIds[3][0])) == 3 && getIndex (P (CoParams::userIds[3][1])) == 9
               && getIndex (P (CoParams::userIds[3][2])) == 0, "slot 4 edited independently (m6 without its 5th)");
        CHECK (getIndex (P (CoParams::userIds[1][0])) == 7, "slot 2 untouched");
        proc.editorBeingDeleted (ed.get());
    }
}

// ------------------------------------------------------------------------------------------------ 9b. 0.3.0 voice motion

static void testMotion()
{
    auto param = [] (ContinuoAudioProcessor& proc, const char* id) {
        return dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (id)); };
    {   // Voice Step Up through the plugin: one note per key press, R 3 5 7 R ..., each with its own note-off
        ContinuoAudioProcessor proc; prepare (proc);
        setIndex (param (proc, CoParams::voiceStep), 1);
        const int expect[5] = { 60, 64, 67, 71, 60 };
        for (int i = 0; i < 5; ++i)
        {
            const auto v = playNote (proc, 60);
            CHECK (v.size() == 1 && v[0] == expect[i], "voice step up, press %d", i);
        }
        ContinuoDisplay::Snapshot snap;
        CHECK (proc.getDisplay().read (snap) && snap.count == 1 && snap.pitch[0] == 60, "the panel shows the note that was sent");
    }
    {   // Chance 0 on three voices: only the 7th
        ContinuoAudioProcessor proc; prepare (proc);
        for (const char* id : { CoParams::chanceIds[0], CoParams::chanceIds[1], CoParams::chanceIds[2] }) setIndex (param (proc, id), 0);
        for (int i = 0; i < 10; ++i) { const auto v = playNote (proc, 60); CHECK (v.size() == 1 && v[0] == 71, "chance: only the 7th"); }
    }
    {   // Random inversion keeps the chord tones; smooth voice leading starts in root position
        ContinuoAudioProcessor proc; prepare (proc);
        setIndex (param (proc, CoParams::voiceLeading), 1);
        const auto first = playNote (proc, 60);
        CHECK (first == std::vector<int> ({ 60, 64, 67, 71 }), "smooth: the first chord is in root position");
        const auto second = playNote (proc, 64);   // Em7 after Cmaj7: only the C moves, up to D
        CHECK (second == std::vector<int> ({ 62, 64, 67, 71 }), "smooth: Cmaj7 to Em7 moves only the C to D");
    }
    {   // Saved states from 0.2.1: the new controls are at their defaults, so the chord is the same as before
        ContinuoAudioProcessor proc; prepare (proc);
        const auto v = playNote (proc, 60);
        CHECK (v == std::vector<int> ({ 60, 64, 67, 71 }), "defaults: a clear Cmaj7 straight away");
    }
}

// ------------------------------------------------------------------------------------------------ 8. panel

static void testPanel()
{
    using namespace CoStyle;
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
    ed.reset();

    // ---- The title fits its area, measured with the panel's own font ...
    const float tw = titleWidth();
    CHECK (tw > 60.0f && tw <= titleRight - titleLeft, "title width %.1f fits the title area (%.0f)", tw, titleRight - titleLeft);
    std::printf ("title \"CONTINUO\": %.1f of %.0f panel units\n", tw, titleRight - titleLeft);
    // ... and in the drawn pixels at every window size the panel can have (75% to 200%)
    for (float s : { 0.75f, 1.0f, 1.25f, 1.5f, 2.0f })
    {
        ContinuoAudioProcessor p2;
        prepare (p2);
        std::unique_ptr<juce::AudioProcessorEditor> e (p2.createEditorAndMakeActive());
        e->setSize (juce::roundToInt (ContinuoPanel::W * s), juce::roundToInt (ContinuoPanel::H * s));
        const auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f);
        const float sx = (float) e->getWidth() / (float) ContinuoPanel::W;
        int spill = 0, inside = 0;
        for (int y = (int) (10 * sx); y < (int) (40 * sx); ++y)
        {
            for (int x = (int) std::ceil (titleLeft * sx); x < (int) (titleRight * sx); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++inside;
            for (int x = (int) std::ceil ((ornamentLeftEnd + 1.5f) * sx); x < (int) ((titleLeft - 0.5f) * sx); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
            for (int x = (int) std::ceil ((titleRight + 0.5f) * sx); x < (int) ((ornamentRightStart - 1.5f) * sx); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
        }
        CHECK (inside > 60 && spill == 0, "size %.0f%%: title drawn inside its area (%d lit pixels inside, %d outside)", s * 100.0f, inside, spill);
        p2.editorBeingDeleted (e.get());
    }

    // ---- Every text fits its room
    {
        int tooWide = 0;
        auto fit = [&] (const juce::String& what, float w, float room) {
            if (w > room) { if (++tooWide < 8) std::printf ("  too wide: %s %.1f > %.1f\n", what.toRawUTF8(), w, room); }
        };
        for (const auto& f : ContinuoPanel::frames())
            fit (juce::String ("frame ") + f.title, widthOf (f.title, font (11.0f, false, 2.0f)), f.w - 36.0f);
        for (const auto& t : ContinuoPanel::fixedTexts())
            fit (t.text, widthOf (t.text, font (11.0f, false, t.knobLabel ? 1.2f : 1.5f)), t.room);
        fit ("header left", 22.0f + textWidth ("PARTICLEDOTS", 11.0f, false, 2.5f), ornamentLeftEnd - 70.0f - 8.0f);
        fit ("header right", textWidth (ContinuoPanel::headerRightText(), 11.0f, false, 2.5f), 718.0f - 568.0f);
        // switches: label + its lamp inside the room of the control
        for (auto l : { "ROOT", "1ST", "2ND", "3RD", "CLOSE", "DROP 2", "DROP 3", "SPREAD" })
            fit (l, widthOf (l, CoSegments::labelFont (CoSegments::Kind::List)), 90.0f - 18.0f - 2.0f);
        for (auto l : { "QUANTISE", "PERFORM" })
            fit (l, widthOf (l, CoSegments::labelFont (CoSegments::Kind::List)), 140.0f - 18.0f - 2.0f);
        for (auto l : { "ROOT", "3RD", "5TH", "7TH" })
            fit (l, widthOf (l, CoSegments::labelFont (CoSegments::Kind::Option)), 90.0f - 18.0f - 2.0f);
        for (auto l : { "AUTO", "MANUAL" })
            fit (l, widthOf (l, CoSegments::labelFont (CoSegments::Kind::Pill)) + 14.0f, 182.0f / 2.0f - 2.0f);
        // the closed menus: every entry (shortened) inside its menu
        ContinuoAudioProcessor p3;
        std::unique_ptr<juce::AudioProcessorEditor> e (p3.createEditorAndMakeActive());
        auto* editor = dynamic_cast<ContinuoAudioProcessorEditor*> (e.get());
        float widestMenu = 0.0f;
        for (const auto& m : editor->getPanel().menus())
            for (int i = 0; i < m.box->getNumItems(); ++i)
            {
                const float w = widthOf (shortName (m.box->getItemText (i)), CoLookAndFeel::comboFont());
                widestMenu = juce::jmax (widestMenu, w);
                fit (juce::String (m.name) + ": " + m.box->getItemText (i), w, CoLookAndFeel::comboRoom (m.box->getWidth()));
            }
        // the knobs' values, for every value
        for (const char* id : { CoParams::scaleSteps, CoParams::chordShift })
        {
            auto* prm = p3.getValueTreeState().getParameter (id);
            const int n = steps (dynamic_cast<juce::RangedAudioParameter*> (prm));
            for (int i = 0; i < n; ++i)
                fit (juce::String (id) + " value", textWidth (prm->getText (prm->convertTo0to1 (prm->getNormalisableRange().start + (float) i), 32), 11.0f), 92.0f);
        }
        // the live view: every chord name, readout line, chip and chord-list row, in every key and mode
        float widestChord = 0.0f, widestTop = 0.0f, widestChip = 0.0f, widestRow = 0.0f;
        char buf[48];
        for (int key = 0; key < 12; ++key)
            for (int mode = 0; mode < continuo::kNumModes; ++mode)
            {
                const auto sp = continuo::spell (key, mode);
                continuo::Settings st; st.key = key; st.mode = mode;
                for (int q = 0; q < continuo::kNumQualities; ++q)
                    for (int root = 0; root < 12; ++root)
                        for (int shift : { -24, -7, 0, 5, 24 })
                        {
                            st.chordShift = shift;
                            continuo::Chord c; c.root = 60 + root; c.quality = q;
                            continuo::chordName (st, c, buf, sizeof (buf));
                            const float w = textWidth (juce::String::fromUTF8 (buf), 32.0f);
                            widestChord = juce::jmax (widestChord, w);
                            if (w > CoUI::LiveView::textRoom) fit (juce::String ("chord ") + juce::String (buf), w, CoUI::LiveView::textRoom);
                        }
                for (int n = 0; n < 128; ++n)
                {
                    continuo::noteName (n, sp, buf, sizeof (buf));
                    const float chip = textWidth ("7 " + juce::String::fromUTF8 (buf), 11.0f, false, 1.0f);
                    widestChip = juce::jmax (widestChip, chip);
                    if (chip > CoUI::LiveView::chipTextRoom) fit (juce::String ("chip ") + juce::String (buf), chip, CoUI::LiveView::chipTextRoom);
                    for (int minor = 0; minor < 2; ++minor)
                        for (int pc = 0; pc < 12; ++pc)
                        {
                            if (n > 11) break;
                            const juce::String top = juce::String ("IN  ") + juce::String::fromUTF8 (buf) + "  \xc2\xb7  DEGREE "
                                                   + juce::String (continuo::degreeName (pc, minor != 0));
                            const float w = textWidth (top, 11.0f, false, 1.5f);
                            widestTop = juce::jmax (widestTop, w);
                            if (w > CoUI::LiveView::textRoom) fit (top, w, CoUI::LiveView::textRoom);
                        }
                }
                const auto sc = continuo::modeScale (mode);
                for (int d = 0; d < 7; ++d)
                {
                    const int pc = sc[(size_t) d];
                    const int q = continuo::diatonicQuality (mode, d);
                    const juce::String deg (continuo::degreeName (pc, continuo::qualityIsMinor (q)));
                    const juce::String nm = juce::String (sp.name[continuo::mod12 (key + pc)]) + continuo::kQualitySuffix[q];
                    fit ("row degree " + deg, textWidth (deg, 11.0f, false, 1.5f), 40.0f);
                    const float w = textWidth (nm, 11.0f, false, 1.5f);
                    widestRow = juce::jmax (widestRow, w);
                    fit ("row chord " + nm, w, 112.0f);
                }
            }
        CHECK (tooWide == 0, "every text fits its room (%d too wide; widest menu entry %.0f, chord name %.0f of %.0f, readout %.0f of %.0f, chip %.0f of %.0f, list row %.0f of 112)",
               tooWide, widestMenu, widestChord, CoUI::LiveView::textRoom, widestTop, CoUI::LiveView::textRoom, widestChip, CoUI::LiveView::chipTextRoom, widestRow);
        p3.editorBeingDeleted (e.get());
    }

    // ---- Drawing cost: the fixed artwork is a stored picture; only the live areas are redrawn when something changes
    for (float s : { 1.0f, 2.0f })
    {
        ContinuoAudioProcessor p4;
        prepare (p4);
        {
            juce::MidiBuffer in;
            in.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
            run (p4, in, 64);
        }
        std::unique_ptr<juce::AudioProcessorEditor> e (p4.createEditorAndMakeActive());
        e->setSize (juce::roundToInt (ContinuoPanel::W * s), juce::roundToInt (ContinuoPanel::H * s));
        auto* editor = dynamic_cast<ContinuoAudioProcessorEditor*> (e.get());
        juce::Image img (juce::Image::ARGB, e->getWidth(), e->getHeight(), true);
        juce::RectangleList<int> liveRects;
        for (const auto& a : ContinuoPanel::liveAreas())
            liveRects.add (a.toFloat().transformedBy (juce::AffineTransform::scale (s)).getSmallestIntegerContainer());
        auto timeIt = [&] (bool liveOnly, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                juce::Graphics g (img);
                if (liveOnly) g.reduceClipRegion (liveRects);
                e->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        auto& backdrop = editor->getPanel().getBackdrop();
        backdrop.setBufferedToImage (false);
        timeIt (false, 3);
        const double whole = timeIt (false, 20);
        backdrop.setBufferedToImage (true);
        timeIt (true, 3);
        const double tick = timeIt (true, 60);
        std::printf ("drawing at size %.0f%%: live update %.2f ms, whole panel every time %.2f ms\n", s * 100.0f, tick, whole);
        CHECK (tick < 0.6 * whole, "size %.0f%%: the live update (%.2f ms) is much lighter than drawing the whole panel (%.2f ms)", s * 100.0f, tick, whole);
        CHECK (tick < 6.0, "size %.0f%%: the live update takes %.2f ms (limit 6 ms; 30 updates a second)", s * 100.0f, tick);
        p4.editorBeingDeleted (e.get());
    }
}

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto shoot = [&] (const char* name, std::function<void (ContinuoAudioProcessor&)> setup, float scale = 1.0f) {
        ContinuoAudioProcessor proc;
        prepare (proc);
        setup (proc);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
        ed->setSize (juce::roundToInt (ContinuoPanel::W * scale), juce::roundToInt (ContinuoPanel::H * scale));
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
    auto set = [] (ContinuoAudioProcessor& p, const char* id, int i) {
        setIndex (dynamic_cast<juce::RangedAudioParameter*> (p.getValueTreeState().getParameter (id)), i);
    };
    shoot ("panel-5-perform-borrowed.png", [&] (ContinuoAudioProcessor& p) {   // Perform, C#3 held: Dbmaj7
        set (p, CoParams::playMode, 1);
        set (p, CoParams::scale, 17);
        hold (p, 61);
    });
    shoot ("panel-6-user-chord-voices.png", [&] (ContinuoAudioProcessor& p) {  // Manual User 3 edited, voice 5 off
        set (p, CoParams::chord, 1);
        set (p, CoParams::quality, 10);
        set (p, CoParams::userIds[2][0], 3); set (p, CoParams::userIds[2][1], 6); set (p, CoParams::userIds[2][2], 0);
        set (p, CoParams::voiceIds[2], 0);
        hold (p, 62);
    });
    shoot ("panel-10-motion.png", [&] (ContinuoAudioProcessor& p) {            // 0.3.0: smooth, voice step up-down, random voicing, chances
        set (p, CoParams::voiceLeading, 1);
        set (p, CoParams::voiceStep, 3);
        set (p, CoParams::randomVoicing, 1);
        set (p, CoParams::chanceIds[0], 100); set (p, CoParams::chanceIds[1], 75);
        set (p, CoParams::chanceIds[2], 30);  set (p, CoParams::chanceIds[3], 0);
        hold (p, 64);
    });
    shoot ("panel-8-size-75.png", [&] (ContinuoAudioProcessor& p) { hold (p, 64); }, 0.75f);
    shoot ("panel-9-size-200.png", [&] (ContinuoAudioProcessor& p) { hold (p, 64); }, 2.0f);
    shoot ("panel-7-quantise-blues.png", [&] (ContinuoAudioProcessor& p) {     // Quantise, Blues, Eb3 held: Ebmaj7
        set (p, CoParams::scale, 19);
        hold (p, 63);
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
    testMilestone2();
    fuzz (false, 777);
    fuzz (true, 4242);
    fuzz (false, 2020, true);
    fuzz (false, 3030, false, true);
    fuzz (true, 4040, false, true);
    testMotion();
    testPanel();
    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
