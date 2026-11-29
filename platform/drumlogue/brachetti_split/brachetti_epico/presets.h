#pragma once
// Brachetti Epico — the presets: what each ensemble plays and how it is voiced.
#include <cstdint>

// From brachetti_common (its README.md indexes every helper):
//   dsp_math.h       preset_column_in
//   knobs.h          name_at
//   modal_bank.h     ModalPresetConfig
//   modal_synth.h    ModalLayout
//   models.h         k_Drumhead
#include "../../brachetti_common/dsp_math.h"
#include "../../brachetti_common/knobs.h"
#include "../../brachetti_common/modal_bank.h"
#include "../../brachetti_common/modal_synth.h"
#include "../../brachetti_common/models.h"

// The knob layout is the modal engine's (brc::ModalLayout); header.c MUST
// match it slot for slot.  Five standard slots carry the ensemble's own knobs
// (a modal role has little to do there here); the standard knob each
// displaced plays at the preset's shipped value (fixed_knob, below).
using Param = brc::ModalLayout;
enum EpicoParam : uint8_t {
    k_paramPlayers = Param::k_paramPartls,   // 12: how many drummers strike (1-6)
    k_paramSpread  = Param::k_paramModel,    // 13: how far apart they land, 0-120 ms
    k_paramPunch   = Param::k_paramRel,      // 15: the transient shaper (brc::Punch)
    k_paramDetune  = Param::k_paramNzRes,    // 21: how far the drums are tuned apart, 0-40 cents
    k_paramSub     = Param::k_paramNzFltr,   // 22: the diving sub boom's level
};

// The ensemble: at most this many players per voice.  Each is a copy of the
// voice's struck modal bank, so the CPU cost of a voice is about this many
// small banks (README, "The CPU budget").
constexpr int kMaxPlayers = 6;

enum Preset : uint8_t {
    k_Taikos = 0,   // 0  a taiko ensemble: five drums, a 36 ms spread
    k_Odaikos,      // 1  three great drums, tight, a heavy sub
    k_WarToms,      // 2  six war toms, loose (66 ms), tuned well apart
    k_Impact,       // 3  the trailer hit: two drums as one, the deepest sub dive, bright air
    k_Thunder,      // 4  six low drums over 120 ms: a rolling rumble
    kNumPresets     // 5 — count
};

// What the Program knob shows: this family's own preset names.  `static`:
// internal linkage, so it is private to this unit (a static local of an
// inline function would be STB_GNU_UNIQUE and shared between units).
static const char* const kPresetNames[] = {
    "Taikos",
    "Odaikos",
    "WarToms",
    "Impact",
    "Thunder",
};
static_assert(sizeof(kPresetNames) / sizeof(kPresetNames[0]) == kNumPresets, "one name per preset");

static inline const char* preset_name(uint8_t idx) {
    return brc::name_at(kPresetNames, idx, "Unknown");
}

// One row per preset, one column per knob in slot order: the knob values each
// preset ships with.  The Pitch column holds the preset's ROOT NOTE (MIDI),
// not a knob value: the Pitch knob is an offset in semitones from it.  The
// columns of the knobs the host owns (Pitch, Poly, Velocity, VlMllRes, Tone,
// Cutoff, Resnc) are never loaded; the static_asserts below pin them.
// NzFq is in the engine's units (÷10: 300 = 3 kHz).
static constexpr int16_t kPresetKnobs[kNumPresets][Param::k_lastParamIndex] = {
    //  Prg Root  Ply  Vel  Ton  Cut Rsnc Gain MlRs MlSt VlRs VlSt Plyr Sprd  Dky Pnch  Mtr  Hit InHm TbRd NzMx Detn  Sub NzFq
    {   0,  40,   0,   1,   0,1999,  71,   5, 300,  30,   0,   0,   5,  30, 180,   0,   0,  30,   1,  12,  18,  30,  50, 300},   // 0: Taikos
    {   1,  33,   0,   1,   0,1999,  71,   5, 200,  20,   0,   0,   3,  15, 190,   0,   0,  20,   1,  15,  12,  20,  70, 200},   // 1: Odaikos
    {   2,  50,   0,   1,   0,1999,  71,   5, 450,  38,   0,   0,   6,  55, 170,   0,   0,  40,   1,  10,  22,  45,  25, 450},   // 2: WarToms
    {   3,  36,   0,   1,   0,1999,  71,   5, 350,  35,   0,   0,   2,   4, 190,   0,   0,  35,   1,  14,  60,  15,  90, 500},   // 3: Impact
    {   4,  31,   0,   1,   0,1999,  71,   5, 200,  20,   0,   0,   6, 100, 195,   0,   0,  20,   1,  16,  25,  60,  60,  60},   // 4: Thunder
};
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramVlMllRes, 0, 0),
              "VlMllRes is not loaded per preset: every row must ship 0");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramPunch, 0, 0),
              "Punch is 0 (off) on every preset");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramTone, 0, 0),
              "Tone is not loaded per preset: every row must ship 0");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramCutoff, 1999, 1999),
              "Cutoff is not loaded per preset: every row must ship 1999");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramResnc, 71, 71),
              "Resnc is not loaded per preset: every row must ship 71");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramDkay, 0, 200),
              "Dkay is 0..200: every consumer saturates at 200");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramPlayers, 1, kMaxPlayers),
              "Players is 1..kMaxPlayers");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramSpread, 0, 100) &&
              brc::preset_column_in(kPresetKnobs, k_paramDetune, 0, 100) &&
              brc::preset_column_in(kPresetKnobs, k_paramSub, 1, 100),
              "Spread and Detune are 0..100; every preset ships a sub (the Sub knob's curve pivots on it)");

