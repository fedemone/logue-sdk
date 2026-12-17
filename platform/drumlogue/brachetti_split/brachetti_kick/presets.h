#pragma once
// Brachetti Kick — the presets: what each one plays and how it is voiced.
#include <cstdint>

// From brachetti_common (its README.md indexes every helper):
//   common_knobs.h   CommonLayout
//   dsp_math.h       phase_inc, preset_column_in
//   knobs.h          RetunedKnob, name_at
//   modal_bank.h     ModalPresetConfig
//   modal_synth.h    ModalLayout
#include "../../brachetti_common/common_knobs.h"
#include "../../brachetti_common/dsp_math.h"
#include "../../brachetti_common/knobs.h"
#include "../../brachetti_common/modal_bank.h"
#include "../../brachetti_common/modal_synth.h"

// The knob layout is the modal engine's (brc::ModalLayout); header.c MUST
// match it slot for slot.  Two of its standard slots carry kick knobs of
// their own (a modal role has little to do on a boom kick): Partls' slot is
// DiveTm, Model's is Punch.  The other dedicated knobs keep their roles under
// names that say what they do on a kick (header.c).
using Param = brc::ModalLayout;
enum KickParam : uint8_t {
    k_paramDiveTm = Param::k_paramPartls,   // 12: how fast the pitch dive falls
    k_paramPunch  = Param::k_paramModel,    // 13: the transient: onset, boom rise, body after the hit
};

enum Preset : uint8_t {
    k_Kick2 = 0,        // 0  — a solid kettledrum-bodied kick
    k_808Sub,           // 1
    k_KickDrum,         // 2  -sample: KickA-Hard-012-CloseRoom.wav (1016Hz +/- 100Hz)
    k_Boom,             // 3  added: the cinematic boom — 808Sub's dive, deeper (125 → 35 Hz) and three times as long
    kNumPresets         // 4 — count
};

// What the Program knob shows: this family's own preset names, in this unit's
// order.  A table of its own (taken from the original brachetti's 40-name
// table, slots noted), and `static`: internal linkage, so it is private to
// this unit.  It must not be a static local of an inline function — GCC makes
// those STB_GNU_UNIQUE, and the drumlogue's loader then shares one copy among
// every unit that defines the same symbol (every family unit once showed the
// first-loaded unit's names).
static const char* const kPresetNames[] = {
    "Kick2",    // slot 0 of the original's 40
    "808Sub",   // slot 2 of the original's 40
    "Kick",     // slot 20 of the original's 40
    "Boom",     // added: cinematic sub drop
};
static_assert(sizeof(kPresetNames) / sizeof(kPresetNames[0]) == kNumPresets, "one name per preset");

static inline const char* preset_name(uint8_t idx) {
    return brc::name_at(kPresetNames, idx, "Unknown");
}

// One row per preset, one column per knob in slot order: the knob values each
// preset ships with.  The Pitch column holds the preset's ROOT NOTE (MIDI),
// not a knob value: the Pitch knob is an offset in semitones from it.  The
// columns of the knobs the host owns (Pitch, VlMllRes, Tone, Cutoff, Resnc)
// are never loaded; the static_asserts below pin them so a preset cannot
// quietly ship its own. int16_t: the stored range is [-10, 1999].
static constexpr int16_t kPresetKnobs[kNumPresets][Param::k_lastParamIndex] = {
    //  Prg Root    -    -  Ton  Cut Rsnc Gain Thmp Snap VThm VSnp DvTm Pnch  Dky  Rel Wght Clck Dive Tune NzMx NzRs NzFl NzFq
    {   0,  36,   0,   0,   0,1999,  71,   4, 360,  30,   0,  40,   0,   0, 200,  18,  10,  36,   1,   0,   1, 420,   0, 380},   // 0: Kick2     — a solid kettledrum-bodied kick
    {   1,  36,   0,   0,   0,1999,  71,  14, 350,  35,   0,   0,   0,   0, 180,   6,  -5,  38,   0,   3,   5, 220,   0, 220},   // 1: 808Sub    — boom_osc pitch dive 160→45 Hz, depth on Dive (the Inharm role)
    {   2,  36,   0,   0,   0,1999,  71,  12, 380,  35,   0,   0,   0,   0, 100,   6,  -5,  38,   0,   3,  15, 220,   0, 220},   // 2: Kick Drum
    {   3,  36,   0,   0,   0,1999,  71,  14, 350,  35,   0,   0,   0,   0, 195,   6,  -5,  38,   0,   3,   8, 220,   0, 160}    // 3: Boom      — boom_osc dive 125→35 Hz, a ~2.5 s tail, a felt beater's contact (kVoicing) and a little dark air
};

