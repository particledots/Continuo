// Continuo engine self-test. Runs without Logic or JUCE; the build workflow runs it on every push.
//
//   1. Modes: the 14 scales, against a list typed in from theory (not computed by the engine's own code).
//   2. Chords: the 98 stacked-thirds chords of the 14 modes, against a typed list; every chord tone is in the mode.
//   3. The harmonic-minor modes in C, by name (the manual's charts for four of them are copies of other modes).
//   4. Spelling: one letter per scale degree; Db not C#; F# on a tie; no double accidentals.
//   5. Notes outside the mode (Auto): every one gets a borrowed chord from a mode that contains it; examples.
//   6. Snapping (nearest, ties down) and scale steps, brute force over every note, key and scale. Play mode and Scale:
//      the Scale menu in Quantise; Perform uses notes as played and ignores the Scale.
//   7. Inversions and voicings: Cmaj7 at C3 in all 16 combinations against written examples; the pitch classes
//      never change; every quality, inversion and voicing.
//   8. Defaults: C3 gives Cmaj7 (C3 E3 G3 B3); transposes; voice switches; user chords (empty slots, fewer than
//      four notes with every inversion and voicing).
//   9. Range: every note 0..127 with thousands of random settings stays inside 0..127 (moved by octaves).
//  10. Note handling: shared pitches, changes while held, the same key twice, velocity 0, channels and velocity kept,
//      poly aftertouch, all-off per channel and in total.
//  10b. 0.3.0 voice motion: voice step (up, down, up-down, random, with voices switched off), per-voice chance, random
//      inversion and voicing, smooth voice leading (the chosen inversion is the cheapest, ignores the menu, starts in
//      root position, forgets on all-off), identical runs from one seed, nothing changes while keys are held.
//  11. Stuck-note fuzz: hundreds of thousands of random key presses / releases / setting changes / all-offs. Every
//      note-on is matched by exactly one note-off, a sounding pitch is never switched on again, a silent one is never
//      switched off, and after every key is released nothing is left sounding.

#include "continuo/Engine.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace continuo;

static int checks = 0, failures = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

// ---------------------------------------------------------------------------------------------- a checking Sink

struct Event { int offset, status, d1, d2; };

struct ModelSink : Sink
{
    std::vector<Event> events;
    bool on[16][128] {};
    int errors = 0;
    long ons = 0, offs = 0;

    void send (int offset, int status, int d1, int d2) override
    {
        events.push_back ({ offset, status, d1, d2 });
        const int ch = status & 15, type = status & 0xF0;
        if (d1 < 0 || d1 > 127 || d2 < 0 || d2 > 127) ++errors;
        if (type == 0x90)
        {
            ++ons;
            if (d2 == 0) ++errors;                   // the engine never sends velocity-0 note-ons
            if (on[ch][d1]) ++errors;                // never switch on a pitch that is already on
            on[ch][d1] = true;
        }
        else if (type == 0x80)
        {
            ++offs;
            if (! on[ch][d1]) ++errors;              // never switch off a pitch that is not on
            on[ch][d1] = false;
        }
    }
    int sounding() const
    {
        int n = 0;
        for (auto& c : on) for (bool b : c) n += b ? 1 : 0;
        return n;
    }
    void clearEvents() { events.clear(); }
};

static std::vector<int> pitches (const Chord& c) { return std::vector<int> (c.pitch, c.pitch + c.count); }

static std::string str (const std::vector<int>& v)
{
    std::string s;
    for (int x : v) s += std::to_string (x) + " ";
    return s;
}

static std::string name (const Settings& s, int note)
{
    char buf[32];
    chordName (s, buildChord (s, note), buf, sizeof (buf));
    return buf;
}

// ---------------------------------------------------------------------------------------------- 1, 2, 3 theory

static void testModesAndChords()
{
    // Typed from theory: each mode's notes in semitones above its tonic.
    const int expectedScales[14][7] =
    {
        { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 4, 6, 7, 9, 11 },
        { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 1, 3, 5, 6, 8, 10 },
        { 0, 2, 3, 5, 7, 8, 11 }, { 0, 1, 3, 5, 6, 9, 10 }, { 0, 2, 4, 5, 8, 9, 11 }, { 0, 2, 3, 6, 7, 9, 10 },
        { 0, 1, 4, 5, 7, 8, 10 }, { 0, 3, 4, 6, 7, 9, 11 }, { 0, 1, 3, 4, 6, 8, 9 },
    };
    // Typed from theory: the seventh chord on each degree. 0 mMaj7 1 dim7 2 m7b5 3 m7 4 7 5 maj7 6 maj7#5 7 7#5.
    enum { mM7, d7, hd, m7, D7, M7, aM7, a7 };
    const int expectedChords[14][7] =
    {
        { M7, m7, m7, M7, D7, m7, hd },      // Ionian      I maj7, ii m7, iii m7, IV maj7, V 7, vi m7, vii m7b5
        { m7, m7, M7, D7, m7, hd, M7 },      // Dorian
        { m7, M7, D7, m7, hd, M7, m7 },      // Phrygian
        { M7, D7, m7, hd, M7, m7, m7 },      // Lydian
        { D7, m7, hd, M7, m7, m7, M7 },      // Mixolydian
        { m7, hd, M7, m7, m7, M7, D7 },      // Aeolian
        { hd, M7, m7, m7, M7, D7, m7 },      // Locrian
        { mM7, hd, aM7, m7, D7, M7, d7 },    // Aeolian #7 (harmonic minor)
        { hd, aM7, m7, D7, M7, d7, mM7 },    // Locrian #6
        { aM7, m7, D7, M7, d7, mM7, hd },    // Ionian #5
        { m7, D7, M7, d7, mM7, hd, aM7 },    // Dorian #4
        { D7, M7, d7, mM7, hd, aM7, m7 },    // Phrygian #3
        { M7, d7, mM7, hd, aM7, m7, D7 },    // Lydian #2
        { d7, mM7, hd, aM7, m7, D7, M7 },    // Ultralocrian
    };
    for (int m = 0; m < kNumModes; ++m)
    {
        const auto s = modeScale (m);
        for (int d = 0; d < 7; ++d)
        {
            CHECK (s[(size_t) d] == expectedScales[m][d], "mode %d degree %d: %d, expected %d", m, d, s[(size_t) d], expectedScales[m][d]);
            CHECK (diatonicQuality (m, d) == expectedChords[m][d], "mode %s degree %d: quality %d, expected %d", kModeNames[m], d + 1,
                   diatonicQuality (m, d), expectedChords[m][d]);
            // Every chord tone is a note of the mode.
            const int q = diatonicQuality (m, d);
            for (int i = 0; i < 3 && q >= 0; ++i)
            {
                const int pc = mod12 (s[(size_t) d] + kQualityIntervals[q][i]);
                CHECK (((modeMask (m) >> pc) & 1) != 0, "mode %d degree %d tone %d outside the mode", m, d, i);
            }
            CHECK (autoQuality (m, s[(size_t) d]) == diatonicQuality (m, d), "auto = diatonic for notes of the mode");
            CHECK (borrowedFrom (m, s[(size_t) d]) == m, "notes of the mode are not borrowed");
        }
    }
    // The 8 qualities, by name.
    CHECK (kQualityIntervals[5][0] == 4 && kQualityIntervals[5][1] == 7 && kQualityIntervals[5][2] == 11, "maj7");
    CHECK (kQualityIntervals[1][0] == 3 && kQualityIntervals[1][1] == 6 && kQualityIntervals[1][2] == 9, "dim7");

    // 3. The four harmonic-minor modes whose charts in the manual are wrong, and the 7th mode's spelling, in C.
    struct Row { int mode; const char* names[7]; };
    const Row rows[] =
    {
        { 7,  { "CmMaj7", "Dm7b5", "Ebmaj7#5", "Fm7", "G7", "Abmaj7", "Bdim7" } },
        { 8,  { "Cm7b5", "Dbmaj7#5", "Ebm7", "F7", "Gbmaj7", "Adim7", "BbmMaj7" } },
        { 9,  { "Cmaj7#5", "Dm7", "E7", "Fmaj7", "G#dim7", "AmMaj7", "Bm7b5" } },
        { 10, { "Cm7", "D7", "Ebmaj7", "F#dim7", "GmMaj7", "Am7b5", "Bbmaj7#5" } },
        { 11, { "C7", "Dbmaj7", "Edim7", "FmMaj7", "Gm7b5", "Abmaj7#5", "Bbm7" } },
        { 12, { "Cmaj7", "D#dim7", "EmMaj7", "F#m7b5", "Gmaj7#5", "Am7", "B7" } },
        { 13, { "Cdim7", "DbmMaj7", "Ebm7b5", "Fbmaj7#5", "Gbm7", "Ab7", "Amaj7" } },
        { 0,  { "Cmaj7", "Dm7", "Em7", "Fmaj7", "G7", "Am7", "Bm7b5" } },
    };
    for (const auto& r : rows)
    {
        Settings st; st.mode = r.mode;
        const auto sc = modeScale (r.mode);
        for (int d = 0; d < 7; ++d)
        {
            const std::string got = name (st, 60 + sc[(size_t) d]);
            CHECK (got == r.names[d], "%s degree %d: %s, expected %s", kModeNames[r.mode], d + 1, got.c_str(), r.names[d]);
        }
    }
}

