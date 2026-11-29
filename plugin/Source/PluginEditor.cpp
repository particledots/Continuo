#include "PluginEditor.h"
#include "Parameters.h"

#include <cstring>

using namespace CoStyle;

namespace
{
    // Knob centres (panel units) and the gold range arc's radius.
    constexpr int kKnobY = 361, kStepsX = 62, kShiftX = 158;
    constexpr float kRing = 31.0f;
    // 0.3.0: the four Chance knobs (Voice motion row at the bottom of the panel)
    constexpr int kChanceY = 498;
    constexpr int kChanceX[4] = { 375, 475, 575, 675 };

    // Flow line between the mode's chord list and the live view (in the gap between their frames).
    constexpr float kListRight = 204.5f, kLiveLeft = 214.5f, kGapX = 209.5f, kChordY = 118.5f;
    constexpr float kRowTop = 196.5f, kRowStep = 15.5f;

    const juce::Rectangle<int> rLive { 216, 58, 290, 240 };

    const juce::Font& capsFont() { static const juce::Font f = font (11.0f, false, 2.0f); return f; }
    const juce::Font& rowFont()  { static const juce::Font f = font (11.0f, false, 1.5f); return f; }
    const juce::Font& labelFont(){ static const juce::Font f = font (11.0f, false, 1.2f); return f; }

    juce::RangedAudioParameter& P (juce::AudioProcessorValueTreeState& a, const char* id) { return *a.getParameter (id); }

    int choiceIndex (const juce::RangedAudioParameter& p)
    {
        return juce::roundToInt (p.convertFrom0to1 (p.getValue()) - p.getNormalisableRange().start);
    }

    void setIndex (juce::RangedAudioParameter& p, int index)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.convertTo0to1 ((float) index + p.getNormalisableRange().start));
        p.endChangeGesture();
    }

    // A path with softly rounded corners through the given points.
    juce::Path run (std::initializer_list<juce::Point<float>> pts)
    {
        juce::Path p;
        std::vector<juce::Point<float>> v (pts);
        p.startNewSubPath (v[0]);
        for (size_t i = 1; i < v.size(); ++i) p.lineTo (v[i]);
        return p.createPathWithRoundedCorners (4.0f);
    }

    void stroke (juce::Graphics& g, const juce::Path& p, float w = 0.9f, bool dotted = false)
    {
        g.setColour (gold());
        if (! dotted) { g.strokePath (p, juce::PathStrokeType (w)); return; }
        juce::Path d;
        const float dash[2] = { 2.0f, 2.5f };
        juce::PathStrokeType (w).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
    }

    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    const char* const kVoiceLetter[4] = { "R", "3", "5", "7" };
}

// ================================================================================================ ValueLabel

namespace CoUI
{
void ValueLabel::paint (juce::Graphics& g) { textAt (g, txt, (float) getWidth() * 0.5f, 10.0f, muted(), 11.0f); }
}

// ================================================================================================ UserChords

namespace CoUI
{
void UserChords::current (int out[3]) const
{
    for (int t = 0; t < 3; ++t)
        out[t] = juce::roundToInt (apvts.getRawParameterValue (CoParams::userIds[slot][t])->load());
}

bool UserChords::refresh()
{
    int now[3];
    current (now);
    return now[0] != shown[0] || now[1] != shown[1] || now[2] != shown[2];
}

bool UserChords::clickKey (int semitones)
{
    int before[3], after[3];
    current (before);
    std::memcpy (after, before, sizeof (after));
    if (! CoParams::toggleUserNote (after, semitones)) return false;
    for (int t = 0; t < 3; ++t)
        if (after[t] != before[t])
            setIndex (*apvts.getParameter (CoParams::userIds[slot][t]), after[t]);
    repaint();
    return true;
}

void UserChords::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (p.y < tabsH && p.x < tabsW) { setSlot ((int) (p.x / (tabsW / 4.0f))); return; }
    if (p.y >= keyY && p.y < keyY + keyH)
    {
        const int pc = (int) (p.x / keyStep);
        if (pc >= 1 && pc <= 11) clickKey (pc);
    }
}