// The standard knobs whose slots the ensemble took still have a value per
// preset: the drums' mode-count offset, their physical model (the
// kettledrum-like Drumhead), the noise burst's release (Rel: how long the
// air hangs on after the sequencer's gate), its attack/decay (NzRes) and its
// filter (NzFltr: 0 = LP, the dark air of a big room).
static const int8_t  kShippedPartls[kNumPresets] = {1, 1, 1, 1, 1};
static const int8_t  kShippedModel[kNumPresets]  = {brc::k_Drumhead, brc::k_Drumhead, brc::k_Drumhead,
                                                    brc::k_Drumhead, brc::k_Drumhead};
static const int8_t  kShippedRel[kNumPresets]    = {19, 19, 18, 19, 20};
static const int16_t kShippedNzRes[kNumPresets]  = {500, 600, 450, 700, 750};
static const int8_t  kShippedNzFltr[kNumPresets] = {0, 0, 0, 0, 0};

// Each preset's drum: one calibrated modal bank, which every player strikes
// (detuned, later, softer).  Ratios of modes 2-4, T60s of modes 1-4 (ms), the
// bank's mix, mode amplitudes 1-4, mode count, then the optional modes 5-6.
// The membrane ratios are DeepBs' (BrcTom: a deep taiko-style head, 1 : 1.59
// : 2.14 : 2.90); the T60s share one scale per preset, which keeps the decay
// SHAPE of a struck head (the upper modes die first).
static constexpr brc::ModalPresetConfig kModalConfigs[kNumPresets] = {
    /* k_Taikos  */ {1.59f, 2.14f, 2.90f, 1400.0f,  700.0f, 380.0f, 200.0f, 0.28f, 0.80f, 0.55f, 0.38f, 0.25f, 4, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_Odaikos */ {1.59f, 2.14f, 2.90f, 1800.0f,  900.0f, 500.0f, 280.0f, 0.28f, 0.85f, 0.50f, 0.32f, 0.20f, 4, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_WarToms */ {1.59f, 2.14f, 2.30f,  800.0f,  420.0f, 230.0f, 130.0f, 0.24f, 0.70f, 0.52f, 0.36f, 0.24f, 4, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_Impact  */ {1.59f, 2.14f, 2.90f, 1400.0f,  600.0f, 300.0f, 160.0f, 0.28f, 0.85f, 0.50f, 0.30f, 0.20f, 4, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_Thunder */ {1.59f, 2.14f, 2.90f, 2200.0f, 1100.0f, 600.0f, 300.0f, 0.28f, 0.85f, 0.45f, 0.28f, 0.18f, 4, 0.0f, 0.0f, 0.0f, 0.0f},
};

// The ensemble bank rings four modes per player (voice.h), and the Partls
// slot is the Players knob, so no knob changes the count: every drum is four.
constexpr bool four_modes(int i = 0) {
    return i >= kNumPresets || (kModalConfigs[i].mode_count == 4 && four_modes(i + 1));
}
static_assert(four_modes(), "every Epico drum has exactly four modes");

// The rest of each preset's voicing.
struct Voicing {
    float modal_mix;       // the bank's level at a strike
    float onset_ms;        // attack ramp of the whole voice, 0 = none
    float noise_band_mix;  // the air burst's body/click balance (0 = the model's default)
    float noise_split;     // body/click split corner (one-pole coefficient)
    // The sub: a sine boom diving from (sub_hz + dive_hz) to sub_hz, both at
    // the preset's root and following the played note.
    float sub_hz;          // where the dive settles
    float dive_hz;         // how far above it the dive starts
    float dive_decay;      // the dive's per-sample decay
    float sub_decay;       // the boom's per-sample decay
    float sub_mix;         // its level at the shipped Sub knob
    float sub_attack_inc;  // attack ramp step per sample (from 0)
    // Each player's stick: a band-passed noise burst at its strike
    // (brc::Transient), the lead's included.
    float stick_gain;
    float stick_decay;     // per sample
    float stick_a_lo;      // low corner (one-pole coefficient)
    float stick_a_hi;      // high corner (one-pole coefficient)
    // Humanising: each strike varies every player's timing and loudness by up
    // to this fraction (deterministic: the voice's own xorshift32).
    float time_jitter;
    float vel_jitter;
};
static const Voicing kVoicing[kNumPresets] = {
    //               modal  onset  band  split |  sub   dive  dive_dk    sub_dk    mix  atk     | stick gain decay  a_lo  a_hi | jitter t  v
    /* k_Taikos  */ {0.28f, 1.0f, 0.40f, 0.05f,  48.0f, 40.0f, 0.99960f, 0.99988f, 0.50f, 0.0020f, 1.20f, 0.99500f, 0.05f, 0.35f, 0.30f, 0.12f},
    /* k_Odaikos */ {0.28f, 2.0f, 0.35f, 0.05f,  38.0f, 50.0f, 0.99965f, 0.99990f, 0.60f, 0.0015f, 0.60f, 0.99400f, 0.03f, 0.20f, 0.25f, 0.10f},
    /* k_WarToms */ {0.24f, 1.0f, 0.45f, 0.05f,  70.0f, 45.0f, 0.99950f, 0.99975f, 0.35f, 0.0025f, 1.50f, 0.99550f, 0.08f, 0.50f, 0.35f, 0.15f},
    /* k_Impact  */ {0.28f, 0.0f, 0.55f, 0.05f,  36.0f, 90.0f, 0.99970f, 0.99992f, 0.65f, 0.0020f, 1.40f, 0.99500f, 0.06f, 0.45f, 0.20f, 0.05f},
    /* k_Thunder */ {0.28f, 3.0f, 0.30f, 0.05f,  34.0f, 30.0f, 0.99970f, 0.99992f, 0.50f, 0.0010f, 0.50f, 0.99300f, 0.03f, 0.18f, 0.40f, 0.18f},
};

// The ensemble's shape: each player's place in the spread (0 = the lead,
// 1 = the last to land), detune (× the Detune knob's cents) and loudness.
// Not evenly spaced: an even spread reads as a flam or a roll, an uneven one
// as several people.
static const float kPlayerTime[kMaxPlayers]   = {0.00f, 0.42f, 0.18f, 0.71f, 0.33f, 1.00f};
static const float kPlayerDetune[kMaxPlayers] = {0.00f, 0.80f, -0.60f, 0.35f, -1.00f, 0.55f};
static const float kPlayerVel[kMaxPlayers]    = {1.00f, 0.86f, 0.93f, 0.78f, 0.90f, 0.74f};

// Output trim: gain-stages each preset into the master limiter, calibrated on
// the note's BODY (the peak over [10 ms, 1 s] at velocity 127 on the
// preset's root put on a body target of 1.5, clamped to <= 1) by
// tools/brachetti_equiv/preset_probe.cpp calib.  Changing a preset's decay
// or level means recalibrating its trim.
static const float kOutTrim[kNumPresets] = {
    /* 0  Taikos  */ 0.10519f,
    /* 1  Odaikos */ 0.18325f,
    /* 2  WarToms */ 0.07298f,
    /* 3  Impact  */ 0.10521f,
    /* 4  Thunder */ 0.12778f,
};