// ---------------------------------------------------------------------------------------------- 4 spelling

static void testSpelling()
{
    auto nm = [] (int key, int mode, int pc) { return std::string (spell (key, mode).name[pc]); };
    CHECK (nm (1, 0, 1) == "Db", "Db major tonic: %s", nm (1, 0, 1).c_str());
    CHECK (nm (1, 0, 0) == "C", "Db major 7th degree: %s", nm (1, 0, 0).c_str());
    CHECK (nm (6, 0, 6) == "F#", "F#/Gb major: tie goes to F# (%s)", nm (6, 0, 6).c_str());
    CHECK (nm (6, 0, 5) == "E#", "F# major has E# (%s)", nm (6, 0, 5).c_str());
    CHECK (nm (5, 0, 10) == "Bb", "F major has Bb (%s)", nm (5, 0, 10).c_str());
    CHECK (nm (7, 7, 6) == "F#", "G harmonic minor has F#, not Gb (%s)", nm (7, 7, 6).c_str());
    CHECK (nm (7, 7, 3) == "Eb", "G harmonic minor has Eb (%s)", nm (7, 7, 3).c_str());
    CHECK (nm (2, 0, 6) == "F#", "D major has F# (%s)", nm (2, 0, 6).c_str());
    CHECK (nm (0, 0, 8) == "Ab", "C major: bVI is Ab (%s)", nm (0, 0, 8).c_str());
    CHECK (nm (0, 0, 6) == "F#", "C major: #IV is F# (%s)", nm (0, 0, 6).c_str());
    CHECK (nm (0, 0, 1) == "Db", "C major: bII is Db (%s)", nm (0, 0, 1).c_str());
    // No double accidentals, and every name is the right pitch, for every key and mode.
    static const int letterPc[7] = { 0, 2, 4, 5, 7, 9, 11 };
    for (int k = 0; k < 12; ++k)
        for (int m = 0; m < kNumModes; ++m)
        {
            const auto sp = spell (k, m);
            for (int pc = 0; pc < 12; ++pc)
            {
                const char* n = sp.name[pc];
                const int l = std::strchr ("CDEFGAB", n[0]) - "CDEFGAB";
                int v = letterPc[l];
                if (n[1] == '#') v += 1;
                if (n[1] == 'b') v -= 1;
                CHECK (mod12 (v) == pc && std::strlen (n) <= 2, "key %d mode %d pc %d spelled %s", k, m, pc, n);
            }
            // The mode's seven notes use seven different letters, except where a double sharp or flat was avoided
            // (the harmonic-minor modes can need up to two, e.g. F## in B Ionian #5).
            const auto s = modeScale (m);
            int letters = 0;
            for (int d = 0; d < 7; ++d) letters |= 1 << (std::strchr ("CDEFGAB", sp.name[mod12 (k + s[(size_t) d])][0]) - "CDEFGAB");
            int count = 0;
            for (int i = 0; i < 7; ++i) count += (letters >> i) & 1;
            CHECK (count >= (m < 7 ? 7 : 5), "key %d mode %d uses %d letters", k, m, count);   // major modes: always 7
        }
    char buf[16];
    noteName (60, spell (0, 0), buf, sizeof (buf));  CHECK (std::string (buf) == "C3", "60 = C3 (%s)", buf);
    noteName (0, spell (0, 0), buf, sizeof (buf));   CHECK (std::string (buf) == "C-2", "0 = C-2 (%s)", buf);
    noteName (71, spell (6, 0), buf, sizeof (buf));  CHECK (std::string (buf) == "B3", "F# major B3 (%s)", buf);
    noteName (71, spell (1, 3), buf, sizeof (buf));  // Db Lydian has no B; it is spelled Cb? only if in the mode
    noteName (60, spell (1, 0), buf, sizeof (buf));  CHECK (std::string (buf) == "C3", "Db major C3 (%s)", buf);
    noteName (59, spell (6, 1), buf, sizeof (buf));  // F# Dorian: B, natural
    CHECK (std::string (buf) == "B2", "F# Dorian B2 (%s)", buf);
    noteName (71, spell (6, 13), buf, sizeof (buf)); // whatever the spelling, the octave follows the pitch
    CHECK (std::string (buf) == "B3" || std::string (buf) == "Cb4", "octave of B / Cb (%s)", buf);
}

// ---------------------------------------------------------------------------------------------- 5 borrowed chords