void UserChords::paint (juce::Graphics& g)
{
    current (shown);
    // the slot tabs: a gold pill with the chosen slot lit
    {
        const juce::Rectangle<float> r (0.5f, 0.5f, tabsW - 1.0f, tabsH - 1.0f);
        g.setColour (gold());
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.7f);
        const float cw = r.getWidth() / 4.0f;
        for (int i = 1; i < 4; ++i) g.fillRect (r.getX() + cw * (float) i - 0.35f, r.getY() + 0.5f, 0.7f, r.getHeight() - 1.0f);
        for (int u = 0; u < 4; ++u)
        {
            const float cx = r.getX() + cw * ((float) u + 0.5f), cy = r.getCentreY();
            const juce::String s (u + 1);
            textIn (g, s, font (11.0f, false, 0.5f), cx + (u == slot ? 4.0f : 0.0f), cy + 4.0f, u == slot ? text() : muted(), juce::Justification::centred);
            if (u == slot) drawLamp (g, cx - 5.0f, cy, true, 2.2f);
        }
    }
    static const bool black[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
    int picked = 0;
    for (int t = 0; t < 3; ++t) picked += shown[t] != 0 ? 1 : 0;
    for (int pc = 0; pc < 12; ++pc)
    {
        const juce::Rectangle<float> k ((float) pc * keyStep + 0.5f, keyY + 0.5f, keyW - 1.0f, keyH - 1.0f);
        bool on = pc == 0;                                   // the root is always on
        for (int t = 0; t < 3; ++t) on = on || (shown[t] != 0 && shown[t] == pc);
        if (on)
        {
            g.setColour (lampFill());
            g.fillRect (k);
            g.setColour (lamp());
            g.drawRect (k, 1.0f);
        }
        else if (black[pc])
        {
            g.setColour (panel());
            g.fillRect (k);
            g.setColour (gold());
            g.drawRect (k, 0.7f);
        }
        else
        {
            g.setColour (text().withAlpha (0.12f));
            g.fillRect (k);
            g.setColour (gold().withAlpha (0.6f));
            g.drawRect (k, 0.6f);
        }
    }
    textIn (g, "ABOVE THE ROOT: " + juce::String (picked) + " OF 3", font (11.0f, false, 1.0f), 0.0f, captionY, muted(), juce::Justification::centredLeft);
}

// ================================================================================================ LiveView

bool LiveView::refresh()
{
    ContinuoDisplay::Snapshot s;
    if (! display.read (s)) return false;
    const bool changed = std::memcmp (&s, &snap, sizeof (s)) != 0;
    snap = s;
    return changed;
}

