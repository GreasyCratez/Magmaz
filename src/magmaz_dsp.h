// magmaz_dsp.h - the building blocks of Magmaz: cheap maths, the phase-bent oscillator, the filter stage, the
// wavefolder, envelopes, random movement, the drive and the plate. No allocation after the constructor.
//
// SPDX-License-Identifier: MIT (all code here is original to GreasyCratez)
//
// Five voices have to fit on a 32-bit ARM core, so nothing is oversampled. Aliasing is dealt with at the source:
//   * every step and every corner of the oscillator gets a two-sample polynomial correction (BLEP / BLAMP);
//   * the wavefolder and the soft clippers are averaged over the sample exactly (first-order antiderivative
//     anti-aliasing), in forms that need no division by a difference and so never lose precision.
#ifndef MAGMAZ_DSP_H
#define MAGMAZ_DSP_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mg {

constexpr float kPi = 3.14159265f;

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }

// 2^x, x within +-12.
inline float fastExp2(float x)
{
    static const float kPow[25] = {
        1.0f / 4096, 1.0f / 2048, 1.0f / 1024, 1.0f / 512, 1.0f / 256, 1.0f / 128, 1.0f / 64, 1.0f / 32, 1.0f / 16,
        1.0f / 8, 1.0f / 4, 1.0f / 2, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096 };
    x = clampf(x, -11.99f, 11.99f);
    int i = (int)x;
    if ((float)i > x) --i;
    const float f = x - (float)i;
    const float p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013333f))));
    return p * kPow[i + 12];
}

// sin(2 pi t) for any |t| < 1e6, error below 2e-4.
inline float sin2pi(float t)
{
    t -= (float)(int)(t + (t >= 0.0f ? 0.5f : -0.5f));                 // -0.5..0.5
    if (t > 0.25f) t = 0.5f - t;
    else if (t < -0.25f) t = -0.5f - t;
    const float x = t * (2.0f * kPi);
    const float x2 = x * x;
    return x * (1.0f + x2 * (-0.16666667f + x2 * (0.0083333310f + x2 * -0.00018363f)));
}

// "Pushed past its limit a control folds back": reflect into lo..hi.
inline float foldInto(float x, float lo, float hi)
{
    const float w = hi - lo;
    float t = (x - lo) / (2.0f * w);
    t -= (float)(int)t;
    if (t < 0.0f) t += 1.0f;
    t *= 2.0f;
    return lo + w * (t <= 1.0f ? t : 2.0f - t);
}

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float bi() { return (float)(int32_t)next() * (1.0f / 2147483648.0f); }        // -1..1
    inline float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }            // 0..1
};

// ------------------------------------------------------------------------------------------------------------
// Oscillator. One phase, bent at a knee k: the first k of the cycle plays the wave's first half, the rest its
// second half (k = 0.5 is unbent). Square, saw, triangle and sine are mixed by weight; "Shark" is saw + triangle.
// ------------------------------------------------------------------------------------------------------------
struct WaveMix { float sq = 0, saw = 0, tri = 0, sine = 0; };

struct Osc
{
    float phase = 0.0f, z = 0.0f;
    bool hi = true;                               // still in the first half

    void reset(float ph) { phase = ph; z = 0.0f; hi = ph < 0.5f; }

