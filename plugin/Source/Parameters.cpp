#include "Parameters.h"

namespace CoParams
{
const char* const voiceIds[4] = { "voiceR", "voice3", "voice5", "voice7" };
const char* const userIds[continuo::kNumUser][3] = {
    { "user1a", "user1b", "user1c" }, { "user2a", "user2b", "user2c" },
    { "user3a", "user3b", "user3c" }, { "user4a", "user4b", "user4c" } };

const char* const chanceIds[4] = { "chanceR", "chance3", "chance5", "chance7" };
const juce::StringArray voiceStepNames { "Off", "Up", "Down", "Up-Down", "Random" };

const juce::StringArray inversionNames { "Root", "1st", "2nd", "3rd" };
const juce::StringArray voicingNames   { "Close", "Drop 2", "Drop 3", "Spread" };

namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

    void addChoice (Layout& l, const char* id, const char* name, const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    }
    void addBool (Layout& l, const char* id, const char* name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }
    void addInt (Layout& l, const char* id, const char* name, int lo, int hi, int def, const char* unit)
    {
        const juce::String u (unit);
        l.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { id, 1 }, name, lo, hi, def,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([u] (int v, int) {
                return (v > 0 ? "+" : "") + juce::String (v) + u; })));
    }
    juce::StringArray fromArray (const char* const* names, int n)
    {
        juce::StringArray a;
        for (int i = 0; i < n; ++i) a.add (names[i]);
        return a;
    }
}

Layout createLayout()
{
    Layout l;
    using namespace continuo;
    addChoice (l, key,       "Key",       fromArray (kKeyNames, 12), 0);
    addChoice (l, mode,      "Mode",      fromArray (kModeNames, kNumModes), 0);
    addChoice (l, chord,     "Chord",     { "Auto", "Manual" }, 0);
    addChoice (l, quality,   "Quality",   fromArray (kQualityNames, kNumQualities), 5);
    addChoice (l, inversion, "Inversion", inversionNames, 0);
    addChoice (l, voicing,   "Voicing",   voicingNames, 0);
    addInt    (l, scaleSteps, "Scale Steps", -14, 14, 0, "");
    addInt    (l, chordShift, "Chord Shift", -24, 24, 0, " st");
    // Milestone 2
    addChoice (l, playMode,  "Play Mode", { "Quantise", "Perform" }, 0);
    juce::StringArray scales { "Off (mode notes)" };
    for (int i = 0; i < kNumScales; ++i) scales.add (kScaleNames[i]);
    addChoice (l, scale,     "Scale",     scales, 0);
    const char* voiceNames[4] = { "Voice R", "Voice 3", "Voice 5", "Voice 7" };
    for (int v = 0; v < 4; ++v) addBool (l, voiceIds[v], voiceNames[v], true);
    const Settings defaults;
    const char* toneNames[3] = { "2nd note", "3rd note", "4th note" };
    for (int u = 0; u < kNumUser; ++u)
        for (int t = 0; t < 3; ++t)
        {
            const juce::String n = "User " + juce::String (u + 1) + " " + toneNames[t];
            l.add (std::make_unique<juce::AudioParameterInt> (
                juce::ParameterID { userIds[u][t], 1 }, n, 0, 11, defaults.user[u][t],
                juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) {
                    return "+" + juce::String (v) + " st"; })));
        }
    // 0.3.0: added at the end (ParameterID version 2). Nothing above this line has changed since 0.1.0.
    auto add2 = [&l] (std::unique_ptr<juce::RangedAudioParameter> p) { l.add (std::move (p)); };
    add2 (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { voiceStep, 2 }, "Voice Step", voiceStepNames, 0));
    add2 (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { voiceLeading, 2 }, "Voice Leading",
                                                        juce::StringArray { "Off", "Smooth" }, 0));
    add2 (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { randomInversion, 2 }, "Random Inversion", false));
    add2 (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { randomVoicing, 2 }, "Random Voicing", false));
    const char* chanceNames[4] = { "Chance Root", "Chance 3rd", "Chance 5th", "Chance 7th" };
    for (int v = 0; v < 4; ++v)
        add2 (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { chanceIds[v], 2 }, chanceNames[v], 0, 100, 100,
            juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int x, int) { return juce::String (x) + " %"; })));
    return l;
}

continuo::Settings read (const juce::AudioProcessorValueTreeState& apvts, bool milestone2Live)
{
    auto v = [&] (const char* id) { return juce::roundToInt (apvts.getRawParameterValue (id)->load()); };
    continuo::Settings s;
    s.key        = v (key);
    s.mode       = v (mode);
    s.manual     = v (chord) == 1;
    s.quality    = v (quality);
    s.inversion  = v (inversion);
    s.voicing    = v (voicing);
    s.scaleSteps = v (scaleSteps);
    s.chordShift = v (chordShift);
    for (int u = 0; u < continuo::kNumUser; ++u)
        for (int t = 0; t < 3; ++t) s.user[u][t] = v (userIds[u][t]);   // User 1..4 sound from 0.1.0 (editor in M2)
    if (milestone2Live)
    {
        s.playMode = v (playMode);
        s.scale    = v (scale);
        for (int i = 0; i < 4; ++i) s.voiceOn[i] = v (voiceIds[i]) != 0;
        // 0.3.0 (the three-argument form keeps the milestone switch of 0.1.0; these are live from 0.3.0)
        s.voiceStep       = v (voiceStep);
        s.voiceLeading    = v (voiceLeading);
        s.randomInversion = v (randomInversion) != 0;
        s.randomVoicing   = v (randomVoicing) != 0;
        for (int i = 0; i < 4; ++i) s.chance[i] = v (chanceIds[i]);
    }
    return s;
}

bool toggleUserNote (int slots[3], int semitones)
{
    if (semitones < 1 || semitones > 11) return false;
    bool on[12] = {};
    int count = 0;
    for (int i = 0; i < 3; ++i)
        if (slots[i] >= 1 && slots[i] <= 11 && ! on[slots[i]]) { on[slots[i]] = true; ++count; }
    if (on[semitones])       on[semitones] = false;
    else if (count < 3)      on[semitones] = true;
    else                     return false;
    int k = 0;
    for (int st = 1; st <= 11; ++st) if (on[st]) slots[k++] = st;
    while (k < 3) slots[k++] = 0;
    return true;
}
}
