// dsp_test.cpp - measures what Magmaz claims to do. Exit code 1 if anything is off.
// SPDX-License-Identifier: MIT
#include "magmaz_bank.h"
#include "magmaz_engine.h"

#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>

using namespace mg;

static int fails = 0;
static void check(bool ok, const std::string& what, double got = 0.0)
{
    std::printf("  %s %s (%.4g)\n", ok ? "ok  " : "FAIL", what.c_str(), got);
    if (!ok) ++fails;
}

struct Rig
{
    std::unique_ptr<Engine> e{ new Engine };
    float v[kParams];
    double fs;
    std::vector<float> L, R;
    explicit Rig(double rate = 44100.0) : fs(rate) { defaults(v); clean(); e->prepare(rate); }
    // a voice with nothing random, filter open, no effects
    void clean()
    {
        v[p_haze] = v[p_magma] = v[p_dusk] = v[p_m_cut] = v[p_rev_mix] = v[p_f_track] = v[p_vel_cut] = v[p_vel_amp] = 0;
        v[p_reso] = 0; v[p_cutoff] = 100; v[p_ae_a] = 0; v[p_ae_s] = 100; v[p_ae_r] = 10; v[p_level] = 60;
    }
    void apply() { e->setParams(v); }
    void start() { apply(); e->reset(); }
    void run(double sec, const std::function<void()>& each = nullptr)
    {
        size_t n = (size_t)(sec * fs), at = L.size();
        L.resize(at + n); R.resize(at + n);
        for (size_t d = 0; d < n; ) {
            const int m = (int)std::min<size_t>(64, n - d);
            e->process(&L[at + d], &R[at + d], m);
            if (each) each();
            d += (size_t)m;
        }
    }
    void clear() { L.clear(); R.clear(); }
};

static double rms(const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b; ++i) s += (double)x[i] * x[i];
    return std::sqrt(s / (double)std::max<size_t>(1, b - a));
}
static double peak(const std::vector<float>& x) { double p = 0; for (float f : x) p = std::max(p, (double)std::fabs(f)); return p; }
static bool finite(const std::vector<float>& x) { for (float f : x) if (!std::isfinite(f)) return false; return true; }
static double tone(const std::vector<float>& x, size_t a, size_t n, double hz, double fs)   // Hann-windowed amplitude
{
    double re = 0, im = 0, w = 0;
    for (size_t i = 0; i < n; ++i) {
        const double h = 0.5 - 0.5 * std::cos(2 * 3.141592653589793 * (double)i / (double)n), p = 2 * 3.141592653589793 * hz * (double)i / fs;
        re += h * x[a + i] * std::cos(p); im += h * x[a + i] * std::sin(p); w += h;
    }
    return 2 * std::sqrt(re * re + im * im) / w;
}
static double phaseAt(const std::vector<float>& x, size_t a, size_t n, double hz, double fs)
{
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos(2 * 3.141592653589793 * (double)i / (double)n), p = 2 * 3.141592653589793 * std::fmod(hz * (double)(a + i) / fs, 1.0);
        re += h * x[a + i] * std::cos(p); im -= h * x[a + i] * std::sin(p); }
    return std::atan2(im, re);
}
// Cents off, from how far the phase of the expected tone turns between two windows (good within a few Hz).
static double centsOff(const std::vector<float>& x, size_t a, size_t gap, size_t n, double hz, double fs)
{
    double d = phaseAt(x, a + gap, n, hz, fs) - phaseAt(x, a, n, hz, fs);
    d -= 2 * 3.141592653589793 * std::round(d / (2 * 3.141592653589793));
    return 1200 * std::log2(1 + d / (2 * 3.141592653589793) * fs / (double)gap / hz);
}
static double db(double x) { return 20 * std::log10(x + 1e-12); }

