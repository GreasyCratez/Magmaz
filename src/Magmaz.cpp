// Magmaz.cpp - a five-voice polysynth whose voices take turns, for standalone MPCs.
//
// SPDX-License-Identifier: MIT
//
// Every note you play goes to the next of five voices, and each voice is a little synth of its own: oscillator
// with a bendable phase, sub, filter, wavefolder, two envelopes, LFO, and its own random life. Eight "characters"
// (Haze, Magma, Tremor, Ember, Ash, Scree, Dusk, Ruins) set how unruly that life is, for all voices together and,
// on a 5 x 8 grid of trims, voice by voice. The signal flow is drawn at the top of src/magmaz_engine.h; every
// parameter is in src/magmaz_params.h; the factory programs are in src/magmaz_bank.h. This file is only the host
// side: parameters, programs, value texts, MIDI and MPE.
//
// Parameter 0 is Level. The MPC nudges parameter 0 on every load, so it is only a volume.
//
// Threads: no worker, no host calls from process() (the preset report in gc_preset_report.h is the house
// exception). All memory is taken in the constructor; prepare() and reset() only raise a flag for the audio thread.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "mpc_cc_map.h"
#include "dsp/mpe.h"
#include "magmaz_bank.h"
#include "magmaz_engine.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

std::vector<std::string> splitChoices(const char* s)
{
    std::vector<std::string> out;
    std::string cur;
    for (const char* c = s; *c; ++c) {
        if (*c == '|') { out.push_back(cur); cur.clear(); }
        else cur.push_back(*c);
    }
    out.push_back(cur);
    return out;
}

std::string timeText(float sec)
{
    char buf[32];
    if (sec < 0.01f) std::snprintf(buf, sizeof buf, "%.1f ms", (double)sec * 1000.0);
    else if (sec < 1.0f) std::snprintf(buf, sizeof buf, "%.0f ms", (double)sec * 1000.0);
    else std::snprintf(buf, sizeof buf, "%.2f s", (double)sec);
    return buf;
}

std::string hzText(float hz)
{
    char buf[32];
    if (hz < 10.0f) std::snprintf(buf, sizeof buf, "%.2f Hz", (double)hz);
    else if (hz < 1000.0f) std::snprintf(buf, sizeof buf, "%.0f Hz", (double)hz);
    else std::snprintf(buf, sizeof buf, "%.1f kHz", (double)hz / 1000.0);
    return buf;
}

} // namespace

class Magmaz : public mpc::Plugin
{
public:
    // Where a note's own Press and Slide can go (MPE).
    enum { kDestTouch = 0, kDestCutoff, kDestRuins, kDestPhase, kDestLevel, kDestVibrato };

