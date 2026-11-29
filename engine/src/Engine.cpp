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
        return buildChord (s, inputNote, s.inversion, s.voicing, true);
    }

    Chord buildChord (const Settings& s, int inputNote, int inversion, int voicing, bool applySwitches)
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
        invertAndVoice (tones, voice, count, clampInt (inversion, 0, 3), clampInt (voicing, 0, 3));

        const int shift = clampInt (s.chordShift, -24, 24);
        for (int i = 0; i < count; ++i)
        {
            if (applySwitches && ! s.voiceOn[voice[i]]) continue;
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

    uint32_t NoteEngine::nextRandom()
    {
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;   // xorshift32
        return rng_;
    }

    bool NoteEngine::roll (int percent)
    {
        if (percent >= 100) return true;
        if (percent <= 0) return false;
        return (int) (nextRandom() % 100u) < percent;
    }

    void NoteEngine::forgetMemory()
    {
        stepCounter_ = 0;
        lastCount_ = 0;
        for (int& p : lastPitch_) p = -1;
    }

    // The least total movement when `n` sorted notes `a` are matched, in order, into `m` sorted notes `b` (n <= m).
    static int pairCost (const int* a, int n, const int* b, int m)
    {
        if (n == 0) return 0;
        if (m < n) return 1 << 28;
        int d = a[0] - b[0]; if (d < 0) d = -d;
        const int take = d + pairCost (a + 1, n - 1, b + 1, m - 1);   // a[0] goes to b[0]
        if (m == n) return take;
        const int skip = pairCost (a, n, b + 1, m - 1);                // b[0] is left out
        return take < skip ? take : skip;
    }

    // Smooth voice leading: of the four inversions, each also an octave down or up, the one that moves least from
    // the last chord. A tie goes to the lower inversion, then to the smaller octave move. With no last chord: root
    // position, no octave move.
    void NoteEngine::bestInversion (const Settings& s, int note, int voicing, int& inversion, int& octaveShift) const
    {
        inversion = 0; octaveShift = 0;
        if (lastCount_ == 0) return;
        int bestCost = 1 << 30;
        static const int shifts[3] = { 0, -12, 12 };
        for (int inv = 0; inv < 4; ++inv)
            for (int sh : shifts)
            {
                Chord f = buildChord (s, note, inv, voicing, false);
                bool inRange = true;
                for (int i = 0; i < f.count; ++i)
                {
                    f.pitch[i] += sh;
                    inRange = inRange && f.pitch[i] >= 0 && f.pitch[i] <= 127;
                }
                if (! inRange) continue;
                const int cost = f.count <= lastCount_ ? pairCost (f.pitch, f.count, lastPitch_, lastCount_)
                                                       : pairCost (lastPitch_, lastCount_, f.pitch, f.count);
                if (cost < bestCost) { bestCost = cost; inversion = inv; octaveShift = sh; }
            }
    }

    Chord NoteEngine::noteOn (int channel, int note, int velocity, int offset, const Settings& s, Sink& out)
    {
        channel &= 15;
        note = clampInt (note, 0, 127);
        if (velocity <= 0) { noteOff (channel, note, 0, offset, out); return Chord(); }
        velocity = clampInt (velocity, 1, 127);

        if (rec_[channel][note].active)   // pressed again without a release: end the previous chord first
            release (channel, note, 0, offset, out);

        // A changed Voice Step or Voice Leading setting starts that feature afresh.
        if (s.voiceStep != seenStep_)       { seenStep_ = s.voiceStep; stepCounter_ = 0; }
        if (s.voiceLeading != seenLeading_) { seenLeading_ = s.voiceLeading; lastCount_ = 0; }

        // Inversion and voicing: decided now (smooth voice leading beats random inversion beats the menu).
        const int voicing = s.randomVoicing ? (int) (nextRandom() % 4u) : clampInt (s.voicing, 0, 3);
        int inversion = clampInt (s.inversion, 0, 3), octaveShift = 0;
        if (s.voiceLeading == 1)      bestInversion (s, note, voicing, inversion, octaveShift);
        else if (s.randomInversion)   inversion = (int) (nextRandom() % 4u);

        Chord full = buildChord (s, note, inversion, voicing, false);   // every voice, before the switches
        for (int i = 0; i < full.count; ++i) full.pitch[i] += octaveShift;   // smooth voice leading only; always inside 0..127
        lastCount_ = full.count;
        for (int i = 0; i < 4; ++i) lastPitch_[i] = i < full.count ? full.pitch[i] : -1;

        // Which of the chord's notes take part (the switches), then Voice Step, then Chance.
        int cand[4], nc = 0;
        for (int i = 0; i < full.count; ++i)
            if (s.voiceOn[full.voice[i]]) cand[nc++] = i;

        bool play[4] = { false, false, false, false };
        if (nc > 0 && s.voiceStep != 0)
        {
            int pos = 0;
            const int c = stepCounter_++;
            switch (s.voiceStep)
            {
                case 1:  pos = c % nc; break;                                         // up
                case 2:  pos = nc - 1 - (c % nc); break;                              // down
                case 3:  { const int period = nc > 1 ? 2 * nc - 2 : 1; const int m = c % period;
                           pos = m < nc ? m : 2 * nc - 2 - m; break; }               // up and down
                default: pos = (int) (nextRandom() % (uint32_t) nc); break;           // random
            }
            const int i = cand[pos];
            play[i] = roll (s.chance[full.voice[i]]);                                 // a miss is a rest
        }
        else if (nc > 0)
        {
            bool any = false;
            for (int k = 0; k < nc; ++k)
            {
                const int i = cand[k];
                play[i] = roll (s.chance[full.voice[i]]);
                any = any || play[i];
            }
            if (! any)                                                                // never silent: the likeliest voice
            {
                int bi = cand[0];
                for (int k = 1; k < nc; ++k)
                    if (s.chance[full.voice[cand[k]]] > s.chance[full.voice[bi]]) bi = cand[k];
                play[bi] = true;
            }
        }

        Chord c;
        c.input = full.input; c.root = full.root; c.quality = full.quality; c.borrowedFrom = full.borrowedFrom;
        for (int i = 0; i < full.count; ++i)
            if (play[i]) { c.pitch[c.count] = full.pitch[i]; c.voice[c.count] = full.voice[i]; ++c.count; }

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
        return c;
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
        forgetMemory();   // transport stop / reset: voice step starts again, voice leading forgets the last chord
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