    // s1 = 0.5 / k, s2 = 0.5 / (1 - k): the slopes of the bent phase
    inline float tick(float inc, float k, float s1, float s2, const WaveMix& w)
    {
        float cur = 0.0f, prev = 0.0f;
        phase += inc;
        if (hi && phase >= k) {                                                          // the knee
            hi = false;
            const float d = clampf((phase - k) / inc, 0.0f, 1.0f), e = 1.0f - d;
            const float h = -2.0f * w.sq;
            const float m = inc * (2.0f * w.saw * (s2 - s1) - 4.0f * w.tri * (s1 + s2));
            prev += d * d * (0.5f * h + m * d * (1.0f / 6.0f));
            cur += e * e * (-0.5f * h + m * e * (1.0f / 6.0f));
        }
        if (phase >= 1.0f) {                                                             // the wrap
            phase -= 1.0f;
            hi = true;
            const float d = clampf(phase / inc, 0.0f, 1.0f), e = 1.0f - d;
            const float h = 2.0f * w.sq - 2.0f * w.saw;
            const float m = inc * (2.0f * w.saw * (s1 - s2) + 4.0f * w.tri * (s1 + s2));
            prev += d * d * (0.5f * h + m * d * (1.0f / 6.0f));
            cur += e * e * (-0.5f * h + m * e * (1.0f / 6.0f));
        }
        const float u = hi ? phase * s1 : 0.5f + (phase - k) * s2;
        cur += w.saw * (2.0f * u - 1.0f);
        cur += hi ? w.sq + w.tri * (4.0f * u - 1.0f) : -w.sq + w.tri * (3.0f - 4.0f * u);
        if (w.sine > 0.0f) cur -= w.sine * sin2pi(u + 0.25f);                              // -cos: in step with the triangle
        const float out = z + prev;
        z = cur;
        return out;
    }
};

struct SubOsc
{
    float phase = 0.0f, z = 0.0f;
    bool hi = true;
    void reset() { phase = 0.0f; z = 0.0f; hi = true; }
    inline float sine(float inc)
    {
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        hi = phase < 0.5f;
        const float o = z;
        z = -sin2pi(phase + 0.25f);
        return o;
    }
    inline float square(float inc)
    {
        float cur = 0.0f, prev = 0.0f;
        phase += inc;
        float h = 0.0f, d = 0.0f;
        if (hi && phase >= 0.5f) { hi = false; h = -1.0f; d = (phase - 0.5f) / inc; }
        else if (phase >= 1.0f) { phase -= 1.0f; hi = true; h = 1.0f; d = phase / inc; }
        if (h != 0.0f) {
            d = clampf(d, 0.0f, 1.0f);
            prev = h * d * d;
            cur = -h * (1.0f - d) * (1.0f - d);
        }
        cur += hi ? 1.0f : -1.0f;
        const float out = z + prev;
        z = cur;
        return out;
    }
};

// ------------------------------------------------------------------------------------------------------------
// Soft clipper x / sqrt(1 + x^2), averaged over the sample: its antiderivative is sqrt(1 + x^2), and the
// difference quotient simplifies to (x0 + x1) / (sqrt(1 + x0^2) + sqrt(1 + x1^2)).
// ------------------------------------------------------------------------------------------------------------
struct SoftClip
{
    float x1 = 0.0f, r1 = 1.0f;
    void reset() { x1 = 0.0f; r1 = 1.0f; }
    inline float process(float x)
    {
        const float r = std::sqrt(1.0f + x * x);
        const float y = (x + x1) / (r + r1);
        x1 = x; r1 = r;
        return y;
    }
};

// ------------------------------------------------------------------------------------------------------------
// Wavefolder y = sin(2 pi x), averaged over the sample: (cos a - cos b) / (b - a) = sin(mid) * sinc(half step).
// ------------------------------------------------------------------------------------------------------------
struct Folder
{
    float x1 = 0.0f;
    void reset() { x1 = 0.0f; }
    inline float process(float x)                 // x in cycles
    {
        const float mid = 0.5f * (x + x1), half = 0.5f * (x - x1);
        x1 = x;
        const float a = half * (2.0f * kPi);
        const float sinc = std::fabs(half) < 0.02f ? 1.0f - a * a * (1.0f / 6.0f) : sin2pi(half) / a;
        return sin2pi(mid) * sinc;
    }
};

