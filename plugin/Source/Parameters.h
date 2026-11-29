// Every control of Continuo, as Logic sees it.
//
// IMPORTANT: these ids, their order, ranges and menu lists were fixed in the first build (0.1.0) and must never
// change. Saved projects and automation refer to them. Controls for milestone 2 are already here (they are stored,
// and shown dimmed on the panel) so nothing has to be added in between.
// If something must be added one day, add it at the END with ParameterID version 2.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <continuo/Engine.h>

namespace CoParams
{
    inline constexpr const char* key        = "key";
    inline constexpr const char* mode       = "mode";
    inline constexpr const char* chord      = "chord";        // Auto / Manual
    inline constexpr const char* quality    = "quality";
    inline constexpr const char* inversion  = "inversion";
    inline constexpr const char* voicing    = "voicing";
    inline constexpr const char* scaleSteps = "scaleSteps";
    inline constexpr const char* chordShift = "chordShift";
    // Milestone 2
    inline constexpr const char* playMode   = "playMode";     // Quantise / Perform
    inline constexpr const char* scale      = "scale";        // Off + 28 scales
    // 0.3.0 (added at the end of the list, ParameterID version 2)
    inline constexpr const char* voiceStep       = "voiceStep";        // Off, Up, Down, Up-Down, Random
    inline constexpr const char* voiceLeading    = "voiceLeading";     // Off, Smooth
    inline constexpr const char* randomInversion = "randomInversion";
    inline constexpr const char* randomVoicing   = "randomVoicing";
    extern const char* const chanceIds[4];                             // chanceR, chance3, chance5, chance7 (0..100 %)
    extern const juce::StringArray voiceStepNames;                     // Off, Up, Down, Up-Down, Random
    extern const char* const voiceIds[4];                     // voiceR, voice3, voice5, voice7
    extern const char* const userIds[continuo::kNumUser][3];  // user1a .. user4c: semitones above the root (0 = empty)

    extern const juce::StringArray inversionNames;            // Root, 1st, 2nd, 3rd
    extern const juce::StringArray voicingNames;              // Close, Drop 2, Drop 3, Spread

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // The current values, for the engine. With milestone2Live false (0.1.0) the milestone-2 controls were replaced by
    // their defaults; from 0.2.0 everything is live.
    continuo::Settings read (const juce::AudioProcessorValueTreeState& apvts, bool milestone2Live);

    // The user chord editor's rule: switch one note (1..11 semitones above the root) of a user chord on or off. The
    // chord keeps up to three notes, stored low to high in slots a, b, c, with empty slots (0) last. With three notes
    // already on, switching on another does nothing (returns false). Pure function: tested without the panel.
    bool toggleUserNote (int slots[3], int semitones);
}