static void rotation()
{
    std::printf("Voice rotation\n");
    auto seq = [](int mode, int notes, bool rst) {
        Rig r; r.v[p_mode] = (float)mode; r.v[p_rr_reset] = rst; r.start();
        std::string s;
        for (int i = 0; i < notes; ++i) {
            r.e->noteOn(40 + i, 100);
            for (int k = 0; k < kVoices; ++k) if (r.e->voiceGate(k) && r.e->voiceNote(k) == 40 + i) s += (char)('1' + k);
            r.run(0.02); r.e->noteOff(40 + i); r.run(0.02);
        }
        return s;
    };
    const std::string f = seq(kForward, 7, false), b = seq(kBackward, 7, false), rr = seq(kRandom, 40, false), z = seq(kForward, 4, true);
    std::printf("  forward %s  backward %s  reset %s\n  random %s\n", f.c_str(), b.c_str(), z.c_str(), rr.c_str());
    check(f == "1234512", "forward goes 1 2 3 4 5 1 2");
    check(b == "1543215", "backward goes 1 5 4 3 2 1 5");
    check(z == "1111", "Reset starts each phrase at voice 1");
    bool all = true, rep = false;
    for (char c = '1'; c <= '5'; ++c) all = all && rr.find(c) != std::string::npos;
    for (size_t i = 1; i < rr.size(); ++i) rep = rep || rr[i] == rr[i - 1];
    check(all && !rep, "random uses every voice and never one twice in a row");
    {   // held chord notes survive while a free voice is left
        Rig r; r.start();
        for (int n : { 40, 44, 47 }) r.e->noteOn(n, 100);
        for (int i = 0; i < 12; ++i) { r.e->noteOn(70 + i, 100); r.e->noteOff(70 + i); }
        int held = 0; for (int k = 0; k < kVoices; ++k) if (r.e->voiceGate(k)) ++held;
        check(held == 3, "a held chord is not eaten by a melody", held);
        r.e->noteOn(50, 100); r.e->noteOn(51, 100); r.e->noteOn(52, 100);
        bool has = false; for (int k = 0; k < kVoices; ++k) has = has || r.e->voiceNote(k) == 52;
        check(has, "the sixth note steals");
    }
    {   // switched-off voices are skipped
        Rig r; r.v[p_v2_on] = r.v[p_v4_on] = 0; r.start();
        std::string s;
        for (int i = 0; i < 4; ++i) { r.e->noteOn(40 + i, 100); for (int k = 0; k < kVoices; ++k) if (r.e->voiceGate(k)) s += (char)('1' + k); r.e->noteOff(40 + i); }
        check(s == "1351", "switched-off voices are skipped: " + s);
    }
    {   // sustain pedal
        Rig r; r.start(); r.e->setPedal(true); r.e->noteOn(40, 100); r.e->noteOff(40); r.run(0.2);
        const bool on = r.e->voiceGate(0); r.e->setPedal(false); r.run(0.2);
        check(on && !r.e->voiceGate(0), "the sustain pedal holds and lets go");
    }
}

static void unison()
{
    std::printf("Unison\n");
    auto notes = [](Rig& r) { std::string s; for (int k = 0; k < kVoices; ++k) s += std::to_string(r.e->voiceNote(k)) + (k < 4 ? " " : ""); return s; };
    Rig r; r.v[p_mode] = kStaccato; r.v[p_ae_a] = 60; r.start();
    r.e->noteOn(40, 100); check(notes(r) == "40 40 40 40 40", "one key: all five voices");
    r.run(0.3);
    r.e->noteOn(47, 100); check(notes(r) == "40 47 40 47 40", "two keys share the voices: " + notes(r));
    r.e->noteOn(52, 100); check(notes(r) == "40 47 52 40 47", "three keys: " + notes(r));
    r.run(0.05);
    r.e->noteOff(47); r.run(0.03);
    check(notes(r) == "40 47 52 40 47", "Grace: the chord keeps its shape for a moment");
    r.run(0.15);
    check(notes(r) == "40 52 40 52 40", "then the voices regroup: " + notes(r));
    auto retrig = [](int mode) {
        Rig q; q.v[p_mode] = (float)mode; q.v[p_ae_a] = 0; q.v[p_ae_d] = 20; q.v[p_ae_s] = 0; q.start();
        q.e->noteOn(40, 100); q.run(0.5); const double before = q.e->voiceEnv(0);
        q.e->noteOn(45, 100); q.run(0.004); return q.e->voiceEnv(0) - before;
    };
    check(retrig(kStaccato) > 0.2, "Staccato starts the envelopes again", retrig(kStaccato));
    check(retrig(kLegato) < 0.01, "Legato does not", retrig(kLegato));
    Rig m; m.v[p_mode] = kMono; m.start(); m.e->noteOn(40, 100); m.e->noteOn(47, 100);
    const std::string a = notes(m); m.e->noteOff(47); const std::string b = notes(m);
    check(a == "47 47 47 47 47" && b == "40 40 40 40 40", "Mono plays one note and falls back to the held key");
}