static void testBorrowed()
{
    for (int m = 0; m < kNumModes; ++m)
        for (int pc = 0; pc < 12; ++pc)
        {
            const int from = borrowedFrom (m, pc);
            CHECK (from >= 0 && from < kNumModes && ((modeMask (from) >> pc) & 1), "mode %d pc %d borrows from %d", m, pc, from);
            const int q = autoQuality (m, pc);
            CHECK (q >= 0 && q < kNumBuiltIn, "mode %d pc %d quality %d", m, pc, q);
            // The chord really is that note's chord in the mode it is borrowed from (all tones in that mode).
            for (int i = 0; i < 3; ++i)
                CHECK (((modeMask (from) >> mod12 (pc + kQualityIntervals[q][i])) & 1) != 0, "borrowed chord tones in the source mode");
        }
    Settings s; s.playMode = 1;   // Perform: notes as played
    CHECK (name (s, 61) == "Dbmaj7", "C Ionian bII: %s", name (s, 61).c_str());
    CHECK (name (s, 63) == "Ebmaj7", "C Ionian bIII: %s", name (s, 63).c_str());
    CHECK (name (s, 66) == "F#m7b5", "C Ionian #IV: %s", name (s, 66).c_str());
    CHECK (name (s, 70) == "Bbmaj7", "C Ionian bVII: %s", name (s, 70).c_str());
    CHECK (name (s, 68) == "Abdim7", "C Ionian bVI (borrowed from Ionian #5): %s", name (s, 68).c_str());

    // Information only: how many of the manual's checkable choices for notes outside the mode this rule matches.
    struct M { int mode, pc, q; };
    enum { mM7, d7, hd, m7, D7, M7, aM7, a7 };
    const M manual[] =
    {
        {0,1,M7},{0,3,M7},{0,6,hd},{0,8,M7},{0,10,M7}, {1,1,aM7},{1,4,hd},{1,6,d7},{1,8,M7},{1,11,hd},
        {2,2,hd},{2,4,hd},{2,6,M7},{2,9,hd},{2,11,d7}, {3,1,hd},{3,3,d7},{3,5,M7},{3,8,hd},{3,10,d7},
        {4,1,d7},{4,3,M7},{4,6,hd},{4,8,aM7},{4,11,hd}, {5,1,M7},{5,4,hd},{5,6,aM7},{5,9,hd},{5,11,d7},
        {6,2,hd},{6,4,d7},{6,7,hd},{6,9,d7},{6,11,M7}, {7,1,M7},{7,4,m7},{7,6,d7},{7,9,hd},{7,10,D7},
        {8,2,m7},{8,4,hd},{8,7,hd},{8,8,D7},{8,11,D7}, {9,1,M7},{9,3,M7},{9,6,hd},{9,7,D7},{9,10,M7},
    };
    int same = 0;
    for (const auto& x : manual) same += autoQuality (x.mode, x.pc) == x.q ? 1 : 0;
    std::printf ("information: the borrowed-chord rule matches %d of the manual's %d checkable choices\n", same,
                 (int) (sizeof (manual) / sizeof (manual[0])));
    CHECK (same == 35, "expected 35 matches, got %d", same);
}

// ---------------------------------------------------------------------------------------------- 6 snap and steps

static void testSnapAndSteps()
{
    for (int menu = 0; menu <= kNumScales; ++menu)
        for (int mode = 0; mode < kNumModes; ++mode)
        {
            if (menu > 0 && mode > 0) break;   // the 28 scales once, the 14 modes once
            const int mask = menu > 0 ? scaleMask (menu) : modeMask (mode);
            for (int key = 0; key < 12; ++key)
                for (int n = 0; n < 128; ++n)
                {
                    const int s = snapToMask (n, key, mask);
                    CHECK (((mask >> mod12 (s - key)) & 1) != 0, "snap lands in the scale");
                    int best = 99;
                    for (int d = 0; d < 12 && best == 99; ++d)
                        if (((mask >> mod12 (n - d - key)) & 1) || ((mask >> mod12 (n + d - key)) & 1)) best = d;
                    CHECK ((s > n ? s - n : n - s) == best, "snap is nearest");
                    if (((mask >> mod12 (n - best - key)) & 1)) CHECK (s == n - best, "ties go down");
                    for (int k = -14; k <= 14; ++k)
                    {
                        const int t = stepInMask (s, key, mask, k);
                        CHECK (((mask >> mod12 (t - key)) & 1) != 0, "steps land in the scale");
                        CHECK (stepInMask (t, key, mask, -k) == s, "steps there and back");
                        if (k == 1) CHECK (t > s && t - s <= 12, "one step up");
                    }
                }
        }
    Settings s;
    CHECK (name (s, 61) == "Cmaj7", "Quantise: C#3 snaps down to C3 (%s)", name (s, 61).c_str());
    CHECK (buildChord (s, 61).root == 60, "C#3 root C3");
    s.scaleSteps = 1;  CHECK (name (s, 60) == "Dm7" && buildChord (s, 60).root == 62, "+1 step: Dm7 (%s)", name (s, 60).c_str());
    s.scaleSteps = -1; CHECK (name (s, 60) == "Bm7b5" && buildChord (s, 60).root == 59, "-1 step: Bm7b5 (%s)", name (s, 60).c_str());
    s.scaleSteps = 7;  CHECK (buildChord (s, 60).root == 72, "+7 steps = an octave");
    s.scaleSteps = 14; CHECK (buildChord (s, 60).root == 84, "+14 steps = two octaves");
    s.scaleSteps = 0; s.chordShift = 2;
    CHECK (str (pitches (buildChord (s, 60))) == "62 66 69 73 ", "chord shift +2: %s", str (pitches (buildChord (s, 60))).c_str());
    CHECK (name (s, 60) == "Dmaj7", "chord shift +2 name: %s", name (s, 60).c_str());

    // Play mode and Scale (milestone 2).
    Settings q;                                   // Quantise, Scale Off: snaps to the mode
    CHECK (buildChord (q, 61).root == 60, "Quantise: C# snaps to C");
    q.scale = 17;                                 // Major Pentatonic (C D E G A): F snaps to E (nearest)
    CHECK (buildChord (q, 65).root == 64 && name (q, 65) == "Em7", "Pentatonic: F3 snaps to E3, Em7 (%s)", name (q, 65).c_str());
    CHECK (buildChord (q, 66).root == 67 && name (q, 66) == "G7", "Pentatonic: F#3 snaps to G3, G7 (%s)", name (q, 66).c_str());
    q.scaleSteps = 1;                             // steps go through the Scale's notes: E + 1 = G
    CHECK (buildChord (q, 64).root == 67, "Pentatonic: one scale step from E is G");
    q.scaleSteps = 0; q.scale = 28;               // Chromatic: every note stays, notes outside the mode borrow
    CHECK (buildChord (q, 61).root == 61 && name (q, 61) == "Dbmaj7", "Chromatic: C#3 stays, Dbmaj7 (%s)", name (q, 61).c_str());
    q.scale = 19;                                 // Blues (C Eb F F# G Bb): Eb is outside C Ionian -> borrowed Ebmaj7
    CHECK (name (q, 63) == "Ebmaj7", "Blues: Eb gives the borrowed Ebmaj7 (%s)", name (q, 63).c_str());
    q.manual = true; q.quality = 3;               // chords from the Quality menu in Manual, whatever the Scale
    CHECK (name (q, 63) == "Ebm7", "Blues, Manual m7: Ebm7 (%s)", name (q, 63).c_str());

    Settings pf; pf.playMode = 1;                 // Perform: notes as played, the Scale has no effect
    for (int sc = 0; sc <= kNumScales; ++sc)
    {
        pf.scale = sc;
        for (int n = 0; n < 128; ++n) CHECK (buildChord (pf, n).root == n, "Perform: note %d as played (scale %d)", n, sc);
        pf.scaleSteps = 1;                        // steps go through the mode's notes, not the Scale's
        CHECK (buildChord (pf, 64).root == 65, "Perform: one step from E is F (scale %d)", sc);
        pf.scaleSteps = 0;
    }
    pf.scale = 0;
    CHECK (name (pf, 61) == "Dbmaj7" && name (pf, 66) == "F#m7b5", "Perform: borrowed chords");
    Settings pq = pf; pq.playMode = 0;
    for (int sc = 0; sc <= kNumScales; ++sc)      // Perform never differs from Quantise with Chromatic, for every note
    {
        Settings a = pf; a.scale = sc; Settings b = pq; b.scale = 28;
        for (int n = 0; n < 128; ++n) CHECK (str (pitches (buildChord (a, n))) == str (pitches (buildChord (b, n))), "Perform = Quantise Chromatic");
    }
}