    Magmaz() : mpc::Plugin(makeInfo())
    {
        for (int i = 0; i < mg::kParams; ++i) {
            const mg::ParamDef& d = mg::paramDef(i);
            if (d.kind == 'B') addParam(mpc::boolParam(d.id, d.name, d.def >= 0.5f));
            else if (d.kind == 'C') addParam(mpc::choiceParam(d.id, d.name, splitChoices(d.choices), (int)std::lround(d.def)));
            else addParam(mpc::intParam(d.id, d.name, (int)d.mn, (int)d.mx, (int)std::lround(d.def)));
        }
        // Display parameters for the five volcanic chamber voice meters (not on Q-Links, not automatable).
        for (int i = 0; i < kLamps; ++i) {
            char id[16], nm[16];
            std::snprintf(id, sizeof id, "v%d_meter", i + 1);
            std::snprintf(nm, sizeof nm, "V%d Meter", i + 1);
            auto d = mpc::floatParam(id, nm, 0.0f, 1.0f, 0.0f, "");
            d.automatable = false;
            addParam(d);
            shown_[i] = -1;
            meter_[i] = 0.0f;
        }
        mpc::MpeOptions o;
        o.destinations = { "Touch", "Cutoff", "Ruins", "Phase", "Level", "Vibrato" };
        o.pressDest = kDestTouch;
        o.slideDest = kDestCutoff;
        o.slideDepth = 50.0f;
        enableMpe(o);                                              // last: the MPE parameters come after ours
        for (int p = 0; p < mg::numPrograms(); ++p) {
            std::vector<float> v((size_t)mg::kParams);
            mg::programValues(p, v.data());
            addProgram(mg::programName(p), std::move(v));       // stops before the MPE settings: those stay the player's
        }
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 44100.0, std::memory_order_release);
        resetPending_.store(true, std::memory_order_release);
    }

    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        if (!ctx.outputs || ctx.numOutputs < 1 || ctx.numFrames <= 0) return;
        const double newFs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        const bool doReset = resetPending_.exchange(false, std::memory_order_acq_rel);

        float v[mg::kParams];
        for (int i = 0; i < mg::kParams; ++i) v[i] = get(i);
        engine_.setParams(v);
        if (newFs > 0.0 && newFs != sr_) { sr_ = newFs; engine_.prepare(sr_); mpeIn_.reset(); resetMeters(); }
        else if (doReset) { engine_.reset(); mpeIn_.reset(); resetMeters(); }
        if (doReset) { bend_ = press_ = 0.0f; for (float& k : keyPress_) k = 0.0f; engine_.setWheel(0.0f); }
        const mpc::Transport& t = ctx.transport;
        engine_.setTransport(t.valid && t.playing, t.ppqValid, t.ppqPos, t.tempoValid ? t.bpm : 0.0);

        mpe_ = mpe();
        perf_ = mpePerformance();
        mpeIn_.setSettings(mpe_);

        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const int n = ctx.numFrames;
        int ev = 0;
        for (int done = 0; done < n; ) {
            while (ev < ctx.numMidiEvents && ctx.midi[ev].sampleOffset <= done) handleMidi(ctx.midi[ev++]);
            int next = n;
            if (ev < ctx.numMidiEvents && ctx.midi[ev].sampleOffset < n) next = ctx.midi[ev].sampleOffset;
            if (next <= done) next = done + 1;
            if (next > n) next = n;
            touchVoices(v);
            engine_.process(outL + done, outR + done, next - done);
            done = next;
        }
        ccMap_.flush(*this);
        showMeters(n);
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        using namespace mg;
        if (index >= kParams && index < kParams + kLamps) { out.clear(); return true; }
        if (index < 0 || index >= kParams) return false;
        char buf[40];
        const int iv = (int)std::lround(plain);
        const bool envClk = get(p_env_clk) >= 0.5f;
        switch (index) {
            case p_cutoff: out = hzText(cutoffHz(plain)); return true;
            case p_ae_a: case p_me_a: out = envClk ? envDivName(divIndex(plain, kEnvDivs)) : timeText(attackSec(plain)); return true;
            case p_ae_d: case p_me_d: out = envClk ? envDivName(divIndex(plain, kEnvDivs)) : timeText(decaySec(plain)); return true;
            case p_ae_r: case p_me_r:
                if (iv >= 100) out = "1 hour";
                else out = envClk ? envDivName(divIndex(plain, kEnvDivs)) : timeText(releaseSec(plain));
                return true;
            case p_lfo_rate:
                out = get(p_lfo_clk) >= 0.5f ? std::string(lfoDivName(divIndex(plain, kLfoDivs))) : hzText(lfoHz(plain, get(p_lfo_range) >= 0.5f));
                return true;
            case p_glide: out = iv == 0 ? std::string("Off") : timeText(glideSecPerOct(plain)); return true;
            case p_tune: std::snprintf(buf, sizeof buf, "%+d ct", iv); out = iv == 0 ? "0 ct" : buf; return true;
            case p_bend: std::snprintf(buf, sizeof buf, "%d st", iv); out = buf; return true;
            default: break;
        }
        if (index >= p_v1_haze && index <= p_v5_ruins && (index - p_v1_haze) % kChars == cDusk) {
            if (iv == 0) out = "C";
            else { std::snprintf(buf, sizeof buf, "%c%d", iv < 0 ? 'L' : 'R', iv < 0 ? -iv : iv); out = buf; }
            return true;
        }
        if (paramDef(index).kind == 'I' && paramDef(index).mn < 0.0f) {      // two-way knobs show their sign
            if (iv == 0) out = "0"; else { std::snprintf(buf, sizeof buf, "%+d", iv); out = buf; }
            return true;
        }
        return false;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Magmaz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('M', 'g', 'm', 'z');
        i.version = 1000;          // 0.1.0 = X*10000 + Y*1000 + Z*10
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.tailSamples = 441000;    // the plate rings on after the note
        return i;
    }

    void handleMidi(const mpc::MidiEvent& e)
    {
        if (mpeIn_.handle(e)) return;                              // MPE: bend, press and slide of one note
        if (ccMap_.handle(*this, e)) return;
        if (e.isNoteOn()) {
            keyPress_[e.note() & 127] = 0.0f;
            engine_.noteOn(e.note(), e.velocity(), e.channel());
        }
        else if (e.isNoteOff()) engine_.noteOff(e.note(), mpe_.enabled ? e.channel() : -1);
        else if (e.isPitchBend()) bend_ = (float)e.pitchBend() / 8192.0f;
        else if (e.isAftertouch()) press_ = (float)e.data[1] / 127.0f;
        else if (e.status() == 0xA0) keyPress_[e.note() & 127] = (float)e.data[2] / 127.0f;   // polyphonic aftertouch
        else if (e.isController()) {
            if (e.controller() == 1) engine_.setWheel((float)e.controllerValue() / 127.0f);
            else if (e.controller() == 64) engine_.setPedal(e.controllerValue() >= 64);
            else if (e.isAllNotesOff()) engine_.allOff();
        }
        else if (e.isProgramChange()) setProgram((int)e.data[1]);
    }

    // Send one source (0..1, or -1..1 for a centred slide) to a destination.
    static void route(mg::Touch& t, int dest, float x, const float* v)
    {
        switch (dest) {
            case kDestTouch: {                                     // the same three Touch knobs as ordinary aftertouch
                t.chars += x * v[mg::p_t_chars] * 0.01f;
                t.cut += x * v[mg::p_t_cut] * 0.01f;
                t.lfo += x * v[mg::p_t_lfo] * 0.01f;
            } break;
            case kDestCutoff:  t.cut += x; break;
            case kDestRuins:   t.ruins += x; break;
            case kDestPhase:   t.phase += x; break;
            case kDestLevel:   t.level *= mpc::clamp(1.0f + x, 0.0f, 2.0f); break;
            case kDestVibrato: t.vib += x < 0.0f ? -x : x; break;
            default: break;
        }
    }

    void touchVoices(const float* v)
    {
        const float bendRange = v[mg::p_bend];
        for (int i = 0; i < mg::kVoices; ++i) {
            if (!engine_.voiceGate(i)) continue;                   // a released note keeps the touch it ended with
            mg::Touch t;
            if (mpe_.enabled) {
                const int ch = engine_.voiceChannel(i);
                t.bend = mpeIn_.bendSemitones(ch) + mpeIn_.masterBend() * bendRange;
                if (perf_.pressOn) route(t, perf_.pressDest, mpeIn_.pressure(ch) * perf_.pressDepth, v);
                if (perf_.slideOn) route(t, perf_.slideDest, (mpeIn_.slide(ch) - mpc::dsp::MpeInput::kSlideNeutral) * 2.0f * perf_.slideDepth, v);
            } else {
                t.bend = bend_ * bendRange;
                const float kp = keyPress_[engine_.voiceNote(i) & 127];
                route(t, kDestTouch, press_ > kp ? press_ : kp, v);
            }
            t.chars = mpc::clamp(t.chars, -1.0f, 1.0f);
            t.cut = mpc::clamp(t.cut, -2.0f, 2.0f);
            t.lfo = mpc::clamp(t.lfo, -1.0f, 1.0f);
            engine_.setVoiceTouch(i, t);
        }
    }

    void resetMeters()
    {
        for (int i = 0; i < kLamps; ++i) { shown_[i] = -1; meter_[i] = 0.0f; }
        liveQuiet_ = (int)(2.0 * sr_);
        liveClock_ = 0;
    }

    void showMeters(int frames)
    {
        const float rate = std::min(1.0f, (float)frames / (0.045f * (float)sr_));
        for (int i = 0; i < kLamps; ++i) {
            const float lvl = engine_.voiceLevel(i);
            const float target = mpc::clamp(std::sqrt(lvl > 0.0f ? lvl : 0.0f) * 1.15f, 0.0f, 1.0f);
            meter_[i] += rate * (target - meter_[i]);
        }
        if (liveQuiet_ > 0) { liveQuiet_ -= frames; return; }
        if ((liveClock_ -= frames) > 0) return;
        liveClock_ = (int)(sr_ / 12.0);
        for (int i = 0; i < kLamps; ++i) {
            const int want = (int)(mpc::clamp(meter_[i], 0.0f, 1.0f) * (float)(kMeterFrames - 1) + 0.5f);
            if (want == shown_[i]) continue;
            shown_[i] = want;
            set(mg::kParams + i, (float)want / (float)(kMeterFrames - 1));
            notifyHostParameterChanged(mg::kParams + i);
        }
    }

    static constexpr int kLamps = mg::kVoices;
    static constexpr int kMeterFrames = 16;
    mg::Engine engine_;
    mpc::CcMap ccMap_;
    mpc::dsp::MpeInput mpeIn_;
    mpc::MpeSettings mpe_;
    mpc::MpePerformance perf_;
    float bend_ = 0.0f, press_ = 0.0f, keyPress_[128] = {};
    float meter_[kLamps] = {};
    int shown_[kLamps] = { -1, -1, -1, -1, -1 };
    int liveClock_ = 0, liveQuiet_ = 88200;
    double sr_ = 44100.0;
    std::atomic<double> pendingFs_{ 0.0 };
    std::atomic<bool> resetPending_{ true };
};

GC_PLUGIN_ENTRY(Magmaz)
