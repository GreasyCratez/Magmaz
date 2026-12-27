// magmaz_bank.h - the factory programs. Each one is the default patch (magmaz_params.h) plus the values listed.
// The Level of each program is set by measurement: tools/level_bank.py.
//
// SPDX-License-Identifier: MIT
#ifndef MAGMAZ_BANK_H
#define MAGMAZ_BANK_H

#include "magmaz_params.h"

#include <cstring>
#include <vector>

namespace mg {

struct Over { int index; float value; };
struct ProgDef { const char* name; std::vector<Over> over; };

enum { SQ = 0, SAW, SHARK, TRI, SINE };
enum { FWD = 0, BACK, RAND, STAC, LEGA, MONO };
enum { L_SINE = 0, L_SAW, L_RAMP, L_SQ, L_VOLC };

#define MG_ALLWAVES(w) {p_v1_wave,w},{p_v2_wave,w},{p_v3_wave,w},{p_v4_wave,w},{p_v5_wave,w}
#define MG_WAVES5(a,b,c,d,e) {p_v1_wave,a},{p_v2_wave,b},{p_v3_wave,c},{p_v4_wave,d},{p_v5_wave,e}
#define MG_OCTS5(a,b,c,d,e) {p_v1_oct,a},{p_v2_oct,b},{p_v3_oct,c},{p_v4_oct,d},{p_v5_oct,e}
#define MG_LEVELS5(a,b,c,d,e) {p_v1_level,a},{p_v2_level,b},{p_v3_level,c},{p_v4_level,d},{p_v5_level,e}

inline const std::vector<ProgDef>& bank()
{
    static const std::vector<ProgDef> k = {
        // --- pads and chords ---
        { "First Eruption", {
            MG_WAVES5(SAW,SHARK,SAW,SHARK,SQ),{p_haze,30},{p_magma,32},{p_ash,14},{p_dusk,70},{p_cutoff,70},{p_reso,24},
            {p_m_cut,30},{p_me_a,45},{p_me_d,70},{p_me_s,40},{p_ae_a,42},{p_ae_d,60},{p_ae_s,80},{p_ae_r,66},{p_sub_level,40},
            {p_rev_mix,42},{p_rev_amt,68},{p_l_ruins,14},{p_lfo_rate,30},{p_lfo_shape,L_VOLC},{p_ruins,8},{p_t_chars,45},{p_level,57} } },
        { "Basalt Choir", {
            MG_ALLWAVES(SHARK),{p_haze,38},{p_magma,40},{p_tremor,18},{p_dusk,80},{p_cutoff,70},{p_reso,12},{p_m_cut,12},
            {p_ae_a,55},{p_ae_s,90},{p_ae_r,70},{p_sub_level,30},{p_rev_mix,50},{p_rev_amt,75},{p_color,42},{p_level,71} } },
        { "Glacier Melt", {
            MG_WAVES5(TRI,SINE,TRI,SINE,SHARK),{p_magma,55},{p_ember,24},{p_dusk,90},{p_phase,20},{p_l_phase,38},{p_lfo_rate,22},
            {p_ae_a,60},{p_ae_s,85},{p_ae_r,76},{p_cutoff,84},{p_m_cut,0},{p_rev_mix,58},{p_rev_amt,84},{p_noise,12},{p_noise_col,45},{p_level,59} } },
        { "Tape Lagoon", {
            MG_WAVES5(SAW,SAW,TRI,SAW,TRI),{p_magma,72},{p_tremor,42},{p_ember,40},{p_haze,24},{p_dusk,60},{p_cutoff,70},{p_reso,15},
            {p_m_cut,16},{p_me_d,62},{p_ae_a,18},{p_ae_d,70},{p_ae_s,60},{p_ae_r,58},{p_noise,14},{p_rev_mix,34},{p_drv_mix,18},{p_drv_amt,22},{p_level,62} } },
        { "Slow Subduction", {
            MG_WAVES5(SAW,SQ,SAW,SQ,SAW),MG_OCTS5(-1,0,0,-1,0),{p_dusk,85},{p_haze,28},{p_cutoff,60},{p_reso,34},{p_l_cut,34},
            {p_lfo_rate,14},{p_lfo_shape,L_VOLC},{p_m_cut,0},{p_ae_a,62},{p_ae_s,95},{p_ae_r,78},{p_drv_mix,40},{p_drv_amt,35},{p_l_color,40},
            {p_rev_mix,45},{p_rev_amt,78},{p_level,60} } },
        // --- the voices disagree: the grid at work ---
        { "Five Strangers", {
            MG_WAVES5(SAW,SQ,TRI,SHARK,SINE),MG_OCTS5(0,-1,1,0,1),MG_LEVELS5(80,68,84,78,90),
            {p_haze,10},{p_magma,10},{p_dusk,75},{p_v2_ruins,40},{p_v3_ember,60},{p_v4_ash,65},{p_v5_tremor,60},{p_v5_haze,30},{p_v1_magma,40},
            {p_cutoff,84},{p_reso,22},{p_m_cut,28},{p_me_d,52},{p_ae_d,60},{p_ae_s,45},{p_ae_r,52},{p_rev_mix,30},{p_level,64} } },
        { "Broken Fifth Voice", {
            MG_ALLWAVES(SAW),{p_haze,12},{p_magma,12},{p_dusk,40},{p_v5_haze,80},{p_v5_ember,95},{p_v5_ash,75},{p_v5_ruins,55},{p_v5_magma,70},
            {p_cutoff,76},{p_m_cut,30},{p_ae_d,58},{p_ae_s,30},{p_ae_r,46},{p_rev_mix,26},{p_level,75} } },
        { "Left Hand Right Hand", {
            MG_WAVES5(SQ,SAW,SAW,SQ,SHARK),{p_mode,BACK},{p_dusk,100},{p_m_dusk,-70},{p_me_a,0},{p_me_d,58},{p_cutoff,78},{p_reso,30},{p_m_cut,32},
            {p_ae_d,52},{p_ae_s,20},{p_ae_r,44},{p_rev_mix,28},{p_level,83} } },
        { "Wrong Turn Rotation", {
            MG_WAVES5(TRI,SQ,SAW,SINE,SHARK),MG_OCTS5(0,1,0,2,-1),MG_LEVELS5(86,62,78,70,84),{p_mode,RAND},{p_dusk,90},{p_scree,45},
            {p_cutoff,80},{p_m_cut,24},{p_ae_d,46},{p_ae_s,0},{p_ae_r,42},{p_rev_mix,38},{p_rev_amt,60},{p_level,86} } },
        // --- plucks and keys ---
        { "Obsidian Pluck", {
            MG_ALLWAVES(SQ),{p_haze,14},{p_dusk,55},{p_cutoff,58},{p_reso,40},{p_m_cut,52},{p_me_d,42},{p_ae_a,0},{p_ae_d,50},{p_ae_s,0},{p_ae_r,46},
            {p_f_track,70},{p_vel_cut,45},{p_rev_mix,30},{p_rev_amt,55},{p_scree,18},{p_level,88} } },
        { "Geyser Bells", {
            MG_ALLWAVES(SINE),MG_OCTS5(0,1,0,1,0),{p_ruins,44},{p_m_ruins,58},{p_me_d,48},{p_ae_a,0},{p_ae_d,66},{p_ae_s,0},{p_ae_r,64},{p_cutoff,92},
            {p_m_cut,0},{p_haze,16},{p_dusk,80},{p_rev_mix,44},{p_rev_amt,70},{p_f_track,40},{p_level,60} } },
        { "Ropy Lava Keys", {
            MG_WAVES5(SHARK,TRI,SHARK,TRI,SHARK),{p_haze,20},{p_magma,30},{p_tremor,14},{p_phase,-25},{p_m_phase,45},{p_me_d,48},{p_cutoff,84},
            {p_m_cut,20},{p_ae_a,2},{p_ae_d,64},{p_ae_s,35},{p_ae_r,44},{p_rev_mix,24},{p_drv_mix,24},{p_drv_amt,18},{p_level,69} } },
        { "Pumice Organ", {
            MG_ALLWAVES(SINE),MG_OCTS5(0,0,1,0,-1),{p_mode,STAC},{p_sub_level,60},{p_haze,8},{p_tremor,24},{p_dusk,40},{p_ruins,16},{p_cutoff,78},{p_m_cut,0},
            {p_ae_a,2},{p_ae_s,100},{p_ae_r,20},{p_osc_level,72},{p_vibrato,45},{p_rev_mix,20},{p_level,47} } },
        { "Falling Rocks", {
            MG_WAVES5(TRI,SHARK,TRI,SQ,TRI),{p_scree,85},{p_ae_a,0},{p_ae_d,44},{p_ae_s,0},{p_ae_r,50},{p_me_d,38},{p_m_cut,40},{p_cutoff,78},{p_reso,36},
            {p_haze,30},{p_dusk,95},{p_ash,20},{p_rev_mix,36},{p_level,86} } },
        // --- basses ---
        { "Magma Chamber", {
            MG_WAVES5(SAW,SQ,SAW,SAW,SQ),MG_OCTS5(-1,-1,-1,-1,-2),{p_mode,MONO},{p_haze,34},{p_dusk,45},{p_sub_level,55},{p_cutoff,54},{p_reso,36},{p_m_cut,36},
            {p_me_d,46},{p_me_s,10},{p_ae_a,0},{p_ae_d,60},{p_ae_s,80},{p_ae_r,24},{p_osc_level,72},{p_drv_mix,35},{p_drv_amt,38},{p_rev_mix,6},{p_level,49} } },
        { "Tectonic Sub", {
            MG_ALLWAVES(SINE),MG_OCTS5(-1,-1,-1,-1,-1),{p_v2_on,0},{p_v3_on,0},{p_v4_on,0},{p_v5_on,0},{p_mode,MONO},{p_sub_level,75},{p_sub_wave,1},
            {p_haze,0},{p_magma,0},{p_dusk,0},{p_cutoff,28},{p_reso,20},{p_m_cut,20},{p_me_d,40},{p_ae_a,0},{p_ae_s,90},{p_ae_r,18},{p_osc_level,80},
            {p_glide,38},{p_rev_mix,0},{p_level,81} } },
        { "Fissure Bass", {
            MG_ALLWAVES(SAW),MG_OCTS5(-1,-1,-1,-1,-1),{p_haze,10},{p_dusk,20},{p_phase,45},{p_m_phase,-60},{p_me_d,44},{p_cutoff,52},{p_reso,48},{p_m_cut,30},
            {p_ae_a,0},{p_ae_d,54},{p_ae_s,30},{p_ae_r,24},{p_ruins,20},{p_fold_pos,1},{p_vel_cut,40},{p_rev_mix,8},{p_level,65} } },
        { "Growling Vent", {
            MG_WAVES5(SAW,SAW,SQ,SQ,SAW),MG_OCTS5(-1,-1,-1,-2,-1),{p_mode,MONO},{p_haze,22},{p_lfo_clk,1},{p_lfo_rate,76},{p_l_cut,44},{p_l_ruins,35},{p_lfo_trig,1},
            {p_cutoff,54},{p_reso,42},{p_m_cut,10},{p_ruins,20},{p_ae_a,0},{p_ae_s,100},{p_ae_r,18},{p_drv_mix,45},{p_drv_amt,45},{p_rev_mix,8},{p_level,49} } },
        // --- leads ---
        { "Unison Flare", {
            MG_ALLWAVES(SAW),MG_OCTS5(0,0,-1,0,0),{p_mode,MONO},{p_haze,52},{p_magma,20},{p_dusk,90},{p_glide,36},{p_cutoff,80},{p_reso,20},{p_m_cut,14},
            {p_ae_a,4},{p_ae_s,90},{p_ae_r,34},{p_vibrato,40},{p_rev_mix,28},{p_drv_mix,20},{p_drv_amt,30},{p_level,64} } },
        { "Molten Legato", {
            MG_WAVES5(SQ,SHARK,SQ,SHARK,SAW),{p_mode,LEGA},{p_haze,24},{p_glide,46},{p_dusk,65},{p_cutoff,65},{p_reso,44},{p_m_cut,26},{p_me_a,30},{p_me_d,60},{p_me_s,40},
            {p_ae_a,16},{p_ae_s,85},{p_ae_r,46},{p_ember,22},{p_rev_mix,32},{p_level,79} } },
        { "Singing Filter", {
            MG_ALLWAVES(TRI),{p_osc_level,18},{p_reso,100},{p_f_track,100},{p_cutoff,38},{p_m_cut,0},{p_noise,22},{p_haze,0},{p_magma,34},{p_tremor,20},{p_dusk,60},{p_glide,30},
            {p_vel_cut,0},{p_t_cut,0},{p_ae_a,26},{p_ae_s,90},{p_ae_r,58},{p_rev_mix,48},{p_rev_amt,72},{p_level,55} } },
        // --- loops, rhythm, movement ---
        { "Looping Craters", {
            MG_WAVES5(SAW,SQ,SHARK,SAW,SQ),{p_ae_loop,1},{p_env_clk,1},{p_ae_a,0},{p_ae_d,50},{p_ae_s,0},{p_ae_r,40},{p_me_loop,1},{p_me_a,0},{p_me_d,31},{p_m_cut,42},
            {p_cutoff,58},{p_reso,36},{p_dusk,90},{p_haze,18},{p_rev_mix,30},{p_level,78} } },
        { "Lava Clock", {
            MG_WAVES5(SQ,SAW,SQ,SAW,TRI),{p_lfo_clk,1},{p_lfo_rate,76},{p_lfo_shape,L_SAW},{p_l_cut,50},{p_l_dusk,60},{p_l_revmix,30},{p_cutoff,68},{p_reso,40},{p_m_cut,0},
            {p_dusk,50},{p_ae_a,2},{p_ae_s,100},{p_ae_r,40},{p_rev_mix,20},{p_level,61} } },
        { "Strombolian Pulse", {
            MG_ALLWAVES(SHARK),{p_ae_loop,1},{p_ae_a,24},{p_ae_d,52},{p_ae_s,10},{p_ae_r,48},{p_ae_track,40},{p_ash,35},{p_scree,30},{p_dusk,85},{p_cutoff,72},{p_reso,28},
            {p_m_cut,20},{p_rev_mix,40},{p_rev_amt,62},{p_level,87} } },
        { "Audio Rate Tremor", {
            MG_ALLWAVES(SINE),{p_ae_loop,1},{p_ae_a,0},{p_ae_d,0},{p_ae_s,0},{p_ae_track,100},{p_ae_r,52},{p_lfo_range,1},{p_lfo_rate,100},{p_lfo_track,100},{p_l_phase,40},
            {p_cutoff,84},{p_m_cut,0},{p_haze,12},{p_dusk,70},{p_rev_mix,36},{p_level,77} } },
        // --- textures ---
        { "Ash Cloud", {
            MG_WAVES5(SHARK,TRI,SHARK,TRI,SAW),{p_ash,88},{p_magma,40},{p_dusk,95},{p_haze,30},{p_cutoff,66},{p_reso,20},{p_m_cut,8},{p_ae_a,48},{p_ae_s,90},{p_ae_r,72},
            {p_rev_mix,55},{p_rev_amt,80},{p_level,79} } },
        { "Reel Burn", {
            MG_ALLWAVES(SAW),{p_ember,92},{p_magma,44},{p_tremor,30},{p_haze,16},{p_dusk,55},{p_cutoff,70},{p_reso,18},{p_m_cut,18},{p_ae_a,10},{p_ae_s,85},{p_ae_r,56},
            {p_drv_mix,30},{p_drv_amt,30},{p_rev_mix,34},{p_level,60} } },
        { "Wind on the Ridge", {
            MG_LEVELS5(0,0,0,0,0),{p_noise,74},{p_noise_col,-10},{p_f_type,1},{p_f_track,100},{p_cutoff,42},{p_reso,78},{p_l_cut,18},{p_lfo_rate,28},{p_lfo_shape,L_VOLC},{p_m_cut,0},
            {p_ae_a,58},{p_ae_s,100},{p_ae_r,70},{p_dusk,100},{p_ash,40},{p_rev_mix,50},{p_rev_amt,78},{p_level,95} } },
        { "Ruined Cathedral", {
            MG_WAVES5(SAW,TRI,SQ,TRI,SAW),{p_ruins,46},{p_l_ruins,-32},{p_lfo_rate,18},{p_lfo_shape,L_VOLC},{p_cutoff,66},{p_reso,26},{p_fold_pos,1},{p_m_cut,10},{p_haze,26},
            {p_dusk,85},{p_ae_a,52},{p_ae_s,90},{p_ae_r,76},{p_rev_mix,62},{p_rev_amt,92},{p_color,38},{p_level,48} } },
        { "Band of Vapour", {
            MG_ALLWAVES(SAW),{p_f_type,1},{p_cutoff,60},{p_reso,52},{p_l_cut,26},{p_lfo_rate,34},{p_m_cut,16},{p_me_a,40},{p_me_d,66},{p_haze,34},{p_dusk,90},{p_ae_a,40},{p_ae_s,85},
            {p_ae_r,64},{p_osc_level,70},{p_rev_mix,42},{p_level,83} } },
        { "Press to Cluster", {
            MG_WAVES5(SHARK,SAW,TRI,SAW,SHARK),{p_mode,MONO},{p_t_chars,-100},{p_t_cut,25},{p_haze,18},{p_dusk,85},{p_cutoff,72},{p_m_cut,14},{p_ae_a,30},{p_ae_s,90},{p_ae_r,60},
            {p_rev_mix,44},{p_rev_amt,66},{p_level,77} } },
        { "Init Voice", {
            {p_haze,0},{p_magma,0},{p_dusk,0},{p_cutoff,100},{p_reso,0},{p_f_track,0},{p_ae_a,0},{p_ae_s,100},{p_ae_r,10},{p_m_cut,0},{p_rev_mix,0},{p_vel_cut,0},{p_t_cut,0},{p_level,62} } },
        // --- with the sequencer (0.2.0): hold a key. New programs only ever go at the end: projects know them by number. ---
        { "Eight Vents", {
            MG_WAVES5(SAW,SQ,SHARK,SAW,TRI),{p_haze,14},{p_dusk,85},{p_cutoff,50},{p_reso,34},{p_m_cut,40},{p_me_d,46},{p_ae_a,0},{p_ae_d,56},{p_ae_s,18},{p_ae_r,50},
            {p_scree,12},{p_rev_mix,32},{p_rev_amt,60},{p_level,83} } },
        { "Crater Walk", {
            MG_WAVES5(SQ,SAW,SQ,SAW,SQ),MG_OCTS5(-1,-1,-1,-1,-1),{p_haze,8},{p_magma,8},{p_dusk,25},{p_cutoff,40},{p_reso,40},{p_m_cut,46},{p_me_d,42},{p_ae_a,0},{p_ae_d,50},
            {p_ae_s,40},{p_ae_r,26},{p_sub_level,42},{p_drv_mix,30},{p_drv_amt,34},{p_rev_mix,8},{p_level,78} } },
        { "Uneven Ground", {
            MG_WAVES5(SINE,TRI,SINE,SHARK,SINE),MG_OCTS5(0,1,0,0,1),{p_haze,20},{p_ember,22},{p_dusk,95},{p_cutoff,66},{p_reso,20},{p_m_cut,24},{p_ae_a,0},{p_ae_d,60},{p_ae_s,0},
            {p_ae_r,62},{p_ruins,14},{p_rev_mix,46},{p_rev_amt,76},{p_level,82} } },
        { "Falling Tide", {
            MG_WAVES5(SHARK,TRI,SAW,TRI,SHARK),{p_magma,34},{p_haze,26},{p_dusk,90},{p_cutoff,56},{p_reso,22},{p_m_cut,18},{p_me_a,30},{p_ae_a,34},{p_ae_s,80},{p_ae_r,66},
            {p_rev_mix,54},{p_rev_amt,82},{p_level,92} } },
    };
    return k;
}

inline int numPrograms() { return (int)bank().size(); }
inline const char* programName(int i) { return bank()[(size_t)(i < 0 ? 0 : (i >= numPrograms() ? numPrograms() - 1 : i))].name; }
inline void programValues(int i, float* v)
{
    defaults(v);
    if (i < 0 || i >= numPrograms()) return;
    for (const Over& o : bank()[(size_t)i].over)
        if (o.index >= 0 && o.index < kParams) v[o.index] = o.value;
}

// The sequencer of a program. Every program that does not name one has it Off, the 32 of 0.1.0 above all.
struct SeqDefn { const char* name; std::vector<Over> over; signed char pitch[kSteps], str[kSteps], time[kSteps], gate[kSteps]; };
inline const std::vector<SeqDefn>& seqBank()
{
    enum { P = 0, L, R, S };                                                   // Play, sLide, Rest, Skip
    static const std::vector<SeqDefn> k = {
        { "Eight Vents", { {s_run,1},{s_rate,9},{s_gate,55},{s_scut,40},{s_sdec,20} },
          { 0, 7, 12, 3, 15, 12, 7, 10 }, { 100, 62, 84, 55, 92, 60, 78, 66 }, { 50,50,50,50,50,50,50,50 }, { P,P,P,P,P,P,P,P } },
        { "Crater Walk", { {s_run,1},{s_rate,9},{s_gate,60},{s_scut,55},{s_swing,18} },
          { 0, 0, 12, 0, 3, 5, 0, 10 }, { 100, 58, 88, 52, 100, 74, 60, 86 }, { 50,50,50,50,50,50,50,50 }, { P,P,P,R,P,L,P,P } },
        { "Uneven Ground", { {s_run,1},{s_rate,6},{s_gate,50},{s_scut,30},{s_sdec,45},{s_len,7} },
          { 0, 12, 7, 14, 5, 10, 3, 0 }, { 100, 64, 80, 56, 94, 60, 74, 70 }, { 68, 32, 50, 24, 74, 38, 58, 50 }, { P,P,P,P,P,P,P,P } },
        { "Falling Tide", { {s_run,2},{s_rate,3},{s_gate,95},{s_order,2},{s_scut,25} },
          { 12, 10, 7, 5, 3, 0, -5, 0 }, { 80, 70, 88, 64, 78, 70, 100, 60 }, { 50, 62, 50, 40, 50, 64, 50, 50 }, { P,L,P,P,L,P,P,S } },
    };
    return k;
}
inline void seqValues(int program, float* v)
{
    seqDefaults(v);
    if (program < 0 || program >= numPrograms()) return;
    for (const SeqDefn& d : seqBank()) {
        if (std::strcmp(d.name, programName(program)) != 0) continue;
        for (const Over& o : d.over) if (o.index >= 0 && o.index < kSeqParams) v[o.index] = o.value;
        for (int i = 0; i < kSteps; ++i) {
            v[stepParam(i, 0)] = (float)d.pitch[i]; v[stepParam(i, 1)] = (float)d.str[i];
            v[stepParam(i, 2)] = (float)d.time[i];  v[stepParam(i, 3)] = (float)d.gate[i];
        }
    }
}

} // namespace mg

#endif // MAGMAZ_BANK_H