// ------------------------------------------------------------------------------------------------------------
// Two-pole state-variable stage, solved without a unit delay. "grit" adds damping that grows with the square of
// the band-pass swing: a hot signal is held back and distorts, and self-oscillation settles at a fixed size.
// ------------------------------------------------------------------------------------------------------------
struct Svf
{
    float s1 = 0.0f, s2 = 0.0f, bp = 0.0f, lp = 0.0f;
    void reset() { s1 = s2 = bp = lp = 0.0f; }
    inline void tick(float x, float g, float k, float grit)
    {
        const float kk = k + grit * bp * bp;
        const float hp = (x - (g + kk) * s1 - s2) / (1.0f + g * (g + kk));
        const float v1 = g * hp;
        bp = v1 + s1;
        s1 = bp + v1;
        const float v2 = g * bp;
        lp = v2 + s2;
        s2 = lp + v2;
    }
    void flush()
    {
        if (!(std::fabs(s1) < 1.0e6f) || !(std::fabs(s2) < 1.0e6f)) reset();
        if (std::fabs(s1) < 1.0e-18f) s1 = 0.0f;
        if (std::fabs(s2) < 1.0e-18f) s2 = 0.0f;
        if (std::fabs(bp) < 1.0e-18f) bp = 0.0f;
    }
};

// ------------------------------------------------------------------------------------------------------------
// Envelope with exact segment times (attack rises on a curve, decay and release fall as a cube), so a looping
// envelope keeps time with the clock. Times come in per tick, already tracked, scattered and clocked.
// ------------------------------------------------------------------------------------------------------------
struct Env
{
    enum { kIdle = 0, kAttack, kDecay, kSustain, kRelease };
    int stage = kIdle;
    float t = 0.0f, v = 0.0f, from = 0.0f;

    void reset() { stage = kIdle; t = v = from = 0.0f; }
    void gateOn() { stage = kAttack; t = 0.0f; from = v; }
    void gateOff() { if (stage != kIdle && stage != kRelease) { stage = kRelease; t = 0.0f; from = v; } }
    bool idle() const { return stage == kIdle; }

    inline float tick(float dt, float a, float d, float s, float r, bool loop)
    {
        for (int guard = 0; guard < 4; ++guard) {
            if (stage == kAttack) {
                t += dt / std::max(a, 1.0e-4f);
                if (t < 1.0f) { v = from + (1.0f - from) * t * (2.0f - t); return v; }
                dt = (t - 1.0f) * std::max(a, 1.0e-4f);                       // the rest of the tick goes to the decay
                stage = kDecay; t = 0.0f; v = 1.0f;
            }
            else if (stage == kDecay) {
                t += dt / std::max(d, 1.0e-4f);
                if (t < 1.0f) { const float q = 1.0f - t; v = s + (1.0f - s) * q * q * q; return v; }
                v = s;
                if (!loop) { stage = kSustain; return v; }
                dt = (t - 1.0f) * std::max(d, 1.0e-4f);
                stage = kAttack; t = 0.0f; from = s;
            }
            else if (stage == kSustain) {
                if (loop) { stage = kAttack; t = 0.0f; from = v; continue; }
                v += (s - v) * std::min(1.0f, dt * 60.0f);                    // the slider moves a held note smoothly
                return v;
            }
            else if (stage == kRelease) {
                t += dt / std::max(r, 1.0e-4f);
                if (t >= 1.0f) { reset(); return 0.0f; }
                const float q = 1.0f - t;
                v = from * q * q * q;
                return v;
            }
            else return 0.0f;
        }
        return v;
    }
};

// A random course: glides on an S-curve from one random value to the next, each leg a slightly different length.
struct Wander
{
    float a = 0.0f, b = 0.0f, t = 1.0f, speed = 1.0f;
    void seed(Rng& r) { a = r.bi(); b = r.bi(); t = r.uni(); speed = 0.7f + 0.6f * r.uni(); }
    inline float tick(float legs, Rng& r)         // legs = how much of a leg passes in this tick
    {
        t += legs * speed;
        if (t >= 1.0f) { t -= 1.0f; if (t >= 1.0f) t = 0.0f; a = b; b = r.bi(); speed = 0.7f + 0.6f * r.uni(); }
        return a + (b - a) * t * t * (3.0f - 2.0f * t);
    }
};