void LiveView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds();
    const float cx = (float) b.getWidth() * 0.5f;
    const auto sp = continuo::spell (snap.key, snap.mode);
    char buf[32];

    if (snap.input < 0)
    {
        textAt (g, "PLAY A NOTE", cx, 70.0f, muted(), 11.0f, juce::Justification::centred, false, 1.5f);
    }
    else
    {
        continuo::noteName (snap.input, sp, buf, sizeof (buf));
        const int rootPc = continuo::mod12 (snap.root - snap.key);
        const juce::String top = juce::String ("IN  ") + juce::String::fromUTF8 (buf) + "  \xc2\xb7  DEGREE "
                               + juce::String (continuo::degreeName (rootPc, continuo::qualityIsMinor (snap.quality)));
        textAt (g, top, cx, 30.0f, muted(), 11.0f, juce::Justification::centred, false, 1.5f);

        continuo::Settings s; s.key = snap.key; s.mode = snap.mode; s.chordShift = snap.shift;
        continuo::Chord c; c.root = snap.root; c.quality = snap.quality;
        continuo::chordName (s, c, buf, sizeof (buf));
        textAt (g, juce::String::fromUTF8 (buf), cx, 74.0f, snap.held > 0 ? text() : muted(), 32.0f);
    }

    // Keyboard strip: three octaves (21 white keys), starting at the C at or below the lowest note.
    int lowest = 48;
    if (snap.count > 0) lowest = snap.pitch[0];
    int startC = (lowest / 12) * 12;
    if (snap.count > 0 && snap.pitch[snap.count - 1] >= startC + 36) startC = juce::jmax (0, ((snap.pitch[snap.count - 1] - 35) / 12) * 12);
    const float wk = 13.0f, kbW = 21.0f * wk, kbH = 66.0f;
    const float kx = std::floor (((float) b.getWidth() - kbW) * 0.5f), ky = 95.0f;
    auto voiceOf = [&] (int note) -> int {
        for (int i = 0; i < snap.count; ++i) if (snap.pitch[i] == note) return snap.voice[i];
        return -1;
    };
    const float dim = snap.held > 0 ? 1.0f : 0.45f;
    auto lit = [&] (juce::Rectangle<float> r) {
        g.setColour (lampFill().withMultipliedAlpha (dim));
        g.fillRect (r);
        g.setColour (lamp().withMultipliedAlpha (dim));
        g.drawRect (r, 1.0f);
    };
    static const int whitePcs[7] = { 0, 2, 4, 5, 7, 9, 11 };
    for (int i = 0; i < 21; ++i)
    {
        const int note = startC + (i / 7) * 12 + whitePcs[i % 7];
        const juce::Rectangle<float> r (kx + (float) i * wk, ky, wk, kbH);
        if (voiceOf (note) >= 0) lit (r);
        else
        {
            g.setColour (text().withAlpha (0.12f));
            g.fillRect (r);
            g.setColour (gold().withAlpha (0.6f));
            g.drawRect (r, 0.6f);
        }
        if (note == snap.input) { g.setColour (text()); g.fillEllipse (r.getCentreX() - 2.6f, ky + kbH - 11.0f, 5.2f, 5.2f); }
    }
    static const int blackAfter[5] = { 0, 1, 3, 4, 5 };   // white key index (in the octave) each black key follows
    static const int blackPcs[5]   = { 1, 3, 6, 8, 10 };
    for (int o = 0; o < 3; ++o)
        for (int k = 0; k < 5; ++k)
        {
            const int note = startC + o * 12 + blackPcs[k];
            const juce::Rectangle<float> r (kx + (float) (o * 7 + blackAfter[k] + 1) * wk - 4.5f, ky, 9.0f, 40.0f);
            if (voiceOf (note) >= 0) lit (r);
            else
            {
                g.setColour (panel());
                g.fillRect (r);
                g.setColour (gold());
                g.drawRect (r, 0.7f);
            }
            if (note == snap.input) { g.setColour (text()); g.fillEllipse (r.getCentreX() - 2.6f, ky + 28.0f, 5.2f, 5.2f); }
        }
    // the chord tones' letters on their keys
    for (int i = 0; i < snap.count; ++i)
    {
        const int note = snap.pitch[i];
        const int pc = continuo::mod12 (note - startC), oct = (note - startC) / 12;
        if (note < startC || oct > 2) continue;
        static const int whiteIndex[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
        float x;
        if (whiteIndex[pc] >= 0) x = kx + (float) (oct * 7 + whiteIndex[pc]) * wk + wk * 0.5f;
        else
        {
            int k = 0; for (int j = 0; j < 5; ++j) if (blackPcs[j] == pc) k = j;
            x = kx + (float) (oct * 7 + blackAfter[k] + 1) * wk;
        }
        textAt (g, kVoiceLetter[juce::jlimit (0, 3, snap.voice[i])], x, ky + 14.0f, lampText().withMultipliedAlpha (dim), 10.0f);
    }
    // Octave label under the first C.
    continuo::noteName (startC, sp, buf, sizeof (buf));
    textAt (g, juce::String::fromUTF8 (buf), kx, ky + kbH + 14.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 1.0f);

    // Note chips: R / 3 / 5 / 7 with note names, in voice order.
    juce::String chips[4]; int n = 0;
    for (int v = 0; v < 4; ++v)
        for (int i = 0; i < snap.count; ++i)
            if (snap.voice[i] == v)
            {
                continuo::noteName (snap.pitch[i], sp, buf, sizeof (buf));
                chips[n++] = juce::String (kVoiceLetter[v]) + " " + juce::String::fromUTF8 (buf);
                break;
            }
    const float cw = 66.0f, gap = 4.0f;
    float x = std::floor (((float) b.getWidth() - ((float) n * cw + (float) (n - 1) * gap)) * 0.5f);
    for (int i = 0; i < n; ++i, x += cw + gap)
    {
        const juce::Rectangle<float> r (x + 0.5f, ky + kbH + 26.5f, cw - 1.0f, 19.0f);
        g.setColour (gold().withMultipliedAlpha (dim));
        g.drawRoundedRectangle (r, 9.5f, 0.7f);
        drawLamp (g, r.getX() + 10.0f, r.getCentreY(), snap.held > 0, 2.2f);
        textIn (g, chips[i], font (11.0f, false, 1.0f), r.getX() + 17.0f, r.getCentreY() + 4.0f, snap.held > 0 ? text() : muted(), juce::Justification::centredLeft);
    }
    if (snap.input >= 0 && snap.held == 0)
        textAt (g, "LAST CHORD", cx, 230.0f, muted(), 11.0f, juce::Justification::centred, false, 1.5f);
}
} // namespace CoUI

