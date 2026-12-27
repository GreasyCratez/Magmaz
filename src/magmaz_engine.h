// magmaz_engine.h - the Magmaz synthesizer: five voices that take turns.
//
// SPDX-License-Identifier: MIT (all code here is original to GreasyCratez)
//
//  per voice (x 5), each with its own random courses, LFO and two envelopes:
//
//    note + glide + Haze + Magma + Tremor - Ember ----+
//                                                     v
//    phase bend (Phase, Env, LFO) ---------------> oscillator --+
//                                                  sub (sine/sq)+--> Osc Level --> [Ruins] --> filter --> [Ruins]
//                                                  pink noise --+    (overdrive      pre       24 dB LP     post
//                                                  + Ash puffs       past half)                36 dB BP
//        --> amp envelope x velocity x Ash --> pan (Dusk, Env, LFO, the voice's own Pan) --+
//                                                                                          |
//    sum of five --> stereo drive (scoop + bent clipper) --> plate --> Level --> ceiling --+--> out
//
//  Control work (envelopes, LFOs, random courses, filter coefficients) runs every 16 samples or at a MIDI event,
//  whichever comes first; gains, cutoff and phase bend glide sample by sample in between.
#ifndef MAGMAZ_ENGINE_H
#define MAGMAZ_ENGINE_H

#include "magmaz_dsp.h"
#include "magmaz_params.h"

#include <cstring>

namespace mg {

enum Mode { kForward = 0, kBackward, kRandom, kStaccato, kLegato, kMono };
enum CharIndex { cHaze = 0, cMagma, cTremor, cEmber, cAsh, cScree, cDusk, cRuins };

// ---- knob laws, shared with the value texts ------------------------------------------------------------------
inline float cutoffHz(float knob)  { return 20.0f * fastExp2(knob * 0.098f); }                 // 20 Hz .. 17.8 kHz
inline float attackSec(float knob) { return 0.001f * fastExp2(knob * 0.1329f); }               // 1 ms .. 10 s
inline float decaySec(float knob)  { return 0.004f * fastExp2(knob * 0.1229f); }               // 4 ms .. 20 s
inline float releaseSec(float knob){ return knob >= 99.5f ? 3600.0f : 0.004f * fastExp2(knob * 0.1288f); }  // .. 30 s, then an hour
inline float lfoHz(float knob, bool fast)                                                      // C to C, six octaves and a bit
{
    return fast ? 1.0219f * fastExp2(knob * 0.06f) : 0.06387f * fastExp2(knob * 0.0623f);
}
inline float glideSecPerOct(float knob) { return knob < 0.5f ? 0.0f : 0.004f * fastExp2(knob * 0.0955f); }   // 4 ms .. 3 s

constexpr int kEnvDivs = 17, kLfoDivs = 18;
inline float envBeats(int i)
{
    static const float k[kEnvDivs] = { 0.0f, 0.0625f, 1.0f / 12, 0.125f, 1.0f / 6, 0.25f, 1.0f / 3, 0.375f, 0.5f,
                                       2.0f / 3, 0.75f, 1.0f, 4.0f / 3, 1.5f, 2.0f, 4.0f, 8.0f };
    return k[i < 0 ? 0 : (i >= kEnvDivs ? kEnvDivs - 1 : i)];
}
inline const char* envDivName(int i)
{
    static const char* k[kEnvDivs] = { "0", "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8",
                                       "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/1", "2/1" };
    return k[i < 0 ? 0 : (i >= kEnvDivs ? kEnvDivs - 1 : i)];
}
inline float lfoBeats(int i)
{
    static const float k[kLfoDivs] = { 32.0f, 16.0f, 8.0f, 6.0f, 4.0f, 3.0f, 8.0f / 3, 2.0f, 1.5f, 4.0f / 3, 1.0f,
                                       0.75f, 2.0f / 3, 0.5f, 0.375f, 1.0f / 3, 0.25f, 0.125f };
    return k[i < 0 ? 0 : (i >= kLfoDivs ? kLfoDivs - 1 : i)];
}
inline const char* lfoDivName(int i)
{
    static const char* k[kLfoDivs] = { "8 bars", "4 bars", "2 bars", "1/1.", "1/1", "1/2.", "1/1T", "1/2", "1/4.", "1/2T",
                                       "1/4", "1/8.", "1/4T", "1/8", "1/16.", "1/8T", "1/16", "1/32" };
    return k[i < 0 ? 0 : (i >= kLfoDivs ? kLfoDivs - 1 : i)];
}
inline int divIndex(float knob, int n) { return (int)(knob * 0.01f * (float)(n - 1) + 0.5f); }

// Expression that belongs to one note. In ordinary MIDI every voice gets the same values.
struct Touch
{
    float bend = 0.0f;                            // semitones
    float chars = 0.0f, cut = 0.0f, lfo = 0.0f;   // -1..1, already scaled by the Touch knobs
    float ruins = 0.0f, phase = 0.0f;             // -1..1
    float level = 1.0f, vib = 0.0f;               // gain, 0..1
};

class Engine
{
public:
    static constexpr int kCtl = 16;
    static constexpr int kNoiseLen = 1 << 16;

    // The one place that takes memory. Call it from a constructor.
    Engine()
    {
        plate_.allocate();
        noise_.assign((size_t)kNoiseLen, 0.0f);
        Rng r; r.s = 0x1234ABCDu;
        float b0 = 0, b1 = 0, b2 = 0, pk = 0;
        for (int i = -4096; i < kNoiseLen; ++i) {                              // pink: three one-poles over white
            const float wn = r.bi();
            b0 = 0.99765f * b0 + wn * 0.0990460f;
            b1 = 0.96300f * b1 + wn * 0.2965164f;
            b2 = 0.57000f * b2 + wn * 1.0526913f;
            if (i >= 0) { noise_[(size_t)i] = b0 + b1 + b2 + wn * 0.1848f; pk += noise_[(size_t)i] * noise_[(size_t)i]; }
        }
        const float g = 0.35f / std::sqrt(pk / (float)kNoiseLen);
        for (float& x : noise_) x *= g;
        defaults(v_);
        prepare(44100.0);
    }

