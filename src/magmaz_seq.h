// magmaz_seq.h - eight steps, three rows: the pitch, the strength and the time of every step.
//
// SPDX-License-Identifier: MIT (all code here is original to GreasyCratez)
//
// It plays the five voices the way a second pair of hands would, so every step goes to the next voice in the rotation
// and an eight-step pattern keeps landing on other voices. Off (the default) it does nothing at all: notes pass it by,
// no block is split and no voice is touched, so a project made before 0.2.0 plays exactly as it did.
//
//   Pitch      semitones added to every key that is held
//   Strength   how hard the step plays: 100 = as hard as the key, 0 = silent. Str Amount is how much the row counts;
//              the same row can also darken (Str Cutoff) and shorten (Str Decay) the weaker steps
//   Time       how long the step lasts, a quarter to four times. Time Amount is how much the row counts.
//              With Time Fit on, the steps share the loop out between them, so an uneven row still ends on the beat
//   Gate       Play, Slide (tied to the step before, the pitch moves), Rest, Skip (left out of the loop)
//
// Time is counted in beats from the first key, at the MPC's tempo; what is left over is carried on, so it cannot drift.
// Real-time: no allocation, no locks, a bounded amount of work per step.
#ifndef MAGMAZ_SEQ_H
#define MAGMAZ_SEQ_H

#include "magmaz_engine.h"

namespace mg {

class Seq
{
public:
    enum Run { kOff = 0, kKeys, kLatch };
    enum Order { kFwd = 0, kBwd, kPendulum, kShuffle };
    enum Kind { kPlay = 0, kSlide, kRest, kSkip };

    bool on() const { return run_ != kOff; }
    int  step() const { return lamp_; }                                        // the step that plays now, 1..8; 0 = none

    // After a load: nothing is held, and the settings are taken as they are.
    void reset(Engine& e, const float* s)
    {
        std::memcpy(s_, s, sizeof s_);
        run_ = pick(s_run, 3);
        nKeys_ = down_ = nSound_ = 0;
        running_ = open_ = joins_ = pedal_ = false; lamp_ = 0;
        e.setSequenced(on());
    }

    // Once a block, before its MIDI.
    void settings(Engine& e, const float* s, double fs, double bpm, bool playing)
    {
        std::memcpy(s_, s, sizeof s_);
        beat_ = 60.0 / (bpm > 20.0 && bpm < 999.0 ? bpm : 120.0) * fs;
        fs_ = fs;
        const int run = pick(s_run, 3);
        if (run != run_) {
            const bool was = on();
            run_ = run;
            if (was != on()) {                                                 // the keys change hands: from the voices to here, or back
                stop(e);
                e.allOff();
                e.setSequenced(on());
                if (on() && nKeys_ > 0) start(e);
                if (!on()) { dropLifted(e); e.setPedal(pedal_); }
            }
            else if (run_ == kKeys && !pedal_) dropLifted(e);                             // Latch to Keys: only what is really held stays
        }
        if (playing != playing_) {
            playing_ = playing;
            if (running_ && playing) { hush(e); start(e); }                    // PLAY: step 1 on the downbeat
            else if (!playing && run_ == kLatch) { stop(e); nKeys_ = 0; }      // STOP also ends a latched pattern
        }
    }

    // ---- keys. Kept in both states, so switching on under a held chord starts with that chord. ----
    void keyDown(Engine& e, int note, int vel, int ch)
    {
        const bool fresh = down_ == 0;
        ++down_;
        if (on() && run_ == kLatch && fresh && running_ && !pedal_) {
            for (int i = 0; i < nKeys_; ++i)
                if (keys_[i].note == note) { stop(e); nKeys_ = 0; return; }    // a latched key pressed again: stop
            nKeys_ = 0;                                                        // a new chord takes over, in time
            if (joining()) hush(e);
        }
        for (int i = 0; i < nKeys_; ++i)
            if (keys_[i].note == note && keys_[i].ch == ch) { keys_[i].down = true; keys_[i].vel = vel; return; }
        if (nKeys_ == kMaxKeys) { silence(e, keys_[0]); removeAt(0); }
        Held& k = keys_[nKeys_++];
        k.note = note; k.ch = ch; k.vel = vel; k.down = true;
        if (!on()) return;
        if (!running_) start(e);
        else if (joining()) { play(e, k); open_ = true; }                      // the rest of a rolled chord joins its step
    }

    void keyUp(Engine& e, int note, int ch)
    {
        if (down_ > 0) --down_;
        for (int i = nKeys_ - 1; i >= 0; --i) {
            if (keys_[i].note != note || !keys_[i].down || (ch >= 0 && keys_[i].ch != ch)) continue;
            keys_[i].down = false;
            if (!pedal_ && run_ != kLatch) drop(e, i);
            return;
        }
    }