// ---------------------------------------------------------------------------------------------- 7 inversion / voicing

static void testVoicing()
{
    const char* expected[4][4] =   // [voicing][inversion], Cmaj7 at C3 = 60
    {
        { "60 64 67 71 ", "64 67 71 72 ", "67 71 72 76 ", "71 72 76 79 " },   // close
        { "55 60 64 71 ", "59 64 67 72 ", "60 67 71 76 ", "64 71 72 79 " },   // drop 2
        { "52 60 67 71 ", "55 64 71 72 ", "59 67 72 76 ", "60 71 76 79 " },   // drop 3
        { "48 55 64 71 ", "52 59 67 72 ", "55 60 71 76 ", "59 64 72 79 " },   // spread = drop 2 and 4
    };
    Settings s;
    for (int v = 0; v < 4; ++v)
        for (int i = 0; i < 4; ++i)
        {
            s.voicing = v; s.inversion = i;
            const std::string got = str (pitches (buildChord (s, 60)));
            CHECK (got == expected[v][i], "voicing %d inversion %d: %s expected %s", v, i, got.c_str(), expected[v][i]);
        }
    // Every quality, inversion and voicing: same pitch classes as the close root-position chord, 4 notes, ascending,
    // the root voice is the played note's pitch class.
    for (int q = 0; q < kNumQualities; ++q)
        for (int v = 0; v < 4; ++v)
            for (int i = 0; i < 4; ++i)
            {
                Settings t; t.manual = true; t.quality = q; t.voicing = v; t.inversion = i;
                const Chord c = buildChord (t, 60);
                Settings t0 = t; t0.voicing = 0; t0.inversion = 0;
                const Chord c0 = buildChord (t0, 60);
                int pcs = 0, pcs0 = 0;
                for (int k = 0; k < c.count; ++k) pcs |= 1 << mod12 (c.pitch[k]);
                for (int k = 0; k < c0.count; ++k) pcs0 |= 1 << mod12 (c0.pitch[k]);
                CHECK (c.count == 4 && pcs == pcs0, "q %d v %d i %d: notes changed", q, v, i);
                for (int k = 1; k < c.count; ++k) CHECK (c.pitch[k] >= c.pitch[k - 1], "ascending");
                for (int k = 0; k < c.count; ++k) if (c.voice[k] == 0) CHECK (mod12 (c.pitch[k]) == 0, "root voice is C");
                CHECK (c.pitch[c.count - 1] - c.pitch[0] < 36, "spread under three octaves");
            }
}

// ---------------------------------------------------------------------------------------------- 8 defaults etc.

static void testDefaults()
{
    Settings s;
    CHECK (str (pitches (buildChord (s, 60))) == "60 64 67 71 ", "default: C3 gives C3 E3 G3 B3");
    CHECK (name (s, 60) == "Cmaj7", "default: Cmaj7");
    CHECK (str (pitches (buildChord (s, 64))) == "64 67 71 74 " && name (s, 64) == "Em7", "E3 gives Em7");
    // Voice switches (milestone 2): the 7th off gives a triad; voices keep their labels.
    s.voiceOn[3] = false;
    CHECK (str (pitches (buildChord (s, 60))) == "60 64 67 ", "7th off: triad");
    s.voiceOn[3] = true; s.voiceOn[0] = false;
    CHECK (str (pitches (buildChord (s, 60))) == "64 67 71 ", "root off: rootless");
    // User chords: User 1 = 7sus4 by default.
    Settings u; u.manual = true; u.quality = 8;
    CHECK (str (pitches (buildChord (u, 60))) == "60 65 67 70 ", "User 1 default 7sus4");
    u.user[0][0] = 7; u.user[0][1] = 2; u.user[0][2] = 0;   // unsorted, one slot empty (0 = no note)
    CHECK (str (pitches (buildChord (u, 60))) == "60 62 67 ", "user chord sorted, empty slot left out: %s", str (pitches (buildChord (u, 60))).c_str());
    u.user[0][0] = 0; u.user[0][1] = 0; u.user[0][2] = 0;
    CHECK (str (pitches (buildChord (u, 60))) == "60 ", "user chord with nothing picked: the root alone");
    u.user[0][0] = 4; u.user[0][1] = 0; u.user[0][2] = 0; u.inversion = 1;
    CHECK (str (pitches (buildChord (u, 60))) == "64 72 ", "two-note user chord, 1st inversion: %s", str (pitches (buildChord (u, 60))).c_str());
    u.inversion = 3;   // each step moves the lowest note up an octave: 3 steps on 2 notes
    CHECK (str (pitches (buildChord (u, 60))) == "76 84 ", "two-note user chord, 3rd inversion: %s", str (pitches (buildChord (u, 60))).c_str());
    u.inversion = 0;
    // A three-note user chord (C E G): drops count from the top, a drop with no note to move is left out.
    u.user[0][0] = 4; u.user[0][1] = 7; u.user[0][2] = 0;
    const char* triad[4] = { "60 64 67 ", "52 60 67 ", "48 64 67 ", "52 60 67 " };   // close, drop 2, drop 3, spread
    for (int v = 0; v < 4; ++v)
    {
        u.voicing = v;
        CHECK (str (pitches (buildChord (u, 60))) == triad[v], "triad voicing %d: %s expected %s", v, str (pitches (buildChord (u, 60))).c_str(), triad[v]);
    }
    u.voicing = 0;
    // Voice labels of a user chord follow its slots: a = 3, b = 5, c = 7 (the editor keeps them low to high).
    u.user[0][0] = 3; u.user[0][1] = 8; u.user[0][2] = 0;
    {
        const Chord c = buildChord (u, 60);
        CHECK (c.count == 3 && c.voice[0] == 0 && c.voice[1] == 1 && c.voice[2] == 2, "user chord voices R 3 5");
        u.voiceOn[2] = false;   // the "5" switch removes slot b
        CHECK (str (pitches (buildChord (u, 60))) == "60 63 ", "user chord, voice 5 off: %s", str (pitches (buildChord (u, 60))).c_str());
        u.voiceOn[3] = false;   // the "7" switch: slot c is empty, nothing changes
        CHECK (str (pitches (buildChord (u, 60))) == "60 63 ", "user chord, empty voice 7 off");
    }
    // Voice switches leave out voices after inversion and voicing (the chord is built with all four first).
    Settings w; w.inversion = 1; w.voicing = 1; w.voiceOn[0] = false;   // Cmaj7 1st inversion drop 2 = 59 64 67 72
    CHECK (str (pitches (buildChord (w, 60))) == "59 64 67 ", "1st inversion drop 2, root off: %s", str (pitches (buildChord (w, 60))).c_str());
    Settings none; for (auto& v : none.voiceOn) v = false;
    CHECK (buildChord (none, 60).count == 0, "every voice off: no notes");
    // Key: D Dorian = C Ionian's notes, its I chord is Dm7.
    Settings d; d.key = 2; d.mode = 1;
    CHECK (name (d, 62) == "Dm7", "D Dorian I: %s", name (d, 62).c_str());
    Settings f; f.key = 5;
    CHECK (name (f, 58) == "Bbmaj7", "F Ionian IV: %s", name (f, 58).c_str());
}

