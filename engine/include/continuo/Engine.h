// Continuo engine: one note in, a chord of up to four notes out.
//
// Two parts:
//   buildChord()  - the maths: from the settings and one played note to up to four output notes (no state).
//   NoteEngine    - the note handling: remembers what was actually sent for every held key, counts shared pitches,
//                   and guarantees that every note it switched on is switched off exactly once.
//
// Plain C++17, no JUCE, no allocation. Output goes to a Sink (the plugin turns it into MIDI at the same sample
// position). Rules (also in the README):
//   - A held chord keeps sounding until its key is released. Settings changed while it is held apply to the next
//     note. A setting change never sends a note.
//   - Note-offs come from the record made at note-on, never from the current settings.
//   - Two keys that give the same pitch on the same channel share one counted note: one note-on, and the note-off
//     only when the last of them is released.
//   - The same key pressed again without a release first ends its previous chord (offs, then the new ons).
//   - Output notes outside 0..127 are moved by whole octaves into range (never wrapped round).
//   - 0.3.0: every choice made by chance (random inversion / voicing, voice step, per-voice chance) and the smooth
//     voice leading choice are made once, at note-on, and written into the key's record. A setting changed while a
//     key is held applies from the next note. The random numbers come from a small generator with a fixed start
//     (setSeed() for tests), so a test run can be repeated exactly.
//   - Smooth voice leading: of the four inversions, each also one octave down or up (12 candidates), the one whose
//     notes can be paired with the last chord's notes (low to high, the smaller chord matched into the larger) with
//     the least total movement in semitones; a tie goes to the lower inversion, then to the smaller octave move; the
//     first chord after a reset is in root position, at the octave of the key played. "The last chord" is the whole chord
//     before the voice switches, Voice Step and Chance.
//   - Order at note-on: chord -> inversion (smooth voice leading overrides random inversion and the Inversion menu)
//     -> voicing (random if on) -> voice switches -> Voice Step picks one voice -> Chance. With Voice Step off, if
//     every voice misses its chance, the voice with the highest chance sounds (a key press is never silent); with
//     Voice Step on, a miss is a rest.

#pragma once
#include "continuo/Theory.h"
#include <cstdint>

namespace continuo
{
    struct Settings
    {
        int  key        = 0;      // 0..11 (C..B)
        int  mode       = 0;      // 0..13
        bool manual     = false;  // false = Auto (chord from the mode), true = Manual (the Quality menu)
        int  quality    = 5;      // 0..11 (8 qualities, then User 1..4)
        int  inversion  = 0;      // 0..3
        int  voicing    = 0;      // 0..3
        int  scaleSteps = 0;      // -14..14: moves the played note by notes of the scale before the chord is built
        int  chordShift = 0;      // -24..24 semitones: moves the finished chord
        int  playMode   = 0;      // 0 = Quantise (snap to the scale), 1 = Perform (notes as played)
        int  scale      = 0;      // 0 = Off (the mode's own notes), 1..28 = the 28 scales. Quantise only.
        bool voiceOn[4] = { true, true, true, true };   // R, 3, 5, 7: switched-off voices are left out at the end
        // 0.3.0
        int  voiceStep     = 0;     // 0 Off, 1 Up, 2 Down, 3 Up-Down, 4 Random: one chord note per key press
        int  voiceLeading  = 0;     // 0 Off, 1 Smooth: the inversion that moves least from the last chord
        int  chance[4]     = { 100, 100, 100, 100 };   // % chance that voice R, 3, 5, 7 sounds
        bool randomInversion = false;
        bool randomVoicing   = false;
        // User chords: semitones above the root, 1..11; 0 = empty slot (no note). Slots a, b, c are voices 3, 5, 7.
        int  user[kNumUser][3] = { { 5, 7, 10 }, { 2, 7, 10 }, { 4, 7, 9 }, { 3, 7, 9 } };
    };

    struct Chord
    {
        int  count = 0;            // number of output notes (0..4), after switched-off voices are removed
        int  pitch[4] {};          // ascending
        int  voice[4] {};          // 0 R, 1 3rd, 2 5th, 3 7th, for each pitch
        int  input = -1;           // the note played
        int  root = -1;            // the chord root after snapping and scale steps (before inversion / voicing)
        int  quality = 0;          // 0..11
        int  borrowedFrom = -1;    // Auto only: the mode the chord comes from (== mode for notes of the mode)
    };