    void prepare(double sampleRate)                                            // no allocation
    {
        fs_ = (float)(sampleRate > 1000.0 ? sampleRate : 44100.0);
        plate_.prepare(fs_);
        dcC_ = 1.0f - fastExp2(-1.4427f * 2.0f * kPi * 8.0f / fs_);
        drvLp_ = 1.0f - fastExp2(-1.4427f * 2.0f * kPi * std::min(9500.0f, 0.4f * fs_) / fs_);
        reset();
    }

    void reset()
    {
        for (int i = 0; i < kVoices; ++i) {
            Voice& o = vc_[i];
            o = Voice();
            o.rng.s = (0x9E3779B9u * (uint32_t)(i * 2 + 1)) ^ 0x51ED270Bu;
            for (int k = 0; k < 8; ++k) o.rng.next();
            o.osc.reset(0.13f + 0.17f * (float)i);
            o.lfoPhase = 0.2f * (float)i;
            o.noisePos = (o.rng.next() >> 8) & (uint32_t)(kNoiseLen - 1);
            o.vol1 = o.rng.bi(); o.vol2 = o.rng.bi();
            o.wow1.seed(o.rng); o.wow2.seed(o.rng); o.flt1.seed(o.rng); o.flt2.seed(o.rng); o.ashV.seed(o.rng); o.ashC.seed(o.rng);
            o.driftK = 0.35f + 0.65f * o.rng.uni();
            if (o.rng.bi() < 0.0f) o.driftK = -o.driftK;
            o.centre = 45.0f + 30.0f * o.rng.uni();
        }
        nKeys_ = 0; next_ = 0; lastPick_ = -1; lastNote_ = -1.0f; graceLeft_ = -1.0f; pedal_ = false;
        lastMode_ = (int)v_[p_mode];
        drive_.reset();
        plate_.reset();
        lfoMax_ = lfoMin_ = 0.0f;
        snap_ = true;
    }

    void setParams(const float* v) { std::memcpy(v_, v, sizeof v_); }
    void setTransport(bool playing, bool ppqValid, double ppq, double bpm)
    {
        playing_ = playing && ppqValid; ppq_ = ppq;
        bpm_ = bpm > 20.0 && bpm < 999.0 ? (float)bpm : 120.0f;
    }
    void setWheel(float w) { wheel_ = clampf(w, 0.0f, 1.0f); }
    void setVoiceTouch(int v, const Touch& t) { vc_[v].touch = t; }

    int  voiceNote(int v) const    { return vc_[v].note; }
    int  voiceChannel(int v) const { return vc_[v].ch; }
    bool voiceGate(int v) const    { return vc_[v].gate; }
    float voiceLevel(int v) const  { return vc_[v].amp.v * vc_[v].velGain; }   // for the skin's meters (phase 2)
    float voicePan(int v) const    { return vc_[v].panNow; }
    float voicePitch(int v) const  { return vc_[v].pitchNow; }                 // semitones, everything included
    float voiceEnv(int v) const    { return vc_[v].amp.v; }

    // ---------------------------------------------------------------------------------------- notes ----
    void noteOn(int note, int vel, int ch = 0)
    {
        checkMode();
        const int m = lastMode_;
        if (m < kStaccato) { rotateOn(note, vel, ch); return; }
        // unison: remember the key, then deal the voices out over the keys that are down
        removeKey(note, ch);
        if (nKeys_ >= kMaxKeys) removeAt(0);
        const bool first = nKeys_ == 0;
        keys_[nKeys_].note = note; keys_[nKeys_].ch = ch; keys_[nKeys_].vel = vel; keys_[nKeys_].down = true;
        ++nKeys_;
        graceLeft_ = -1.0f;
        deal(m != kLegato || first);
    }

    void noteOff(int note, int ch = -1)
    {
        checkMode();
        if (lastMode_ < kStaccato) {
            for (int i = 0; i < kVoices; ++i) {
                Voice& o = vc_[i];
                if (o.gate && !o.held && o.note == note && (ch < 0 || o.ch == ch)) {
                    if (pedal_) o.held = true;
                    else release(i);
                    break;
                }
            }
            return;
        }
        for (int i = nKeys_ - 1; i >= 0; --i) {
            if (keys_[i].note != note || !keys_[i].down || (ch >= 0 && keys_[i].ch != ch)) continue;
            if (pedal_) { keys_[i].down = false; return; }
            removeAt(i);
            keysChanged();
            return;
        }
    }

    void setPedal(bool down)
    {
        if (down == pedal_) return;
        pedal_ = down;
        if (down) return;
        for (int i = 0; i < kVoices; ++i) if (vc_[i].held) release(i);
        bool any = false;
        for (int i = nKeys_ - 1; i >= 0; --i) if (!keys_[i].down) { removeAt(i); any = true; }
        if (any) keysChanged();
    }

    void allOff()
    {
        nKeys_ = 0; graceLeft_ = -1.0f; pedal_ = false;
        for (int i = 0; i < kVoices; ++i) release(i);
    }

    // ------------------------------------------------------------------- for the sequencer (magmaz_seq.h) ----
    // While it plays, the step's strength scales every note that starts. Never set otherwise: all of this is idle then.
    void setSequenced(bool on) { sequenced_ = on; }
    void setStrength(float gain, float cutOct, float decMul) { stGain_ = gain; stCut_ = cutOct; stDec_ = decMul; }
    bool rotationResets() const { return v_[p_rr_reset] >= 0.5f; }
    void restartRotation() { next_ = 0; }
    void liftAll()                                                             // the step's gate closes
    {
        nKeys_ = 0; graceLeft_ = -1.0f;
        for (int i = 0; i < kVoices; ++i) if (vc_[i].gate) release(i);
    }
    // A sounding note moves to another pitch without a new attack: at the Glide rate, or in 60 ms with Glide off.
    void slideNote(int from, int to, int ch)
    {
        for (int i = 0; i < nKeys_; ++i) if (keys_[i].note == from && keys_[i].ch == ch) keys_[i].note = to;
        for (int i = 0; i < kVoices; ++i) {
            Voice& o = vc_[i];
            if (!o.gate || o.note != from || o.ch != ch || o.slid) continue;
            o.note = to; o.target = (float)to; o.slid = true;
            o.slideRate = std::fabs(o.target - o.pitch) * (1.0f / 0.06f);
            strike(o, o.vel);
            lastNote_ = (float)to;
            if (lastMode_ < kStaccato) break;                                  // rotation: one voice a note
        }
    }
    void slidesDone() { for (int i = 0; i < kVoices; ++i) vc_[i].slid = false; }

