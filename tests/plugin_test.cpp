// plugin_test.cpp - Magmaz as the MPC sees it: MIDI in, MPE, aftertouch, value texts. Exit code 1 if anything is off.
// SPDX-License-Identifier: MIT
#include <algorithm>
#include <atomic>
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
    std::printf("  %s %s (%.4g)\n", ok ? "ok  " : "FAIL", what.c_str(), got);
    if (!ok) ++fails;
}

struct Host
{
    Magmaz p;
    float l[128], r[128];
    std::vector<mpc::MidiEvent> q;
    double pk = 0;
    explicit Host(const char* prog) { p.prepare(44100, 128); for (int i = 0; i < mg::numPrograms(); ++i) if (!std::strcmp(mg::programName(i), prog)) p.setProgram(i); }
    void set(const char* id, float v) { for (int i = 0; i < p.numParams(); ++i) if (p.param(i).id == id) p.set(i, v); }
    void send(int s, int a, int b) { mpc::MidiEvent e; e.size = 3; e.data[0] = (uint8_t)s; e.data[1] = (uint8_t)a; e.data[2] = (uint8_t)b; q.push_back(e); }
    void run(double sec)
    {
        pk = 0;
        for (int n = (int)(sec * 44100 / 128) + 1; n > 0; --n) {
            float* o[2] = { l, r };
            mpc::ProcessContext c; c.outputs = o; c.numOutputs = 2; c.numFrames = 128; c.midi = q.data(); c.numMidiEvents = (int)q.size(); c.sampleRate = 44100;
            p.process(c); q.clear();
            for (float x : l) pk = std::max(pk, (double)std::fabs(x));
        }
    }
    double pitch(int v) { return p.engine_.voicePitch(v); }
};