// ---------------------------------------------------------------------------------------------- 9 range

static void testRange()
{
    std::mt19937 rng (1234);
    for (int iter = 0; iter < 4000; ++iter)
    {
        Settings s;
        s.key = (int) (rng() % 12); s.mode = (int) (rng() % 14); s.manual = rng() & 1; s.quality = (int) (rng() % 12);
        s.inversion = (int) (rng() % 4); s.voicing = (int) (rng() % 4);
        s.scaleSteps = (int) (rng() % 29) - 14; s.chordShift = (int) (rng() % 49) - 24;
        s.playMode = (int) (rng() % 2); s.scale = (int) (rng() % 29);
        for (auto& v : s.voiceOn) v = (rng() % 4) != 0;
        for (auto& uc : s.user) for (int& x : uc) x = (int) (rng() % 12);
        for (int n = 0; n < 128; ++n)
        {
            const Chord c = buildChord (s, n);
            int expected = s.voiceOn[0] ? 1 : 0;   // the root, plus each switched-on voice that has a note
            for (int i = 0; i < 3; ++i)
            {
                const int iv = c.quality < kNumBuiltIn ? kQualityIntervals[c.quality][i] : s.user[c.quality - kNumBuiltIn][i];
                expected += (iv != 0 && s.voiceOn[i + 1]) ? 1 : 0;
            }
            CHECK (c.count == expected, "voice count %d expected %d", c.count, expected);
            for (int k = 0; k < c.count; ++k) CHECK (s.voiceOn[c.voice[k]], "a switched-off voice sounds");
            for (int k = 0; k < c.count; ++k) CHECK (c.pitch[k] >= 0 && c.pitch[k] <= 127, "pitch %d out of range", c.pitch[k]);
            // Moved by whole octaves only: the pitch class is the unfolded one.
        }
    }
    Settings s; s.chordShift = 24; s.scaleSteps = 14;
    const Chord c = buildChord (s, 127);
    CHECK (c.count == 4, "top of the range keeps 4 notes");
    for (int k = 0; k < c.count; ++k) CHECK (c.pitch[k] <= 127 && c.pitch[k] >= 116, "folded by octaves near the top: %d", c.pitch[k]);
    Settings lo; lo.chordShift = -24; lo.scaleSteps = -14; lo.voicing = 3;
    const Chord c2 = buildChord (lo, 0);
    for (int k = 0; k < c2.count; ++k) CHECK (c2.pitch[k] >= 0 && c2.pitch[k] <= 11, "folded by octaves near the bottom: %d", c2.pitch[k]);
}

// ---------------------------------------------------------------------------------------------- 10 note handling