// ================================================================================================ fixed texts

const std::vector<ContinuoPanel::Frame>& ContinuoPanel::frames()
{
    static const std::vector<Frame> f = {
        { 14.5f, 52.5f, 190, 250, "KEY & MODE", false },   { 214.5f, 52.5f, 294, 250, "NOW PLAYING", true },
        { 518.5f, 52.5f, 207, 112, "CHORD", false },       { 518.5f, 174.5f, 207, 128, "SHAPE", false },
        { 14.5f, 312.5f, 190, 132, "TRANSPOSE", false },   { 214.5f, 312.5f, 176, 132, "NOTES IN", false },
        { 400.5f, 312.5f, 108, 132, "VOICES", false },     { 518.5f, 312.5f, 207, 132, "USER CHORDS", false },
        { 14.5f, 454.5f, 300, 126, "VOICE MOTION", false }, { 324.5f, 454.5f, 401, 126, "CHANCE", false } };
    return f;
}

const std::vector<ContinuoPanel::FixedText>& ContinuoPanel::fixedTexts()
{
    static const std::vector<FixedText> t = {
        { "KEY", 26.5f, 80.5f, false, 166 },             { "MODE", 26.5f, 128.5f, false, 166 },
        { "CHORDS IN THIS MODE", 26.5f, 178.5f, false, 166 },
        { "CHORD", 530.5f, 80.5f, false, 183 },          { "QUALITY", 530.5f, 128.5f, false, 183 },
        { "INVERSION", 530.5f, 202.5f, false, 96 },      { "VOICING", 630.5f, 202.5f, false, 90 },
        { "PLAY MODE", 226.5f, 340.5f, false, 152 },     { "SCALE", 226.5f, 398.5f, false, 152 },
        { "SCALE STEPS", (float) kStepsX, 413.0f, true, 92 }, { "CHORD SHIFT", (float) kShiftX, 413.0f, true, 92 },
        { "VOICE STEP", 26.5f, 482.5f, false, 110 },     { "VOICE LEADING", 154.5f, 482.5f, false, 150 },
        { "RANDOM", 154.5f, 530.5f, false, 150 },
        { "ROOT", (float) kChanceX[0], (float) kChanceY + 52.0f, true, 92 }, { "3RD", (float) kChanceX[1], (float) kChanceY + 52.0f, true, 92 },
        { "5TH", (float) kChanceX[2], (float) kChanceY + 52.0f, true, 92 },  { "7TH", (float) kChanceX[3], (float) kChanceY + 52.0f, true, 92 } };
    return t;
}

juce::String ContinuoPanel::headerRightText() { return juce::String ("MIDI EFFECT  ") + JucePlugin_VersionString; }

// ================================================================================================ panel