// ------------------------------------------------------------------------------------------------------------
// Stereo drive: a scoop that Color moves (it phases when Color is modulated), then a bent soft clipper per side.
// ------------------------------------------------------------------------------------------------------------
struct Drive
{
    Svf scoop[2];
    SoftClip clip[2];
    float dc[2] = {}, lp[2] = {};
    void reset() { for (int c = 0; c < 2; ++c) { scoop[c].reset(); clip[c].reset(); dc[c] = lp[c] = 0.0f; } }
    // g = scoop frequency (tan form), pre = gain into the clipper, post = gain after, lpc / dcc = one-pole amounts
    inline float process(int c, float x, float g, float pre, float post, float lpc, float dcc)
    {
        scoop[c].tick(x, g, 0.9f, 0.0f);
        const float in = (x - 0.62f * 0.9f * scoop[c].bp) * pre;
        float y = clip[c].process(in + 0.22f);                         // the two halves of an inverter never match
        dc[c] += dcc * (y - dc[c]);
        y = (y - dc[c]) * post;
        lp[c] += lpc * (y - lp[c]);
        return lp[c];
    }
};

// ------------------------------------------------------------------------------------------------------------
// Plate: pre-delay, four diffusers a side, eight damped lines mixed by a Householder matrix, two of them slowly
// moving. One control sets length, movement and width together.
// ------------------------------------------------------------------------------------------------------------
struct Plate
{
    static constexpr int kN = 8, kAp = 4, kLineMax = 16384, kApMax = 2048;
    std::vector<float> mem;
    float* line[kN] = {};
    float* ap[2][kAp] = {};
    float* pre = nullptr;
    int len[kN] = {}, apLen[2][kAp] = {}, preLen = 0, w = 0;
    float damp[kN] = {}, low[kN] = {}, gain[kN] = {}, dampC = 0.5f, fs = 44100.0f, norm = 0.2f, lfo = 0.0f, dep = 0.0f, width = 1.0f;
    float tiltL = 0.0f, tiltR = 0.0f, tiltC = 0.1f, tilt = 0.0f, lowC = 0.005f, sideLow = 0.0f, sideC = 0.03f;

