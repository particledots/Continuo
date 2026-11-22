// Continuo engine: the music theory.
//
// Everything here is built from music theory, not copied from anywhere: the two parent scales (major and harmonic
// minor), their 14 modes, the 8 seventh-chord qualities, stacking thirds to get each scale degree's chord, the
// "borrowed chord" rule for notes outside the mode, snapping to a scale, inversions and voicings.
// Plain C++17, no JUCE, no plugin code. Header + Theory.cpp.

#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace continuo
{
    constexpr int kNumModes     = 14;   // 7 modes of the major scale, then 7 modes of the harmonic minor scale
    constexpr int kNumQualities = 12;   // 8 seventh chords, then User 1..4
    constexpr int kNumBuiltIn   = 8;
    constexpr int kNumUser      = 4;

    // Menu names. The order is fixed from 0.1.0 (saved projects store the menu position).
    extern const char* const kModeNames[kNumModes];
    extern const char* const kQualityNames[kNumQualities];     // long names for the Quality menu
    extern const char* const kQualitySuffix[kNumQualities];    // short chord-symbol suffix: "maj7", "m7b5", ...
    extern const char* const kKeyNames[12];                    // "C", "C#/Db", ...

    // The 8 qualities as semitones above the root (3rd, 5th, 7th). Order = the hardware knob's order.
    // 0 mMaj7, 1 dim7, 2 m7b5, 3 m7, 4 7, 5 maj7, 6 maj7#5, 7 7#5.
    constexpr int kQualityIntervals[kNumBuiltIn][3] =
    {
        { 3, 7, 11 }, { 3, 6, 9 }, { 3, 6, 10 }, { 3, 7, 10 },
        { 4, 7, 10 }, { 4, 7, 11 }, { 4, 8, 11 }, { 4, 8, 10 },
    };

    // The 7 pitch classes of a mode, relative to its own tonic, ascending (first is always 0).
    std::array<int, 7> modeScale (int mode);
    // 12-bit mask of the mode's notes relative to its tonic (bit n = n semitones above the tonic).
    int modeMask (int mode);

    // The quality index (0..7) of the seventh chord built by stacking thirds on the given degree (0..6) of a mode.
    int diatonicQuality (int mode, int degree);

    // Quality (0..7) used in Auto for a pitch class (0..11 semitones above the key) in a mode. A note of the mode gets
    // its own stacked-thirds chord. A note outside the mode gets a borrowed chord: the chord that note has in the
    // nearest mode on the same key that contains it (fewest notes different; on a tie the earlier mode in the menu).
    int autoQuality (int mode, int pitchClass);
    // Which mode the chord of autoQuality() comes from (the mode itself for its own notes).
    int borrowedFrom (int mode, int pitchClass);

    // The 28 scales (same list and order as the other particledots plugins). Menu entry 0 is "Off".
    constexpr int kNumScales = 28;
    extern const char* const kScaleNames[kNumScales];
    int scaleMask (int menuIndex);   // 0 = Off -> 0; 1..28 -> 12-bit mask relative to the key

    // Nearest note at or around `note` whose pitch class (relative to `key`) is in `mask`. Ties go down.
    // An empty mask returns the note unchanged.
    int snapToMask (int note, int key, int mask);
    // The k-th note of the mask above (k > 0) or below (k < 0) `note`, counting only mask notes and never `note`
    // itself. k == 0 returns `note`. An empty mask returns `note`.
    int stepInMask (int note, int key, int mask, int k);

    // Inversion: 0 root, 1..3 = 1st..3rd. Voicing: 0 close, 1 drop 2, 2 drop 3, 3 spread (drop 2 and 4).
    // `tones` are four pitches in close root position, ascending; `voice` says which chord tone each is (0 R, 1 3rd,
    // 2 5th, 3 7th). Both arrays are rearranged in place, kept sorted from low to high.
    void invertAndVoice (int tones[4], int voice[4], int inversion, int voicing);
    // The same for a chord of `count` notes (1..4; a user chord with fewer than three notes picked). Each inversion
    // step still moves the lowest note up an octave. Drops count from the top: drop 2 needs at least 2 notes, drop 3
    // at least 3, the "4" of Spread at least 4; a drop that has no note to move is left out.
    void invertAndVoice (int tones[4], int voice[4], int count, int inversion, int voicing);

    // Note spelling for a key and mode. The mode's seven notes each get their own letter (so G harmonic minor has
    // F#, D Dorian #4 has G#); the tonic is spelled whichever way needs fewer accidentals (Db rather than C#; F# on a
    // tie). A spelling that would need a double sharp or flat uses the plain name instead (A, not Bbb). Notes outside
    // the mode follow the degree names: bII, bIII, #IV, bVI, bVII above the tonic.
    struct Spelling { const char* name[12]; };   // indexed by absolute pitch class 0..11 (C = 0)
    Spelling spell (int key, int mode);
    // Degree name for a pitch class above the key: "I", "bII", "II", "bIII", ..., upper or lower case.
    const char* degreeName (int pitchClass, bool lowerCase);
    bool qualityIsMinor (int quality);   // minor 3rd (for lower-case degree names)

    constexpr int clampInt (int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
    constexpr int mod12 (int v) { return ((v % 12) + 12) % 12; }
} // namespace continuo
