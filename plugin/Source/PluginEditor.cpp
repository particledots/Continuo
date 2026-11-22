#include "PluginEditor.h"
#include "Parameters.h"
#include "Style.h"

#include <cstring>

using namespace CoStyle;

namespace
{
    void label (juce::Graphics& g, const juce::String& s, int x, int y, int w = 160, juce::Colour c = muted(), float size = 11.0f)
    {
        g.setColour (c);
        g.setFont (font (size));
        g.drawText (s, x, y, w, 14, juce::Justification::centredLeft, true);
    }

    void block (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour c = section())
    {
        g.setColour (c);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
    }

    juce::RangedAudioParameter& P (juce::AudioProcessorValueTreeState& a, const char* id)
    {
        return *a.getParameter (id);
    }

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

    // Layout of the design (720 x 440).
    const juce::Rectangle<int> rLeft   { 14, 50, 160, 244 };
    const juce::Rectangle<int> rLive   { 186, 50, 348, 244 };
    const juce::Rectangle<int> rRight  { 546, 50, 160, 244 };
    const juce::Rectangle<int> rXpose  { 14, 306, 160, 120 };
    const juce::Rectangle<int> rM2     { 186, 306, 520, 120 };
}

// ================================================================================================ Segmented

namespace CoUI
{
Segmented::Segmented (juce::RangedAudioParameter& p, juce::StringArray l, int cols, bool amber)
    : param (p), labels (std::move (l)), columns (cols > 0 ? cols : labels.size()), amberFirst (amber) {}

int Segmented::current() const { return juce::jlimit (0, labels.size() - 1, choiceIndex (param)); }

juce::Rectangle<float> Segmented::cell (int i) const
{
    const int rows = (labels.size() + columns - 1) / columns;
    const float gap = 3.0f;
    const float cw = ((float) getWidth() - gap * (float) (columns - 1)) / (float) columns;
    const float ch = ((float) getHeight() - gap * (float) (rows - 1)) / (float) rows;
    return { (float) (i % columns) * (cw + gap), (float) (i / columns) * (ch + gap), cw, ch };
}

void Segmented::paint (juce::Graphics& g)
{
    shown = current();
    for (int i = 0; i < labels.size(); ++i)
    {
        const auto r = cell (i);
        const bool on = i == shown;
        const juce::Colour fill = on ? (amberFirst && i == 0 ? voice (1) : text()) : control();
        g.setColour (fill);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on ? (amberFirst && i == 0 ? onDark() : panel()) : text());
        g.setFont (font (11.0f));
        g.drawText (labels[i], r, juce::Justification::centred, true);
    }
}

void Segmented::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < labels.size(); ++i)
        if (cell (i).contains (e.position)) { setIndex (param, i); repaint(); return; }
}

bool Segmented::refresh() { return current() != shown; }

// ================================================================================================ Chip

Chip::Chip (juce::RangedAudioParameter& p, juce::String l, juce::Colour c) : param (p), label (std::move (l)), colour (c) {}

void Chip::paint (juce::Graphics& g)
{
    const bool on = param.getValue() >= 0.5f;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (on) { g.setColour (colour.withAlpha (0.18f)); g.fillRoundedRectangle (r, 4.0f); }
    g.setColour (colour);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setColour (on ? colour : muted());
    g.setFont (font (11.0f));
    g.drawText (label, r, juce::Justification::centred, false);
}

void Chip::mouseDown (const juce::MouseEvent&) { setIndex (param, param.getValue() >= 0.5f ? 0 : 1); repaint(); }

// ================================================================================================ UserChords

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
    for (int u = 0; u < 4; ++u)
        if (juce::Rectangle<float> ((float) (u * 26), (float) tabY, 22.0f, 18.0f).contains (p)) { setSlot (u); return; }
    if (p.y >= (float) keyY && p.y < (float) (keyY + keyH))
    {
        const int pc = (int) (p.x / (float) keyStep);
        if (pc >= 1 && pc <= 11) clickKey (pc);
    }
}