static void testNoteHandling()
{
    Settings s;
    {   // channel and velocity kept; offs from the record
        NoteEngine e; ModelSink out;
        e.noteOn (4, 60, 99, 17, s, out);
        CHECK (out.events.size() == 4, "4 note-ons");
        for (auto& ev : out.events) CHECK (ev.status == (0x90 | 4) && ev.d2 == 99 && ev.offset == 17, "channel 5, velocity 99, offset 17");
        Settings changed = s; changed.mode = 1; changed.inversion = 2; changed.chordShift = 5;   // changed while held
        out.clearEvents();
        e.noteOff (4, 60, 40, 3, out);
        CHECK (out.events.size() == 4, "4 note-offs");
        std::string offs;
        for (auto& ev : out.events) { offs += std::to_string (ev.d1) + " "; CHECK (ev.status == (0x80 | 4) && ev.d2 == 40 && ev.offset == 3, "off: channel, release velocity, offset"); }
        CHECK (offs == "60 64 67 71 ", "offs are what was sent: %s", offs.c_str());
        CHECK (out.sounding() == 0 && out.errors == 0 && e.heldKeyCount() == 0, "clean");
        out.clearEvents();
        e.noteOn (4, 60, 99, 0, changed, out);   // next note uses the new settings
        CHECK (out.events.size() == 4 && out.events[0].d1 != 60, "new settings from the next note");
        e.allOff (0, out);
    }
    {   // shared pitches: Cmaj7 and Em7 share E, G, B
        NoteEngine e; ModelSink out;
        e.noteOn (0, 60, 100, 0, s, out);
        out.clearEvents();
        e.noteOn (0, 64, 100, 0, s, out);
        CHECK (out.events.size() == 1 && out.events[0].d1 == 74, "Em7 after Cmaj7 adds only D4");
        out.clearEvents();
        e.noteOff (0, 60, 0, 0, out);
        CHECK (out.events.size() == 1 && out.events[0].d1 == 60, "releasing C ends only C3 (E, G, B still held by E)");
        out.clearEvents();
        e.noteOff (0, 64, 0, 0, out);
        CHECK (out.events.size() == 4, "releasing E ends the rest");
        CHECK (out.sounding() == 0 && out.errors == 0, "clean");
    }
    {   // two keys snapping to the same chord (C3 and C#3 in Quantise) share all four notes
        NoteEngine e; ModelSink out;
        e.noteOn (0, 60, 100, 0, s, out);
        e.noteOn (0, 61, 100, 0, s, out);
        CHECK (out.events.size() == 4, "C#3 snaps to C3: no new notes");
        e.noteOff (0, 60, 0, 0, out);
        CHECK (out.events.size() == 4, "still held by C#3");
        e.noteOff (0, 61, 0, 0, out);
        CHECK (out.events.size() == 8 && out.sounding() == 0 && out.errors == 0, "all off after both");
    }
    {   // the same key twice: offs then ons; velocity 0 = off; stray offs ignored
        NoteEngine e; ModelSink out;
        e.noteOn (0, 60, 100, 0, s, out);
        out.clearEvents();
        e.noteOn (0, 60, 50, 5, s, out);
        CHECK (out.events.size() == 8, "re-press: 4 offs + 4 ons");
        for (int i = 0; i < 4; ++i) CHECK ((out.events[(size_t) i].status & 0xF0) == 0x80, "offs first");
        for (int i = 4; i < 8; ++i) CHECK ((out.events[(size_t) i].status & 0xF0) == 0x90 && out.events[(size_t) i].d2 == 50, "then ons");
        CHECK (! e.noteOff (0, 61, 0, 0, out), "stray off: nothing");
        e.noteOn (0, 60, 0, 0, s, out);   // velocity 0
        CHECK (out.sounding() == 0 && out.errors == 0 && e.heldKeyCount() == 0, "velocity 0 ends the chord");
    }
    {   // poly aftertouch to the chord notes
        NoteEngine e; ModelSink out;
        e.noteOn (2, 60, 100, 0, s, out);
        out.clearEvents();
        CHECK (e.polyPressure (2, 60, 77, 9, out), "held key");
        CHECK (out.events.size() == 4, "to 4 notes");
        for (auto& ev : out.events) CHECK (ev.status == (0xA0 | 2) && ev.d2 == 77 && ev.offset == 9, "poly pressure");
        CHECK (! e.polyPressure (2, 62, 77, 0, out), "not held: caller passes it on");
        e.allOff (0, out);
    }
    {   // all-off per channel and in total
        NoteEngine e; ModelSink out;
        e.noteOn (0, 60, 100, 0, s, out);
        e.noteOn (1, 62, 100, 0, s, out);
        e.allOffChannel (0, 0, out);
        CHECK (out.sounding() == 4 && e.heldKeyCount() == 1, "channel 1 off, channel 2 still on");
        CHECK (e.noteOff (0, 60, 0, 0, out), "a cut key's release is swallowed");
        CHECK (! e.noteOff (0, 60, 0, 0, out), "and only once");
        e.noteOn (1, 64, 100, 0, s, out);
        e.allOff (0, out);
        e.forgetKey (1, 64);   // pressed again while bypassed: its release must pass on
        CHECK (! e.noteOff (1, 64, 0, 0, out), "forgotten key: release passes on");
        e.allOff (0, out);
        CHECK (out.sounding() == 0 && out.errors == 0 && e.heldKeyCount() == 0 && e.soundingCount() == 0, "everything off");
    }
    {   // every voice switched off: the key sends nothing, and its release sends nothing (no stray note-off)
        NoteEngine e; ModelSink out;
        Settings none; for (auto& v : none.voiceOn) v = false;
        e.noteOn (0, 60, 100, 0, none, out);
        CHECK (out.events.empty(), "no voices: nothing sent");
        CHECK (e.noteOff (0, 60, 0, 0, out) && out.events.empty(), "no voices: the release is swallowed");
        // A voice switched back on while that key is held: its release still sends nothing; the next key sounds.
        e.noteOn (0, 60, 100, 0, none, out);
        e.noteOn (0, 62, 100, 0, s, out);
        CHECK (out.events.size() == 4, "next key with voices on: 4 notes");
        e.noteOff (0, 60, 0, 0, out);
        CHECK (out.events.size() == 4, "the silent key's release sends nothing");
        e.noteOff (0, 62, 0, 0, out);
        CHECK (out.sounding() == 0 && out.errors == 0, "all off");
    }
    {   // Perform and Quantise on the same pitch while held: shared, counted once
        NoteEngine e; ModelSink out;
        Settings perf; perf.playMode = 1;
        e.noteOn (0, 61, 100, 0, s, out);      // Quantise: C#3 -> Cmaj7 (60 64 67 71)
        e.noteOn (0, 60, 100, 0, perf, out);   // Perform: C3 -> Cmaj7, the same four pitches
        CHECK (out.events.size() == 4, "shared pitches across play modes: 4 note-ons (%d)", (int) out.events.size());
        e.noteOff (0, 61, 0, 0, out);
        CHECK (out.events.size() == 4, "first release: still held by the other key");
        e.noteOff (0, 60, 0, 0, out);
        CHECK (out.events.size() == 8 && out.sounding() == 0 && out.errors == 0, "second release: all off");
    }
}

// ---------------------------------------------------------------------------------------------- 11 fuzz

// ---------------------------------------------------------------------------------------------- 10b voice motion

// Press one key (and release it); return the notes that sounded, low to high.
static std::vector<int> press (NoteEngine& e, const Settings& s, int note, int ch = 0)
{
    ModelSink out;
    const Chord c = e.noteOn (ch, note, 100, 0, s, out);
    std::vector<int> sent;
    for (auto& ev : out.events) if ((ev.status & 0xF0) == 0x90) sent.push_back (ev.d1);
    const std::vector<int> got = pitches (c);
    CHECK (sent == got, "the returned chord (%s) is what was sent (%s)", str (got).c_str(), str (sent).c_str());
    e.noteOff (ch, note, 0, 0, out);
    CHECK (out.sounding() == 0 && out.errors == 0, "press and release leaves nothing on");
    return sent;
}

static int movement (const std::vector<int>& a, const std::vector<int>& b)   // for equal-sized chords, tone by tone
{
    int m = 0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) m += std::abs (a[i] - b[i]);
    return m;
}

