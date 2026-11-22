// Continuo engine: chords and note handling (see Engine.h).

#include "continuo/Engine.h"
#include <cstdio>
#include <cstring>

namespace continuo
{
    int inputMask (const Settings& s)
    {
        // The Scale menu is for Quantise only: in Perform mode (and with Scale Off) it is the mode's own notes.
        const int scaleIndex = s.playMode == 0 ? clampInt (s.scale, 0, kNumScales) : 0;
        return scaleIndex == 0 ? modeMask (clampInt (s.mode, 0, kNumModes - 1)) : scaleMask (scaleIndex);
    }

    static int foldIntoRange (int p)
    {
        while (p < 0)   p += 12;
        while (p > 127) p -= 12;
        return p;
    }

    Chord buildChord (const Settings& s, int inputNote)
    {
        Chord c;
        const int key  = clampInt (s.key, 0, 11);
        const int mode = clampInt (s.mode, 0, kNumModes - 1);
        const int mask = inputMask (s);

        int n = clampInt (inputNote, 0, 127);
        c.input = n;
        if (s.playMode == 0) n = snapToMask (n, key, mask);              // Quantise: to the nearest scale note
        n = stepInMask (n, key, mask, clampInt (s.scaleSteps, -14, 14)); // Scale steps
        c.root = n;

        const int pc = mod12 (n - key);
        if (s.manual)
        {
            c.quality = clampInt (s.quality, 0, kNumQualities - 1);
        }
        else
        {
            c.quality = autoQuality (mode, pc);
            c.borrowedFrom = borrowedFrom (mode, pc);
        }

        // The chord's notes above the root. A user chord's slot set to 0 is empty (no note): the editor picks up to
        // three notes above the root and leaves the rest at 0. Each slot keeps its voice (3, 5, 7) for the switches.
        int tones[4] = { n, 0, 0, 0 };
        int voice[4] = { 0, 1, 2, 3 };
        int count = 1;
        for (int i = 0; i < 3; ++i)
        {
            const int iv = c.quality < kNumBuiltIn ? kQualityIntervals[c.quality][i]
                                                   : clampInt (s.user[c.quality - kNumBuiltIn][i], 0, 11);
            if (iv == 0) continue;
            tones[count] = n + iv;
            voice[count] = i + 1;
            ++count;
        }
        invertAndVoice (tones, voice, count, s.inversion, s.voicing);

        const int shift = clampInt (s.chordShift, -24, 24);
        for (int i = 0; i < count; ++i)
        {
            if (! s.voiceOn[voice[i]]) continue;
            c.pitch[c.count] = foldIntoRange (tones[i] + shift);
            c.voice[c.count] = voice[i];
            ++c.count;
        }
        for (int i = 1; i < c.count; ++i)   // folding can change the order: sort again (stable)
        {
            const int p = c.pitch[i], v = c.voice[i];
            int j = i - 1;
            while (j >= 0 && c.pitch[j] > p) { c.pitch[j + 1] = c.pitch[j]; c.voice[j + 1] = c.voice[j]; --j; }
            c.pitch[j + 1] = p; c.voice[j + 1] = v;
        }
        return c;
    }

    void chordName (const Settings& s, const Chord& c, char* buf, int bufSize)
    {
        if (bufSize <= 0) return;
        if (c.root < 0) { buf[0] = 0; return; }
        const Spelling sp = spell (s.key, s.mode);
        std::snprintf (buf, (size_t) bufSize, "%s%s", sp.name[mod12 (c.root + clampInt (s.chordShift, -24, 24))],
                       kQualitySuffix[clampInt (c.quality, 0, kNumQualities - 1)]);
    }

    void noteName (int note, const Spelling& sp, char* buf, int bufSize)
    {
        if (bufSize <= 0) return;
        int octave = (note >= 0 ? note / 12 : (note - 11) / 12) - 2;
        const char* n = sp.name[mod12 (note)];
        if (n[0] == 'C' && mod12 (note) == 11) ++octave;   // Cb belongs to the octave above its B
        if (n[0] == 'B' && mod12 (note) == 0)  --octave;   // B# belongs to the octave below its C
        std::snprintf (buf, (size_t) bufSize, "%s%d", n, octave);
    }