static void pitch()
{
    std::printf("Pitch, sources, aliasing\n");
    const char* wn[5] = { "square", "saw", "shark", "triangle", "sine" };
    for (int w = 0; w < 5; ++w) {
        Rig r; for (int k = 0; k < kVoices; ++k) r.v[voiceParam(k, 3)] = (float)w;
        r.start(); r.e->noteOn(69, 100); r.run(1.2);
        const double c = centsOff(r.L, 8192, 4096, 8192, 440, r.fs);
        check(tone(r.L, 8192, 8192, 440, r.fs) > 0.02 && std::fabs(c) < 0.5, std::string(wn[w]) + " at A 440, cents off", c);
    }
    // aliasing: a high saw; everything that is not a harmonic is rubbish
    for (int kase = 0; kase < 3; ++kase) {
        Rig r; if (kase == 1) r.v[p_phase] = 60; if (kase == 2) { r.v[p_ruins] = 50; for (int k = 0; k < kVoices; ++k) r.v[voiceParam(k, 3)] = SINE; }
        r.start(); r.e->noteOn(93, 100); r.run(1.2);                                   // 1760 Hz
        double harm = 0, bad = 0; const size_t n = 16384;
        for (int h = 1; h * 1760.0 < 20000; ++h) harm += std::pow(tone(r.L, 8192, n, h * 1760.0, r.fs), 2);
        for (double f = 100; f < 12000; f += 21.5) { const double q = std::fmod(f, 1760.0); if (q > 30 && q < 1730) bad += std::pow(tone(r.L, 8192, n, f, r.fs), 2) / 1.5; }
        const char* nm[3] = { "saw", "saw with the phase bent", "sine folded by Ruins 50" };
        check(10 * std::log10(bad / harm) < (kase == 2 ? -38 : -45), std::string("aliasing below 12 kHz, 1760 Hz ") + nm[kase], 10 * std::log10(bad / harm));
    }
    { Rig r; r.v[p_sub_level] = 80; r.v[p_osc_level] = 0; r.start(); r.e->noteOn(69, 100); r.run(1);
      check(tone(r.L, 8192, 32768, 220, r.fs) > 0.05, "the sub sits an octave down", tone(r.L, 8192, 32768, 220, r.fs)); }
}