ContinuoPanel::ContinuoPanel (ContinuoAudioProcessor& p)
    : proc (p), apvts (p.getValueTreeState()), userChords (p.getValueTreeState()), live (p.getDisplay())
{
    setLookAndFeel (&lnf);
    using namespace CoParams;

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, W, H);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Key & Mode
    combo (keyBox, keyAtt, key, { 27, 87, 166, 22 });
    combo (modeBox, modeAtt, mode, { 27, 135, 166, 22 });

    // Chord
    segs (chord, { "AUTO", "MANUAL" }, { 531, 87, 182, 22 }, CoSegments::Kind::Pill);
    combo (qualityBox, qualityAtt, quality, { 531, 135, 182, 22 });

    // Shape
    inversionSeg = &segs (inversion, { "ROOT", "1ST", "2ND", "3RD" }, { 531, 211, 90, 68 }, CoSegments::Kind::List);
    segs (voicing, { "CLOSE", "DROP 2", "DROP 3", "SPREAD" }, { 631, 211, 90, 68 }, CoSegments::Kind::List);

    // Transpose
    knob (scaleSteps, kStepsX, kKnobY);
    knob (chordShift, kShiftX, kKnobY);

    // Notes in
    segs (playMode, { "QUANTISE", "PERFORM" }, { 227, 347, 140, 34 }, CoSegments::Kind::List);
    combo (scaleBox, scaleAtt, scale, { 227, 405, 152, 22 });

    // Voice motion and Chance (0.3.0)
    segs (voiceStep, { "OFF", "UP", "DOWN", "UP-DOWN", "RANDOM" }, { 27, 487, 118, 75 }, CoSegments::Kind::List);
    segs (voiceLeading, { "OFF", "SMOOTH" }, { 155, 487, 140, 30 }, CoSegments::Kind::List);
    randomInvSeg = &segs (randomInversion, { "INVERSION" }, { 155, 536, 140, 16 }, CoSegments::Kind::Option);
    segs (randomVoicing, { "VOICING" }, { 155, 552, 140, 16 }, CoSegments::Kind::Option);
    for (int v = 0; v < 4; ++v)
    {
        knob (chanceIds[v], kChanceX[v], kChanceY);
        chanceLabels[v].setBounds (kChanceX[v] - 46, kChanceY + 57, 92, 16);
        addAndMakeVisible (chanceLabels[v]);
    }

    // Voices
    const char* vn[4] = { "ROOT", "3RD", "5TH", "7TH" };
    for (int v = 0; v < 4; ++v)
        segs (voiceIds[v], { vn[v] }, { 413, 332 + 22 * v, 90, 22 }, CoSegments::Kind::Option);

    // User chords and the live view
    userChords.setBounds (530, 334, 186, 80);
    addAndMakeVisible (userChords);
    {   // open the editor on the user chord in use, if the Quality menu is on one
        const int q = juce::roundToInt (apvts.getRawParameterValue (quality)->load());
        if (q >= continuo::kNumBuiltIn) userChords.setSlot (q - continuo::kNumBuiltIn);
    }
    live.setBounds (rLive);
    addAndMakeVisible (live);
    live.refresh();

    setSize (W, H);
    updateTexts();
    timerCallback();      // the lit chord, the dimmed menus: right from the first picture
    startTimerHz (30);
}

ContinuoPanel::~ContinuoPanel() { stopTimer(); setLookAndFeel (nullptr); }

void ContinuoPanel::combo (juce::ComboBox& b, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att,
                           const char* id, juce::Rectangle<int> r)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&P (apvts, id))) b.addItemList (c->choices, 1);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, b);
    b.setBounds (r);
    b.setComponentID (id);
    addAndMakeVisible (b);
}

CoSegments& ContinuoPanel::segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r, CoSegments::Kind kind)
{
    segments.push_back (std::make_unique<CoSegments> (P (apvts, id), std::move (labels), kind));
    auto& s = *segments.back();
    s.setBounds (r);
    s.setComponentID (id);
    addAndMakeVisible (s);
    return s;
}

CoKnob& ContinuoPanel::knob (const char* id, int cx, int cy)
{
    knobs.push_back (std::make_unique<CoKnob> (apvts, id));
    auto& k = *knobs.back();
    k.setBounds (cx - 31, cy - 31, 62, 62);
    k.setComponentID (id);
    addAndMakeVisible (k);
    return k;
}

void ContinuoPanel::updateTexts()
{
    stepsText = P (apvts, CoParams::scaleSteps).getCurrentValueAsText();
    shiftText = P (apvts, CoParams::chordShift).getCurrentValueAsText();
    for (int v = 0; v < 4; ++v) chanceText[v] = P (apvts, CoParams::chanceIds[v]).getCurrentValueAsText();
}

juce::Array<juce::Rectangle<int>> ContinuoPanel::liveAreas()
{
    juce::Array<juce::Rectangle<int>> a;
    a.add ({ 18, 186, 184, 114 });          // the mode's chord list
    a.add ({ 203, 50, 14, 256 });           // the flow line in the gap between the list and the live view
    a.add (rLive);                           // the live view
    a.add ({ 20, 416, 180, 16 });           // the knobs' values
    return a;
}