void UserChords::paint (juce::Graphics& g)
{
    current (shown);
    for (int u = 0; u < 4; ++u)
    {
        const juce::Rectangle<float> t ((float) (u * 26), (float) tabY, 22.0f, 18.0f);
        g.setColour (u == slot ? text() : control());
        g.fillRoundedRectangle (t, 4.0f);
        g.setColour (u == slot ? panel() : text());
        g.setFont (font (11.0f));
        g.drawText (juce::String (u + 1), t, juce::Justification::centred);
    }
    static const bool black[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
    int picked = 0;
    for (int t = 0; t < 3; ++t) picked += shown[t] != 0 ? 1 : 0;
    for (int pc = 0; pc < 12; ++pc)
    {
        juce::Colour c = black[pc] ? control() : text();
        for (int t = 2; t >= 0; --t) if (shown[t] != 0 && shown[t] == pc) c = voice (t + 1);
        if (pc == 0) c = voice (0);
        g.setColour (c);
        g.fillRect (pc * keyStep, keyY, keyW, keyH);
    }
    label (g, "notes above the root  (" + juce::String (picked) + " of 3)", 0, captionY, getWidth(), muted());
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
    g.setColour (CoStyle::display());
    g.fillRoundedRectangle (b.toFloat(), 8.0f);

    const auto sp = continuo::spell (snap.key, snap.mode);
    char buf[32];

    if (snap.input < 0)
    {
        g.setColour (muted());
        g.setFont (font (12.0f));
        g.drawText ("play a note", b.withHeight (40).withY (20), juce::Justification::centred);
    }
    else
    {
        continuo::noteName (snap.input, sp, buf, sizeof (buf));
        const int rootPc = continuo::mod12 (snap.root - snap.key);
        const juce::String top = juce::String ("IN  ") + juce::String (buf) + "   \xc2\xb7   degree "
                               + continuo::degreeName (rootPc, continuo::qualityIsMinor (snap.quality));
        g.setColour (muted());
        g.setFont (font (11.0f));
        g.drawText (juce::CharPointer_UTF8 (top.toRawUTF8()), b.getX(), 10, b.getWidth(), 14, juce::Justification::centred);

        continuo::Settings s; s.key = snap.key; s.mode = snap.mode; s.chordShift = snap.shift;
        continuo::Chord c; c.root = snap.root; c.quality = snap.quality;
        continuo::chordName (s, c, buf, sizeof (buf));
        g.setColour (snap.held > 0 ? text() : muted());
        g.setFont (font (32.0f));
        g.drawText (buf, b.getX(), 26, b.getWidth(), 40, juce::Justification::centred);
    }

    // Keyboard strip: three octaves (21 white keys), starting at the C at or below the lowest note.
    int lowest = 48;
    if (snap.count > 0) lowest = snap.pitch[0];
    int startC = (lowest / 12) * 12;
    if (snap.count > 0 && snap.pitch[snap.count - 1] >= startC + 36) startC = juce::jmax (0, ((snap.pitch[snap.count - 1] - 35) / 12) * 12);
    const int whiteW = 15, kbW = 21 * whiteW, kbH = 70;
    const int kx = b.getX() + (b.getWidth() - kbW) / 2, ky = 78;
    auto colourOf = [&] (int note) -> int {
        for (int i = 0; i < snap.count; ++i) if (snap.pitch[i] == note) return snap.voice[i];
        return -1;
    };
    const float dim = snap.held > 0 ? 1.0f : 0.45f;
    static const int whitePcs[7] = { 0, 2, 4, 5, 7, 9, 11 };
    for (int i = 0; i < 21; ++i)
    {
        const int note = startC + (i / 7) * 12 + whitePcs[i % 7];
        const int v = colourOf (note);
        g.setColour (v >= 0 ? voice (v).withMultipliedAlpha (dim) : text());
        g.fillRect (kx + i * whiteW, ky, whiteW, kbH);
        g.setColour (line());
        g.drawRect (kx + i * whiteW, ky, whiteW + 1, kbH);
        if (note == snap.input) { g.setColour (panel()); g.fillEllipse ((float) (kx + i * whiteW + 4), (float) (ky + kbH - 12), 7.0f, 7.0f); }
    }
    static const int blackAfter[5] = { 0, 1, 3, 4, 5 };   // white key index (in the octave) each black key follows
    static const int blackPcs[5]   = { 1, 3, 6, 8, 10 };
    for (int o = 0; o < 3; ++o)
        for (int k = 0; k < 5; ++k)
        {
            const int note = startC + o * 12 + blackPcs[k];
            const int x = kx + (o * 7 + blackAfter[k] + 1) * whiteW - 5;
            const int v = colourOf (note);
            g.setColour (v >= 0 ? voice (v).withMultipliedAlpha (dim) : control());
            g.fillRect (x, ky, 10, 42);
            if (note == snap.input) { g.setColour (text()); g.fillEllipse ((float) x + 1.5f, (float) ky + 32.0f, 7.0f, 7.0f); }
        }
    // Octave label under the first C.
    continuo::noteName (startC, sp, buf, sizeof (buf));
    g.setColour (muted());
    g.setFont (font (11.0f));
    g.drawText (buf, kx, ky + kbH + 2, 40, 14, juce::Justification::centredLeft);

    // Note chips: R / 3 / 5 / 7 with note names, in voice order.
    const char* vname[4] = { "R", "3", "5", "7" };
    juce::String chips[4]; int vs[4]; int n = 0;
    for (int v = 0; v < 4; ++v)
        for (int i = 0; i < snap.count; ++i)
            if (snap.voice[i] == v)
            {
                continuo::noteName (snap.pitch[i], sp, buf, sizeof (buf));
                chips[n] = juce::String (vname[v]) + " " + juce::String (buf); vs[n] = v; ++n; break;
            }
    const int cw = 62, gap = 8;
    int cx = b.getX() + (b.getWidth() - (n * cw + (n - 1) * gap)) / 2;
    for (int i = 0; i < n; ++i, cx += cw + gap)
    {
        const juce::Rectangle<float> r ((float) cx, (float) (ky + kbH + 22), (float) cw, 20.0f);
        g.setColour (voice (vs[i]).withMultipliedAlpha (dim));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setFont (font (12.0f));
        g.drawText (chips[i], r, juce::Justification::centred);
    }
    if (snap.input >= 0 && snap.held == 0)
    {
        g.setColour (muted());
        g.setFont (font (11.0f));
        g.drawText ("last chord", b.getX(), b.getBottom() - 20, b.getWidth(), 14, juce::Justification::centred);
    }
}

// ================================================================================================ LookAndFeel

LookAndFeel::LookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, control());
    setColour (juce::ComboBox::outlineColourId, line());
    setColour (juce::ComboBox::textColourId, text());
    setColour (juce::ComboBox::arrowColourId, muted());
    setColour (juce::PopupMenu::backgroundColourId, section());
    setColour (juce::PopupMenu::textColourId, text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, line());
    setColour (juce::PopupMenu::highlightedTextColourId, text());
    setColour (juce::Slider::textBoxTextColourId, muted());
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const float d = (float) juce::jmin (w, h) - 4.0f;
    const auto r = juce::Rectangle<float> (d, d).withCentre ({ (float) x + (float) w * 0.5f, (float) y + (float) h * 0.5f });
    g.setColour (control());
    g.fillEllipse (r);
    g.setColour (line());
    g.drawEllipse (r, 2.0f);
    const float a = start + pos * (end - start);
    const auto c = r.getCentre();
    const float len = d * 0.5f - 3.0f;
    g.setColour (text());
    g.drawLine (c.x + std::sin (a) * len * 0.35f, c.y - std::cos (a) * len * 0.35f, c.x + std::sin (a) * len, c.y - std::cos (a) * len, 2.0f);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    juce::Path p;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    p.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (muted());
    g.fillPath (p);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (12.0f); }