    void pedal(Engine& e, bool down)
    {
        if (down == pedal_) return;
        pedal_ = down;
        if (!down && run_ != kLatch) dropLifted(e);
    }

    void allOff(Engine& e) { stop(e); nKeys_ = down_ = 0; pedal_ = false; }

    // The key a sounding note came from (its own pressure still belongs to that key).
    int keyOf(int note) const
    {
        for (int i = 0; i < nSound_; ++i) if (sound_[i].note == note) return sound_[i].key;
        return note;
    }

    // ---- time ----
    // What is due now: at most one gate and one step a call.
    void due(Engine& e)
    {
        if (!running_) return;
        if (open_ && gate_ <= kNow) hush(e);
        if (left_ <= kNow) next(e);
    }
    // Frames until something is due, at least 1, at most n.
    int frames(int n) const
    {
        if (!running_) return n;
        const double b = (open_ && gate_ < left_ ? gate_ : left_) * beat_;
        if (b >= (double)n) return n;
        const int f = (int)std::ceil(b);
        return f < 1 ? 1 : f;
    }
    void pass(int n)
    {
        if (!running_) return;
        const double b = (double)n / beat_;
        left_ -= b; gate_ -= b; since_ += (double)n;
    }

private:
    static constexpr int kMaxKeys = kVoices;
    static constexpr int kMaxCycle = 2 * kSteps;
    static constexpr double kNow = 1.0e-9;
    struct Held { int note = 0, ch = 0, vel = 100; bool down = false; };
    struct Sound { int note = 0, ch = 0, key = 0; };

    int   pick(int p, int n) const { const int v = (int)(s_[p] + 0.5f); return v < 0 ? 0 : (v >= n ? n - 1 : v); }
    float part(int p) const { return s_[p] * 0.01f; }
    int   length() const { const int n = pick(s_len, kSteps + 1); return n < 1 ? 1 : n; }
    int   kind(int step) const { return pick(stepParam(step, 3), 4); }
    // How long a step wants to be, 1 = one step of the rate. Position in the loop decides the swing.
    double weight(int at) const
    {
        const float oct = (s_[stepParam(list_[at], 2)] - 50.0f) * 0.04f * part(s_tamt);
        const double t = oct == 0.0f ? 1.0 : (double)fastExp2(oct);
        const double sw = (double)part(s_swing) * 0.5;
        return t * ((at & 1) ? 1.0 - sw : 1.0 + sw);
    }

    void start(Engine& e)
    {
        running_ = true; open_ = joins_ = false;
        left_ = gate_ = since_ = 0.0;
        at_ = 0; n_ = 0; mask_ = -1;
        if (e.rotationResets()) e.restartRotation();
    }
    void stop(Engine& e) { hush(e); running_ = joins_ = false; lamp_ = 0; }
    void hush(Engine& e) { if (nSound_ > 0) e.liftAll(); nSound_ = 0; open_ = false; }

    // The order of one trip round the loop. Shuffle plays every step once a trip, so the loop keeps its length.
    void build(int order, int len)
    {
        n_ = 0;
        for (int i = 0; i < len; ++i) {
            const int s = order == kBwd ? len - 1 - i : i;
            if (kind(s) != kSkip) list_[n_++] = s;
        }
        if (order == kPendulum) {                                              // there and back, the two ends once
            const int top = n_;
            for (int i = top - 2; i > 0; --i) list_[n_++] = list_[i];
        }
        if (order == kShuffle)
            for (int i = n_ - 1; i > 0; --i) std::swap(list_[i], list_[(int)(dice_.next() % (uint32_t)(i + 1))]);
    }