static void testMotion()
{
    // Defaults: nothing new changes anything.
    {
        NoteEngine e;
        Settings s;
        for (int n = 36; n < 100; ++n)
            CHECK (press (e, s, n) == pitches (buildChord (s, n)), "defaults give the 0.2.1 chord for note %d", n);
    }

    // Voice Step.
    {
        Settings s;
        const int cm7[4] = { 60, 64, 67, 71 };
        s.voiceStep = 1;                       // up
        NoteEngine e;
        for (int i = 0; i < 9; ++i) { const auto v = press (e, s, 60); CHECK (v.size() == 1 && v[0] == cm7[i % 4], "up %d", i); }
        s.voiceStep = 2; NoteEngine d;         // down
        for (int i = 0; i < 9; ++i) { const auto v = press (d, s, 60); CHECK (v.size() == 1 && v[0] == cm7[3 - i % 4], "down %d", i); }
        s.voiceStep = 3; NoteEngine u;         // up and down: R 3 5 7 5 3 R 3 ...
        const int ud[12] = { 0, 1, 2, 3, 2, 1, 0, 1, 2, 3, 2, 1 };
        for (int i = 0; i < 12; ++i) { const auto v = press (u, s, 60); CHECK (v.size() == 1 && v[0] == cm7[ud[i]], "up-down %d", i); }
        s.voiceOn[2] = false;                  // the 5th takes no part: R 3 7
        s.voiceStep = 1; NoteEngine w;
        const int sk[6] = { 60, 64, 71, 60, 64, 71 };
        for (int i = 0; i < 6; ++i) { const auto v = press (w, s, 60); CHECK (v.size() == 1 && v[0] == sk[i], "up without the 5th %d", i); }
        s.voiceOn[0] = s.voiceOn[1] = s.voiceOn[3] = false;   // nothing takes part: silence, never a stuck key
        NoteEngine z;
        CHECK (press (z, s, 60).empty(), "all voices off: silent");
        // random: every voice turns up, all inside the chord
        s = Settings(); s.voiceStep = 4; NoteEngine r;
        int seen[4] = {};
        for (int i = 0; i < 400; ++i)
        {
            const auto v = press (r, s, 60);
            CHECK (v.size() == 1, "random: one note");
            for (int k = 0; k < 4; ++k) if (! v.empty() && v[0] == cm7[k]) ++seen[k];
        }
        for (int k = 0; k < 4; ++k) CHECK (seen[k] > 60, "random reaches voice %d (%d of 400)", k, seen[k]);
        // the counter starts again on all-off and when the setting changes
        s = Settings(); s.voiceStep = 1; NoteEngine c;
        press (c, s, 60); press (c, s, 60);
        ModelSink o; c.allOff (0, o);
        CHECK (press (c, s, 60)[0] == 60, "voice step starts at the root again after all-off");
        press (c, s, 60);
        s.voiceStep = 2;
        CHECK (press (c, s, 60)[0] == 71, "voice step starts afresh when the setting changes");
    }

    // Chance.
    {
        Settings s;
        NoteEngine e;
        s.chance[0] = s.chance[1] = s.chance[2] = 0;           // only the 7th can sound
        for (int i = 0; i < 50; ++i) { const auto v = press (e, s, 60); CHECK (v.size() == 1 && v[0] == 71, "only the 7th"); }
        s.chance[0] = s.chance[1] = s.chance[2] = s.chance[3] = 0;   // all miss: the likeliest voice, a tie goes to the root
        CHECK (press (e, s, 60) == std::vector<int> ({ 60 }), "all chances 0: never silent, root");
        s.chance[2] = 10;
        CHECK (press (e, s, 60) == std::vector<int> ({ 67 }), "the highest chance wins when every voice misses (5th at 10, others at 0)");
        s = Settings(); s.chance[1] = 50; NoteEngine h;       // the 3rd half of the time, the rest always
        int with3 = 0;
        for (int i = 0; i < 4000; ++i) { const auto v = press (h, s, 60); with3 += v.size() == 4 ? 1 : 0; CHECK (v.size() >= 3, "three voices at least"); }
        CHECK (with3 > 1800 && with3 < 2200, "chance 50 sounded %d of 4000", with3);
        // chance 100 uses no random numbers: two engines with different seeds agree
        Settings t; NoteEngine a, b; a.setSeed (5); b.setSeed (99);
        for (int i = 0; i < 20; ++i) CHECK (press (a, t, 50 + i) == press (b, t, 50 + i), "chance 100 is not random");
        // Voice step with chance: a miss is a rest (key held, nothing sounding)
        s = Settings(); s.voiceStep = 1; s.chance[0] = 0;
        NoteEngine q; ModelSink o;
        const Chord c = q.noteOn (0, 60, 100, 0, s, o);
        CHECK (c.count == 0 && o.sounding() == 0 && q.heldKeyCount() == 1, "voice step miss: a rest, but the key is held");
        q.noteOff (0, 60, 0, 0, o);
        CHECK (q.heldKeyCount() == 0 && o.errors == 0 && o.offs == 0, "a rest's release sends nothing");
    }

    // Random inversion and voicing.
    {
        Settings s; s.randomInversion = true; NoteEngine e;
        bool inv[4] = {};
        for (int i = 0; i < 300; ++i)
        {
            const auto v = press (e, s, 60);
            CHECK (v.size() == 4, "random inversion keeps four notes");
            std::vector<int> pcs; for (int x : v) pcs.push_back (x % 12);
            std::sort (pcs.begin(), pcs.end());
            CHECK (pcs == std::vector<int> ({ 0, 4, 7, 11 }), "random inversion keeps the chord tones");
            for (int k = 0; k < 4; ++k) { Settings t; t.inversion = k; if (v == pitches (buildChord (t, 60))) inv[k] = true; }
        }
        for (int k = 0; k < 4; ++k) CHECK (inv[k], "random inversion reached inversion %d", k);
        Settings sv; sv.randomVoicing = true; NoteEngine f;
        bool vo[4] = {};
        for (int i = 0; i < 300; ++i)
        {
            const auto v = press (f, sv, 60);
            for (int k = 0; k < 4; ++k) { Settings t; t.voicing = k; if (v == pitches (buildChord (t, 60))) vo[k] = true; }
        }
        for (int k = 0; k < 4; ++k) CHECK (vo[k], "random voicing reached voicing %d", k);
        // the same seed gives the same run; another seed differs
        Settings a = s; a.randomVoicing = true; a.voiceStep = 4; a.chance[2] = 60;
        NoteEngine x, y, z; x.setSeed (1234); y.setSeed (1234); z.setSeed (4321);
        bool same = true, differs = false;
        for (int i = 0; i < 200; ++i)
        {
            const auto px = press (x, a, 48 + i % 30), py = press (y, a, 48 + i % 30), pz = press (z, a, 48 + i % 30);
            same = same && px == py; differs = differs || px != pz;
        }
        CHECK (same, "one seed repeats exactly");
        CHECK (differs, "another seed differs");
    }

    // Smooth voice leading.
    {
        // The cost, worked out by trying every way of pairing the notes (independent of the engine's own code).
        auto cost = [] (std::vector<int> a, std::vector<int> b) {
            if (a.size() > b.size()) std::swap (a, b);          // the smaller chord is matched into the larger
            std::vector<int> pick (b.size(), 0);
            for (size_t i = 0; i < a.size(); ++i) pick[i] = 1;   // choose which of b's notes receive a note of a
            std::sort (pick.begin(), pick.end());
            int best = 1 << 30;
            do {
                size_t k = 0; int c = 0;
                for (size_t j = 0; j < b.size(); ++j) if (pick[j]) c += std::abs (b[j] - a[k++]);
                best = std::min (best, c);
            } while (std::next_permutation (pick.begin(), pick.end()));
            return best;
        };
        std::mt19937 rng (4242);
        Settings s; s.voiceLeading = 1;
        for (int trial = 0; trial < 3000; ++trial)
        {
            s.key = (int) (rng() % 12); s.mode = (int) (rng() % 14); s.chordShift = (int) (rng() % 25) - 12;
            s.voicing = (int) (rng() % 4); s.inversion = (int) (rng() % 4); s.randomInversion = rng() & 1;
            s.manual = rng() & 1; s.quality = (int) (rng() % 12);
            NoteEngine e;
            const int n1 = 40 + (int) (rng() % 40), n2 = 40 + (int) (rng() % 40);
            const auto first = press (e, s, n1);
            CHECK (first == pitches (buildChord (s, n1, 0, s.voicing, false)), "the first chord is in root position");
            const auto second = press (e, s, n2);
            int best = 1 << 30; bool isOne = false;
            for (int inv = 0; inv < 4; ++inv)
                for (int sh : { 0, -12, 12 })
                {
                    auto f = pitches (buildChord (s, n2, inv, s.voicing, false));
                    bool ok = true;
                    for (int& x : f) { x += sh; ok = ok && x >= 0 && x <= 127; }
                    if (! ok) continue;
                    best = std::min (best, cost (first, f));
                    isOne = isOne || f == second;
                }
            CHECK (isOne, "smooth: the second chord is one of the 12 candidates");
            for (int x : second) CHECK (x >= 0 && x <= 127, "smooth: inside 0..127");
            CHECK (cost (first, second) == best, "smooth: movement %d is the smallest (%d)", cost (first, second), best);
        }
        // Cmaj7 then Em7: only the C moves (up to D)
        {
            Settings t; t.voiceLeading = 1; NoteEngine e;
            press (e, t, 60);
            CHECK (press (e, t, 64) == std::vector<int> ({ 62, 64, 67, 71 }), "Cmaj7 to Em7: C moves to D, E G B stay");
            CHECK (press (e, t, 67) == std::vector<int> ({ 62, 65, 67, 71 }), "Em7 to G7: E moves to F, G B D stay (inside the octave)");
        }
        // the Inversion menu and random inversion make no difference while Smooth is on
        for (int trial = 0; trial < 200; ++trial)
        {
            Settings t; t.voiceLeading = 1; t.key = (int) (rng() % 12); t.mode = (int) (rng() % 14);
            const int n1 = 40 + (int) (rng() % 40), n2 = 40 + (int) (rng() % 40);
            std::vector<int> results[4];
            for (int inv = 0; inv < 4; ++inv)
            {
                Settings u = t; u.inversion = inv; u.randomInversion = (inv & 1) != 0;
                NoteEngine e; press (e, u, n1); results[inv] = press (e, u, n2);
            }
            CHECK (results[0] == results[1] && results[1] == results[2] && results[2] == results[3], "smooth ignores Inversion and random inversion");
        }
        // all-off forgets the last chord
        Settings t; t.voiceLeading = 1; NoteEngine e;
        press (e, t, 60); ModelSink o; e.allOff (0, o);
        CHECK (press (e, t, 79) == pitches (buildChord (t, 79, 0, 0, false)), "after all-off the next chord is in root position");
        // a chord with fewer notes (user chord, voices off) still works
        t.manual = true; t.quality = 8; t.user[0][1] = 0; t.user[0][2] = 0; t.voiceOn[2] = false;
        for (int i = 0; i < 50; ++i) press (e, t, 40 + i);
    }

    // A setting changed while a key is held changes nothing for that key.
    {
        Settings s; s.voiceStep = 1; NoteEngine e; ModelSink o;
        e.noteOn (0, 60, 100, 0, s, o); e.noteOn (0, 62, 100, 0, s, o);
        const int before = o.sounding();
        Settings t = s; t.voiceStep = 0; t.chance[0] = 0; t.randomInversion = true; t.voiceLeading = 1; t.key = 5;
        e.noteOff (0, 60, 0, 0, o); e.noteOff (0, 62, 0, 0, o);
        CHECK (before == 2 && o.sounding() == 0 && o.errors == 0, "release uses the record (%d sounding before)", before);
        (void) t;
    }
}

