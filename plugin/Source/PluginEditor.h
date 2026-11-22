// The Continuo panel. Layout follows the approved draft (2026-11-21): Key / Mode and the mode's chords on the left,
// the live chord in the middle, Chord / Quality / Inversion / Voicing on the right, Transpose at the bottom left and
// milestone 2's controls (Play mode, Scale, Voices, User chords) at the bottom right, dimmed until milestone 2.
// The panel is drawn at a fixed design size and scaled as a whole when the window is resized.

#pragma once

#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace CoUI
{
    // A row (or grid) of buttons bound to a choice / switch parameter: one button per menu entry.
    class Segmented final : public juce::Component
    {
    public:
        Segmented (juce::RangedAudioParameter& p, juce::StringArray labels, int columns = 0, bool amberFirst = false);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        bool refresh();   // true if the value changed since the last paint
    private:
        juce::RangedAudioParameter& param;
        juce::StringArray labels;
        int columns;
        bool amberFirst;
        int shown = -1;
        int current() const;
        juce::Rectangle<float> cell (int i) const;
    };

    // One on/off chip (the voice switches).
    class Chip final : public juce::Component
    {
    public:
        Chip (juce::RangedAudioParameter& p, juce::String label, juce::Colour colour);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
    private:
        juce::RangedAudioParameter& param;
        juce::String label;
        juce::Colour colour;
    };

    // The live chord: note in, chord name, keyboard strip with the four notes, note names.
    class LiveView final : public juce::Component
    {
    public:
        explicit LiveView (const ContinuoDisplay& d) : display (d) {}
        void paint (juce::Graphics&) override;
        bool refresh();
    private:
        const ContinuoDisplay& display;
        ContinuoDisplay::Snapshot snap { -1, -1, 0, 0, {}, {}, 0, 0, 0, 0 };
    };

    class LookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getPopupMenuFont() override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    };
}

class ContinuoPanel final : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 720, H = 440;
    explicit ContinuoPanel (ContinuoAudioProcessor&);
    ~ContinuoPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ContinuoAudioProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    CoUI::LookAndFeel lnf;

    juce::ComboBox keyBox, modeBox, qualityBox, scaleBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, modeAtt, qualityAtt, scaleAtt;
    std::unique_ptr<CoUI::Segmented> chordSeg, inversionSeg, voicingSeg, playModeSeg;
    juce::Slider stepsKnob, shiftKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> stepsAtt, shiftAtt;
    std::unique_ptr<CoUI::Chip> voiceChips[4];
    CoUI::LiveView live;

    int lastKey = -1, lastMode = -1, lastManual = -1, lastRootPc = -99, lastSteps = 99, lastShift = 99;

    void timerCallback() override;
    void paintModeChords (juce::Graphics&, juce::Rectangle<int>);
    void paintM2 (juce::Graphics&, juce::Rectangle<int>);
    static void setupKnob (juce::Slider&);
};

class ContinuoAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ContinuoAudioProcessorEditor (ContinuoAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    ContinuoPanel& getPanel() { return panel; }
private:
    ContinuoPanel panel;
};