// Knobs retuned by ear on hardware after the preset was voiced: its row ships
// the new value and the knob's anchor stays where the preset was voiced, so
// the preset now plays what that knob position played (brc::RetunedKnob).
static constexpr brc::RetunedKnob kRetuned[] = {
    {1, Param::k_paramDkay, 195},   // 808Sub: Dkay 1950 → 1800
    {2, Param::k_paramDkay, 195},   // Kick:   Dkay 1950 → 1000
};
static_assert(brc::preset_column_in(kPresetKnobs, brc::CommonLayout::k_paramReserved2, 0, 0) &&
              brc::preset_column_in(kPresetKnobs, brc::CommonLayout::k_paramReserved3, 0, 0),
              "slots 2-3 are the unit's File and Action (user_files.h): every row ships 0");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramVlMllRes, 0, 0),
              "VlMllRes is not loaded per preset: every row must ship 0");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramTone, 0, 0),
              "Tone is not loaded per preset: every row must ship 0");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramCutoff, 1999, 1999),
              "Cutoff is not loaded per preset: every row must ship 1999");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramResnc, 71, 71),
              "Resnc is not loaded per preset: every row must ship 71");
static_assert(brc::preset_column_in(kPresetKnobs, Param::k_paramDkay, 0, 200),
              "Dkay is 0..200: every consumer saturates at 200");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramDiveTm, 0, 0) &&
              brc::preset_column_in(kPresetKnobs, k_paramPunch, 0, 0),
              "DiveTm and Punch are 0 on every preset: their mappings are the identity there");

// The two standard knobs whose slots the kick gave away still have a value
// per preset: the one each shipped with, so the modal body (Kick2) and the
// noise burst's band balance (the Model knob's default) play as voiced.
static const int8_t kShippedPartls[kNumPresets] = {2, 2, 2, 2};
static const int8_t kShippedModel[kNumPresets]  = {3, 5, 5, 5};