    void next(Engine& e)
    {
        // The loop is laid out anew at its start, and when Steps, Order or a Skip changed under way.
        const int order = pick(s_order, 4), len = length();
        int mask = order | len << 2;
        for (int s = 0; s < len; ++s) if (kind(s) == kSkip) mask |= 64 << s;
        const bool changed = mask != mask_;
        if (changed || at_ >= n_) {
            const bool under = changed && mask_ >= 0 && at_ < n_ && at_ > 0;
            const int last = under ? list_[at_ - 1] : -1, was = at_;
            mask_ = mask;
            build(order, len);
            at_ = 0;
            if (under) {                                                       // go on after the step that has just played
                for (int i = was - 1; i < n_; ++i) if (list_[i] == last) { at_ = i + 1; break; }
                if (at_ == 0) for (int i = 0; i < n_; ++i) if (list_[i] == last) { at_ = i + 1; break; }
                if (at_ >= n_) at_ = 0;
            }
            units_ = (double)(n_ - at_);
        }
        const double rate = rateBeats(pick(s_rate, kRates));
        if (n_ == 0) { hush(e); lamp_ = 0; left_ += rate; return; }            // every step is skipped
        if (at_ == 0 && pick(s_voices, 2) == 1) e.restartRotation();

        double len1 = weight(at_);
        if (s_[s_fit] >= 0.5f) {
            // the steps that are left share out the time that is left: turning a knob under way still ends on the beat
            double sum = 0.0;
            for (int i = at_; i < n_; ++i) sum += weight(i);
            len1 *= units_ / sum;
            units_ -= len1;
        }
        else units_ = (double)(n_ - at_ - 1);
        const int step = list_[at_++];
        const double beats = len1 * rate;
        left_ += beats;
        if (left_ < kNow) left_ = kNow;
        since_ = 0.0;
        lamp_ = step + 1;

        const int k = kind(step);
        joins_ = k != kRest;
        if (k == kRest) { hush(e); return; }
        offset_ = (int)std::lround(s_[stepParam(step, 0)]);
        const float hard = 1.0f - part(s_samt) * (1.0f - part(stepParam(step, 1)));
        e.setStrength(hard * hard, part(s_scut) * (hard - 1.0f) * 5.0f, fastExp2(part(s_sdec) * (hard - 1.0f) * 5.0f));
        if (k == kSlide && open_ && nSound_ == nKeys_) {
            for (int i = 0; i < nSound_; ++i) {
                const int to = shifted(keys_[i].note);
                e.slideNote(sound_[i].note, to, sound_[i].ch);
                sound_[i].note = to; sound_[i].key = keys_[i].note;
            }
            e.slidesDone();
        } else {
            hush(e);
            for (int i = 0; i < nKeys_; ++i) play(e, keys_[i]);
        }
        open_ = nSound_ > 0;
        // A step that the next one slides out of stays open until then.
        const int after = at_ < n_ ? kind(list_[at_]) : order == kShuffle ? (int)kPlay : kind(list_[0]);
        gate_ = after == kSlide ? left_ + 1.0 : beats * (double)part(s_gate);
    }

    bool joining() const { return joins_ && gate_ > kNow && since_ < 0.05 * fs_; }
    int  shifted(int note) const { const int n = note + offset_; return n < 0 ? 0 : (n > 127 ? 127 : n); }
    void play(Engine& e, const Held& k)
    {
        if (nSound_ >= kMaxKeys) return;
        Sound& o = sound_[nSound_++];
        o.note = shifted(k.note); o.ch = k.ch; o.key = k.note;
        e.noteOn(o.note, k.vel, k.ch);
    }
    void silence(Engine& e, const Held& k)
    {
        for (int i = 0; i < nSound_; ++i)
            if (sound_[i].key == k.note && sound_[i].ch == k.ch) {
                e.noteOff(sound_[i].note, sound_[i].ch);
                for (int j = i + 1; j < nSound_; ++j) sound_[j - 1] = sound_[j];
                --nSound_;
                return;
            }
    }
    void removeAt(int i) { for (; i + 1 < nKeys_; ++i) keys_[i] = keys_[i + 1]; --nKeys_; }
    void drop(Engine& e, int i)
    {
        const Held k = keys_[i];
        removeAt(i);
        if (!on()) return;
        if (nKeys_ == 0) stop(e);
        else silence(e, k);
    }
    void dropLifted(Engine& e) { for (int i = nKeys_ - 1; i >= 0; --i) if (!keys_[i].down) drop(e, i); }

    float  s_[kSeqParams] = {};
    double fs_ = 44100.0, beat_ = 22050.0;                                     // frames in a beat
    double left_ = 0.0, gate_ = 0.0, since_ = 0.0;                             // beats to the next step, beats of gate; frames since the step
    double units_ = 0.0;                                                       // Time Fit: what is left of this trip, in steps
    int    run_ = kOff, lamp_ = 0, offset_ = 0;
    int    list_[kMaxCycle] = {}, n_ = 0, at_ = 0, mask_ = -1;
    bool   running_ = false, open_ = false, joins_ = false, pedal_ = false, playing_ = false;
    Held   keys_[kMaxKeys];
    int    nKeys_ = 0, down_ = 0;
    Sound  sound_[kMaxKeys];
    int    nSound_ = 0;
    Rng    dice_;
};

} // namespace mg

#endif // MAGMAZ_SEQ_H