int main()
{
    std::printf("Plugin level\n");
    {   // MPE: one note number on three channels, each with its own bend, press and slide, each ended by its own note-off
        Host h("Init Voice"); h.set("mpe_on", 1); h.set("t_chars", 0); h.set("t_cut", 50); h.set("cutoff", 50); h.run(0.02);
        for (int c = 1; c <= 3; ++c) { h.send(0xE0 | c, 0, c == 2 ? 80 : 64); h.send(0x90 | c, 60, 100); }
        h.run(0.2);
        check(std::fabs(h.pitch(0) - 60) < 0.01 && std::fabs(h.pitch(1) - 72) < 0.05 && std::fabs(h.pitch(2) - 60) < 0.01, "MPE bend moves its own note only, semitones", h.pitch(1) - 60);
        h.send(0xD0 | 3, 127, 0); h.run(0.2);
        check(h.p.engine_.vc_[2].tsm.cut > 0.45f && std::fabs(h.p.engine_.vc_[0].tsm.cut) < 0.01f, "MPE press opens its own note only", h.p.engine_.vc_[2].tsm.cut);
        h.send(0xB0 | 1, 74, 127); h.run(0.2);
        check(h.p.engine_.vc_[0].tsm.cut > 0.4f && std::fabs(h.p.engine_.vc_[1].tsm.cut) < 0.01f, "MPE slide moves its own note only", h.p.engine_.vc_[0].tsm.cut);
        h.send(0x80 | 2, 60, 0); h.run(0.3);
        check(h.p.engine_.voiceGate(0) && !h.p.engine_.voiceGate(1) && h.p.engine_.voiceGate(2), "an MPE note-off ends its own channel's note only");
        h.send(0x81, 60, 0); h.send(0x83, 60, 0); h.run(0.4); h.run(0.1);
        check(h.pk < 1e-4, "silent after the note-offs (short release, no plate)", h.pk);
    }
    {   // MPE in Mono: all five voices follow the one note's channel
        Host h("Init Voice"); h.set("mpe_on", 1); h.set("mode", 5); h.run(0.02); h.send(0x91, 60, 100); h.send(0xE1, 0, 80); h.run(0.2);
        bool all = true; for (int v = 0; v < 5; ++v) all = all && std::fabs(h.pitch(v) - 72) < 0.05;
        check(all, "MPE bend in Mono takes all five voices along");
    }
    {   // ordinary MIDI: bend, wheel, channel and polyphonic aftertouch
        Host h("Init Voice"); h.set("t_cut", 100); h.run(0.02); h.send(0x90, 60, 100); h.send(0x90, 64, 100); h.send(0xE0, 127, 127); h.run(0.2);
        check(std::fabs(h.pitch(0) - 62) < 0.01 && std::fabs(h.pitch(1) - 66) < 0.01, "the bend wheel moves everything two semitones", h.pitch(0) - 60);
        h.send(0xE0, 0, 64); h.send(0xA0, 64, 127); h.run(0.2);
        check(std::fabs(h.p.engine_.vc_[0].tsm.cut) < 0.01f && h.p.engine_.vc_[1].tsm.cut > 0.95f, "polyphonic aftertouch touches one key", h.p.engine_.vc_[1].tsm.cut);
        h.send(0xD0, 127, 0); h.run(0.2);
        check(h.p.engine_.vc_[0].tsm.cut > 0.95f, "channel aftertouch touches all", h.p.engine_.vc_[0].tsm.cut);
        h.send(0xD0, 0, 0); h.send(0xB0, 1, 127); double lo = 1e9, hi = 0;
        for (int i = 0; i < 400; ++i) { h.run(0.004); lo = std::min(lo, h.pitch(0)); hi = std::max(hi, h.pitch(0)); }
        check(hi - lo > 0.3, "the mod wheel brings vibrato, semitones", hi - lo);
        h.send(0xB0, 123, 0); h.run(0.3); h.run(0.1); check(h.pk < 1e-4, "all notes off", h.pk);
    }
    {   // aftertouch the other way: the voices part into a chord round voice 3
        Host h("Press to Cluster"); h.set("haze", 0); h.set("magma", 0); h.run(0.02); h.send(0x90, 60, 100); h.run(0.1); h.send(0xD0, 127, 0); h.run(0.5);
        const double w[5] = { 48, 55, 60, 67, 76 }; double worst = 0; for (int v = 0; v < 5; ++v) worst = std::max(worst, std::fabs(h.pitch(v) - w[v]));
        check(worst < 0.1, "Touch Chars down: a chord with voice 3 left alone, worst error", worst);
    }
    {   // picking a program leaves the player's MPE set-up alone
        Host h("Init Voice"); h.set("mpe_on", 1); h.set("mpe_bend_range", 24); h.p.setProgram(3);
        check(h.p.mpe().enabled && h.p.mpe().bendRange == 24, "a program pick keeps the MPE settings");
    }
    {   // every value text fits the screen and says something
        Host h("Init Voice"); int bad = 0;
        for (int i = 0; i < mg::kParams; ++i) for (float t : { 0.0f, 0.37f, 0.5f, 1.0f }) {
            std::string s; const float v = h.p.param(i).toPlain(t); if (!h.p.formatValue(i, v, s)) s = h.p.param(i).display(v);
            if (s.empty() || s.size() > 9) { ++bad; std::printf("       %s: '%s'\n", h.p.param(i).name.c_str(), s.c_str()); }
        }
        check(bad == 0, "value texts are 1 to 9 characters", bad);
        bool ids = true; for (int v = 0; v < 5; ++v) for (int c = 0; c < 8; ++c) { const std::string n = mg::paramDef(mg::trimParam(v, c)).name; ids = ids && n[1] == '1' + v; }
        ids = ids && std::string(mg::paramDef(mg::trimParam(4, mg::cRuins)).name) == "V5 Ruins" && std::string(mg::paramDef(mg::voiceParam(4, 3)).name) == "V5 Wave";
        check(ids, "the voice tables line up with their names");
    }
    std::printf(fails ? "[plugin] %d FAILED\n" : "[plugin] all passed\n", fails);
    return fails ? 1 : 0;
}
