// magmaz_params.h - the one parameter table of Magmaz (ids, names, ranges, defaults), shared by the engine,
// the host file, the tests and (through build/params.json) the skin.
//
// SPDX-License-Identifier: MIT
//
// ORDER IS IDENTITY. Once Magmaz is released, never insert, remove or reorder a line: append at the end.
// The five voice meters and the MPE parameters (enableMpe()) come after MAGMAZ_PARAMS, and the sequencer's own table
// (MAGMAZ_SEQ_PARAMS, 0.2.0) after those: a new parameter goes at the very end, never into MAGMAZ_PARAMS.
// Parameter 0 is Level (the MPC nudges parameter 0 on every load, so it is only a volume).
// Parameters 0..31 also answer to fixed MIDI CCs (mpc_cc_map.h), so the most played ones come first.
//
// Kinds: I = whole number, B = switch, C = choice (names separated by '|').
#ifndef MAGMAZ_PARAMS_H
#define MAGMAZ_PARAMS_H

namespace mg {

constexpr int kVoices = 5;
constexpr int kChars = 8;                 // Haze, Magma, Tremor, Ember, Ash, Scree, Dusk, Ruins

#define MG_WAVES "Square|Saw|Shark|Triangle|Sine"
#define MG_MODES "Forward|Backward|Random|Staccato|Legato|Mono"

// Eight trims for one voice: added to the global knob, so a voice can be wilder or calmer than the rest.
// Dusk is the exception: here it moves that voice left (-) or right (+).
#define MG_TRIMS(X, v) \
    X(v##haze,   "V" #v " x",  I,-100, 100,   0, "")

#define MAGMAZ_PARAMS(X) \
    X(level,     "Level",      I,   0, 100,  70, "") \
    /* THE EIGHT CHARACTERS: the first four move the pitch, each voice on its own random course */ \
    X(haze,      "Haze",       I,   0, 100,  18, "") \
    X(magma,     "Magma",      I,   0, 100,  15, "") \
    X(tremor,    "Tremor",     I,   0, 100,   0, "") \
    X(ember,     "Ember",      I,   0, 100,   0, "") \
    X(ash,       "Ash",        I,   0, 100,   0, "") \
    X(scree,     "Scree",      I,   0, 100,   0, "") \
    X(dusk,      "Dusk",       I,   0, 100,  45, "") \
    X(ruins,     "Ruins",      I,   0, 100,   0, "") \
    /* FILTER */ \
    X(cutoff,    "Cutoff",     I,   0, 100,  62, "") \
    X(reso,      "Reso",       I,   0, 100,  18, "") \
    X(f_type,    "Filter",     C,   0,   1,   0, "Low|Band") \
    X(f_track,   "Key Track",  I,-100, 100,  40, "") \
    /* AMP ENVELOPE */ \
    X(ae_a,      "Attack",     I,   0, 100,   8, "") \
    X(ae_d,      "Decay",      I,   0, 100,  55, "") \
    X(ae_s,      "Sustain",    I,   0, 100,  75, "") \
    X(ae_r,      "Release",    I,   0, 100,  45, "") \
    /* LFO: five of them, one per voice, one set of controls */ \
    X(lfo_rate,  "LFO Rate",   I,   0, 100,  50, "") \
    X(lfo_range, "LFO Range",  C,   0,   1,   0, "Slow|Fast") \
    X(lfo_shape, "LFO Shape",  C,   0,   4,   0, "Sine|Saw|Ramp|Square|Volcano") \
    X(lfo_track, "LFO Track",  I,-100, 100,   0, "") \
    /* EFFECTS */ \
    X(rev_amt,   "Rev Amount", I,   0, 100,  45, "") \
    X(rev_mix,   "Rev Mix",    I,   0, 100,  22, "") \
    X(drv_amt,   "Drive",      I,   0, 100,  30, "") \
    X(drv_mix,   "Drive Mix",  I,   0, 100,   0, "") \
    X(color,     "FX Color",   I,   0, 100,  50, "") \
    /* PLAY */ \
    X(mode,      "Voice Mode", C,   0,   5,   0, MG_MODES) \
    X(glide,     "Glide",      I,   0, 100,   0, "") \
    /* MOD ENVELOPE */ \
    X(me_a,      "Mod Attack", I,   0, 100,   0, "") \
    X(me_d,      "Mod Decay",  I,   0, 100,  50, "") \
    X(me_s,      "Mod Sustain",I,   0, 100,   0, "") \
    X(me_r,      "Mod Rel",    I,   0, 100,  40, "") \
    X(ae_track,  "Amp Track",  I,-100, 100,   0, "") \
    X(ae_loop,   "Amp Loop",   B,   0,   1,   0, "") \
    X(me_track,  "Mod Track",  I,-100, 100,   0, "") \
    X(me_loop,   "Mod Loop",   B,   0,   1,   0, "") \
    X(env_clk,   "Env Clock",  B,   0,   1,   0, "") \
    X(lfo_clk,   "LFO Clock",  B,   0,   1,   0, "") \
    X(lfo_trig,  "LFO Retrig", B,   0,   1,   0, "") \
    /* PHASE bends the waveform's phase angle (left or right) before anything modulates it */ \
    X(phase,     "Phase",      I,-100, 100,   0, "") \
    /* MOD ENVELOPE destinations: up = more, down = inverted */ \
    X(m_phase,   "Env Phase",  I,-100, 100,   0, "") \
    X(m_cut,     "Env Cutoff", I,-100, 100,  25, "") \
    X(m_lfo,     "Env LFO",    I,-100, 100,   0, "") \
    X(m_dusk,    "Env Dusk",   I,-100, 100,   0, "") \
    X(m_ruins,   "Env Ruins",  I,-100, 100,   0, "") \
    /* LFO destinations: per voice for the first four, and for the four effect knobs the highest (up) or the */ \
    /* lowest (down) of the five LFOs */ \
    X(l_phase,   "LFO Phase",  I,-100, 100,   0, "") \
    X(l_cut,     "LFO Cutoff", I,-100, 100,   0, "") \
    X(l_dusk,    "LFO Dusk",   I,-100, 100,   0, "") \
    X(l_ruins,   "LFO Ruins",  I,-100, 100,   0, "") \
    X(l_revmix,  "LFO RevMix", I,-100, 100,   0, "") \
    X(l_drvmix,  "LFO DrvMix", I,-100, 100,   0, "") \
    X(l_fxamt,   "LFO FX Amt", I,-100, 100,   0, "") \
    X(l_color,   "LFO Color",  I,-100, 100,   0, "") \
    /* SOURCES shared by all voices */ \
    X(osc_level, "Osc Level",  I,   0, 100,  50, "") \
    X(sub_level, "Sub Level",  I,   0, 100,   0, "") \
    X(sub_wave,  "Sub Wave",   C,   0,   1,   0, "Sine|Square") \
    X(sub_oct,   "Sub Octave", C,   0,   1,   0, "-1|-2") \
    X(noise,     "Noise",      I,   0, 100,   0, "") \
    X(noise_col, "Noise Color",I,-100, 100,   0, "") \
    X(tune,      "Tune",       I,-100, 100,   0, "") \
    X(drift,     "Key Drift",  I,   0, 100,   0, "") \
    X(fold_pos,  "Ruins Pos",  C,   0,   1,   0, "Post|Pre") \
    /* THE FIVE VOICES */ \
    X(v1_on,     "V1 On",      B,   0,   1,   1, "") \
    X(v1_level,  "V1 Level",   I,   0, 100,  80, "") \
    X(v1_oct,    "V1 Octave",  I,  -3,   3,   0, "") \
    X(v1_wave,   "V1 Wave",    C,   0,   4,   1, MG_WAVES) \
    X(v2_on,     "V2 On",      B,   0,   1,   1, "") \
    X(v2_level,  "V2 Level",   I,   0, 100,  80, "") \
    X(v2_oct,    "V2 Octave",  I,  -3,   3,   0, "") \
    X(v2_wave,   "V2 Wave",    C,   0,   4,   1, MG_WAVES) \
    X(v3_on,     "V3 On",      B,   0,   1,   1, "") \
    X(v3_level,  "V3 Level",   I,   0, 100,  80, "") \
    X(v3_oct,    "V3 Octave",  I,  -3,   3,   0, "") \
    X(v3_wave,   "V3 Wave",    C,   0,   4,   1, MG_WAVES) \
    X(v4_on,     "V4 On",      B,   0,   1,   1, "") \
    X(v4_level,  "V4 Level",   I,   0, 100,  80, "") \
    X(v4_oct,    "V4 Octave",  I,  -3,   3,   0, "") \
    X(v4_wave,   "V4 Wave",    C,   0,   4,   1, MG_WAVES) \
    X(v5_on,     "V5 On",      B,   0,   1,   1, "") \
    X(v5_level,  "V5 Level",   I,   0, 100,  80, "") \
    X(v5_oct,    "V5 Octave",  I,  -3,   3,   0, "") \
    X(v5_wave,   "V5 Wave",    C,   0,   4,   1, MG_WAVES) \
    /* THE GRID: the eight characters trimmed voice by voice (added to the global knob). The Dusk column is a */ \
    /* pan position for that voice. */ \
    X(v1_haze,   "V1 Haze",    I,-100, 100,   0, "") \
    X(v1_magma,  "V1 Magma",   I,-100, 100,   0, "") \
    X(v1_tremor, "V1 Tremor",  I,-100, 100,   0, "") \
    X(v1_ember,  "V1 Ember",   I,-100, 100,   0, "") \
    X(v1_ash,    "V1 Ash",     I,-100, 100,   0, "") \
    X(v1_scree,  "V1 Scree",   I,-100, 100,   0, "") \
    X(v1_dusk,   "V1 Pan",     I,-100, 100,   0, "") \
    X(v1_ruins,  "V1 Ruins",   I,-100, 100,   0, "") \
    X(v2_haze,   "V2 Haze",    I,-100, 100,   0, "") \
    X(v2_magma,  "V2 Magma",   I,-100, 100,   0, "") \
    X(v2_tremor, "V2 Tremor",  I,-100, 100,   0, "") \
    X(v2_ember,  "V2 Ember",   I,-100, 100,   0, "") \
    X(v2_ash,    "V2 Ash",     I,-100, 100,   0, "") \
    X(v2_scree,  "V2 Scree",   I,-100, 100,   0, "") \
    X(v2_dusk,   "V2 Pan",     I,-100, 100,   0, "") \
    X(v2_ruins,  "V2 Ruins",   I,-100, 100,   0, "") \
    X(v3_haze,   "V3 Haze",    I,-100, 100,   0, "") \
    X(v3_magma,  "V3 Magma",   I,-100, 100,   0, "") \
    X(v3_tremor, "V3 Tremor",  I,-100, 100,   0, "") \
    X(v3_ember,  "V3 Ember",   I,-100, 100,   0, "") \
    X(v3_ash,    "V3 Ash",     I,-100, 100,   0, "") \
    X(v3_scree,  "V3 Scree",   I,-100, 100,   0, "") \
    X(v3_dusk,   "V3 Pan",     I,-100, 100,   0, "") \
    X(v3_ruins,  "V3 Ruins",   I,-100, 100,   0, "") \
    X(v4_haze,   "V4 Haze",    I,-100, 100,   0, "") \
    X(v4_magma,  "V4 Magma",   I,-100, 100,   0, "") \
    X(v4_tremor, "V4 Tremor",  I,-100, 100,   0, "") \
    X(v4_ember,  "V4 Ember",   I,-100, 100,   0, "") \
    X(v4_ash,    "V4 Ash",     I,-100, 100,   0, "") \
    X(v4_scree,  "V4 Scree",   I,-100, 100,   0, "") \
    X(v4_dusk,   "V4 Pan",     I,-100, 100,   0, "") \
    X(v4_ruins,  "V4 Ruins",   I,-100, 100,   0, "") \
    X(v5_haze,   "V5 Haze",    I,-100, 100,   0, "") \
    X(v5_magma,  "V5 Magma",   I,-100, 100,   0, "") \
    X(v5_tremor, "V5 Tremor",  I,-100, 100,   0, "") \
    X(v5_ember,  "V5 Ember",   I,-100, 100,   0, "") \
    X(v5_ash,    "V5 Ash",     I,-100, 100,   0, "") \
    X(v5_scree,  "V5 Scree",   I,-100, 100,   0, "") \
    X(v5_dusk,   "V5 Pan",     I,-100, 100,   0, "") \
    X(v5_ruins,  "V5 Ruins",   I,-100, 100,   0, "") \
    /* TOUCH and PLAY. Touch Chars: up = pressure pours in the four pitch characters, down = it pulls the */ \
    /* voices apart into a chord around voice 3 */ \
    X(t_chars,   "Touch Chars",I,-100, 100,   0, "") \
    X(t_cut,     "Touch Cut",  I,-100, 100,  20, "") \
    X(t_lfo,     "Touch LFO",  I,-100, 100,   0, "") \
    X(vel_amp,   "Vel Level",  I,   0, 100,  50, "") \
    X(vel_cut,   "Vel Cutoff", I,   0, 100,  15, "") \
    X(vibrato,   "Vibrato",    I,   0, 100,  30, "") \
    X(bend,      "Bend Range", I,   0,  24,   2, "") \
    X(rr_reset,  "Reset",      B,   0,   1,   0, "") \
    X(grace,     "Grace",      B,   0,   1,   1, "")

enum ParamIndex {
#define X(id, name, kind, mn, mx, def, ch) p_##id,
    MAGMAZ_PARAMS(X)
#undef X
    kParams
};

// Strides of the two voice tables.
constexpr int kVoiceStride = 4;                          // on, level, octave, wave
inline int voiceParam(int v, int k) { return p_v1_on + v * kVoiceStride + k; }
inline int trimParam(int v, int c)  { return p_v1_haze + v * kChars + c; }

struct ParamDef { const char* id; const char* name; char kind; float mn, mx, def; const char* choices; };

inline const ParamDef& paramDef(int i)
{
    static const ParamDef k[] = {
#define X(id, name, kind, mn, mx, def, ch) { #id, name, #kind[0], (float)(mn), (float)(mx), (float)(def), ch },
        MAGMAZ_PARAMS(X)
#undef X
    };
    return k[i < 0 ? 0 : (i >= kParams ? kParams - 1 : i)];
}

inline void defaults(float* v) { for (int i = 0; i < kParams; ++i) v[i] = paramDef(i).def; }

// ---- THE SEQUENCER (0.2.0) -------------------------------------------------------------------------------------
// A table of its own, because it comes AFTER everything 0.1.0 had: 131 sound parameters, five voice meters, twelve MPE
// settings (indices 0..147). Putting these lines in the table above would move the meters and the MPE settings in
// people's saved projects. The defaults are silent: Seq Run is Off. Later additions go after the Seq Step lamp.
constexpr int kSteps = 8;
constexpr int kFirstSeqParam = 148;       // checked when the plugin is made
constexpr int kRates = 12;
#define MG_RATES "1/1|1/2|1/4 D|1/4|1/8 D|1/4 T|1/8|1/16 D|1/8 T|1/16|1/16 T|1/32"
#define MG_STEP(X, n) \
    X(n##_pitch, "S" #n, " Pitch",    I, -24,  24,   0, "") \
    X(n##_str,   "S" #n, " Strength", I,   0, 100, 100, "") \
    X(n##_time,  "S" #n, " Time",     I,   0, 100,  50, "") \
    X(n##_gate,  "S" #n, " Gate",     C,   0,   3,   0, "Play|Slide|Rest|Skip")
#define MAGMAZ_SEQ_PARAMS(X) \
    /* RUN: Keys plays while a key is held, Latch goes on until the key is pressed again */ \
    X(run,       "Seq Run",    "", C,   0,   2,   0, "Off|Keys|Latch") \
    X(rate,      "Seq Rate",   "", C,   0,  11,   6, MG_RATES) \
    X(len,       "Seq Steps",  "", I,   1,   8,   8, "") \
    X(order,     "Seq Order",  "", C,   0,   3,   0, "Forward|Backward|Pendulum|Shuffle") \
    /* FEEL */ \
    X(gate,      "Seq Gate",   "", I,   5, 100,  60, "") \
    X(swing,     "Seq Swing",  "", I,   0, 100,   0, "") \
    X(fit,       "Time Fit",   "", B,   0,   1,   1, "") \
    X(voices,    "Seq Voices", "", C,   0,   1,   0, "Rotate|Restart") \
    /* INFLUENCE: how much the Strength row and the Time row count */ \
    X(samt,      "Str Amount", "", I,   0, 100, 100, "") \
    X(scut,      "Str Cutoff", "", I,-100, 100,   0, "") \
    X(sdec,      "Str Decay",  "", I,-100, 100,   0, "") \
    X(tamt,      "Time Amount","", I,   0, 100, 100, "") \
    MG_STEP(X, 1) MG_STEP(X, 2) MG_STEP(X, 3) MG_STEP(X, 4) MG_STEP(X, 5) MG_STEP(X, 6) MG_STEP(X, 7) MG_STEP(X, 8)

enum SeqParamIndex {
#define X(id, a, b, kind, mn, mx, def, ch) s_##id,
    MAGMAZ_SEQ_PARAMS(X)
#undef X
    kSeqParams
};
inline int stepParam(int step, int row) { return s_1_pitch + step * 4 + row; }       // row: pitch, strength, time, gate

inline const ParamDef& seqDef(int i)
{
    static const ParamDef k[] = {
#define X(id, a, b, kind, mn, mx, def, ch) { "sq_" #id, a b, #kind[0], (float)(mn), (float)(mx), (float)(def), ch },
        MAGMAZ_SEQ_PARAMS(X)
#undef X
    };
    return k[i < 0 ? 0 : (i >= kSeqParams ? kSeqParams - 1 : i)];
}
inline void seqDefaults(float* v) { for (int i = 0; i < kSeqParams; ++i) v[i] = seqDef(i).def; }
inline double rateBeats(int i)
{
    static const double k[kRates] = { 4.0, 2.0, 1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return k[i < 0 ? 0 : (i >= kRates ? kRates - 1 : i)];
}

} // namespace mg

#endif // MAGMAZ_PARAMS_H