static void characters()
{
    std::printf("The eight characters\n");
    auto spreadOf = [](int c, float amt, int trimVoice, float trim) {       // pitch range of voices 1 and 2 over 12 s, in cents
        Rig r; r.v[p_haze + c] = amt; if (trimVoice >= 0) r.v[trimParam(trimVoice, c)] = trim;
        r.start(); r.e->noteOn(60, 100); r.e->noteOn(60, 100);
        double lo[2] = { 1e9, 1e9 }, hi[2] = { -1e9, -1e9 };
        r.run(12, [&] { for (int k = 0; k < 2; ++k) { lo[k] = std::min(lo[k], (double)r.e->voicePitch(k)); hi[k] = std::max(hi[k], (double)r.e->voicePitch(k)); } });
        return std::pair<double, double>((hi[0] - lo[0]) * 100, (hi[1] - lo[1]) * 100);
    };
    check(spreadOf(cMagma, 0, -1, 0).first < 0.01, "all at zero: the pitch stands still", spreadOf(cMagma, 0, -1, 0).first);
    check(spreadOf(cMagma, 100, -1, 0).first > 40, "Magma 100 drifts, cents", spreadOf(cMagma, 100, -1, 0).first);
    check(spreadOf(cTremor, 100, -1, 0).first > 40, "Tremor 100 flutters, cents", spreadOf(cTremor, 100, -1, 0).first);
    check(spreadOf(cEmber, 100, -1, 0).first > 150, "Ember 100 dips, cents", spreadOf(cEmber, 100, -1, 0).first);
    const auto only2 = spreadOf(cMagma, 0, 1, 100);
    check(only2.first < 0.01 && only2.second > 40, "the grid: voice 2 alone drifts, voice 1 stands still", only2.second);
    const auto calm2 = spreadOf(cMagma, 100, 1, -100);
    check(calm2.first > 40 && calm2.second < 0.01, "and a trim of -100 calms one voice", calm2.second);
    {   // Haze: a new value with each key press
        Rig r; r.v[p_haze] = 100; r.start(); double lo = 1e9, hi = -1e9; int distinct = 0; double last = 1e9;
        for (int i = 0; i < 40; ++i) { r.e->noteOn(60, 100); int k0 = i % 5; r.run(0.01); const double p = r.e->voicePitch(k0); if (std::fabs(p - last) > 1e-4) ++distinct; last = p; lo = std::min(lo, p); hi = std::max(hi, p); r.e->noteOff(60); r.run(0.01); }
        check(distinct >= 39 && hi - lo > 0.8 && hi - lo <= 1.51, "Haze detunes every key press anew, semitones", hi - lo);
    }
    {   // Ash moves the level, and adds noise
        auto wobble = [](float a) { Rig r; r.v[p_ash] = a; r.start(); r.e->noteOn(60, 100); r.run(8); double lo = 1e9, hi = 0;
            for (size_t i = 22050; i + 4410 < r.L.size(); i += 4410) { const double x = rms(r.L, i, i + 4410); lo = std::min(lo, x); hi = std::max(hi, x); } return db(hi / lo); };
        check(wobble(0) < 0.5 && wobble(100) > 6, "Ash moves the level, dB", wobble(100));
    }
    {   // Scree scatters the release
        auto times = [](float s) { Rig r; r.v[p_scree] = s; r.v[p_ae_r] = 45; r.start(); double lo = 1e9, hi = 0;
            for (int i = 0; i < 30; ++i) { r.e->noteOn(60, 100); r.run(0.05); const int k = i % 5; r.e->noteOff(60); double t = 0; while (r.e->voiceEnv(k) > 0.0f && t < 5) { r.run(0.005); t += 0.005; } r.e->allOff(); lo = std::min(lo, t); hi = std::max(hi, t); r.run(0.0); r.clear(); }
            return hi / lo; };
        check(times(0) < 1.1 && times(100) > 5, "Scree scatters the release, longest / shortest", times(100));
    }
    {   // Dusk places the voices: 1 middle, 2 and 4 left, 3 and 5 right
        Rig r; r.v[p_dusk] = 100; r.start(); for (int i = 0; i < 5; ++i) r.e->noteOn(60, 100); r.run(0.05);
        check(r.e->voicePan(0) == 0 && r.e->voicePan(1) == -0.5f && r.e->voicePan(3) == -1 && r.e->voicePan(2) == 0.5f && r.e->voicePan(4) == 1, "Dusk 100: 4 2 1 3 5 from left to right");
        r.v[p_dusk] = 0; r.v[p_v1_dusk] = -60; r.apply(); r.run(0.05);
        check(std::fabs(r.e->voicePan(0) + 0.6) < 1e-5 && r.e->voicePan(1) == 0, "V1 Pan moves voice 1 only", r.e->voicePan(0));
    }
    {   // Ruins folds: a sine grows harmonics, and level stays sane
        auto thd = [](float a) { Rig r; r.v[p_ruins] = a; for (int k = 0; k < kVoices; ++k) r.v[voiceParam(k, 3)] = SINE; r.start(); r.e->noteOn(57, 100); r.run(1);
            double h = 0; for (int i = 2; i < 20; ++i) h += std::pow(tone(r.L, 8192, 16384, 220.0 * i, r.fs), 2); return db(std::sqrt(h) / tone(r.L, 8192, 16384, 220, r.fs)); };
        const double t0 = thd(0), t30 = thd(30), t100 = thd(100);
        check(t0 < -45 && t30 > t0 + 10 && t100 > -6, "Ruins grows harmonics, dB at 100", t100);
    }
}