    // ---------------------------------------------------------------------------------------- audio ----
    void process(float* outL, float* outR, int n)
    {
        checkMode();
        for (int done = 0; done < n; ) {
            const int m = std::min(kCtl, n - done);
            block(outL + done, outR + done, m);
            done += m;
            ppq_ += (double)m * (double)bpm_ / (60.0 * (double)fs_);
        }
    }

private:
    struct Voice
    {
        // note
        int note = 60, ch = 0;
        bool gate = false, held = false, started = false;
        int vel = 100; bool slid = false; float slideRate = 0.0f, stDec = 1.0f;   // the sequencer's
        float target = 60.0f, pitch = 60.0f, velGain = 1.0f, velCut = 0.0f, velTarget = 1.0f;
        // sound
        Osc osc; SubOsc sub; SoftClip od; Folder fold; Svf f1, f2, f3;
        float nLp = 0.0f, dc = 0.0f;
        uint32_t noisePos = 0;
        Env amp, mod;
        // the values the sample loop glides between; k < 0 = take the first control values as they are
        float g = 0.1f, gain = 0.0f, panL = 0.7f, panR = 0.7f, k = -1.0f, foldA = 0.0f, inc = 0.001f, noiseG = 0.0f;
        WaveMix mix;
        float level = 0.8f, on = 1.0f, ruinS = 0.0f, phaseS = 0.0f;
        // chance
        Rng rng;
        float hazeR = 0.0f, scA = 0.0f, scD = 0.0f, scR = 0.0f;
        Wander wow1, wow2, flt1, flt2, ashV, ashC;
        float emberT = 1.0f, emberLen = 0.2f, emberDep = 0.0f, emberWait = 0.5f;
        float puffT = 1.0f, puffLen = 0.1f, puffDep = 0.0f, puffWait = 0.4f;
        float driftK = 0.0f, centre = 60.0f;
        // LFO
        float lfoPhase = 0.0f, lfoOut = 0.0f, vol0 = 0.0f, vol1 = 0.0f, vol2 = 0.0f;
        int lfoHalf = 0;
        Touch touch, tsm;
        float panNow = 0.0f, pitchNow = 60.0f;
    };
    struct Key { int note = 0, ch = 0, vel = 100; bool down = false; };
    static constexpr int kMaxKeys = 16;

    float knob(int p) const { return v_[p] * 0.01f; }
    bool enabled(int v) const { return v_[voiceParam(v, 0)] >= 0.5f; }
    // global knob + this voice's trim
    float character(int v, int c) const { return clampf((v_[p_haze + c] + v_[trimParam(v, c)]) * 0.01f, 0.0f, 1.0f); }

    void checkMode()
    {
        const int m = (int)v_[p_mode];
        if (m == lastMode_) return;
        const bool family = (m < kStaccato) != (lastMode_ < kStaccato);
        lastMode_ = m;
        if (family) { nKeys_ = 0; graceLeft_ = -1.0f; for (int i = 0; i < kVoices; ++i) release(i); }
        else if (m >= kStaccato && nKeys_ > 0) deal(false);
    }

    void release(int i) { vc_[i].gate = false; vc_[i].held = false; vc_[i].amp.gateOff(); vc_[i].mod.gateOff(); }

    void strike(Voice& o, int vel)
    {
        const float vf = (float)vel * (1.0f / 127.0f);
        o.velTarget = 1.0f - knob(p_vel_amp) * (1.0f - vf * vf);
        o.velCut = knob(p_vel_cut) * (vf - 0.6f) * 6.0f;
        o.stDec = 1.0f;
        if (sequenced_) { o.velTarget *= stGain_; o.velCut += stCut_; o.stDec = stDec_; }
    }

    void startNote(int i, int note, int vel, int ch, bool trigger)
    {
        Voice& o = vc_[i];
        o.note = note; o.ch = ch;
        o.target = (float)note;
        // each voice glides from the note it played last, as five separate synths would
        if (!o.started) { o.pitch = lastNote_ >= 0.0f ? lastNote_ : (float)note; o.started = true; }
        if (v_[p_glide] < 0.5f) o.pitch = (float)note;
        lastNote_ = (float)note;
        o.vel = vel; o.slideRate = 0.0f;
        strike(o, vel);
        o.hazeR = o.rng.bi();                                                  // a new detune with every key press
        o.gate = true; o.held = false;
        if (!trigger) return;
        o.scA = o.rng.bi(); o.scD = o.rng.bi(); o.scR = o.rng.bi();
        if (o.amp.idle()) {
            // from silence: nothing old may leak into the new note
            o.velGain = o.velTarget;
            o.f1.reset(); o.f2.reset(); o.f3.reset(); o.od.reset(); o.fold.reset(); o.dc = 0.0f;
            const float r = knob(p_reso);
            o.f2.s1 = o.f3.s1 = 0.02f * r * r * r * r;                         // a nudge, so a wide-open filter starts to sing
            o.gain = 0.0f; o.k = -1.0f;
        }
        if (v_[p_lfo_trig] >= 0.5f) { o.lfoPhase = 0.0f; o.lfoHalf = 0; }
        o.amp.gateOn();
        o.mod.gateOn();
    }