juce::Font LookAndFeel::getPopupMenuFont() { return font (13.0f); }
void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (6, 0, box.getWidth() - 26, box.getHeight());
    l.setFont (getComboBoxFont (box));
}
} // namespace CoUI

// ================================================================================================ ContinuoPanel

void ContinuoPanel::setupKnob (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 60, 14);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s.setVelocityBasedMode (false);
    s.setMouseDragSensitivity (180);
    s.setColour (juce::Slider::textBoxTextColourId, muted());
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}

ContinuoPanel::ContinuoPanel (ContinuoAudioProcessor& p)
    : proc (p), apvts (p.getValueTreeState()), userChords (p.getValueTreeState()), live (p.getDisplay())
{
    setLookAndFeel (&lnf);
    using namespace CoParams;
    auto fill = [] (juce::ComboBox& b, juce::RangedAudioParameter& prm) {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&prm)) b.addItemList (c->choices, 1);
    };
    fill (keyBox, P (apvts, key));         keyAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, key, keyBox);
    fill (modeBox, P (apvts, mode));       modeAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, mode, modeBox);
    fill (qualityBox, P (apvts, quality)); qualityAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, quality, qualityBox);
    fill (scaleBox, P (apvts, scale));     scaleAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, scale, scaleBox);
    for (auto* b : { &keyBox, &modeBox, &qualityBox, &scaleBox }) addAndMakeVisible (*b);

    chordSeg     = std::make_unique<CoUI::Segmented> (P (apvts, chord), juce::StringArray { "Auto", "Manual" }, 0, true);
    inversionSeg = std::make_unique<CoUI::Segmented> (P (apvts, inversion), inversionNames);
    voicingSeg   = std::make_unique<CoUI::Segmented> (P (apvts, voicing), voicingNames, 2);
    playModeSeg  = std::make_unique<CoUI::Segmented> (P (apvts, playMode), juce::StringArray { "Quantise", "Perform" });
    for (auto* s : { chordSeg.get(), inversionSeg.get(), voicingSeg.get(), playModeSeg.get() }) addAndMakeVisible (*s);

    setupKnob (stepsKnob); setupKnob (shiftKnob);
    stepsAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, scaleSteps, stepsKnob);
    shiftAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, chordShift, shiftKnob);
    addAndMakeVisible (stepsKnob); addAndMakeVisible (shiftKnob);

    const char* vl[4] = { "R", "3", "5", "7" };
    for (int v = 0; v < 4; ++v)
    {
        voiceChips[v] = std::make_unique<CoUI::Chip> (P (apvts, voiceIds[v]), vl[v], voice (v));
        addAndMakeVisible (*voiceChips[v]);
    }
    addAndMakeVisible (userChords);
    {   // open the editor on the user chord in use, if the Quality menu is on one
        const int q = juce::roundToInt (apvts.getRawParameterValue (quality)->load());
        if (q >= continuo::kNumBuiltIn) userChords.setSlot (q - continuo::kNumBuiltIn);
    }
    addAndMakeVisible (live);

    // Milestone 2's controls: dimmed and not usable in 0.1.0, live from 0.2.0.
    for (juce::Component* c : { (juce::Component*) playModeSeg.get(), (juce::Component*) &scaleBox, (juce::Component*) &userChords,
                                (juce::Component*) voiceChips[0].get(), (juce::Component*) voiceChips[1].get(),
                                (juce::Component*) voiceChips[2].get(), (juce::Component*) voiceChips[3].get() })
    {
        c->setEnabled (! ContinuoAudioProcessor::milestone2Live ? false : true);
        c->setAlpha (ContinuoAudioProcessor::milestone2Live ? 1.0f : 0.45f);
    }

    scaleBox.setAlpha (juce::roundToInt (apvts.getRawParameterValue (playMode)->load()) == 1 ? 0.6f : 1.0f);   // Perform: unused

    setSize (W, H);
    live.refresh();
    startTimerHz (30);
}