static void filterTest()
{
    std::printf("Filter\n");
    auto resp = [](int type, float cut, double hz) {
        Rig r; for (int k = 0; k < kVoices; ++k) r.v[voiceParam(k, 3)] = SINE; r.v[p_f_type] = (float)type; r.v[p_cutoff] = cut; r.v[p_osc_level] = 15;
        const float n = 69.0f + 12.0f * (float)std::log2(hz / 440.0); r.start(); r.e->noteOn((int)std::lround(n), 100); r.run(1);
        const double f = 440.0 * std::pow(2.0, ((int)std::lround(n) - 69) / 12.0); return db(tone(r.L, 8192, 16384, f, r.fs));
    };
    const float cut = 50;                                                              // 598 Hz
    const double lp = resp(0, cut, 4699) - resp(0, cut, 2349), pass = resp(0, 100, 131) - resp(0, cut, 131);
    check(lp < -21 && lp > -28, "low-pass falls 24 dB an octave", lp);
    check(std::fabs(pass) < 1.5, "and leaves the bass alone", pass);
    const double up = resp(1, cut, 4699) - resp(1, cut, 2349), dn = resp(1, cut, 598) - resp(1, cut, 147);
    check(up < -13 && dn > 15, "band-pass falls on both sides: up, dB / octave", up);
    {   // self-oscillation tracks the keys
        for (int note : { 48, 60, 72 }) {
            Rig r; r.v[p_osc_level] = 0; r.v[p_reso] = 100; r.v[p_f_track] = 100; r.v[p_cutoff] = 38; r.start(); r.e->noteOn(note, 100); r.run(2);
            const double f = cutoffHz(38) * std::pow(2.0, (note - 60) / 12.0);
            double best = 0, at = 0; for (double q = f * 0.94; q < f * 1.06; q += f * 0.002) { const double a = tone(r.L, 40000, 32768, q, r.fs); if (a > best) { best = a; at = q; } }
            check(best > 0.03 && std::fabs(1200 * std::log2(at / f)) < 25, "full Reso sings in tune, cents off", 1200 * std::log2(at / f));
        }
    }
}

static void timing()
{
    std::printf("Envelopes and LFO\n");
    auto loopHz = [](Rig& r, int voice, double sec) { int c = 0; float a = 0, b = 0; r.run(sec, nullptr); r.clear();
        size_t n = (size_t)(sec * r.fs); float l, q; for (size_t i = 0; i < n; ++i) { r.e->process(&l, &q, 1); const float x = r.e->voiceEnv(voice); if (b > a && b >= x && b > 0.5f) ++c; a = b; b = x; } return c / sec; };
    { Rig r; r.v[p_ae_loop] = 1; r.v[p_ae_a] = r.v[p_ae_d] = r.v[p_ae_s] = 0; r.start(); r.e->noteOn(60, 100); const double h = loopHz(r, 0, 2);
      check(std::fabs(h - 32.7) < 1, "the shortest loop runs at C1, Hz", h); }
    { Rig r; r.v[p_ae_loop] = 1; r.v[p_ae_a] = r.v[p_ae_d] = r.v[p_ae_s] = 0; r.v[p_ae_track] = 100; r.start(); r.e->noteOn(72, 100); const double h = loopHz(r, 0, 2);
      check(std::fabs(h - 65.4) < 2, "with full tracking an octave up doubles it, Hz", h); }
    { Rig r; r.v[p_ae_loop] = 1; r.v[p_env_clk] = 1; r.v[p_ae_a] = 0; r.v[p_ae_d] = 50; r.v[p_ae_s] = 0; r.start(); r.e->setTransport(false, false, 0, 120); r.e->noteOn(60, 100); const double h = loopHz(r, 0, 8);
      check(std::fabs(h - 4.0) < 0.13, "clocked loop of an eighth at 120 bpm, Hz", h); }
    check(std::fabs(lfoHz(0, false) - 0.0639) < 0.001 && std::fabs(lfoHz(100, false) - 4.8) < 0.15 && std::fabs(lfoHz(100, true) - 65.4) < 0.5, "LFO ranges end on C", lfoHz(100, true));
    { Rig r; r.v[p_ae_r] = 100; r.start(); r.e->noteOn(60, 100); r.run(0.1); r.e->noteOff(60); r.run(10); check(r.e->voiceEnv(0) > 0.98, "Release 100 holds on", r.e->voiceEnv(0)); }
    {   // glide: constant rate, slower going down
        auto t = [](int a, int b) { Rig r; r.v[p_mode] = kMono; r.v[p_glide] = 70; r.start(); r.e->noteOn(a, 100); r.run(0.1); r.e->noteOn(b, 100); double s = 0; while (std::fabs(r.e->voicePitch(0) - (float)b) > 0.01f && s < 9) { r.run(0.005); s += 0.005; } return s; };
        const double u = t(48, 60), u2 = t(48, 72), d = t(60, 48);
        check(std::fabs(u2 / u - 2) < 0.05 && std::fabs(d / u - 1.1) < 0.04, "glide: two octaves take twice as long, down 10 % longer", d / u);
    }
    {   // the LFO is locked to the song: the same bar position gives the same pan, whatever came before
        auto panAt = [](double before) { Rig r; r.v[p_lfo_clk] = 1; r.v[p_l_dusk] = 60; r.start(); r.e->noteOn(60, 100); r.run(before);
            r.e->setTransport(true, true, 8.37, 120); r.run(0.001); return (double)r.e->voicePan(0); };
        check(std::fabs(panAt(0.1) - panAt(0.733)) < 1e-4 && std::fabs(panAt(0.1)) > 0.01, "a clocked LFO follows the song position", panAt(0.1));
    }
    {   // the shared LFO on an effect knob: up uses the highest of the five, down the lowest
        // (with Dusk at 0 the dry sound is mono, so the side signal is all plate; measured while the notes are held)
        auto wet = [](float amt) { Rig r; r.v[p_rev_mix] = 50; r.v[p_l_revmix] = amt; r.v[p_rev_amt] = 60; r.start(); for (int i = 0; i < 5; ++i) r.e->noteOn(40 + i * 5, 100); r.run(1); r.clear(); r.run(3);
            for (size_t i = 0; i < r.L.size(); ++i) r.L[i] -= r.R[i];
            return db(rms(r.L, 0, r.L.size())); };
        check(wet(45) > wet(-45) + 3, "LFO RevMix: up opens the plate, down closes it, dB apart", wet(45) - wet(-45));
    }
}

