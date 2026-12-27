// seq_test.cpp - the sequencer, through the whole plugin. Exit code 1 if anything is off.
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_plugin.h"
#include "mpc_cc_map.h"
#include "dsp/mpe.h"
#define GC_PLUGIN_ENTRY(x)                 // no exported entry point here
#define private public                     // the test looks at the voices
#include "Magmaz.cpp"
#undef private

static int fails = 0;
static void check(bool ok, const std::string& what, double got = 0.0)
{
    std::printf("  %s %s (%.5g)\n", ok ? "ok  " : "FAIL", what.c_str(), got);
    if (!ok) ++fails;
}

struct Hit { double t; int step, voice, note; float gain; };

struct Host
{
    Magmaz p;
    float l[512], r[512];
    std::vector<mpc::MidiEvent> q;
    std::vector<Hit> hits;
    std::vector<float> rec;
    long now = 0;
    int size = 1, lastStep = 0;
    bool gate[5] = {}, playing = false;
    int note[5] = {}; uint32_t bad = 0; double bpm = 120, pk = 0;
    explicit Host(const char* prog = "Init Voice") { p.prepare(44100, 512); pick(prog); }
    void pick(const char* prog) { for (int i = 0; i < mg::numPrograms(); ++i) if (!std::strcmp(mg::programName(i), prog)) { p.before(effSetProgram, i, nullptr); p.setProgram(i); } }
    int id(const std::string& s) { for (int i = 0; i < p.numParams(); ++i) if (p.param(i).id == s) return i; std::printf("no %s\n", s.c_str()); std::exit(2); }
    void set(const std::string& s, float v) { p.set(id(s), v); }
    void row(const char* what, std::vector<float> v) { for (size_t i = 0; i < v.size(); ++i) set("sq_" + std::to_string(i + 1) + "_" + what, v[i]); }
    void send(int s, int a, int b, int off = 0) { mpc::MidiEvent e; e.size = 3; e.sampleOffset = off; e.data[0] = (uint8_t)s; e.data[1] = (uint8_t)a; e.data[2] = (uint8_t)b; q.push_back(e); }
    void on(int n, int v = 100) { send(0x90, n, v); }
    void off(int n) { send(0x80, n, 0); }
    void run(double sec, bool watch = true)
    {
        pk = 0;
        for (long end = now + (long)(sec * 44100); now < end; now += size) {
            float* o[2] = { l, r };
            mpc::ProcessContext c; c.outputs = o; c.numOutputs = 2; c.numFrames = size; c.midi = q.data(); c.numMidiEvents = (int)q.size(); c.sampleRate = 44100;
            c.transport.valid = true; c.transport.playing = playing; c.transport.tempoValid = true; c.transport.bpm = bpm;
            c.transport.ppqValid = true; c.transport.ppqPos = (double)now / 44100.0 * bpm / 60.0;
            p.process(c); q.clear();
            for (int i = 0; i < size; ++i) { if (!std::isfinite(l[i]) || !std::isfinite(r[i])) ++bad; pk = std::max(pk, (double)std::fabs(l[i])); rec.push_back(l[i]); }
            if (watch) look();
        }
    }
    void look()                                 // at one frame a block: which voice was struck, and when
    {
        for (int v = 0; v < 5; ++v) {
            const auto& o = p.engine_.vc_[v];
            if (o.gate && o.amp.stage == mg::Env::kAttack && o.amp.t < 0.03f && (hits.empty() || hits.back().voice != v + 1 || (now / 44100.0 - hits.back().t) > 0.004))
                hits.push_back({ now / 44100.0, p.seq_.step(), v + 1, o.note, o.velTarget });
        }
    }
    std::string voices() { std::string s; for (auto& h : hits) s += (char)('0' + h.voice); return s; }
    std::string steps() { std::string s; for (auto& h : hits) s += (char)('0' + h.step); return s; }
    int gates() { int n = 0; for (int v = 0; v < 5; ++v) n += p.engine_.voiceGate(v); return n; }
};