    void rotateOn(int note, int vel, int ch)
    {
        if (v_[p_rr_reset] >= 0.5f && !sequenced_) {                          // all keys up: start again at voice 1
            bool any = false;
            for (int i = 0; i < kVoices; ++i) any = any || vc_[i].gate;
            if (!any) next_ = 0;
        }
        // The next voice in the rotation takes the note. A voice whose key is still down is passed over while a
        // free one is left, so a held chord is not eaten; with every voice busy the rotation steals in turn.
        int order[kVoices];
        const int m = lastMode_;
        for (int k = 0; k < kVoices; ++k)
            order[k] = m == kBackward ? (next_ - k + 2 * kVoices) % kVoices : (next_ + k) % kVoices;
        if (m == kRandom)
            for (int k = kVoices - 1; k > 0; --k) {
                const int j = (int)(dice_.next() % (uint32_t)(k + 1));
                std::swap(order[k], order[j]);
            }
        int pick = -1;
        for (int pass = 0; pass < 3 && pick < 0; ++pass)                       // free, then only held by the pedal, then any
            for (int k = 0; k < kVoices; ++k) {
                const int i = order[k];
                if (!enabled(i)) continue;
                if (pass == 0 && vc_[i].gate) continue;
                if (pass == 1 && vc_[i].gate && !vc_[i].held) continue;
                if (m == kRandom && pass == 0 && i == lastPick_ && moreFree(i)) continue;
                pick = i; break;
            }
        if (pick < 0) return;                                                  // every voice is switched off
        lastPick_ = pick;
        next_ = m == kBackward ? (pick + kVoices - 1) % kVoices : (pick + 1) % kVoices;
        startNote(pick, note, vel, ch, true);
    }
    bool moreFree(int except) const
    {
        for (int i = 0; i < kVoices; ++i) if (i != except && enabled(i) && !vc_[i].gate) return true;
        return false;
    }

    void removeAt(int i) { for (; i + 1 < nKeys_; ++i) keys_[i] = keys_[i + 1]; --nKeys_; }
    void removeKey(int note, int ch) { for (int i = nKeys_ - 1; i >= 0; --i) if (keys_[i].note == note && keys_[i].ch == ch) removeAt(i); }

    // A key went up in a unison mode. With Grace on, the voices wait a moment before they regroup, so a chord let go
    // with untidy fingers fades as a chord instead of jumping to its last note.
    void keysChanged()
    {
        if (nKeys_ == 0) { graceLeft_ = -1.0f; for (int i = 0; i < kVoices; ++i) release(i); return; }
        if (v_[p_grace] >= 0.5f && lastMode_ != kMono) graceLeft_ = 0.09f;
        else deal(false);
    }

    void deal(bool retrigger)
    {
        if (nKeys_ == 0) return;
        int who[kVoices], n = 0;
        for (int i = 0; i < kVoices; ++i) if (enabled(i)) who[n++] = i;
        if (n == 0) return;
        const int notes = lastMode_ == kMono ? 1 : std::min(nKeys_, n);
        for (int j = 0; j < n; ++j) {
            const Key& k = keys_[nKeys_ - notes + j % notes];                  // the latest keys win
            Voice& o = vc_[who[j]];
            const bool trig = retrigger || !o.gate;
            if (trig || o.note != k.note || o.ch != k.ch) startNote(who[j], k.note, k.vel, k.ch, trig);
        }
    }

    // ------------------------------------------------------------------------------------- control ----
    float lfoShape(Voice& o, int shape)
    {
        const float p = o.lfoPhase;
        switch (shape) {
            case 0: return sin2pi(p);
            case 1: return 1.0f - 2.0f * p;                                    // falls
            case 2: return 2.0f * p - 1.0f;                                    // rises
            case 3: return p < 0.5f ? 1.0f : -1.0f;
            default: {                                                          // Volcano: two random values a cycle, slewed
                const int h = p < 0.5f ? 0 : 1;
                if (h != o.lfoHalf) { o.lfoHalf = h; o.vol1 = o.vol2; o.vol2 = o.rng.bi(); }
                const float t = 2.0f * p - (float)h;
                return o.vol1 + (o.vol2 - o.vol1) * t * t * (3.0f - 2.0f * t);
            }
        }
    }

    void envTimes(const Voice& o, int pa, bool loop, float trackAmt, float scree, float sus, float& a, float& d, float& r) const
    {
        const float ka = v_[pa], kd = v_[pa + 1], kr = v_[pa + 3];
        const bool clk = v_[p_env_clk] >= 0.5f;
        if (clk) {
            const float beat = 60.0f / bpm_;
            a = std::max(0.001f, envBeats(divIndex(ka, kEnvDivs)) * beat);
            d = std::max(0.004f, envBeats(divIndex(kd, kEnvDivs)) * beat);
            r = kr >= 99.5f ? 3600.0f : std::max(0.004f, envBeats(divIndex(kr, kEnvDivs)) * beat);
        } else {
            a = attackSec(ka); d = decaySec(kd); r = releaseSec(kr);
            if (loop) {
                // at its shortest the loop runs at C1, 32.7 Hz, and a raised sustain shortens both halves
                const float sh = std::max(1.0f - sus, 0.05f);
                a = std::max(a, 0.01529f) * sh; d = std::max(d, 0.01529f) * sh;
            }
        }
        if (scree > 0.0f) {
            // Attack and decay are scattered as a pair: only the one that is open, or both when both are shut.
            // On the clock the scatter moves in octaves, so the envelope stays in time.
            const bool aMin = ka < 0.5f, dMin = kd < 0.5f;
            const float w = 2.6f * scree;
            if (!aMin || dMin) a *= spread(aMin ? 2.2f * std::fabs(o.scA) : o.scA, w, clk);
            if (!dMin || aMin) d *= spread(dMin ? 2.2f * std::fabs(o.scD) : o.scD, w, clk);
            if (kr < 99.5f) r *= spread(o.scR, w, clk);
        }
        if (!clk && trackAmt != 0.0f) {
            const float t = fastExp2(-trackAmt * (o.pitch - 60.0f) * (1.0f / 12.0f));
            a *= t; d *= t;
            if (kr < 99.5f) r *= t;
        }
    }
    static float spread(float rnd, float w, bool clk)
    {
        float oct = rnd * w;
        if (clk) oct = (float)(int)(oct + (oct >= 0.0f ? 0.5f : -0.5f));
        return fastExp2(oct);
    }