ContinuoPanel::~ContinuoPanel() { stopTimer(); setLookAndFeel (nullptr); }

void ContinuoPanel::resized()
{
    keyBox.setBounds (rLeft.getX() + 8, rLeft.getY() + 24, 144, 24);
    modeBox.setBounds (rLeft.getX() + 8, rLeft.getY() + 72, 144, 24);

    live.setBounds (rLive);

    const int rx = rRight.getX() + 8, rw = 144;
    chordSeg->setBounds (rx, rRight.getY() + 24, rw, 22);
    qualityBox.setBounds (rx, rRight.getY() + 72, rw, 24);
    inversionSeg->setBounds (rx, rRight.getY() + 122, rw, 22);
    voicingSeg->setBounds (rx, rRight.getY() + 172, rw, 47);

    stepsKnob.setBounds (rXpose.getX() + 8, rXpose.getY() + 24, 68, 62);
    shiftKnob.setBounds (rXpose.getX() + 84, rXpose.getY() + 24, 68, 62);

    const int colW = (rM2.getWidth() - 32) / 3;
    const int c0 = rM2.getX() + 10, c1 = c0 + colW + 6, c2 = c1 + colW + 6;
    playModeSeg->setBounds (c0, rM2.getY() + 40, colW - 8, 22);
    scaleBox.setBounds (c0, rM2.getY() + 86, colW - 8, 22);
    for (int v = 0; v < 4; ++v) voiceChips[v]->setBounds (c1 + v * 34, rM2.getY() + 40, 28, 22);
    userChords.setBounds (c2, rM2.getY() + 40, colW, 70);
}