    void allocate()
    {
        mem.assign((size_t)(kN * kLineMax + 2 * kAp * kApMax + kLineMax), 0.0f);
        float* p = mem.data();
        for (int i = 0; i < kN; ++i) { line[i] = p; p += kLineMax; }
        for (int c = 0; c < 2; ++c) for (int i = 0; i < kAp; ++i) { ap[c][i] = p; p += kApMax; }
        pre = p;
    }
    void prepare(float sampleRate)                              // no allocation; good up to 192 kHz
    {
        fs = sampleRate;
        static const float ms[kN] = { 31.7f, 37.3f, 41.9f, 47.1f, 53.3f, 59.9f, 67.1f, 73.7f };
        static const float am[2][kAp] = { { 4.77f, 3.59f, 9.31f, 7.13f }, { 4.61f, 3.73f, 9.07f, 7.39f } };
        for (int i = 0; i < kN; ++i) len[i] = std::min(kLineMax - 64, (int)(ms[i] * 0.001f * fs) | 1);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < kAp; ++i) apLen[c][i] = std::min(kApMax - 1, (int)(am[c][i] * 0.001f * fs) | 1);
        preLen = std::min(kLineMax - 1, (int)(0.012f * fs));
        reset();
        set(0.45f, 0.5f);
    }
    void reset()
    {
        std::fill(mem.begin(), mem.end(), 0.0f);
        for (int i = 0; i < kN; ++i) damp[i] = low[i] = 0.0f;
        w = 0; tiltL = tiltR = sideLow = 0.0f;
    }
    // Once a control tick. amount 0..1: 0.35 s .. 14 s, still .. swimming, narrow .. wide. colour 0..1: dark .. bright
    void set(float amount, float colour)
    {
        const float rt = 0.35f * fastExp2(amount * 5.3f);
        const float perSec = -9.9657843f / rt;                                  // -60 dB as a power of two
        for (int i = 0; i < kN; ++i) gain[i] = fastExp2(perSec * (float)len[i] / fs);
        norm = (1.15f - 0.42f * std::min(1.0f, amount * 2.0f)) * std::sqrt(std::max(1.0f - gain[4] * gain[4], 1.0e-4f));  // a long tail is not a louder one
        dampC = 1.0f - fastExp2(-1.4427f * 2.0f * kPi * 1400.0f * fastExp2(colour * 3.3f) / fs);
        tiltC = 1.0f - fastExp2(-1.4427f * 2.0f * kPi * 800.0f / fs);
        tilt = (colour - 0.5f) * 1.1f;
        lowC = 2.0f * kPi * 45.0f / fs;
        sideC = 1.0f - fastExp2(-1.4427f * 2.0f * kPi * 260.0f / fs);
        dep = (0.00004f + 0.00042f * amount) * fs;
        width = 0.35f + 0.65f * std::min(1.0f, amount * 1.6f);
    }
    inline float diffuse(int c, float x)
    {
        for (int i = 0; i < kAp; ++i) {
            float* b = ap[c][i];
            const float d = b[(w - apLen[c][i]) & (kApMax - 1)];
            const float gn = i < 2 ? 0.7f : 0.6f;
            const float y = d - gn * x;
            b[w & (kApMax - 1)] = x + gn * y;
            x = y;
        }
        return x;
    }
    inline void process(float inL, float inR, float& outL, float& outR)
    {
        // the pre-delay carries the sum, the difference goes straight in
        pre[w & (kLineMax - 1)] = 0.5f * (inL + inR);
        const float m = pre[(w - preLen) & (kLineMax - 1)], sd = 0.5f * (inL - inR);
        const float xl = diffuse(0, m + sd), xr = diffuse(1, m - sd);
        lfo += 0.41f / fs;
        if (lfo >= 1.0f) lfo -= 1.0f;
        const float tri = 4.0f * std::fabs(lfo - 0.5f) - 1.0f;
        float o[kN], sum = 0.0f;
        for (int i = 0; i < kN; ++i) {
            float v;
            if (i == 2 || i == 7) {
                const float dl = (float)len[i] + dep * (i == 2 ? 1.0f + tri : 1.0f - tri);
                const int di = (int)dl;
                const float f = dl - (float)di;
                v = line[i][(w - di) & (kLineMax - 1)] * (1.0f - f) + line[i][(w - di - 1) & (kLineMax - 1)] * f;
            } else v = line[i][(w - len[i]) & (kLineMax - 1)];
            damp[i] += dampC * (v - damp[i]);
            low[i] += lowC * (damp[i] - low[i]);                               // no rumble and no DC in the loop
            o[i] = (damp[i] - low[i]) * gain[i];
            sum += o[i];
        }
        sum *= 2.0f / (float)kN;
        for (int i = 0; i < kN; ++i) line[i][w & (kLineMax - 1)] = ((i & 1) ? xr : xl) + o[i] - sum;
        ++w;
        w &= 0xFFFFF;
        // each ear hears all eight lines (its own four louder), with unrelated signs: four alone let a steady note lean 5 dB
        float l = (0.8f * (o[0] - o[2] + o[4] - o[6]) + 0.6f * (o[1] + o[3] - o[5] - o[7])) * norm;
        float r = (0.8f * (o[1] - o[3] + o[5] - o[7]) + 0.6f * (o[0] + o[2] - o[4] - o[6])) * norm;
        tiltL += tiltC * (l - tiltL);
        tiltR += tiltC * (r - tiltR);
        l += tilt * (l - 2.0f * tiltL) ;                                       // more top, less bottom, or the reverse
        r += tilt * (r - 2.0f * tiltR);
        const float mid = 0.5f * (l + r);
        float side = 0.5f * (l - r) * width;
        sideLow += sideC * (side - sideLow);                                   // the low end of the tail stays in the middle
        side -= sideLow;
        outL = mid + side;
        outR = mid - side;
    }
    void flush()
    {
        if (std::fabs(sideLow) < 1.0e-18f) sideLow = 0.0f;
        for (int i = 0; i < kN; ++i) {
            if (std::fabs(damp[i]) < 1.0e-18f) damp[i] = 0.0f;
            if (std::fabs(low[i]) < 1.0e-18f) low[i] = 0.0f;
        }
    }
};

} // namespace mg

#endif // MAGMAZ_DSP_H
