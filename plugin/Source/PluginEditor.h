// The Continuo panel. Layout follows the approved draft (2026-11-21): Key / Mode and the mode's chords on the left,
// the live chord in the middle, Chord / Quality / Inversion / Voicing on the right, Transpose at the bottom left and
// milestone 2's controls (Play mode, Scale, Voices, User chords) at the bottom right (dimmed in 0.1.0, live from 0.2.0).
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

    // The user chord editor: slot tabs 1-4 and a 12-key strip (the root plus up to three notes above it).
    // Clicking a key above the root switches that note on or off in the selected slot (CoParams::toggleUserNote).
    class UserChords final : public juce::Component
    {
    public:
        explicit UserChords (juce::AudioProcessorValueTreeState& a) : apvts (a) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void setSlot (int s) { slot = juce::jlimit (0, 3, s); repaint(); }
        int  getSlot() const { return slot; }
        bool clickKey (int semitones);   // what a click on that key does; false if nothing changed
        bool refresh();                  // true if the selected slot's notes changed since the last paint
        static constexpr int tabY = 0, keyY = 26, keyW = 11, keyStep = 13, keyH = 24, captionY = 54;
    private:
        juce::AudioProcessorValueTreeState& apvts;
        int slot = 0;
        int shown[3] { -1, -1, -1 };
        void current (int out[3]) const;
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
    CoUI::UserChords userChords;
    CoUI::LiveView live;

    int lastKey = -1, lastMode = -1, lastManual = -1, lastRootPc = -99, lastSteps = 99, lastShift = 99;
    int lastQuality = -1, lastPlayMode = -1;

public:
    CoUI::UserChords& getUserChords() { return userChords; }
private:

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