    // The mask the played note snaps to and steps through: the Scale menu's scale in Quantise mode, otherwise (Scale
    // Off, or Perform mode) the mode's own notes.
    int inputMask (const Settings& s);

    // The chord with the Settings' own inversion and voicing and the voice switches applied (no chance, no voice
    // step, no voice leading: those belong to NoteEngine).
    Chord buildChord (const Settings& s, int inputNote);
    // The same with an inversion and voicing given, and the voice switches applied only if applySwitches.
    Chord buildChord (const Settings& s, int inputNote, int inversion, int voicing, bool applySwitches);

    // Chord name for display, e.g. "Em7", "Bbmaj7", "F#m7b5", "C user 2". Writes into buf (at least 24 chars).
    void chordName (const Settings& s, const Chord& c, char* buf, int bufSize);
    // Note name with octave in Logic's convention (60 = C3), e.g. "E3", "Bb-1", spelled for the key and mode.
    void noteName (int note, const Spelling& sp, char* buf, int bufSize);

    // Receives the engine's output. Status: 0x80 note-off, 0x90 note-on, 0xA0 poly aftertouch (+ channel 0..15).
    struct Sink
    {
        virtual ~Sink() = default;
        virtual void send (int sampleOffset, int status, int data1, int data2) = 0;
    };

    class NoteEngine
    {
    public:
        NoteEngine() { clear(); }

        // A key goes down. Velocity 0 is treated as a key going up (MIDI's rule). Returns the chord that was actually
        // sent for this key (count 0 = a rest or a key going up).
        Chord noteOn (int channel, int note, int velocity, int offset, const Settings& s, Sink& out);
        // A key goes up. Returns true if the key had a chord (false: nothing was sent for it; the caller passes the
        // message on unchanged, which keeps notes that went round the plugin while it was bypassed from sticking).
        bool noteOff (int channel, int note, int releaseVelocity, int offset, Sink& out);
        // Poly aftertouch for a held key goes to each of its chord notes. Returns false if the key has no chord.
        bool polyPressure (int channel, int note, int value, int offset, Sink& out);

        // Switch off everything this engine has sent (transport stop, reset, All Notes Off). Keys still down are
        // remembered as "cut": their later release is swallowed (returns true, sends nothing), so no stray note-off
        // reaches the instrument.
        void allOff (int offset, Sink& out);
        // The same for one channel (an All Notes Off / All Sound Off on that channel).
        void allOffChannel (int channel, int offset, Sink& out);
        // A key went down while the plugin was bypassed (its note went round the engine): forget any "cut" mark so
        // its release is passed on and ends that note.
        void forgetKey (int channel, int note);

        // The start of the random numbers (tests use it to repeat a run exactly).
        void setSeed (uint32_t seed) { rng_ = seed ? seed : 1u; }

        // Information (tests and the panel).
        int  soundingCount() const;            // pitches currently switched on
        int  heldKeyCount() const;             // keys with a chord
        bool isSounding (int channel, int pitch) const { return count_[channel & 15][pitch & 127] > 0; }
        int  heldOnChannel (int channel) const;

    private:
        struct Record { bool active; bool cut; int8_t n; uint8_t pitch[4]; };
        Record   rec_[16][128];
        uint16_t count_[16][128];
        int      held_;
        uint32_t rng_ = 0x9E3779B9u;
        int      stepCounter_ = 0;
        int      lastPitch_[4] = { -1, -1, -1, -1 };   // the last chord's notes, low to high (for smooth voice leading)
        int      lastCount_ = 0;
        int      seenStep_ = 0, seenLeading_ = 0;

        void clear();
        uint32_t nextRandom();
        bool roll (int percent);
        void bestInversion (const Settings& s, int note, int voicing, int& inversion, int& octaveShift) const;
        void forgetMemory();
        void release (int channel, int note, int releaseVelocity, int offset, Sink& out);
    };
} // namespace continuo