void ContinuoPanel::paint (juce::Graphics& g)
{
    g.fillAll (window());
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);

    // Header
    g.setColour (text());
    g.setFont (font (20.0f));
    g.drawText ("C O N T I N U O", 16, 10, 300, 26, juce::Justification::centredLeft);
    g.setColour (muted());
    g.setFont (font (11.0f));
    g.drawText (juce::CharPointer_UTF8 ("chord MIDI effect  \xc2\xb7  particledots  \xc2\xb7  " JucePlugin_VersionString),
                W - 320, 14, 304, 20, juce::Justification::centredRight);
    g.setColour (line());
    g.drawHorizontalLine (40, 14.0f, (float) W - 14.0f);

    // Left: Key, Mode, the mode's chords
    block (g, rLeft);
    label (g, "KEY", rLeft.getX() + 8, rLeft.getY() + 8);
    label (g, "MODE", rLeft.getX() + 8, rLeft.getY() + 56);
    paintModeChords (g, rLeft);

    // Right: harmony
    block (g, rRight);
    const int rx = rRight.getX() + 8;
    label (g, "CHORD", rx, rRight.getY() + 8);
    const bool manual = juce::roundToInt (apvts.getRawParameterValue (CoParams::chord)->load()) == 1;
    label (g, manual ? "QUALITY" : "QUALITY  (used in Manual)", rx, rRight.getY() + 56);
    label (g, "INVERSION", rx, rRight.getY() + 106);
    label (g, "VOICING", rx, rRight.getY() + 156);

    // Transpose
    block (g, rXpose);
    label (g, "TRANSPOSE", rXpose.getX() + 8, rXpose.getY() + 8);
    g.setColour (text());
    g.setFont (font (11.0f));
    g.drawText ("Scale steps", rXpose.getX() + 4, rXpose.getY() + 96, 76, 14, juce::Justification::centred);
    g.drawText ("Chord shift", rXpose.getX() + 80, rXpose.getY() + 96, 76, 14, juce::Justification::centred);

    paintM2 (g, rM2);
}

void ContinuoPanel::paintModeChords (juce::Graphics& g, juce::Rectangle<int> r)
{
    const int k = juce::roundToInt (apvts.getRawParameterValue (CoParams::key)->load());
    const int m = juce::roundToInt (apvts.getRawParameterValue (CoParams::mode)->load());
    label (g, "CHORDS IN THIS MODE", r.getX() + 8, r.getY() + 106);
    ContinuoDisplay::Snapshot s;
    int litPc = -1;
    if (proc.getDisplay().read (s) && s.input >= 0 && s.key == k && s.mode == m)
        litPc = continuo::mod12 (s.root - k);
    const auto sp = continuo::spell (k, m);
    const auto sc = continuo::modeScale (m);
    for (int d = 0; d < 7; ++d)
    {
        const int pc = sc[(size_t) d];
        const int q = continuo::diatonicQuality (m, d);
        const juce::String deg = continuo::degreeName (pc, continuo::qualityIsMinor (q));
        const juce::String nm = juce::String (sp.name[continuo::mod12 (k + pc)]) + continuo::kQualitySuffix[q];
        const juce::Rectangle<int> row (r.getX() + 6, r.getY() + 124 + d * 16, r.getWidth() - 12, 15);
        const bool lit = pc == litPc;
        if (lit) { g.setColour (voice (0)); g.fillRoundedRectangle (row.toFloat(), 3.0f); }
        g.setColour (lit ? panel() : muted());
        g.setFont (font (11.0f));
        g.drawText (deg, row.withWidth (38).translated (4, 0), juce::Justification::centredLeft);
        g.drawText (nm, row.withTrimmedLeft (44), juce::Justification::centredLeft);
    }
}