static void clicks()
{
    std::printf("Clicks and safety\n");
    {   // jumping knobs on a held sine: no sample step much larger than the sine's own
        for (int p : { (int)p_cutoff, (int)p_ruins, (int)p_dusk, (int)p_osc_level, (int)p_rev_mix, (int)p_drv_mix, (int)p_phase, (int)p_v1_level, (int)p_v1_wave, (int)p_v1_on, (int)p_level }) {
            Rig r; for (int k = 0; k < kVoices; ++k) r.v[voiceParam(k, 3)] = SINE; r.start(); r.e->noteOn(45, 100); r.run(0.5);
            auto step = [&](size_t a, size_t b) { double m = 0; for (size_t i = a + 2; i < b; ++i) m = std::max(m, (double)std::fabs(r.L[i] - 2 * r.L[i - 1] + r.L[i - 2])); return m; };
            const size_t at = r.L.size(); const float was = r.v[p]; const ParamDef& d = paramDef(p);
            r.v[p] = was > (d.mn + d.mx) / 2 ? (p == p_cutoff ? 30.0f : d.mn) : (p == p_phase ? 50.0f : (p == p_osc_level ? 50.0f : d.mx)); if (p == p_v1_wave) r.v[p] = TRI; r.apply(); r.run(0.004);
            check(step(at - 400, at + 170) < 0.045, std::string("no click when ") + d.name + " jumps", step(at - 400, at + 170));
        }
    }
    {   // fuzz: every knob, every mode, notes, pedal, touch
        Rng z; double pk = 0; bool ok = true;
        for (double fs : { 44100.0, 48000.0, 96000.0 }) {
            Rig r(fs); r.start(); r.L.reserve(1 << 22); r.R.reserve(1 << 22);
            for (int i = 0; i < 6000; ++i) {
                for (int k = 0; k < 3; ++k) { const int p = (int)(z.next() % kParams); const ParamDef& d = paramDef(p); r.v[p] = z.next() % 4 == 0 ? (z.next() & 1 ? d.mx : d.mn) : std::round(d.mn + (d.mx - d.mn) * z.uni()); }
                r.v[p_level] = 100; r.apply();
                const int n = 24 + (int)(z.next() % 80);
                if (z.next() & 1) r.e->noteOn(n, 1 + (int)(z.next() % 127)); else r.e->noteOff(n);
                if (z.next() % 40 == 0) r.e->setPedal(z.next() & 1);
                if (z.next() % 200 == 0) r.e->allOff();
                Touch t; t.bend = z.bi() * 48; t.chars = z.bi(); t.cut = z.bi() * 2; t.lfo = z.bi(); t.ruins = z.bi(); t.phase = z.bi(); r.e->setVoiceTouch((int)(z.next() % 5), t);
                r.e->setTransport(z.next() & 1, true, i * 0.1, 20 + 280 * z.uni());
                r.clear(); r.run((1 + z.next() % 512) / fs); ok = ok && finite(r.L) && finite(r.R); pk = std::max(pk, std::max(peak(r.L), peak(r.R)));
            }
        }
        check(ok && pk <= 1.0, "18000 random moves: finite and never over full scale", pk);
    }
    for (float a : { 0.0f, 30.0f, 60.0f, 100.0f }) {                  // the plate: a longer tail is not a louder one
        auto lev = [&](float mix) { Rig r; r.v[p_rev_amt] = a; r.v[p_rev_mix] = mix; r.v[p_level] = 40; r.v[p_haze] = r.v[p_magma] = 40; r.start(); for (int n : { 48, 55, 60, 64 }) r.e->noteOn(n, 100); r.run(12); return db(rms(r.L, r.L.size() / 2, r.L.size())); };
        const double g = lev(100) - lev(0); check(g < 2.5 && g > -8, "plate level against dry, dB, at Rev Amount " + std::to_string((int)a), g);
    }
    {   // silence after everything
        Rig r; programValues(0, r.v); r.start(); r.e->noteOn(60, 100); r.run(1); r.e->noteOff(60); r.run(60);
        check(rms(r.L, r.L.size() - 4410, r.L.size()) < 1e-5, "a pad dies away completely in a minute", rms(r.L, r.L.size() - 4410, r.L.size()));
    }
    {   // the block size does not matter to the notes (events are honoured inside a block)
        Rig r; r.start(); r.e->noteOn(60, 100); r.run(1); const double dc = [&] { double s = 0; for (float f : r.L) s += f; return s / (double)r.L.size(); }();
        check(std::fabs(dc) < 0.003, "no DC", dc);
    }
}