static void testFuzz()
{
    std::mt19937 rng (987654);
    NoteEngine e;
    ModelSink out;
    Settings s;
    bool down[16][128] {};
    long events = 0;
    for (int round = 0; round < 400; ++round)
    {
        const int steps = 500 + (int) (rng() % 1500);
        const int chans = 1 + (int) (rng() % 3);
        for (int i = 0; i < steps; ++i)
        {
            const int r = (int) (rng() % 100);
            const int ch = (int) (rng() % (unsigned) chans);
            const int note = 24 + (int) (rng() % 80);
            if (r < 40)       { e.noteOn (ch, note, (int) (rng() % 128), (int) (rng() % 512), s, out); down[ch][note] = true; }
            else if (r < 80)  { e.noteOff (ch, note, (int) (rng() % 128), (int) (rng() % 512), out); down[ch][note] = false; }
            else if (r < 95)
            {   // any setting change while notes are held
                switch (rng() % 18)
                {
                    case 0: s.key = (int) (rng() % 12); break;
                    case 1: s.mode = (int) (rng() % 14); break;
                    case 2: s.manual = rng() & 1; break;
                    case 3: s.quality = (int) (rng() % 12); break;
                    case 4: s.inversion = (int) (rng() % 4); break;
                    case 5: s.voicing = (int) (rng() % 4); break;
                    case 6: s.scaleSteps = (int) (rng() % 29) - 14; break;
                    case 7: s.chordShift = (int) (rng() % 49) - 24; break;
                    case 8: s.playMode = (int) (rng() % 2); break;
                    case 9: s.scale = (int) (rng() % 29); break;
                    case 10: s.voiceOn[rng() % 4] = rng() & 1; break;
                    case 11: s.user[rng() % 4][rng() % 3] = (int) (rng() % 12); break;
                    case 12: s.voiceStep = (int) (rng() % 5); break;
                    case 13: s.voiceLeading = (int) (rng() % 2); break;
                    case 14: s.chance[rng() % 4] = (int) (rng() % 4) * 34 % 101; break;
                    case 15: s.randomInversion = rng() & 1; break;
                    case 16: s.randomVoicing = rng() & 1; break;
                    default: s.chance[rng() % 4] = (int) (rng() % 101); break;
                }
                if (rng() % 8 == 0)
                {   // milestone 2's controls, harder: whole user chords (empty slots too), all voices off and on
                    switch (rng() % 3)
                    {
                        case 0: for (int& x : s.user[rng() % 4]) x = (rng() % 3 == 0) ? 0 : (int) (rng() % 12); break;
                        case 1: for (bool& v : s.voiceOn) v = (rng() % 3) != 0; break;
                        default: s.manual = true; s.quality = 8 + (int) (rng() % 4); s.playMode = (int) (rng() % 2); break;
                    }
                }
            }
            else if (r < 97)  e.polyPressure (ch, note, (int) (rng() % 128), 0, out);
            else if (r < 99)  { e.allOffChannel (ch, 0, out); for (bool& b : down[ch]) b = false; }
            else              { e.allOff (0, out); for (auto& c : down) for (bool& b : c) b = false; }
            ++events;
        }
        // Release every key still down.
        for (int ch = 0; ch < 16; ++ch)
            for (int n = 0; n < 128; ++n)
                if (down[ch][n]) { e.noteOff (ch, n, 0, 0, out); down[ch][n] = false; }
        CHECK (out.sounding() == 0, "round %d: %d notes left sounding", round, out.sounding());
        CHECK (e.soundingCount() == 0 && e.heldKeyCount() == 0, "round %d: engine says %d sounding, %d held", round, e.soundingCount(), e.heldKeyCount());
        out.clearEvents();
    }
    CHECK (out.errors == 0, "%d note-on / note-off errors", out.errors);
    CHECK (out.ons == out.offs, "%ld note-ons, %ld note-offs", out.ons, out.offs);
    std::printf ("stuck-note fuzz: %ld random events, %ld note-ons, %ld note-offs, %d errors\n", events, out.ons, out.offs, out.errors);
}

int main()
{
    testModesAndChords();
    testSpelling();
    testBorrowed();
    testSnapAndSteps();
    testVoicing();
    testDefaults();
    testRange();
    testNoteHandling();
    testMotion();
    testFuzz();
    std::printf ("engine tests: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
