#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"

bool ContinuoDisplay::read (Snapshot& s) const
{
    const uint32_t a = seq.load (std::memory_order_acquire);
    if (a & 1u) return false;
    s.input = input.load(); s.root = root.load(); s.quality = quality.load(); s.count = count.load();
    for (int i = 0; i < 4; ++i) { s.pitch[i] = pitch[i].load(); s.voice[i] = voice[i].load(); }
    s.key = key.load(); s.mode = mode.load(); s.shift = shift.load(); s.held = held.load();
    return seq.load (std::memory_order_acquire) == a;
}

ContinuoAudioProcessor::ContinuoAudioProcessor()
    : AudioProcessor (BusesProperties()),   // a MIDI effect: no audio buses
      apvts (*this, nullptr, "Continuo", CoParams::createLayout())
{
}

bool ContinuoAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet().isDisabled() && layouts.getMainInputChannelSet().isDisabled();
}

// Logic may call these when it stops, resets or rebuilds the plugin. A MIDI effect cannot send MIDI from here, so
// the next block starts by switching off every note the plugin has sent.
void ContinuoAudioProcessor::prepareToPlay (double, int) { pendingAllOff = true; out.ensureSize (4096); }
void ContinuoAudioProcessor::releaseResources()          { pendingAllOff = true; }
void ContinuoAudioProcessor::reset()                     { pendingAllOff = true; }

void ContinuoAudioProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)          { process (m, b.getNumSamples(), false); }
void ContinuoAudioProcessor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer& m)         { process (m, b.getNumSamples(), false); }
void ContinuoAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m)  { process (m, b.getNumSamples(), true); }
void ContinuoAudioProcessor::processBlockBypassed (juce::AudioBuffer<double>& b, juce::MidiBuffer& m) { process (m, b.getNumSamples(), true); }

namespace
{
    struct BufferSink final : continuo::Sink
    {
        juce::MidiBuffer& buffer;
        int last;
        BufferSink (juce::MidiBuffer& b, int lastSample) : buffer (b), last (lastSample) {}
        void send (int offset, int status, int d1, int d2) override
        {
            buffer.addEvent (juce::MidiMessage (status, d1, d2), juce::jlimit (0, last, offset));
        }
    };
}

// The whole MIDI path. Every event keeps its sample position; nothing is delayed.
//   Note-on      -> the chord's notes (or, when bypassed, passed on unchanged)
//   Note-off     -> the note-offs recorded for that key; a key without a chord passes on unchanged
//   Poly AT      -> copied to the key's chord notes; otherwise passed on
//   All Notes Off / All Sound Off -> every note the plugin sent on that channel is switched off, then passed on
//   Everything else (controllers, pitch bend, channel pressure, program changes, ...) passes on unchanged, in order.
void ContinuoAudioProcessor::process (juce::MidiBuffer& midi, int numSamples, bool bypassed)
{
    out.clear();
    const int last = juce::jmax (0, numSamples - 1);
    BufferSink sink (out, last);

    if (pendingAllOff.exchange (false))
        engine.allOff (0, sink);

    // Transport stop: switch off everything at the start of the first stopped block.
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            const bool playing = pos->getIsPlaying();
            if (wasPlaying && ! playing) engine.allOff (0, sink);
            wasPlaying = playing;
        }

    const continuo::Settings s = CoParams::read (apvts, milestone2Live);
    bool held = false;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int at = juce::jlimit (0, last, meta.samplePosition);
        const int ch = m.getChannel() - 1;   // 0..15 (0 is never used for channel messages)

        if (m.isNoteOn())   // velocity 1..127 (JUCE counts velocity 0 as a note-off)
        {
            if (bypassed)
            {
                engine.forgetKey (ch, m.getNoteNumber());
                out.addEvent (m, at);
            }
            else
            {
                engine.noteOn (ch, m.getNoteNumber(), m.getVelocity(), at, s, sink);
                publish (continuo::buildChord (s, m.getNoteNumber()), s);
            }
            held = true;
        }
        else if (m.isNoteOff())
        {
            if (! engine.noteOff (ch, m.getNoteNumber(), m.getVelocity(), at, sink))
                out.addEvent (m, at);   // not one of ours: pass it on
            held = true;
        }
        else if (m.isAftertouch())
        {
            if (bypassed || ! engine.polyPressure (ch, m.getNoteNumber(), m.getAfterTouchValue(), at, sink))
                out.addEvent (m, at);
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            engine.allOffChannel (ch, at, sink);
            out.addEvent (m, at);
            held = true;
        }
        else
        {
            out.addEvent (m, at);
        }
    }
    midi.swapWith (out);
    if (held || display.held.load() != engine.heldKeyCount()) publishHeld();
}

void ContinuoAudioProcessor::publish (const continuo::Chord& c, const continuo::Settings& s)
{
    display.seq.fetch_add (1, std::memory_order_acq_rel);
    display.input = c.input; display.root = c.root; display.quality = c.quality; display.count = c.count;
    for (int i = 0; i < 4; ++i) { display.pitch[i] = i < c.count ? c.pitch[i] : -1; display.voice[i] = i < c.count ? c.voice[i] : 0; }
    display.key = s.key; display.mode = s.mode; display.shift = s.chordShift;
    display.seq.fetch_add (1, std::memory_order_acq_rel);
}

void ContinuoAudioProcessor::publishHeld() { display.held = engine.heldKeyCount(); }

void ContinuoAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("pluginVersion", JucePlugin_VersionString);
        copyXmlToBinary (*xml, destData);
    }
}

void ContinuoAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ContinuoAudioProcessor::createEditor() { return new ContinuoAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ContinuoAudioProcessor(); }