    struct Block { float gT, gainT, plT, prT, kT, foldT, incT, noiseT, lvlT; };

    void control(int i, float dt, float smC, Block& b)
    {
        Voice& o = vc_[i];
        const bool first = o.k < 0.0f;
        const Touch& tt = o.touch;
        Touch& t = o.tsm;
        if (first) t = tt;
        else {
            const float tc = std::min(1.0f, dt * 90.0f);
            t.bend += (tt.bend - t.bend) * std::min(1.0f, dt * 400.0f);
            t.chars += tc * (tt.chars - t.chars); t.cut += tc * (tt.cut - t.cut); t.lfo += tc * (tt.lfo - t.lfo);
            t.ruins += tc * (tt.ruins - t.ruins); t.phase += tc * (tt.phase - t.phase);
            t.level += tc * (tt.level - t.level); t.vib += tc * (tt.vib - t.vib);
        }

        // glide: so long per octave, 10 % longer going down
        if (o.pitch != o.target) {
            const float spo = glideSecPerOct(v_[p_glide]);
            if (spo <= 0.0f && o.slideRate > 0.0f) {                            // a sequencer slide with Glide off
                const float mv = o.slideRate * dt;
                o.pitch = o.pitch < o.target ? std::min(o.target, o.pitch + mv) : std::max(o.target, o.pitch - mv);
            }
            else if (spo <= 0.0f) o.pitch = o.target;
            else if (o.pitch < o.target) o.pitch = std::min(o.target, o.pitch + 12.0f * dt / spo);
            else o.pitch = std::max(o.target, o.pitch - 12.0f * dt / (spo * 1.1f));
        }

        // envelopes
        float a, d, r;
        const bool aLoop = v_[p_ae_loop] >= 0.5f, mLoop = v_[p_me_loop] >= 0.5f;
        envTimes(o, p_ae_a, aLoop, knob(p_ae_track), character(i, cScree), knob(p_ae_s), a, d, r);
        if (o.stDec != 1.0f && !aLoop) { d *= o.stDec; r *= o.stDec; }           // Str Decay: weaker steps are shorter
        const float amp = o.amp.tick(dt, a, d, knob(p_ae_s), r, aLoop);
        envTimes(o, p_me_a, mLoop, knob(p_me_track), 0.0f, knob(p_me_s), a, d, r);
        if (o.stDec != 1.0f && !mLoop) { d *= o.stDec; r *= o.stDec; }
        const float env = o.mod.tick(dt, a, d, knob(p_me_s), r, mLoop);

        // LFO
        const float lfoMod = knob(p_m_lfo) * env * 5.0f + t.lfo * 4.0f;        // octaves
        float hz;
        const bool lclk = v_[p_lfo_clk] >= 0.5f;
        const float beats = lfoBeats(divIndex(v_[p_lfo_rate], kLfoDivs));
        if (lclk) hz = bpm_ / (60.0f * beats);
        else hz = lfoHz(v_[p_lfo_rate], v_[p_lfo_range] >= 0.5f) * fastExp2(knob(p_lfo_track) * (o.pitch - 60.0f) * (1.0f / 12.0f));
        hz *= fastExp2(lfoMod);
        if (lclk && playing_ && lfoMod == 0.0f && v_[p_lfo_trig] < 0.5f) {     // locked to the song position
            const double c = ppq_ / (double)beats + 0.2 * (double)i;
            o.lfoPhase = (float)(c - std::floor(c));
            if (o.lfoPhase >= 1.0f) o.lfoPhase = 0.0f;
        } else {
            o.lfoPhase += std::min(0.45f, hz * dt);
            if (o.lfoPhase >= 1.0f) o.lfoPhase -= 1.0f;
        }
        const float lfo = lfoShape(o, (int)v_[p_lfo_shape]);
        o.lfoOut = lfo;

        // ---- the characters that move the pitch ----
        const float press = std::max(0.0f, t.chars);
        const float haze = clampf(character(i, cHaze) + press, 0.0f, 1.0f);
        const float magma = clampf(character(i, cMagma) + press, 0.0f, 1.0f);
        const float trem = clampf(character(i, cTremor) + press, 0.0f, 1.0f);
        const float ember = clampf(character(i, cEmber) + press, 0.0f, 1.0f);
        float st = o.hazeR * haze * haze * 0.75f;                                                  // +-75 cents at the top
        const float w1 = o.wow1.tick(dt * 0.55f, o.rng), w2 = o.wow2.tick(dt * 1.35f, o.rng);
        st += (0.7f * w1 + 0.3f * w2) * magma * magma * 0.70f;                                     // tape wow
        const float f1 = o.flt1.tick(dt * 11.0f, o.rng), f2 = o.flt2.tick(dt * 23.0f, o.rng);
        st += (0.6f * f1 + 0.4f * f2) * trem * trem * 0.60f;                                       // tape flutter
        // Ember: now and then a finger on the reel. Bursts come sooner and pull harder as it opens (or as you press).
        if (o.emberT >= 1.0f) {
            o.emberWait -= dt * (0.25f + 1.6f * ember + 3.0f * press);
            if (o.emberWait <= 0.0f && ember > 0.0f) {
                o.emberT = 0.0f;
                o.emberLen = 0.12f + 0.38f * o.rng.uni();
                o.emberDep = 0.35f + 0.65f * o.rng.uni();
                o.emberWait = 0.25f + 1.0f * o.rng.uni();
            }
        } else {
            o.emberT += dt / o.emberLen;
            const float q = clampf(o.emberT, 0.0f, 1.0f);
            const float shp = 6.75f * q * (1.0f - q) * (1.0f - q);                                 // quick down, slow back
            st -= shp * o.emberDep * ember * ember * 4.0f;
        }
        // pressure the other way: the voices part into a chord round voice 3
        static const float kCluster[kVoices] = { -12.0f, -5.0f, 0.0f, 7.0f, 16.0f };
        st += kCluster[i] * std::max(0.0f, -t.chars);
        // vibrato from the wheel (or a note's own expression), through this voice's LFO
        st += lfo * std::min(1.0f, wheel_ + t.vib) * knob(p_vibrato) * 1.2f;
        // Key Drift: each voice tracks the keys a little wrong, more so away from its own centre note
        st += (o.pitch - o.centre) * (1.0f / 12.0f) * o.driftK * knob(p_drift) * 0.30f;
        st += t.bend + knob(p_tune);
        o.pitchNow = o.pitch + st + 12.0f * v_[voiceParam(i, 2)];
        b.incT = std::min(0.45f, 440.0f / fs_ * fastExp2((o.pitchNow - 69.0f) * (1.0f / 12.0f)));

        // ---- Ash: level and cutoff wander, and the noise comes in puffs ----
        const float ash = character(i, cAsh);
        const float av = o.ashV.tick(dt * 6.5f, o.rng), ac = o.ashC.tick(dt * 4.7f, o.rng);
        const float ashGain = 1.0f - ash * 0.85f * clampf(0.5f + 0.75f * av, 0.0f, 1.0f);
        float puff = 0.0f;
        if (o.puffT >= 1.0f) {
            o.puffWait -= dt * (0.5f + 4.0f * ash);
            if (o.puffWait <= 0.0f && ash > 0.0f) {
                o.puffT = 0.0f; o.puffLen = 0.03f + 0.44f * o.rng.uni() * o.rng.uni();
                o.puffDep = 0.3f + 0.7f * o.rng.uni(); o.puffWait = 0.15f + 1.1f * o.rng.uni();
            }
        } else {
            o.puffT += dt / o.puffLen;
            const float q = clampf(o.puffT, 0.0f, 1.0f);
            puff = 6.75f * q * (1.0f - q) * (1.0f - q) * o.puffDep * ash;
        }

        // ---- filter ----
        const float oct = cutS_ + knob(p_f_track) * (o.pitch - 60.0f) * (1.0f / 12.0f) + knob(p_m_cut) * env * 8.0f
                        + knob(p_l_cut) * lfo * 4.0f + t.cut * 4.0f + o.velCut + ash * ac * 1.6f;
        const float fc = clampf(20.0f * fastExp2(oct), 16.0f, std::min(19000.0f, 0.42f * fs_));
        const float x = kPi * fc / fs_;                                         // tan as a Pade form, good to 0.42 fs
        const float x2 = x * x;
        b.gT = x * (945.0f - 105.0f * x2 + x2 * x2) / (945.0f - 420.0f * x2 + 15.0f * x2 * x2);

        // ---- controls that fold back when pushed past their end ----
        const float hs = first ? 1.0f : smC;                                    // the hand on the knob is smoothed, the modulation is not
        o.phaseS += hs * (knob(p_phase) - o.phaseS);
        o.ruinS += hs * (character(i, cRuins) - o.ruinS);
        const float ph = foldInto(o.phaseS + knob(p_m_phase) * env + knob(p_l_phase) * lfo + t.phase, -1.0f, 1.0f);
        const float edge = std::min(0.45f, 2.0f * b.incT);
        b.kT = clampf(0.5f - 0.485f * ph, std::max(0.015f, edge), 1.0f - std::max(0.015f, edge));
        const float ruins = o.ruinS + knob(p_m_ruins) * env + knob(p_l_ruins) * lfo + t.ruins;
        b.foldT = foldInto(ruins, 0.0f, 1.0f);

        // ---- place: 4 and 2 left, 1 in the middle, 3 and 5 right ----
        static const float kPlace[kVoices] = { 0.0f, -0.5f, 0.5f, -1.0f, 1.0f };
        const float me = knob(p_m_dusk) * env;
        const float open = foldInto(knob(p_dusk) + me, -1.0f, 1.0f);            // below zero the order is reversed
        float pan = kPlace[i] * open + (i == 0 ? me : 0.0f) + knob(p_l_dusk) * lfo;
        pan = clampf(foldInto(pan, -1.0f, 1.0f) + v_[trimParam(i, cDusk)] * 0.01f, -1.0f, 1.0f);
        o.panNow = pan;
        b.plT = std::sqrt(0.5f * (1.0f - pan));
        b.prT = std::sqrt(0.5f * (1.0f + pan));

        // ---- level ----
        const float sc = first ? 1.0f : smC;
        o.velGain += sc * (o.velTarget - o.velGain);
        o.on += sc * ((enabled(i) ? 1.0f : 0.0f) - o.on);
        const float lv = knob(voiceParam(i, 1));
        o.level += sc * (lv * lv * 1.5625f - o.level);                          // 1.0 at the default 80
        b.lvlT = o.level;
        b.gainT = amp * o.velGain * ashGain * t.level * o.on * uniGain_;
        const float nz = knob(p_noise);
        b.noiseT = nz * nz * 1.6f + puff * 1.3f;

        WaveMix w;
        switch ((int)v_[voiceParam(i, 3)]) {
            case 0: w.sq = 0.62f; break;
            case 1: w.saw = 1.0f; break;
            case 2: w.saw = 0.5f; w.tri = 0.62f; break;
            case 3: w.tri = 1.1f; break;
            default: w.sine = 0.9f; break;
        }
        o.mix.sq += sc * (w.sq - o.mix.sq); o.mix.saw += sc * (w.saw - o.mix.saw);
        o.mix.tri += sc * (w.tri - o.mix.tri); o.mix.sine += sc * (w.sine - o.mix.sine);
        if (o.mix.sine < 1.0e-5f) o.mix.sine = 0.0f;

        if (first) {
            o.k = b.kT; o.g = b.gT; o.panL = b.plT; o.panR = b.prT; o.foldA = b.foldT; o.inc = b.incT; o.noiseG = b.noiseT;
        }
    }

