// Continuo engine: the music theory (see Theory.h).

#include "continuo/Theory.h"

using std::size_t;

namespace continuo
{
    const char* const kModeNames[kNumModes] =
    {
        "Ionian", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Locrian",
        "Aeolian #7 (harmonic minor)", "Locrian #6", "Ionian #5", "Dorian #4", "Phrygian #3", "Lydian #2",
        "Ultralocrian (Super Locrian bb7)",
    };

    const char* const kQualityNames[kNumQualities] =
    {
        "Minor major 7th", "Diminished 7th", "Half diminished (m7b5)", "Minor 7th", "Dominant 7th", "Major 7th",
        "Augmented major 7th", "Augmented 7th", "User 1", "User 2", "User 3", "User 4",
    };

    const char* const kQualitySuffix[kNumQualities] =
    {
        "mMaj7", "dim7", "m7b5", "m7", "7", "maj7", "maj7#5", "7#5", " user 1", " user 2", " user 3", " user 4",
    };

    const char* const kKeyNames[12] =
    {
        "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B",
    };

    // The 28 scales: same names, order and notes as the other particledots plugins (COMPLICATOR's Scales.h).
    struct ScaleDef { const char* name; int notes[12]; int count; };
    static const ScaleDef kScaleDefs[kNumScales] =
    {
        { "Major (Ionian)",            { 0, 2, 4, 5, 7, 9, 11 },                7 },
        { "Dorian",                    { 0, 2, 3, 5, 7, 9, 10 },                7 },
        { "Phrygian",                  { 0, 1, 3, 5, 7, 8, 10 },                7 },
        { "Lydian",                    { 0, 2, 4, 6, 7, 9, 11 },                7 },
        { "Mixolydian",                { 0, 2, 4, 5, 7, 9, 10 },                7 },
        { "Aeolian (Natural Minor)",   { 0, 2, 3, 5, 7, 8, 10 },                7 },
        { "Locrian",                   { 0, 1, 3, 5, 6, 8, 10 },                7 },
        { "Harmonic Minor",            { 0, 2, 3, 5, 7, 8, 11 },                7 },
        { "Melodic Minor",             { 0, 2, 3, 5, 7, 9, 11 },                7 },
        { "Harmonic Major",            { 0, 2, 4, 5, 7, 8, 11 },                7 },
        { "Hungarian Minor",           { 0, 2, 3, 6, 7, 8, 11 },                7 },
        { "Phrygian Dominant",         { 0, 1, 4, 5, 7, 8, 10 },                7 },
        { "Double Harmonic (Byzantine)", { 0, 1, 4, 5, 7, 8, 11 },              7 },
        { "Neapolitan Minor",          { 0, 1, 3, 5, 7, 8, 11 },                7 },
        { "Neapolitan Major",          { 0, 1, 3, 5, 7, 9, 11 },                7 },
        { "Enigmatic",                 { 0, 1, 4, 6, 8, 10, 11 },               7 },
        { "Major Pentatonic",          { 0, 2, 4, 7, 9 },                       5 },
        { "Minor Pentatonic",          { 0, 3, 5, 7, 10 },                      5 },
        { "Blues",                     { 0, 3, 5, 6, 7, 10 },                   6 },
        { "Hirajoshi",                 { 0, 2, 3, 7, 8 },                       5 },
        { "In Sen",                    { 0, 1, 5, 7, 10 },                      5 },
        { "Kumoi",                     { 0, 2, 3, 7, 9 },                       5 },
        { "Iwato",                     { 0, 1, 5, 6, 10 },                      5 },
        { "Whole Tone",                { 0, 2, 4, 6, 8, 10 },                   6 },
        { "Octatonic (Whole-Half)",    { 0, 2, 3, 5, 6, 8, 9, 11 },             8 },
        { "Octatonic (Half-Whole)",    { 0, 1, 3, 4, 6, 7, 9, 10 },             8 },
        { "Prometheus",                { 0, 2, 4, 6, 9, 10 },                   6 },
        { "Chromatic",                 { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, 12 },
    };

    const char* const kScaleNames[kNumScales] =
    {
        kScaleDefs[0].name,  kScaleDefs[1].name,  kScaleDefs[2].name,  kScaleDefs[3].name,  kScaleDefs[4].name,
        kScaleDefs[5].name,  kScaleDefs[6].name,  kScaleDefs[7].name,  kScaleDefs[8].name,  kScaleDefs[9].name,
        kScaleDefs[10].name, kScaleDefs[11].name, kScaleDefs[12].name, kScaleDefs[13].name, kScaleDefs[14].name,
        kScaleDefs[15].name, kScaleDefs[16].name, kScaleDefs[17].name, kScaleDefs[18].name, kScaleDefs[19].name,
        kScaleDefs[20].name, kScaleDefs[21].name, kScaleDefs[22].name, kScaleDefs[23].name, kScaleDefs[24].name,
        kScaleDefs[25].name, kScaleDefs[26].name, kScaleDefs[27].name,
    };

    int scaleMask (int menuIndex)
    {
        if (menuIndex < 1 || menuIndex > kNumScales) return 0;
        int m = 0;
        const auto& s = kScaleDefs[menuIndex - 1];
        for (int i = 0; i < s.count; ++i) m |= 1 << s.notes[i];
        return m;
    }

    // ---------------------------------------------------------------------------------------------- modes

    // Parent scales: the major scale (T T S T T T S) and the harmonic minor scale (T S T T S 3S S).
    static constexpr int kMajor[7]         = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int kHarmonicMinor[7] = { 0, 2, 3, 5, 7, 8, 11 };

    std::array<int, 7> modeScale (int mode)
    {
        mode = clampInt (mode, 0, kNumModes - 1);
        const int* parent = mode < 7 ? kMajor : kHarmonicMinor;
        const int start = mode % 7;
        std::array<int, 7> s {};
        for (int i = 0; i < 7; ++i) s[(size_t) i] = mod12 (parent[(start + i) % 7] - parent[start]);
        return s;   // ascending, because a rotation of an ascending scale, re-based, stays ascending
    }

    int modeMask (int mode)
    {
        int m = 0;
        for (int pc : modeScale (mode)) m |= 1 << pc;
        return m;
    }

    static int qualityFromIntervals (int third, int fifth, int seventh)
    {
        for (int q = 0; q < kNumBuiltIn; ++q)
            if (kQualityIntervals[q][0] == third && kQualityIntervals[q][1] == fifth && kQualityIntervals[q][2] == seventh)
                return q;
        return -1;   // never happens for the 14 modes (checked by the engine test)
    }

    int diatonicQuality (int mode, int degree)
    {
        const auto s = modeScale (mode);
        degree = clampInt (degree, 0, 6);
        const int r = s[(size_t) degree];
        auto up = [&] (int steps) { return mod12 (s[(size_t) ((degree + steps) % 7)] - r); };
        return qualityFromIntervals (up (2), up (4), up (6));   // stack thirds: skip one scale note each time
    }

    static int degreeOf (int mode, int pc)
    {
        const auto s = modeScale (mode);
        for (int i = 0; i < 7; ++i)
            if (s[(size_t) i] == pc) return i;
        return -1;
    }

    static int popcount12 (int m)
    {
        int c = 0;
        for (int i = 0; i < 12; ++i) c += (m >> i) & 1;
        return c;
    }

    int borrowedFrom (int mode, int pitchClass)
    {
        mode = clampInt (mode, 0, kNumModes - 1);
        pitchClass = mod12 (pitchClass);
        if (degreeOf (mode, pitchClass) >= 0) return mode;
        const int home = modeMask (mode);
        int best = -1, bestDist = 99;
        for (int other = 0; other < kNumModes; ++other)
        {
            const int m = modeMask (other);
            if (((m >> pitchClass) & 1) == 0) continue;
            const int dist = popcount12 (m ^ home) / 2;   // notes that differ
            if (dist < bestDist) { bestDist = dist; best = other; }   // strict: on a tie the earlier mode stays
        }
        return best;   // every pitch class is in at least one mode, so never -1
    }

    int autoQuality (int mode, int pitchClass)
    {
        const int from = borrowedFrom (mode, pitchClass);
        return diatonicQuality (from, degreeOf (from, mod12 (pitchClass)));
    }

    // ---------------------------------------------------------------------------------------------- snapping

    static bool inMask (int note, int key, int mask) { return ((mask >> mod12 (note - key)) & 1) != 0; }

    int snapToMask (int note, int key, int mask)
    {
        if ((mask & 0xFFF) == 0) return note;
        for (int d = 0; d < 12; ++d)
        {
            if (inMask (note - d, key, mask)) return note - d;   // checked first: ties go down
            if (inMask (note + d, key, mask)) return note + d;
        }
        return note;
    }

    int stepInMask (int note, int key, int mask, int k)
    {
        if ((mask & 0xFFF) == 0 || k == 0) return note;
        const int dir = k > 0 ? 1 : -1;
        int left = k > 0 ? k : -k;
        int n = note;
        while (left > 0)
        {
            n += dir;
            if (inMask (n, key, mask)) --left;
        }
        return n;
    }

    // ---------------------------------------------------------------------------------------------- voicing

    static void sortByPitch (int tones[4], int voice[4], int count)
    {
        for (int i = 1; i < count; ++i)   // insertion sort: stable, so equal pitches keep their order
        {
            const int t = tones[i], v = voice[i];
            int j = i - 1;
            while (j >= 0 && tones[j] > t) { tones[j + 1] = tones[j]; voice[j + 1] = voice[j]; --j; }
            tones[j + 1] = t; voice[j + 1] = v;
        }
    }

    void invertAndVoice (int tones[4], int voice[4], int inversion, int voicing)
    {
        invertAndVoice (tones, voice, 4, inversion, voicing);
    }

    void invertAndVoice (int tones[4], int voice[4], int count, int inversion, int voicing)
    {
        count = clampInt (count, 1, 4);
        sortByPitch (tones, voice, count);
        inversion = clampInt (inversion, 0, 3);
        for (int i = 0; i < inversion; ++i)   // the lowest note moves up an octave, once per inversion
        {
            tones[0] += 12;
            sortByPitch (tones, voice, count);
        }
        // Counted from the top: [count-1] highest. "Drop 2" = the second note from the top.
        auto drop = [&] (int fromTop) { const int i = count - fromTop; if (i >= 0) tones[i] -= 12; };
        switch (clampInt (voicing, 0, 3))
        {
            case 1: drop (2); break;              // drop 2
            case 2: drop (3); break;              // drop 3
            case 3: drop (2); drop (4); break;    // spread = drop 2 and 4
            default: break;                       // close
        }
        sortByPitch (tones, voice, count);
    }

    // ---------------------------------------------------------------------------------------------- names

    static const char* const kNames[7][3] =   // [letter][accidental + 1]
    {
        { "Cb", "C", "C#" }, { "Db", "D", "D#" }, { "Eb", "E", "E#" }, { "Fb", "F", "F#" },
        { "Gb", "G", "G#" }, { "Ab", "A", "A#" }, { "Bb", "B", "B#" },
    };
    static constexpr int kLetterPc[7] = { 0, 2, 4, 5, 7, 9, 11 };

    static int accidentalFor (int pc, int letter)   // -6..5: how far pc is from the letter's natural note
    {
        return mod12 (pc - kLetterPc[letter] + 6) - 6;
    }

    static int letterOfNatural (int pc)   // the letter whose natural note is pc, or -1
    {
        for (int l = 0; l < 7; ++l) if (kLetterPc[l] == pc) return l;
        return -1;
    }

    Spelling spell (int key, int mode)
    {
        key = mod12 (key);
        const auto s = modeScale (mode);
        // Tonic letter candidates: the natural letter, or the letter below (sharp) and above (flat).
        int candidates[2], nc = 0;
        if (letterOfNatural (key) >= 0) candidates[nc++] = letterOfNatural (key);
        else { candidates[nc++] = letterOfNatural (mod12 (key - 1)); candidates[nc++] = letterOfNatural (mod12 (key + 1)); }   // sharp first
        int bestLetter = candidates[0], bestDoubles = 99, bestTotal = 99;
        for (int i = 0; i < nc; ++i)   // fewest double accidentals, then fewest accidentals; F# beats Gb on a tie
        {
            int doubles = 0, total = 0;
            for (int d = 0; d < 7; ++d)
            {
                const int a = accidentalFor (mod12 (key + s[(size_t) d]), (candidates[i] + d) % 7);
                doubles += (a > 1 || a < -1) ? 1 : 0;
                total += a < 0 ? -a : a;
            }
            if (doubles < bestDoubles || (doubles == bestDoubles && total < bestTotal))
            { bestDoubles = doubles; bestTotal = total; bestLetter = candidates[i]; }
        }
        Spelling sp {};
        static const char* const plainSharp[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* const plainFlat[12]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        // Notes outside the mode: by degree above the tonic (letter steps up, and the accidental wanted).
        static constexpr int degLetter[12] = { 0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6 };
        for (int iv = 0; iv < 12; ++iv)
        {
            const int pc = mod12 (key + iv);
            int letter = (bestLetter + degLetter[iv]) % 7;
            for (int d = 0; d < 7; ++d)
                if (s[(size_t) d] == iv) letter = (bestLetter + d) % 7;   // a note of the mode: its own letter
            const int a = accidentalFor (pc, letter);
            if (a >= -1 && a <= 1) sp.name[pc] = kNames[letter][a + 1];
            else                   sp.name[pc] = (a < 0 ? plainFlat : plainSharp)[pc];
        }
        return sp;
    }

    const char* degreeName (int pitchClass, bool lowerCase)
    {
        static const char* const up[12] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
        static const char* const lo[12] = { "i", "bii", "ii", "biii", "iii", "iv", "#iv", "v", "bvi", "vi", "bvii", "vii" };
        return (lowerCase ? lo : up)[mod12 (pitchClass)];
    }

    bool qualityIsMinor (int quality) { return quality >= 0 && quality <= 3; }
} // namespace continuo
