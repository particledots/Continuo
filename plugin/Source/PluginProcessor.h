// The Continuo plugin: an AU MIDI effect (type aumi) for Logic's MIDI FX slot. No audio.
// The wrapper hands the engine the notes and the control values; the engine hands notes back.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <continuo/Engine.h>
#include <atomic>

// What the panel shows: the last chord played (written by the audio thread, read by the panel).
struct ContinuoDisplay
{
    std::atomic<uint32_t> seq { 0 };   // odd while being written
    std::atomic<int> input { -1 }, root { -1 }, quality { 0 }, count { 0 };
    std::atomic<int> pitch[4] {}, voice[4] {};
    std::atomic<int> key { 0 }, mode { 0 }, shift { 0 };
    std::atomic<int> held { 0 };       // keys currently held (0 = the panel dims the chord)

    struct Snapshot { int input, root, quality, count, pitch[4], voice[4], key, mode, shift, held; };
    bool read (Snapshot& s) const;     // false if it was being written (try again next frame)
};

class ContinuoAudioProcessor final : public juce::AudioProcessor
{
public:
    ContinuoAudioProcessor();
    ~ContinuoAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Continuo"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getValueTreeState() { return apvts; }
    const ContinuoDisplay& getDisplay() const { return display; }

    // Milestone 2's controls (Play mode, Scale, Voices) are live from 0.2.0 (stored but unused in 0.1.0).
    static constexpr bool milestone2Live = true;

private:
    juce::AudioProcessorValueTreeState apvts;
    continuo::NoteEngine engine;     // used by the audio thread only
    juce::MidiBuffer out;
    std::atomic<bool> pendingAllOff { false };
    bool wasPlaying = false;
    ContinuoDisplay display;

    void process (juce::MidiBuffer& midi, int numSamples, bool bypassed);
    void publish (const continuo::Chord& c, const continuo::Settings& s);
    void publishHeld();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ContinuoAudioProcessor)
};