void ContinuoPanel::paintM2 (juce::Graphics& g, juce::Rectangle<int> r)
{
    const float a = ContinuoAudioProcessor::milestone2Live ? 1.0f : 0.45f;
    g.setColour (section().withMultipliedAlpha (a));
    g.fillRoundedRectangle (r.toFloat(), 8.0f);
    if (! ContinuoAudioProcessor::milestone2Live)
    {
        juce::Path border, dashed;
        border.addRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f);
        const float dashes[2] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, border, dashes, 2);
        g.setColour (tagLine().withAlpha (0.8f));
        g.fillPath (dashed);
        const juce::Rectangle<float> tag ((float) r.getRight() - 150.0f, (float) r.getY() + 7.0f, 140.0f, 16.0f);
        g.setColour (tagLine());
        g.drawRoundedRectangle (tag, 4.0f, 1.0f);
        g.setColour (tagText());
        g.setFont (font (11.0f));
        g.drawText ("arrives in milestone 2", tag, juce::Justification::centred);
    }
    const int colW = (r.getWidth() - 32) / 3;
    const int c0 = r.getX() + 10, c1 = c0 + colW + 6, c2 = c1 + colW + 6;
    const juce::Colour lc = muted().withMultipliedAlpha (a);
    label (g, "PLAY MODE", c0, r.getY() + 24, colW, lc);
    const bool perform = juce::roundToInt (apvts.getRawParameterValue (CoParams::playMode)->load()) == 1;
    label (g, perform ? "SCALE  (used in Quantise)" : "SCALE", c0, r.getY() + 70, colW, lc);
    label (g, "VOICES", c1, r.getY() + 24, colW, lc);
    label (g, "USER CHORDS", c2, r.getY() + 24, colW, lc);
    // The user chord slots and their 12-key strip are the UserChords component.
}

void ContinuoPanel::timerCallback()
{
    bool dirty = false;
    if (live.refresh()) { live.repaint(); dirty = true; }
    for (auto* s : { chordSeg.get(), inversionSeg.get(), voicingSeg.get(), playModeSeg.get() })
        if (s->refresh()) s->repaint();
    for (auto& c : voiceChips) c->repaint();
    if (userChords.refresh()) userChords.repaint();
    const int q = juce::roundToInt (apvts.getRawParameterValue (CoParams::quality)->load());
    if (q != lastQuality)
    {   // choosing User 1-4 in the Quality menu opens that slot in the editor
        if (lastQuality >= 0 && q >= continuo::kNumBuiltIn) userChords.setSlot (q - continuo::kNumBuiltIn);
        lastQuality = q;
    }
    const int pm = juce::roundToInt (apvts.getRawParameterValue (CoParams::playMode)->load());
    scaleBox.setAlpha (pm == 1 ? 0.6f : 1.0f);
    if (pm != lastPlayMode) { lastPlayMode = pm; repaint (rM2); }
    const int k = juce::roundToInt (apvts.getRawParameterValue (CoParams::key)->load());
    const int m = juce::roundToInt (apvts.getRawParameterValue (CoParams::mode)->load());
    const int man = juce::roundToInt (apvts.getRawParameterValue (CoParams::chord)->load());
    qualityBox.setAlpha (man == 1 ? 1.0f : 0.6f);
    if (k != lastKey || m != lastMode || man != lastManual || dirty)
    {
        lastKey = k; lastMode = m; lastManual = man;
        repaint (rLeft); repaint (rRight); repaint (rM2);
    }
}

// ================================================================================================ Editor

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