void ContinuoPanel::timerCallback()
{
    if (live.refresh()) live.repaint();
    if (userChords.refresh()) userChords.repaint();

    const int q = juce::roundToInt (apvts.getRawParameterValue (CoParams::quality)->load());
    if (q != lastQuality)
    {   // choosing User 1-4 in the Quality menu opens that slot in the editor
        if (lastQuality >= 0 && q >= continuo::kNumBuiltIn) userChords.setSlot (q - continuo::kNumBuiltIn);
        lastQuality = q;
    }
    // Quality only counts in Manual, Scale only in Quantise: dimmed otherwise
    const int pm = juce::roundToInt (apvts.getRawParameterValue (CoParams::playMode)->load());
    const int man = juce::roundToInt (apvts.getRawParameterValue (CoParams::chord)->load());
    scaleBox.setAlpha (pm == 1 ? dimAlpha : 1.0f);
    qualityBox.setAlpha (man == 1 ? 1.0f : dimAlpha);

    // The chord list's lit row follows the chord being played
    const int k = juce::roundToInt (apvts.getRawParameterValue (CoParams::key)->load());
    const int m = juce::roundToInt (apvts.getRawParameterValue (CoParams::mode)->load());
    ContinuoDisplay::Snapshot s;
    int lit = -1;
    if (proc.getDisplay().read (s) && s.input >= 0 && s.key == k && s.mode == m) lit = continuo::mod12 (s.root - k);
    if (lit != litPc || k != lastKey || m != lastMode)
    {
        litPc = lit; lastKey = k; lastMode = m;
        repaint (liveAreas()[0]);
        repaint (liveAreas()[1]);
    }
    // Smooth voice leading chooses the inversion itself (and random inversion is ignored): both are dimmed
    const int vl = juce::roundToInt (apvts.getRawParameterValue (CoParams::voiceLeading)->load());
    if (inversionSeg != nullptr) inversionSeg->setAlpha (vl == 1 ? dimAlpha : 1.0f);
    if (randomInvSeg != nullptr) randomInvSeg->setAlpha (vl == 1 ? dimAlpha : 1.0f);

    const juce::String a = stepsText, b = shiftText;
    updateTexts();
    if (a != stepsText || b != shiftText) repaint (liveAreas()[3]);
    for (int v = 0; v < 4; ++v) chanceLabels[v].setText (chanceText[v]);
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void ContinuoPanel::paintBackdrop (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);

    // Header
    textIn (g, "CONTINUO", titleFont(), titleCentre, titleBaseline, goldText(), juce::Justification::centred);
    g.setColour (gold());
    g.fillRect (180.0f, 24.6f, ornamentLeftEnd - 180.0f, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, 560.0f - ornamentRightStart, 0.8f);
    g.fillEllipse (178.2f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (558.2f, 23.2f, 3.6f, 3.6f);
    textAt (g, "PARTICLEDOTS", 22.0f, 29.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 2.5f);
    textAt (g, headerRightText(), 718.0f, 29.0f, muted(), 11.0f, juce::Justification::centredRight, false, 2.5f);

    // Section frames, each with its title set into the top line
    for (const auto& f : frames())
    {
        g.setColour (gold());
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, 10.0f, 0.9f);
        const juce::String t (f.title);
        const float tw = widthOf (t, capsFont());
        const float tx = f.centred ? f.x + f.w * 0.5f - tw * 0.5f : f.x + 18.0f;
        g.setColour (panel());
        g.fillRect (tx - 6.0f, f.y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, t, capsFont(), tx, f.y + 4.0f, goldText(), juce::Justification::centredLeft);
    }

    // Row titles and knob labels
    for (const auto& t : fixedTexts())
    {
        if (t.knobLabel) textIn (g, t.text, labelFont(), t.x, t.y, text(), juce::Justification::centred);
        else             textIn (g, t.text, rowFont(), t.x, t.y, goldText(), juce::Justification::centredLeft);
    }

    // The knobs' range arcs (7:30 round to 4:30) with a dot at each end
    std::vector<juce::Point<int>> centres { { kStepsX, kKnobY }, { kShiftX, kKnobY } };
    for (int v = 0; v < 4; ++v) centres.push_back ({ kChanceX[v], kChanceY });
    for (const auto& c : centres)
    {
        const int kx = c.x, ky = c.y;
        juce::Path arc;
        arc.addCentredArc ((float) kx, (float) ky, kRing, kRing, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = kRing * 0.70710678f;
        g.fillEllipse ((float) kx - d - 1.8f, (float) ky + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse ((float) kx + d - 1.8f, (float) ky + d - 1.8f, 3.6f, 3.6f);
    }

    // Flow lines that are always there (dotted: only while it counts). Quality counts only in Manual; Scale only in Quantise.
    const float mx = 667.75f;
    stroke (g, run ({ { mx, 108.5f }, { mx, 134.5f } }), 0.9f, true);
    node (g, mx, 108.5f); node (g, mx, 134.5f);
    const float sx = 326.5f;
    stroke (g, run ({ { sx, 363.5f }, { sx, 404.5f } }), 0.9f, true);
    node (g, sx, 363.5f); node (g, sx, 404.5f);
}

// ------------------------------------------------------------------------------------------------ live drawing

void ContinuoPanel::paintOverChildren (juce::Graphics& g)
{
    // Only what lies in the area being redrawn is drawn (text is the expensive part).
    const auto clip = g.getClipBounds();
    const auto areas = liveAreas();
    const bool listArea = clip.intersects (areas[0]) || clip.intersects (areas[1]) || clip.intersects (areas[2]);

    if (listArea)
    {
        // The mode's seven chords; the one being played is lit, with its flow line to the live view
        const int k = juce::roundToInt (apvts.getRawParameterValue (CoParams::key)->load());
        const int m = juce::roundToInt (apvts.getRawParameterValue (CoParams::mode)->load());
        const auto sp = continuo::spell (k, m);
        const auto sc = continuo::modeScale (m);
        float litY = -1.0f;
        for (int d = 0; d < 7; ++d)
        {
            const int pc = sc[(size_t) d];
            const int q = continuo::diatonicQuality (m, d);
            const juce::String deg (continuo::degreeName (pc, continuo::qualityIsMinor (q)));
            const juce::String nm = juce::String (sp.name[continuo::mod12 (k + pc)]) + continuo::kQualitySuffix[q];
            const float cy = kRowTop + kRowStep * (float) d;
            const bool on = pc == litPc;
            if (on) litY = cy;
            if (clip.intersects (areas[0]))
            {
                drawLamp (g, 34.0f, cy, on, 3.0f);
                textIn (g, deg, rowFont(), 48.0f, cy + 4.0f, on ? text() : muted(), juce::Justification::centredLeft);
                textIn (g, nm, rowFont(), 88.0f, cy + 4.0f, on ? text() : muted(), juce::Justification::centredLeft);
            }
        }
        if (litY >= 0.0f)
        {
            stroke (g, run ({ { kListRight, litY }, { kGapX, litY }, { kGapX, kChordY }, { kLiveLeft, kChordY } }));
            node (g, kListRight, litY);
            node (g, kLiveLeft, kChordY);
        }
    }

    // Values under the knobs
    if (clip.intersects (areas[3]))
    {
        textAt (g, stepsText, (float) kStepsX, (float) kKnobY + 67.0f, muted(), 11.0f);
        textAt (g, shiftText, (float) kShiftX, (float) kKnobY + 67.0f, muted(), 11.0f);
    }
}

// ================================================================================================ editor

ContinuoAudioProcessorEditor::ContinuoAudioProcessorEditor (ContinuoAudioProcessor& p)
    : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) ContinuoPanel::W / (double) ContinuoPanel::H);
    setResizeLimits (ContinuoPanel::W * 3 / 4, ContinuoPanel::H * 3 / 4, ContinuoPanel::W * 2, ContinuoPanel::H * 2);
    setSize (ContinuoPanel::W, ContinuoPanel::H);
}

void ContinuoAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (CoStyle::window()); }

void ContinuoAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) ContinuoPanel::W;
    panel.setTransform (juce::AffineTransform::scale (scale));
    panel.setBounds (0, 0, ContinuoPanel::W, ContinuoPanel::H);
}