    // The five LFOs share the effect knobs: upwards by the highest of them, downwards by the lowest.
    float shared(int amtParam) const
    {
        const float a = knob(amtParam);
        return a >= 0.0f ? a * lfoMax_ : -a * lfoMin_;
    }

    void block(float* outL, float* outR, int n)
    {
        const float dt = (float)n / fs_;
        const float smC = snap_ ? 1.0f : std::min(1.0f, dt * 110.0f);           // about 9 ms
        const float dn = 1.0f / (float)n;
        cutS_ += smC * (v_[p_cutoff] * 0.098f - cutS_);
        resS_ += smC * (knob(p_reso) - resS_);
        oscS_ += smC * (knob(p_osc_level) - oscS_);
        subS_ += smC * (knob(p_sub_level) - subS_);
        colS_ += smC * (knob(p_noise_col) - colS_);
        uniGain_ += smC * ((lastMode_ >= kStaccato ? 0.6f : 1.0f) - uniGain_);

        if (graceLeft_ >= 0.0f) { graceLeft_ -= dt; if (graceLeft_ < 0.0f) deal(false); }

        float bl[kCtl], br[kCtl];
        for (int s = 0; s < n; ++s) bl[s] = br[s] = 0.0f;

        // shared voice constants
        const bool band = v_[p_f_type] >= 0.5f, pre = v_[p_fold_pos] >= 0.5f;
        const float r = resS_, r2 = r * r;
        const float k1 = band ? 1.5f - 0.9f * r : 1.55f - 0.55f * r;
        const float k2 = band ? 1.5f - 1.44f * r - 0.08f * r2 * r2 : 1.15f - 1.1f * r - 0.10f * r2 * r2;
        const float grit = 0.04f + 0.55f * r2;
        const float g1 = k1 * 1.05f, g2 = band ? 0.45f + 0.55f * std::max(0.15f, k2) : 1.0f;
        const float oscG = oscS_ < 0.5f ? 2.2f * oscS_ * oscS_ : 0.55f * (1.0f + (oscS_ - 0.5f) * 7.0f);
        const float od = clampf((oscS_ - 0.5f) * 2.0f, 0.0f, 1.0f);
        const float odPost = 1.0f / (1.0f + od * 0.9f);
        const float subG = subS_ * subS_ * 1.1f, subR = v_[p_sub_oct] >= 0.5f ? 0.25f : 0.5f;
        const bool subSq = v_[p_sub_wave] >= 0.5f;
        const float nC = 1.0f - fastExp2(-1.4427f * 2.0f * kPi * 800.0f / fs_);
        const float nLo = colS_ < 0.0f ? 1.0f - 0.6f * colS_ : 1.0f - colS_, nHi = colS_ > 0.0f ? 1.0f + 1.4f * colS_ : 1.0f + colS_;

        float mx = -1.0f, mn = 1.0f, wt = 0.0f;
        for (int i = 0; i < kVoices; ++i) {
            Voice& o = vc_[i];
            if (o.amp.idle()) {                                                 // asleep: only its LFO keeps turning
                o.lfoPhase += std::min(0.45f, lfoHz(v_[p_lfo_rate], v_[p_lfo_range] >= 0.5f) * dt);
                if (o.lfoPhase >= 1.0f) o.lfoPhase -= 1.0f;
                continue;
            }
            Block b;
            control(i, dt, smC, b);
            const float ev = std::min(1.0f, o.amp.v * 2.0f);                    // a dying voice lets go of the effects
            mx = std::max(mx, o.lfoOut * ev - (1.0f - ev));
            mn = std::min(mn, o.lfoOut * ev + (1.0f - ev));
            wt = std::max(wt, ev);

            const float dg = (b.gT - o.g) * dn, da = (b.gainT - o.gain) * dn, dl = (b.plT - o.panL) * dn, dr = (b.prT - o.panR) * dn;
            const float dk = (b.kT - o.k) * dn, df = (b.foldT - o.foldA) * dn, di = (b.incT - o.inc) * dn, dz = (b.noiseT - o.noiseG) * dn;
            const bool moving = std::fabs(dk) > 1.0e-7f;
            const bool folding = o.foldA > 0.0005f || b.foldT > 0.0005f;
            const bool noisy = o.noiseG > 1.0e-5f || b.noiseT > 1.0e-5f;
            const bool sub = subG > 1.0e-4f;
            const float vg = oscG * b.lvlT;
            float s1 = 0.5f / o.k, s2 = 0.5f / (1.0f - o.k);
            float g = o.g, gain = o.gain, pl = o.panL, pr = o.panR, k = o.k, fa = o.foldA, inc = o.inc, nzg = o.noiseG;
            for (int s = 0; s < n; ++s) {
                g += dg; gain += da; pl += dl; pr += dr; inc += di;
                if (moving) {
                    k += dk;
                    const float q = 0.5f / (k * (1.0f - k));
                    s1 = (1.0f - k) * q; s2 = k * q;
                }
                float x = o.osc.tick(inc, k, s1, s2, o.mix) * vg;
                if (sub) x += (subSq ? o.sub.square(inc * subR) * 0.62f : o.sub.sine(inc * subR)) * subG * b.lvlT;
                if (noisy) {
                    nzg += dz;
                    const float w = noise_[o.noisePos];
                    o.noisePos = (o.noisePos + 1) & (uint32_t)(kNoiseLen - 1);
                    o.nLp += nC * (w - o.nLp);
                    x += (o.nLp * nLo + (w - o.nLp) * nHi) * nzg;
                }
                if (od > 0.0f) x = lerp(x, o.od.process(x * 1.5f), od) * odPost;
                if (folding) fa += df;
                if (folding && pre) x = ruin(o, x, fa);
                o.f1.tick(x, g, k1, 0.04f);
                if (band) {
                    o.f2.tick(o.f1.bp * g1, g, k1, 0.04f);
                    o.f3.tick(o.f2.bp * g1, g, k2, grit);
                    x = o.f3.bp * g2 + 0.10f * o.f1.lp;
                } else {
                    o.f2.tick(o.f1.lp, g, k2, grit);
                    x = o.f2.lp;
                }
                if (folding && !pre) x = ruin(o, x, fa);
                o.dc += dcC_ * (x - o.dc);
                x = (x - o.dc) * gain;
                bl[s] += x * pl;
                br[s] += x * pr;
            }
            o.g = b.gT; o.gain = b.gainT; o.panL = b.plT; o.panR = b.prT; o.k = b.kT; o.foldA = b.foldT; o.inc = b.incT; o.noiseG = b.noiseT;
            o.f1.flush(); o.f2.flush(); o.f3.flush();
            if (!(std::fabs(o.dc) < 1.0e6f) || std::fabs(o.dc) < 1.0e-18f) o.dc = 0.0f;
        }

        // the shared LFO value fades in and out instead of jumping when voices come and go
        const float lc = snap_ ? 1.0f : std::min(1.0f, dt * 500.0f);
        lfoMax_ += lc * ((wt > 0.0f ? mx * wt : 0.0f) - lfoMax_);
        lfoMin_ += lc * ((wt > 0.0f ? mn * wt : 0.0f) - lfoMin_);

        effects(bl, br, n, smC, dn);

        const float lev = knob(p_level);
        const float lt = lev * lev * 1.55f;
        const float l0 = snap_ ? lt : levelS_;
        const float l1 = l0 + smC * (lt - l0);
        for (int s = 0; s < n; ++s) {
            const float a = l0 + (l1 - l0) * (float)(s + 1) * dn;
            outL[s] = ceiling(bl[s] * a);
            outR[s] = ceiling(br[s] * a);
        }
        levelS_ = l1;
        snap_ = false;
    }