    // ---------------------------------------------------------------------------------------------- NoteEngine

    void NoteEngine::clear()
    {
        std::memset (rec_, 0, sizeof (rec_));
        std::memset (count_, 0, sizeof (count_));
        held_ = 0;
    }

    void NoteEngine::noteOn (int channel, int note, int velocity, int offset, const Settings& s, Sink& out)
    {
        channel &= 15;
        note = clampInt (note, 0, 127);
        if (velocity <= 0) { noteOff (channel, note, 0, offset, out); return; }
        velocity = clampInt (velocity, 1, 127);

        if (rec_[channel][note].active)   // pressed again without a release: end the previous chord first
            release (channel, note, 0, offset, out);

        const Chord c = buildChord (s, note);
        Record& r = rec_[channel][note];
        r.active = true;
        r.cut = false;
        r.n = 0;
        for (int i = 0; i < c.count; ++i)
        {
            const int p = c.pitch[i];
            bool dup = false;
            for (int j = 0; j < r.n; ++j) dup = dup || r.pitch[j] == p;
            if (dup) continue;   // the same pitch twice in one chord counts once
            r.pitch[r.n++] = (uint8_t) p;
            if (count_[channel][p]++ == 0)
                out.send (offset, 0x90 | channel, p, velocity);
        }
        ++held_;
    }

    void NoteEngine::release (int channel, int note, int releaseVelocity, int offset, Sink& out)
    {
        Record& r = rec_[channel][note];
        for (int j = 0; j < r.n; ++j)
        {
            const int p = r.pitch[j];
            if (count_[channel][p] > 0 && --count_[channel][p] == 0)
                out.send (offset, 0x80 | channel, p, clampInt (releaseVelocity, 0, 127));
        }
        r.active = false;
        r.n = 0;
        --held_;
    }

    bool NoteEngine::noteOff (int channel, int note, int releaseVelocity, int offset, Sink& out)
    {
        channel &= 15;
        note = clampInt (note, 0, 127);
        Record& r = rec_[channel][note];
        if (r.cut) { r.cut = false; return true; }   // its chord was already switched off: nothing more to send
        if (! r.active) return false;
        release (channel, note, releaseVelocity, offset, out);
        return true;
    }

    bool NoteEngine::polyPressure (int channel, int note, int value, int offset, Sink& out)
    {
        channel &= 15;
        note = clampInt (note, 0, 127);
        const Record& r = rec_[channel][note];
        if (! r.active) return false;
        for (int j = 0; j < r.n; ++j)
            out.send (offset, 0xA0 | channel, r.pitch[j], clampInt (value, 0, 127));
        return true;
    }

    void NoteEngine::allOffChannel (int channel, int offset, Sink& out)
    {
        channel &= 15;
        for (int p = 0; p < 128; ++p)
            if (count_[channel][p] > 0)
            {
                count_[channel][p] = 0;
                out.send (offset, 0x80 | channel, p, 0);
            }
        for (int n = 0; n < 128; ++n)
            if (rec_[channel][n].active)
            {
                rec_[channel][n].active = false;
                rec_[channel][n].cut = true;
                rec_[channel][n].n = 0;
                --held_;
            }
    }

    void NoteEngine::allOff (int offset, Sink& out)
    {
        for (int ch = 0; ch < 16; ++ch) allOffChannel (ch, offset, out);
    }

    void NoteEngine::forgetKey (int channel, int note)
    {
        rec_[channel & 15][clampInt (note, 0, 127)].cut = false;
    }

    int NoteEngine::soundingCount() const
    {
        int n = 0;
        for (int ch = 0; ch < 16; ++ch)
            for (int p = 0; p < 128; ++p) n += count_[ch][p] > 0 ? 1 : 0;
        return n;
    }

    int NoteEngine::heldKeyCount() const { return held_; }

    int NoteEngine::heldOnChannel (int channel) const
    {
        int n = 0;
        for (int k = 0; k < 128; ++k) n += rec_[channel & 15][k].active ? 1 : 0;
        return n;
    }
} // namespace continuo