// Each preset's calibrated modal bank: ratios of modes 2-4, T60s of modes 1-4
// (ms), LoadPreset's mix, mode amplitudes 1-4, mode count, then the optional
// ratios and amplitudes of modes 5 and 6.
static const brc::ModalPresetConfig kModalConfigs[kNumPresets] = {
    /* k_Kick2: a fundamental-dominant kettledrum thump.  The boom carries
       most of this preset (boom_mix 0.85 vs modal_mix 0.46), so `boom_decay`
       in kVoicing must move with these T60s — shorten only one
       half and the tail only half shortens.  Dkay is the reference anchor, so
       the shipped knob position plays exactly this data either way. */
    {1.340f, 1.664f, 1.980f, 660.0f, 240.0f, 120.0f, 60.0f, 0.38f, 0.95f, 0.20f, 0.12f, 0.08f, 4, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_808Sub: no modal bank */ {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_KickDrum: no modal bank */ {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_Boom: no modal bank */     {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0.0f, 0.0f, 0.0f, 0.0f}
};

// The rest of each preset's voicing.
struct Voicing {
    float modal_mix;       // the modal bank's level at a strike
    float onset_ms;        // attack ramp of the whole voice, 0 = none
    float chirp_hz;        // metallic FM chirp on the strike, 0 = none
    float noise_band_mix;  // noise burst body/click balance, 0 = the Model knob's default
    float noise_split;     // body/click split corner (one-pole coefficient)
    // The pitch envelope LoadPreset gives a voice (a strike restores it only
    // where the unit says so).
    float pitch_env;       // start level
    float pitch_decay;     // per sample
    float pitch_amount;    // Hz at pitch_env = 1
    // The boom: a low sine body under the strike (boom_mix 0 = none).
    float boom_inc;        // phase increment (fixed booms; swept ones recompute it)
    float boom_env;        // start level
    float boom_decay;      // per sample
    float boom_mix;
    float boom_attack_env; // attack ramp start
    float boom_attack_inc; // attack ramp step per sample
    // ── Added after the split (the original three leave mallet_gain 1 and
    // contact_ms 0, which keeps their code paths and their sound) ──────────
    // mallet_gain scales the exciter's mallet: its sub-millisecond tick, which
    // a preset with a beater contact of its own mutes (0).
    float mallet_gain;
    // The beater meeting the head (brc::Contact): its contact time (0 = none;
    // a harder strike is a shorter one, ×1.3 at the softest), the pulse's
    // level, and its thud / knock / grain (voice_layers.h).
    float contact_ms;
    float contact_gain;
    float thud;
    float knock;
    float knock_hz;
    float knock_ms;
    float grain;
};
static const Voicing kVoicing[kNumPresets] = {
    //                    modal  onset  chirp  band  split | pitch env decay amount | boom inc env decay mix attack_env attack_inc | mallet | contact gain thud knock knock_hz knock_ms grain
    /* k_Kick2        */ {0.46000f, 2.00000f, 200.00000f, 0.00000f, 0.00000f, 0.00000f, 0.00000f, 0.00000f, brc::phase_inc(58.0f), 1.00000f, 0.9996333f, 0.85000f, 0.00000f, 0.00300f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_808Sub       */ {0.00000f, 0.00000f, 0.00000f, 0.00000f, 0.00000f, 1.00000f, 0.99900f, 115.00000f, 0.00589f, 1.00000f, 0.99982f, 0.60000f, 0.00000f, 0.00100f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* k_KickDrum     */ {0.00000f, 2.00000f, 0.00000f, 0.00000f, 0.05000f, 1.00000f, 0.99890f, 9.00000f, brc::phase_inc(58.0f), 1.00000f, 0.99990448f, 0.70000f, 0.00000f, 0.00350f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    // Boom: 808Sub's sweep (the boom follows the pitch envelope, see
    // sweep_boom), from 125 Hz down to a 35 Hz floor with τ ≈ 69 ms, and a
    // boom τ ≈ 0.35 s (T60 ≈ 2.4 s) for the trailer tail.  Struck by a big
    // felt beater (a 4 ms contact, a 95 Hz knock — the head's punch — T60
    // 70 ms) instead of the mallet's tick, which is muted.
    /* k_Boom         */ {0.00000f, 0.00000f, 0.00000f, 0.00000f, 0.00000f, 1.00000f, 0.99970f, 90.00000f, brc::phase_inc(35.0f), 1.00000f, 0.99994f, 0.60000f, 0.00000f, 0.00100f, 0.0f, 4.0f, 1.0f, 1.0f, 0.6f, 95.0f, 70.0f, 0.08f}
};

// Output trim: gain-stages each preset into the master limiter.  Calibrated
// on the note's BODY, not its strike — the peak over [10 ms, 1 s] at velocity
// 127 on the preset's root, put on a body target (1.5) near the limiter
// threshold — so the limiter catches transients instead of holding whole
// notes at the ceiling.  Clamped to <= 1: it only gives back drive the master
// stage could not use.  Changing a preset's decay or level means
// recalibrating its trim (brachetti/calib_probe.cpp does it).
static const float kOutTrim[kNumPresets] = {
    /* 0  Kick2   */ 0.26584f,
    /* 1  808Sub  */ 0.35315f,
    /* 2  Kick    */ 0.29166f,
    /* 3  Boom    */ 0.32000f
};