int main()
{
    std::printf("Sequencer\n");
    {   // Off: nothing of it is there
        Host h; h.on(60); h.run(0.3); check(h.hits.size() == 1 && h.p.seq_.step() == 0 && h.gates() == 1, "Off: one key is one held note", (double)h.hits.size());
        h.off(60); h.run(0.1); check(h.gates() == 0, "Off: and it ends with the key");
    }
    {   // 1/16 at 120: 125 ms a step, through the five voices; the pitch row on top of the key
        Host h; h.set("sq_run", 1); h.set("sq_rate", 9); h.row("pitch", { 0, 7, 12, 3, 15, 12, 7, -10 }); h.on(60); h.run(2.02);
        double worst = 0; for (size_t i = 0; i < h.hits.size(); ++i) worst = std::max(worst, std::fabs(h.hits[i].t - h.hits[0].t - 0.125 * (double)i));
        check(h.hits.size() == 17 && worst < 0.00005, "sixteen steps, worst timing error in ms", worst * 1000);
        check(h.steps() == "12345678123456781", "steps in order");
        check(h.voices() == "12345123451234512", "every step goes to the next voice");
        const int want[8] = { 60, 67, 72, 63, 75, 72, 67, 50 }; bool ok = true; for (int i = 0; i < 16; ++i) ok = ok && h.hits[(size_t)i].note == want[i % 8];
        check(ok, "the pitch row is added to the key");
        h.off(60); h.run(0.02); check(h.gates() == 0 && h.p.seq_.step() == 0, "it stops with the key");
        h.hits.clear(); h.on(48); h.run(0.02); check(h.hits.size() == 1 && h.hits[0].step == 1 && h.hits[0].note == 48, "the next key starts at step 1");
    }
    {   // a long run does not drift, also at an odd tempo
        Host h; h.size = 16; h.bpm = 133.7; h.set("sq_run", 1); h.set("sq_rate", 8); h.on(60);
        const double step = 60.0 / 133.7 / 3.0; int last = 0, count = -1; double at = 0;
        for (int b = 0; b < 30 * 44100 / 16; ++b) { h.run(16.0 / 44100.0 - 1e-9, false); if (h.p.seq_.step() != last) { last = h.p.seq_.step(); ++count; at = (double)(h.now - 16) / 44100.0; } }
        const double err = at - step * (double)count; check(count == (int)(30.0 / step), "steps in 30 s", count);
        check(std::fabs(err) < 0.0008, "no drift after 30 s at 133.7 bpm, ms", err * 1000);
    }
    {   // Time: with Fit the loop keeps its length; the amount scales the row
        for (int fit = 0; fit < 2; ++fit) for (int amt : { 0, 50, 100 }) {
            Host h; h.set("sq_run", 1); h.set("sq_rate", 9); h.set("sq_fit", (float)fit); h.set("sq_tamt", (float)amt);
            h.row("time", { 100, 50, 0, 50, 75, 50, 25, 90 }); h.on(60); h.run(4.2);
            std::vector<double> at; for (auto& x : h.hits) if (x.step == 1) at.push_back(x.t);
            const double loop = at.size() > 1 ? at[1] - at[0] : 0, first = h.hits[1].t - h.hits[0].t, third = h.hits[3].t - h.hits[2].t;
            double sum = 0; for (double t : { 100, 50, 0, 50, 75, 50, 25, 90 }) sum += std::exp2((t - 50) * 0.04 * amt / 100);
            const double want = fit ? 1.0 : 0.125 * sum;
            check(std::fabs(loop - want) < 0.0002, std::string(fit ? "Time Fit" : "free time") + ", Time Amount " + std::to_string(amt) + ": the loop lasts, s", loop);
            check(std::fabs(first / third - std::exp2(100 * 0.04 * amt / 100)) < 0.01 * std::exp2(100 * 0.04 * amt / 100), "   the longest step against the shortest", first / third);
        }
    }
    {   // turning Time, Steps and Rate while it plays: the loop still ends where it should
        Host h; h.set("sq_run", 1); h.set("sq_rate", 9); h.on(60); h.run(0.30); h.set("sq_5_time", 90); h.set("sq_7_time", 10); h.run(0.2); h.set("sq_2_time", 100); h.run(1.6);
        std::vector<double> at; for (auto& x : h.hits) if (x.step == 1) at.push_back(x.t);
        check(at.size() == 3 && std::fabs(at[1] - at[0] - 1.0) < 0.0002 && std::fabs(at[2] - at[1] - 1.0) < 0.0002, "Time turned under way: the loop still lasts a bar", at.size() > 1 ? at[1] - at[0] : 0);
        h.hits.clear(); h.set("sq_len", 5); h.run(1.5); check(h.steps().find("123451") != std::string::npos && h.steps().find('6') == std::string::npos, "Steps 5: " + h.steps());
        Host g; g.set("sq_run", 1); g.set("sq_rate", 9); g.on(60); g.run(0.30); g.hits.clear(); g.set("sq_len", 5); g.run(0.7); check(g.steps().substr(0, 4) == "4512", "shortened under way it goes on from where it was: " + g.steps());
    }
    {   // Strength and its influence
        for (int amt : { 0, 50, 100 }) {
            Host h; h.set("sq_run", 1); h.set("sq_rate", 9); h.set("sq_samt", (float)amt); h.set("vel_amp", 0); h.row("str", { 100, 50, 0, 75, 100, 100, 100, 100 }); h.on(60); h.run(0.6);
            const float a = amt * 0.01f; auto g = [&](float s) { const float x = 1 - a * (1 - s); return x * x; };
            const bool ok = std::fabs(h.hits[0].gain - 1) < 1e-4 && std::fabs(h.hits[1].gain - g(.5f)) < 1e-4 && std::fabs(h.hits[2].gain - g(0)) < 1e-4 && std::fabs(h.hits[3].gain - g(.75f)) < 1e-4;
            check(ok, "Str Amount " + std::to_string(amt) + ": level of the 0 step", h.hits[2].gain);
        }
        Host h; h.set("sq_run", 1); h.set("sq_rate", 9); h.set("sq_scut", 100); h.set("sq_sdec", 100); h.row("str", { 100, 50 }); h.on(60); h.run(0.2);
        check(std::fabs(h.p.engine_.vc_[0].velCut) < 1e-4 && h.p.engine_.vc_[1].velCut < -2.0f && h.p.engine_.vc_[1].stDec < 0.3f, "a weak step is darker and shorter", h.p.engine_.vc_[1].velCut);
        h.set("sq_run", 0); h.off(60); h.run(0.05); h.on(60); h.run(0.05); bool clean = true; for (auto& v : h.p.engine_.vc_) if (v.gate) clean = clean && v.stDec == 1.0f && v.velCut == 0.0f;
        check(clean, "switched off, a key plays at full strength again");
    }
    {   // Slide, Rest, Skip
        Host h; h.set("sq_run", 1); h.set("sq_rate", 9); h.row("pitch", { 0, 12, 5, 7 }); h.row("gate", { 0, 1, 2, 3, 0, 3, 3, 0 }); h.on(48); h.run(0.13);
        check(h.gates() == 1 && h.p.engine_.vc_[0].note == 60 && h.p.engine_.vc_[0].pitch < 59.0f, "a slide is on its way, not there at once", h.p.engine_.vc_[0].pitch);
        h.run(0.07); check(h.hits.size() == 1 && std::fabs(h.p.engine_.vc_[0].pitch - 60) < 0.01, "a slide arrives, without a new attack", h.p.engine_.vc_[0].pitch);
        h.run(0.08); check(h.gates() == 0 && h.p.seq_.step() == 3, "a rest is silent");
        h.run(0.9); check(h.steps().substr(0, 6) == "158158" , "skipped steps are left out: " + h.steps());
        Host a; a.set("sq_run", 1); a.row("gate", { 3, 3, 3, 3, 3, 3, 3, 3 }); a.on(60); a.run(1.0); check(a.hits.empty() && a.gates() == 0, "every step skipped: silence");
        a.row("gate", { 0 }); a.run(1.0); check(a.hits.size() >= 2, "and back again");
    }
    {   // orders
        Host b; b.set("sq_run", 1); b.set("sq_rate", 9); b.set("sq_order", 1); b.on(60); b.run(1.1); check(b.steps() == "876543218", "Backward: " + b.steps());
        Host p; p.set("sq_run", 1); p.set("sq_rate", 9); p.set("sq_order", 2); p.set("sq_len", 4); p.on(60); p.run(1.3); check(p.steps() == "12343212343", "Pendulum: " + p.steps());
        Host s; s.set("sq_run", 1); s.set("sq_rate", 9); s.set("sq_order", 3); s.on(60); s.run(4.05); bool each = true, differ = false; const std::string t = s.steps();
        for (size_t i = 0; i + 8 <= t.size(); i += 8) { std::string x = t.substr(i, 8); if (i && x != t.substr(0, 8)) differ = true; std::sort(x.begin(), x.end()); each = each && x == "12345678"; }
        check(each && differ, "Shuffle: every step once a trip, a new order each time: " + t.substr(0, 24));
        for (int o = 0; o < 4; ++o) { Host one; one.set("sq_run", 1); one.set("sq_rate", 9); one.set("sq_order", (float)o); one.set("sq_len", 1); one.on(60); one.run(0.6); check(one.steps() == "11111", "one step, order " + std::to_string(o)); }
    }
    {   // voices
        Host h; h.set("sq_run", 1); h.set("sq_rate", 9); h.set("sq_voices", 1); h.on(60); h.run(1.9); check(h.voices() == "1234512312345123", "Restart: the loop begins on voice 1: " + h.voices());
        Host b; b.set("sq_run", 1); b.set("sq_rate", 9); b.set("mode", 1); b.on(60); b.run(0.7); check(b.voices() == "154321", "Backward rotation: " + b.voices());
        Host r; r.set("sq_run", 1); r.set("sq_rate", 9); r.set("rr_reset", 1); r.on(60); r.run(0.7); check(r.voices() == "123451", "Reset on: the rotation still turns under a held key: " + r.voices());
        for (int m = 3; m < 6; ++m) { Host u; u.set("sq_run", 1); u.set("sq_rate", 9); u.set("mode", (float)m); u.row("gate", { 0, 1, 0, 2 }); u.row("pitch", { 0, 5, 7 }); u.on(48); u.run(0.2); bool all = true; for (auto& v : u.p.engine_.vc_) all = all && v.gate && v.note == 53;
            check(all, "unison mode " + std::to_string(m) + ": all five slide together"); u.run(0.2); check(u.gates() == 0, "   and all five rest"); u.off(48); u.run(0.1); check(u.gates() == 0, "   and end"); }
    }
    {   // chords
        Host h; h.set("sq_run", 1); h.set("sq_rate", 9); h.on(48); h.run(0.02); h.on(52); h.on(55); h.run(0.02); check(h.gates() == 3, "a rolled chord joins its first step", h.gates());
        h.run(0.1); check(h.gates() == 3, "and stays together", h.gates()); h.off(52); h.run(0.002); check(h.gates() == 2, "one key let go: its note ends", h.gates());
        for (int n : { 60, 64, 67, 71 }) h.on(n); h.run(0.4); check(h.gates() <= 5, "never more than five notes", h.gates());
        for (int n : { 48, 55, 60, 64, 67, 71 }) h.off(n); h.run(0.05); check(h.gates() == 0, "all keys up: silence", h.gates());
    }
    {   // Latch, the pedal, PLAY and STOP, all notes off
        Host h; h.set("sq_run", 2); h.set("sq_rate", 9); h.on(60); h.run(0.05); h.off(60); h.run(0.5); check(h.hits.size() == 5, "Latch goes on without the key", (double)h.hits.size());
        h.hits.clear(); h.on(67); h.run(0.05); h.off(67); h.run(0.4); bool ok = true; for (auto& x : h.hits) ok = ok && x.note == 67; check(ok && h.hits[0].step != 1, "a new key takes over in time: " + h.steps());
        h.on(67); h.run(0.02); h.off(67); h.run(0.3); check(h.gates() == 0 && h.p.seq_.step() == 0, "the same key again stops it");
        h.on(60); h.run(0.3); h.off(60); h.playing = true; h.hits.clear(); h.run(0.05); check(h.hits.size() == 1 && h.hits[0].step == 1, "PLAY starts at step 1");
        h.playing = false; h.run(0.05); check(h.gates() == 0 && h.p.seq_.step() == 0, "STOP ends a latched pattern");
        h.on(60); h.run(0.1); h.set("sq_run", 1); h.run(0.2); check(h.p.seq_.step() > 0, "Latch to Keys with the key down: goes on"); h.off(60); h.run(0.05); check(h.gates() == 0, "   and ends with it");
        Host p; p.set("sq_run", 1); p.set("sq_rate", 9); p.send(0xB0, 64, 127); p.on(60); p.run(0.1); p.off(60); p.run(0.3); check(p.p.seq_.step() > 0, "the pedal holds the keys"); p.send(0xB0, 64, 0); p.run(0.05); check(p.gates() == 0 && p.p.seq_.step() == 0, "   until it comes up");
        p.on(60); p.run(0.1); p.send(0xB0, 123, 0); p.run(0.05); check(p.gates() == 0 && p.p.seq_.step() == 0, "all notes off");
    }
    {   // switching it under a held chord
        Host h; h.set("sq_rate", 9); h.on(60); h.on(64); h.run(0.2); h.set("sq_run", 1); h.hits.clear(); h.run(0.4); check(h.hits.size() == 8, "switched on under a held chord it takes the chord over", (double)h.hits.size());
        h.set("sq_run", 0); h.run(0.05); check(h.gates() == 0, "switched off: silence"); h.off(60); h.off(64); h.on(67); h.run(0.05); check(h.gates() == 1 && h.p.engine_.lastNote_ == 67, "and the keys play again"); h.off(67); h.run(0.05); check(h.gates() == 0, "with no note left over");
    }
    {   // the pressure of a key follows it to the shifted note; MPE bend too
        Host h; h.set("sq_run", 1); h.set("sq_1_pitch", 12); h.set("t_cut", 100); h.on(60); h.run(0.05); h.send(0xA0, 60, 127); h.run(0.1); check(h.p.engine_.vc_[0].tsm.cut > 0.9f, "aftertouch of the key reaches its step", h.p.engine_.vc_[0].tsm.cut);
        Host m; m.set("sq_run", 1); m.set("mpe_on", 1); m.send(0x91, 60, 100); m.send(0xE1, 0, 80); m.run(0.1); check(std::fabs(m.p.engine_.voicePitch(0) - 72) < 0.05, "MPE bend reaches its step", m.p.engine_.voicePitch(0)); m.send(0x81, 60, 0); m.run(0.05); check(m.gates() == 0, "MPE: the note-off ends it");
    }
    {   // the block size changes nothing
        std::vector<float> a; double worst = 0;
        for (int size : { 32, 128, 441, 512 }) {
            Host h("Uneven Ground"); h.size = size; h.on(57); h.run(1.5, false); if (a.empty()) { a = h.rec; continue; }
            std::vector<int> on1, on2; (void)on1; double e = 0, s = 0; const size_t n = std::min(a.size(), h.rec.size());
            for (size_t i = 0; i < n; ++i) { e += std::pow(a[i] - h.rec[i], 2); s += a[i] * a[i]; } worst = std::max(worst, std::sqrt(e / s)); }
        std::printf("       (sound at other block sizes differs by %.3g; the voices' random courses follow the blocks)\n", worst);
        std::string ref; bool same = true;
        for (int size : { 1, 7, 128, 512 }) { Host h("Uneven Ground"); h.size = size; h.on(57); h.run(3.0, false); const std::string s = std::to_string(h.p.seq_.step()) + "/" + std::to_string((int)std::lround(h.p.seq_.left_ * 1000 + (h.now - 132300) / h.p.seq_.beat_ * 1000)); if (ref.empty()) ref = s; same = same && s == ref; }
        check(same, "the clock is the same at every block size, step/beats left: " + ref);
    }
    {   // anything goes: random settings, keys and transport
        mg::Rng rng; uint32_t bad = 0; int stuck = 0; double peak = 0;
        for (int round = 0; round < 60; ++round) {
            Host h; h.size = 32 + (int)(rng.next() % 481); std::vector<int> held;
            for (int k = 0; k < 60; ++k) {
                for (int j = 0; j < 6; ++j) { const int i = 148 + (int)(rng.next() % 44); h.p.setNormalised(i, rng.uni()); }
                if (rng.uni() < 0.2f) h.set("mode", (float)(rng.next() % 6));
                if (rng.uni() < 0.1f) h.set("rr_reset", (float)(rng.next() % 2));
                if (rng.uni() < 0.6f) { const int n = 30 + (int)(rng.next() % 70); h.on(n, 1 + (int)(rng.next() % 127)); held.push_back(n); }
                if (!held.empty() && rng.uni() < 0.5f) { const size_t at = rng.next() % held.size(); h.off(held[at]); held.erase(held.begin() + (long)at); }
                if (rng.uni() < 0.15f) h.send(0xB0, 64, rng.uni() < 0.5f ? 0 : 127);
                h.playing = rng.uni() < 0.5f; h.bpm = 30 + 270 * rng.uni(); h.run(0.03, false); peak = std::max(peak, h.pk);
            }
            for (int n : held) h.off(n); h.send(0xB0, 64, 0); h.run(0.02, false);
            if (h.p.getInt(148) == 2) h.set("sq_run", 1); h.run(0.05, false); stuck += h.gates(); bad += h.bad;
        }
        check(bad == 0 && peak <= 1.0, "60 random sessions: finite, peak", peak); check(stuck == 0, "and no note hangs", stuck);
    }
    {   // states: a 0.1.0 state (148 parameters) switches it off, a new one brings it back
        Host h("Eight Vents"); check(h.p.getInt(148) == 1 && h.p.getInt(h.id("sq_2_pitch")) == 7, "a program with a sequence brings it along");
        std::vector<uint8_t> now = h.p.internalSaveState(); h.pick("First Eruption"); check(h.p.getInt(148) == 0 && h.p.getInt(h.id("sq_2_pitch")) == 0, "a program without one switches it off");
        h.p.before(effSetChunk, (VstIntPtr)now.size(), now.data()); h.p.internalLoadState(now.data(), now.size()); check(h.p.getInt(148) == 1 && h.p.getInt(h.id("sq_2_pitch")) == 7, "a saved sequence comes back");
        std::vector<uint8_t> old = now; old[8] = 148; h.p.before(effSetChunk, (VstIntPtr)old.size(), old.data()); check(h.p.getInt(148) == 0, "a state of 0.1.0 has it Off");
    }
    {   // value texts
        Host h; int bad = 0; for (int i = 148; i < 192; ++i) for (float t : { 0.0f, 0.37f, 0.5f, 1.0f }) { std::string s; const float v = h.p.param(i).toPlain(t); if (!h.p.formatValue(i, v, s)) s = h.p.param(i).display(v); if (s.empty() || s.size() > 9) { ++bad; std::printf("       %s: '%s'\n", h.p.param(i).name.c_str(), s.c_str()); } }
        check(bad == 0 && h.p.numParams() == 193, "value texts are 1 to 9 characters", bad);
        bool names = true; for (int s = 0; s < 8; ++s) for (int r = 0; r < 4; ++r) names = names && std::string(mg::seqDef(mg::stepParam(s, r)).name) == "S" + std::to_string(s + 1) + (r == 0 ? " Pitch" : r == 1 ? " Strength" : r == 2 ? " Time" : " Gate");
        check(names, "the step table lines up with its names");
    }
    {   // what it costs, against the same five voices held
        double us[2]; for (int k = 0; k < 2; ++k) { double best = 1e9; for (int n = 0; n < 3; ++n) { Host h("Eight Vents"); h.size = 128; if (k == 0) h.set("sq_run", 0); h.set("sq_rate", 11); h.set("ae_r", 90); h.set("ae_s", 100); h.set("sq_gate", 100); for (int m : { 45, 52, 57, 60, 64 }) h.on(m); h.run(0.5, false);
            const auto t = std::chrono::steady_clock::now(); h.run(4.0, false); best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count() / 4.0 * 100); } us[k] = best; }
        std::printf("       load on this computer: five held keys %.2f %%, the sequencer on the same five keys %.2f %%\n", us[0], us[1]);
        check(us[1] < us[0] * 1.6 + 0.3, "the sequencer costs little", us[1] - us[0]);
    }
    std::printf(fails ? "[seq] %d FAILED\n" : "[seq] all passed\n", fails);
    return fails ? 1 : 0;
}