    // Ruins: a sine folder. The first tenth fades it in; after that the level into it climbs to several folds.
    inline float ruin(Voice& o, float x, float a)
    {
        const float drive = 0.22f + 1.15f * a * (0.35f + 0.65f * a);
        const float y = o.fold.process(x * drive + 0.035f * a);                 // a little lopsided: even harmonics too
        const float wet = std::min(1.0f, a * 10.0f);
        return x + wet * (y * (0.92f - 0.30f * a) - x);
    }

    void effects(float* bl, float* br, int n, float smC, float dn)
    {
        const float dm0 = drvMixS_, rm0 = revMixS_;
        const float sm2 = snap_ ? 1.0f : std::min(1.0f, smC * 3.0f);
        drvMixS_ += sm2 * (foldInto(knob(p_drv_mix) + shared(p_l_drvmix), 0.0f, 1.0f) - drvMixS_);
        revMixS_ += sm2 * (foldInto(knob(p_rev_mix) + shared(p_l_revmix), 0.0f, 1.0f) - revMixS_);
        const float fxm = shared(p_l_fxamt);
        drvAmtS_ += sm2 * (foldInto(knob(p_drv_amt) + fxm, 0.0f, 1.0f) - drvAmtS_);
        revAmtS_ += sm2 * (foldInto(knob(p_rev_amt) + fxm, 0.0f, 1.0f) - revAmtS_);
        colorS_ += sm2 * (foldInto(knob(p_color) + shared(p_l_color), 0.0f, 1.0f) - colorS_);

        if (dm0 > 0.0005f || drvMixS_ > 0.0005f) {
            const float fc = std::min(260.0f * fastExp2(colorS_ * 4.0f), 0.3f * fs_);
            const float g = std::tan(kPi * fc / fs_);
            const float preG = 1.6f * fastExp2(drvAmtS_ * 5.0f), post = 0.62f / (0.55f + 0.45f * std::min(preG, 6.0f) / 6.0f);
            for (int s = 0; s < n; ++s) {
                const float m = dm0 + (drvMixS_ - dm0) * (float)(s + 1) * dn;
                bl[s] += m * (drive_.process(0, bl[s], g, preG, post, drvLp_, dcC_) - bl[s]);
                br[s] += m * (drive_.process(1, br[s], g, preG, post, drvLp_, dcC_) - br[s]);
            }
            drive_.scoop[0].flush(); drive_.scoop[1].flush();
        }
        plate_.set(revAmtS_, colorS_);
        const bool wetOn = rm0 > 0.0005f || revMixS_ > 0.0005f;
        for (int s = 0; s < n; ++s) {
            float wl, wr;
            plate_.process(bl[s], br[s], wl, wr);                                // it always listens, so turning Mix up finds a tail
            if (!wetOn) continue;
            const float m = rm0 + (revMixS_ - rm0) * (float)(s + 1) * dn;
            const float dry = 1.0f - m * m, wet = m * (2.0f - m);
            bl[s] = bl[s] * dry + wl * wet;
            br[s] = br[s] * dry + wr * wet;
        }
        plate_.flush();
    }

