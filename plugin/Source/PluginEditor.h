// 0.3.0 grows the panel downwards (Voice motion and Chance); nothing above it moved.
// The Continuo panel, in the gold "sections" look of Anamnesis 0.3.1 (approved 2026-11-29). Laid out at 740 x 596 units
// and scaled as a whole when the window is resized. Controls and their ids are unchanged; only the look changed.
//
// Drawing is split in two so the panel stays light to draw:
//   - the fixed artwork (frames, titles, labels, knob arcs, the fixed flow lines) is a child component drawn once into a
//     stored picture (again only when the window opens or is resized);
//   - 30 times a second only what has changed is redrawn: the live view, the mode's chord list with its flow line, the
//     knobs' value texts.

#pragma once

#include "PluginProcessor.h"
#include "Controls.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace CoUI
{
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
        static constexpr float tabsW = 116.0f, tabsH = 20.0f, keyY = 30.0f, keyH = 26.0f, keyStep = 15.5f, keyW = 14.0f,
                               captionY = 74.0f;
    private:
        juce::AudioProcessorValueTreeState& apvts;
        int slot = 0;
        int shown[3] { -1, -1, -1 };
        void current (int out[3]) const;
    };

    // A small text under a knob (the Chance values). It repaints itself only when its text changes.
    class ValueLabel final : public juce::Component
    {
    public:
        ValueLabel() { setInterceptsMouseClicks (false, false); }
        void setText (const juce::String& t) { if (t != txt) { txt = t; repaint(); } }
        void paint (juce::Graphics&) override;
    private:
        juce::String txt;
    };

    // The live chord: note in, chord name, keyboard strip with the four notes, note names.
    class LiveView final : public juce::Component
    {
    public:
        explicit LiveView (const ContinuoDisplay& d) : display (d) {}
        void paint (juce::Graphics&) override;
        bool refresh();
        // Room for the texts (panel units), also used by the check program.
        static constexpr float textRoom = 276.0f, chipTextRoom = 46.0f;
    private:
        const ContinuoDisplay& display;
        ContinuoDisplay::Snapshot snap { -1, -1, 0, 0, {}, {}, 0, 0, 0, 0 };
    };
}

class ContinuoPanel final : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = CoStyle::panelW, H = CoStyle::panelH;
    explicit ContinuoPanel (ContinuoAudioProcessor&);
    ~ContinuoPanel() override;
    void paintOverChildren (juce::Graphics&) override;

    CoUI::UserChords& getUserChords() { return userChords; }

    // For the check program: the fixed artwork layer, and the areas redrawn when something changes (panel units).
    juce::Component& getBackdrop() { return backdrop; }
    static juce::Array<juce::Rectangle<int>> liveAreas();

    // For the check program: every fixed text and frame, with the room each has (panel units).
    struct FixedText { const char* text; float x, y; bool knobLabel; float room; };
    struct Frame { float x, y, w, h; const char* title; bool centred; };
    static const std::vector<FixedText>& fixedTexts();
    static const std::vector<Frame>& frames();
    static juce::String headerRightText();
    // The closed menus (their items, and the width each menu is drawn at).
    struct MenuInfo { const char* name; const juce::ComboBox* box; };
    std::vector<MenuInfo> menus() const { return { { "Key", &keyBox }, { "Mode", &modeBox }, { "Quality", &qualityBox }, { "Scale", &scaleBox } }; }
    const juce::String& getStepsText() const { return stepsText; }
    const juce::String& getShiftText() const { return shiftText; }
    void refreshTexts() { updateTexts(); }

private:
    struct Backdrop : public juce::Component
    {
        explicit Backdrop (ContinuoPanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        ContinuoPanel& owner;
    };

    ContinuoAudioProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    CoLookAndFeel lnf;
    Backdrop backdrop { *this };

    juce::ComboBox keyBox, modeBox, qualityBox, scaleBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, modeAtt, qualityAtt, scaleAtt;
    std::vector<std::unique_ptr<CoSegments>> segments;
    std::vector<std::unique_ptr<CoKnob>> knobs;
    CoUI::UserChords userChords;
    CoUI::LiveView live;
    CoUI::ValueLabel chanceLabels[4];

    int litPc = -1, lastKey = -1, lastMode = -1, lastQuality = -1;
    juce::String stepsText, shiftText, chanceText[4];
    CoSegments* inversionSeg = nullptr;
    CoSegments* randomInvSeg = nullptr;

    void timerCallback() override;
    void updateTexts();
    void paintBackdrop (juce::Graphics&);
    CoSegments& segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r, CoSegments::Kind kind);
    CoKnob& knob (const char* id, int cx, int cy);
    void combo (juce::ComboBox&, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>&, const char* id, juce::Rectangle<int>);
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