static void programs()
{
    std::printf("Programs (note 48 + 55 + 60 held 3 s, released 3 s)\n");
    for (int p = 0; p < numPrograms(); ++p) {
        Rig r; programValues(p, r.v); r.start(); r.e->setTransport(false, false, 0, 120);
        for (int n : { 48, 55, 60 }) r.e->noteOn(n, 105);
        r.run(3); for (int n : { 48, 55, 60 }) r.e->noteOff(n); r.run(3);
        double best = 0; for (size_t i = 0; i + 8820 < r.L.size(); i += 4410) best = std::max(best, 0.5 * (std::pow(rms(r.L, i, i + 8820), 2) + std::pow(rms(r.R, i, i + 8820), 2)));
        const double l = 10 * std::log10(best + 1e-12), pk = std::max(peak(r.L), peak(r.R)), bal = db(rms(r.L, 0, r.L.size()) / rms(r.R, 0, r.R.size()));
        const bool ok = finite(r.L) && pk < 0.98 && l > -26 && l < -6 && std::fabs(bal) < 7;
        std::printf("  %s %-22s %6.1f dB  peak %.2f  L/R %+5.1f dB\n", ok ? "ok  " : "FAIL", programName(p), l, pk, bal);
        if (!ok) ++fails;
    }
}

static void speed()
{
    Rig r; r.v[p_noise] = 40; r.v[p_sub_level] = 60; r.v[p_sub_wave] = 1; r.v[p_osc_level] = 80; r.v[p_ruins] = 60; r.v[p_l_phase] = 50; r.v[p_f_type] = 1; r.v[p_drv_mix] = 50; r.v[p_rev_mix] = 50; r.v[p_lfo_range] = 1;
    r.start(); for (int i = 0; i < 5; ++i) r.e->noteOn(50 + i, 100);
    const auto t0 = std::chrono::steady_clock::now(); r.run(20);
    std::printf("Worst case, five voices, everything on: %.2f %% of one PC core\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 20 * 100);
}

int main(int argc, char** argv)
{
    // dsp_test [group]: tools/run_tests.py runs the groups side by side, and "speed" alone so its figure is honest
    const std::string g = argc > 1 ? argv[1] : "all";
    const bool all = g == "all";
    if (all || g == "voices") { rotation(); unison(); timing(); }
    if (all || g == "sound") { pitch(); filterTest(); }
    if (all || g == "chars") characters();
    if (all || g == "safety") clicks();
    if (all || g == "programs") programs();
    if (all || g == "speed") speed();
    std::printf(fails ? "[%s] %d FAILED\n" : "[%s] all passed\n", g.c_str(), fails);
    return fails ? 1 : 0;
}