    // Straight up to 0.7, then a knee that never passes 1.
    static inline float ceiling(float x)
    {
        const float a = std::fabs(x);
        if (a <= 0.7f) return x;
        if (!(a < 1.0e6f)) return 0.0f;
        const float e = (a - 0.7f) / 0.3f;
        const float y = 0.7f + 0.3f * e / std::sqrt(1.0f + e * e);
        return x < 0.0f ? -y : y;
    }

    float fs_ = 44100.0f, bpm_ = 120.0f, dcC_ = 0.001f, drvLp_ = 0.7f;
    double ppq_ = 0.0;
    bool playing_ = false, pedal_ = false, snap_ = true, sequenced_ = false;
    float stGain_ = 1.0f, stCut_ = 0.0f, stDec_ = 1.0f;                        // the strength of the step that plays
    float v_[kParams];
    Voice vc_[kVoices];
    Key keys_[kMaxKeys];
    int nKeys_ = 0, next_ = 0, lastPick_ = -1, lastMode_ = 0;
    float lastNote_ = -1.0f, graceLeft_ = -1.0f, uniGain_ = 1.0f, wheel_ = 0.0f;
    float cutS_ = 6.0f, resS_ = 0.2f, oscS_ = 0.5f, subS_ = 0.0f, colS_ = 0.0f, levelS_ = 0.5f;
    float drvMixS_ = 0.0f, revMixS_ = 0.0f, drvAmtS_ = 0.0f, revAmtS_ = 0.0f, colorS_ = 0.5f, lfoMax_ = 0.0f, lfoMin_ = 0.0f;
    Rng dice_;
    std::vector<float> noise_;
    Drive drive_;
    Plate plate_;
};

} // namespace mg

#endif // MAGMAZ_ENGINE_H
