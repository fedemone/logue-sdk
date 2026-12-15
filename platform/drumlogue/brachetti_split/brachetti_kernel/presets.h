#pragma once
// Brachetti Kernel — the knob layout and the presets.
#include <cstdint>

// From brachetti_common (its README.md indexes every helper):
//   common_knobs.h   CommonLayout
//   dsp_math.h       preset_column_in
//   knobs.h          HostKnob, RetunedKnob, name_at
#include "../../brachetti_common/common_knobs.h"
#include "../../brachetti_common/dsp_math.h"
#include "../../brachetti_common/knobs.h"
#include "modal_drum_data.h"
#include "modal_drum_data_toms.h"

// ── The knobs, slot by slot ─────────────────────────────────────────────────
// MUST match header.c slot for slot: the preset table below has one column per
// slot, and a parameter added here without its row in header.c (or vice
// versa) silently shifts every column of every preset.  Pages 1-2 are the
// common knobs (../../brachetti_common/common_knobs.h).  Pages 3-6 are this family's (no Model,
// NzRes or NzFltr: the kernel's noise is its own wedge).
enum ParamIndex : uint8_t {
    k_paramProgram   = brc::CommonLayout::k_paramProgram,  // 0  page 1: common (brc::CommonLayout)
    k_paramPitch     = brc::CommonLayout::k_paramPitch,  // 1
    k_paramReserved2 = brc::CommonLayout::k_paramReserved2,  // 2  File: the unit's (user_files.h)
    k_paramReserved3 = brc::CommonLayout::k_paramReserved3,  // 3  Action: the unit's (user_files.h)
    k_paramTone      = brc::CommonLayout::k_paramTone,  // 4  page 2: common (brc::CommonLayout)
    k_paramCutoff    = brc::CommonLayout::k_paramCutoff,  // 5
    k_paramResnc     = brc::CommonLayout::k_paramResnc,  // 6
    k_paramGain      = brc::CommonLayout::k_paramGain,  // 7
    k_paramMlltRes   = brc::CommonLayout::k_firstDedicated,  // 8  page 3: dedicated
    k_paramMlltStif,   // 9
    k_paramVlMllRes,   // 10
    k_paramVlMllStf,   // 11
    k_paramPartls,     // 12  page 4: dedicated
    k_paramDkay,       // 13
    k_paramRel,        // 14
    k_paramMterl,      // 15
    k_paramHitPos,     // 16  page 5: dedicated
    k_paramInharm,     // 17
    k_paramTubRad,     // 18
    k_paramPunch,      // 19  the transient shaper (brc::Punch)
    k_paramNzMix,      // 20  page 6: dedicated
    k_paramNzFltFrq,   // 21
    k_paramDepth,      // 22  the shell's depth (recipe->cavity: FlrTom, DkTenor)
    k_lastParamIndex     // marker
};
static_assert(k_lastParamIndex == 23, "header.c declares 23 params");

// ── The presets ─────────────────────────────────────────────────────────────
enum Preset : uint8_t {
    k_Timpani = 0,      // 0  -sample: Orchestral-Timpani-C.wav (239 Hz ± 20 Hz)
    k_Taiko,            // 1  -sample: Taiko-Hit.wav (1582 Hz ± 50 Hz)
    k_Odaiko,           // 2  added: the great taiko, Taiko's modes a fifth down, ringing ~2.5× longer
    k_GranCassa,        // 3  added: concert bass drum, Timpani's modes 16 semitones down under a felt beater
    k_FloorTom,         // 4  added: floor tom, measured from a loose-headed tom recording
    k_Tenor,            // 5  added: tenor drum, measured from a tight-headed tom recording
    k_DarkTenor,        // 6  added: a darker tenor drum with more boom, on the floor tom's measured drum
    kNumPresets         // 7  count
};

// What the Program knob shows: this family's own preset names, in this unit's
// order.  A table of its own (taken from the original brachetti's 40-name
// table, slots noted), and `static`: internal linkage, so it is private to
// this unit.  It must not be a static local of an inline function — GCC makes
// those STB_GNU_UNIQUE, and the drumlogue's loader then shares one copy among
// every unit that defines the same symbol (every family unit once showed the
// first-loaded unit's names).
static const char* const kPresetNames[] = {
    "Timpni",   // slot 5 of the original's 40
    "Taiko",    // slot 7 of the original's 40
    "Odaiko",   // added: cinematic low drum
    "GrCassa",  // added: cinematic low drum
    "FlrTom",   // added: cinematic floor tom
    "Tenor",    // added: cinematic tenor drum
    "DkTenor",  // added: cinematic tenor drum, darker, with more boom
};
static_assert(sizeof(kPresetNames) / sizeof(kPresetNames[0]) == kNumPresets, "one name per preset");

static inline const char* preset_name(uint8_t idx) {
    return brc::name_at(kPresetNames, idx, "Unknown");
}

// One row per preset, one column per knob in slot order: the knob values the
// preset ships with.  The Pitch column holds the preset's ROOT NOTE (MIDI),
// not a knob value: the Pitch knob is an offset in semitones from it.  The
// columns of the knobs the host owns (VlMllRes, Tone, Cutoff, Resnc) are
// never loaded; the static_asserts below pin them so a preset cannot quietly
// ship its own.  int16_t: the stored range is [-10, 1999].
//
//  * Timpani: note 52 (E3) — the kettle's dominant sustained partial measures
//    165.5 Hz ≈ E3 (the 110 Hz A2 principal sits a fifth below), so the
//    display names the pitch you hear; 52 is also the kernel recipe's root,
//    so the shipped row plays the approved render at ratio 1.
//  * Taiko: a bright open "TAAAN" — data-driven inharmonic modes and a bright
//    1472 Hz partial (ratio 16.86, the "AAN" vowel) from Taiko-Hit.wav, a
//    brighter crack (NzMix 52, NzFltFrq 800 ≈ 8 kHz) and a leaner boom for a
//    brighter, longer ring.
static constexpr int16_t kPresetKnobs[kNumPresets][k_lastParamIndex] = {
    //  Prg Root    -    -  Ton  Cut Rsnc Gain MlRs MlSt VlRs VlSt Ptls  Dky  Rel  Mtr  Hit InHm TbRd Pnch NzMx NzFq Dpth
    {   0,  52,   0,   0,   0,1999,  71,   4, 360,  30,   0,  40,   2, 150,  18,  10,  36,   1,   0,   0,   1, 380, 167},   // 0: Timpani
    {   1,  41,   0,   0,   0,1999,  71,   5, 250,  45,   0,   0,   1, 120,  15,  10,  30,   0,  16,   0,  52, 800, 167},   // 1: Taiko
    {   2,  34,   0,   0,   0,1999,  71,   5, 300,  40,   0,   0,   1, 103,  15,  10,  30,   0,  18,   0,  45, 600, 167},   // 2: Odaiko
    {   3,  36,   0,   0,   0,1999,  71,   4, 200,  20,   0,  40,   2, 120,  18,   5,  20,   1,  18,   0,  20, 200, 167},   // 3: GrCassa
    {   4,  41,   0,   0,   0,1999,  71,   4, 300,  40,   0,  40,   2, 140,  15,  10,  30,   0,  16,   0,   1, 380, 167},   // 4: FlrTom
    {   5,  50,   0,   0,   0,1999,  71,   4, 350,  35,   0,  40,   2, 100,  15,  10,  30,   0,  20,   0,   1, 380, 167},   // 5: Tenor
    {   6,  48,   0,   0,   0,1999,  71,   4, 300,  40,   0,  40,   2, 140,  15,  10,  30,   0,  16,   0,   1, 380, 167}    // 6: DkTenor
};

// Knobs retuned by ear on hardware after the preset was voiced: its row ships
// the new value and the knob's anchor stays where the preset was voiced, so
// the preset now plays what that knob position played (brc::RetunedKnob).
static constexpr brc::RetunedKnob kRetuned[] = {
    {2, k_paramDkay,   160},   // Odaiko:  Dkay 1600 → 1030
    {3, k_paramDkay,   170},   // GrCassa: Dkay 1700 → 1200
    {5, k_paramTubRad,  14},   // Tenor:   TubRad 7.0 → 10.0
};
static_assert(brc::preset_column_in(kPresetKnobs, brc::CommonLayout::k_paramReserved2, 0, 0) &&
              brc::preset_column_in(kPresetKnobs, brc::CommonLayout::k_paramReserved3, 0, 0),
              "slots 2-3 are the unit's File and Action (user_files.h): every row ships 0");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramVlMllRes, 0, 0),
              "VlMllRes is not loaded per preset: every row must ship 0");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramPunch, 0, 0),
              "Punch is 0 (off) on every preset");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramTone, 0, 0),
              "Tone is not loaded per preset: every row must ship 0");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramCutoff, 1999, 1999),
              "Cutoff is not loaded per preset: every row must ship 1999");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramResnc, 71, 71),
              "Resnc is not loaded per preset: every row must ship 71");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramDkay, 0, 200),
              "Dkay is 0..200: every consumer saturates at 200");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramDepth, 50, 300),
              "Depth is 5.0-30.0 in (stored x10)");
static_assert(brc::preset_column_in(kPresetKnobs, k_paramPartls, 0, 4),
              "Partls is 0..4 in this unit");

// The knobs the host owns, with their header.c defaults: a Program change
// leaves them where they are and Init() seeds them (brc::HostKnob, knobs.h).
// MUST track header.c's `.init` fields for these slots.
static const brc::HostKnob kHostKnobs[] = {
    { k_paramPitch,    0    },
    { k_paramTone,     0    },
    { k_paramCutoff,   1999 },
    { k_paramResnc,    71   },
    { k_paramVlMllRes, 0    },
};

// The added presets' recipes: the measured mode tables and recorded
// transients of Timpani and Taiko (modal_drum_data.h), played lower, longer
// and softer.  Their root_note stays the table's own (the transpose is the
// preset's root column, as for a Pitch turn), and out_gain puts the raw
// velocity-1.0 peak at the preset's root on ~0.95, as the two originals.
//
//  * Odaiko (root 34, A#1: the 87 Hz partial a fifth down, 58 Hz): the
//    great taiko of a trailer hit.  Taiko's modes with a third of its
//    decay_scale (tails ~2.5× longer), a slower bloom (the bigger head swells
//    later), a heavier knock and a slower noise wedge for the long air.
//  * GrCassa (root 36, C2: Timpani's 165 Hz partial 16 semitones down,
//    66 Hz): the orchestral gran cassa.  Timpani's modes under a felt
//    beater — a third of the knock, a 12 ms bloom — with a dark, slow noise
//    wedge for the room-filling rumble Timpani ships without.  Only the
//    table's first 100 modes (its 56 measured ones, 99.8 % of the energy,
//    and the fill up to 4.4 kHz, 1.7 kHz once transposed): the rest of the
//    fill moves no band by 1 dB here, and the full 280 put two full banks
//    in a Program change between GrCassa and Timpani (~3,690 cycles per
//    frame on unit_cycles.sh, above the 3,366 that once stopped the audio);
//    at 100 it costs what Taiko → Timpani does (~2,900), and GrCassa
//    alone half of Timpani.
//
// FlrTom and Tenor are measured instead, each from a recording of its own
// (modal_drum_data_toms.h, made by tools/kernel_tables/kernel_table.py):
// the modes with their measured polarity, the knock, the strike's pitch
// glide and the balance of the two gains.  root_note is the pitch the main
// partial settles at; the gains are the measured ones scaled together so a
// velocity-127 strike at the preset's root peaks at ~0.95.  No bloom (the
// measured knock is the attack).
//  * FlrTom (root 41, F2, 87 Hz): a loose-headed tom (Tom2-004-CloseRoom,
//    settling at 121.6 Hz) 5.7 semitones down.  Its pitch drops 65 % over
//    ~82 ms at full velocity, as measured: the floor tom's "boww".  Only the
//    table's first 36 modes (to 610 Hz) ring: above that a mode rings as a
//    steady tone where the recording has a noise-like wash, so the noise
//    wedge plays it instead (bright to dark over ~1 s).  glide_damp: the
//    head loses energy fastest while it is still stretched.  The wedge and
//    glide_damp were fitted to the recording band by band (four bands,
//    eight windows from 0 to 1.5 s: mean gap 1.5 dB, 3.2 with the whole
//    table and no wedge; the glide and glide_damp were refit once more with
//    the shell's air, below).  material_hz 250: Mterl tilts the modes above
//    250 Hz, since none rings above 610 (700 on the others).
//  * Tenor (root 50, D3, 147 Hz): a tight-headed tom (Tom1-001-CloseRoom,
//    233 Hz) 8 semitones down: a bigger shell, little glide (10 %), a
//    bright stick attack.  Only the table's first 26 modes (to 642 Hz) ring,
//    as FlrTom's 36: with the whole table its 1,015 and 1,043 Hz modes rang
//    on alone, beating, over the recording's wash (a metallic ring, built up
//    by a ratchet).  The noise wedge and glide_damp were fitted to the
//    recording band by band (six bands, eight windows to 1.4 s: mean gap
//    2.6 dB, 3.5 with the whole table); material_hz 300, under its top mode.
//    Its attack peak depends on the pitch (the knock and the modes add or
//    cancel): at the root they partly cancel, so its gains are higher, and
//    the kernel's limiter shaves the attack at other pitches (by up to ~8 dB
//    at Pitch +9).
//  * DkTenor (root 48, C3, 131 Hz): the darker tenor drum with more boom.
//    Tenor's own drum cannot give it (its main partial sits in a cluster of
//    close modes that beat its low ring away in ~0.4 s), so it plays
//    FlrTom's drum 1.3 semitones up from the recording, with less glide
//    (30 %: a tighter head), the modes tilted down 9 dB per octave above
//    the fundamental (amp_tilt 1.5), a quarter of the stick's knock and a
//    darker wedge (material_hz 250, as FlrTom).  Against Tenor, over the
//    first 300 ms and relative to the 150-600 Hz band: under 150 Hz +5 dB,
//    0.6-2 kHz -20 dB, 2-8 kHz -15 dB; the low band rings ~2x longer
//    (0.9 s to -30 dB, Tenor 0.43).
//  * The shell's air (kLowTomCavity: FlrTom and DkTenor; the Depth knob).
//    The recording's 169 Hz partial barely glides and its 405 Hz one does
//    not glide at all: the resonant head, and the air column of a ~16.7"
//    shell (343 m/s / 2L).  So the table's 121 Hz and 169 Hz partials
//    (modes 0 and 7) play as two heads coupled through the air, the batter
//    (114 Hz on its own, gliding with the strike) and the resonant head
//    (162 Hz, not gliding), 44 Hz apart in coupling, which puts the pair on
//    the table's 121.3 and 168.9 Hz; mode 28 (405 Hz) is the air column.
//    The recording does not pin the coupling (a weak and a strong one fit
//    within 0.2 dB).  FlrTom's glide and glide_damp were refit with it
//    (0.407 and 6.45; mean band gap 1.6-1.8 dB, 1.4 without the air).
//    Depth moves the coupling (as 1/sqrt(L)) and the column (as 1/L): a
//    deeper shell, a lower and longer boom.  At its pitch (87 Hz, 5.7
//    semitones under the recording) FlrTom's boom rings shorter than without
//    the air (0.47 s, 0.77 before): the air's spring does not soften with
//    the head's tension.
static const ModalDrumCavity kLowTomCavity = {
    0, 7, 28,                 // the batter's (0,1), the resonant head's, the air column
    114.1702f, 162.0448f,     // the heads alone (Hz)
    16.666f, 405.135f,        // the shell depth of the fit (in) and its air column (Hz)
    44.4f,                    // the coupling through the air (Hz)
    0.1f,                     // the resonant head's share at the batter
    3.8145f, 12.0086f,        // the heads' losses (1/s)
    43.7f                     // the strike's force
};
static const ModalDrumRecipe kOdaikoRecipe    = { kTaikoModes,    71, kTaikoTransient48,   3360, 0.11f, 0.36f,  2.5f, 28.0f, 0.12f, 0.10f, 1.6f, 0.471033f, 0.007352f, 2.0f, 0.952f, 41.0f, 0.10f, 45.0f, 0.0f, 0.0f, 700.0f, nullptr };
static const ModalDrumRecipe kGranCassaRecipe = { kTimpaniModes, 100, kTimpaniTransient48, 3360, 0.14f, 0.15f,  1.0f, 12.0f, 0.00f, 0.04f, 1.5f, 0.150000f, 0.007352f, 2.0f, 0.961f, 52.0f, 0.10f, 45.0f, 0.0f, 0.0f, 700.0f, nullptr };
static const ModalDrumRecipe kFloorTomRecipe  = { kLowTomModes,   36, kLowTomTransient48,  3360, 0.13599f, 0.94509f, 1.0f, 0.0f, 1.00f, 0.12f, 6.6f, 0.63f, 0.05f, 0.56f, 0.961f, 46.73f, 0.407f, 12.16f, 6.45f, 0.0f, 250.0f, &kLowTomCavity };
static const ModalDrumRecipe kTenorRecipe     = { kHighTomModes,  26, kHighTomTransient48, 3360, 0.10283f, 1.67699f, 1.0f, 0.0f, 1.00f, 0.61f, 7.2f, 0.362f, 0.235f, 6.1f, 0.961f, 58.00f, 0.100f, 8.48f, 40.0f, 0.0f, 300.0f, nullptr };
static const ModalDrumRecipe kDarkTenorRecipe = { kLowTomModes,   36, kLowTomTransient48,  3360, 0.31831f, 0.55305f, 1.0f, 0.0f, 1.00f, 0.12f, 6.6f, 0.35f, 0.05f, 0.56f, 0.961f, 46.73f, 0.300f, 12.16f, 8.5f, 1.5f, 250.0f, &kLowTomCavity };

// The kernel recipe behind each preset: the approved standalone renders
// (105_timp_wedge / 110_taiko_wedge; see modal_drum_data.h), then the added
// presets' recipes above.
static const ModalDrumRecipe* const kRecipes[kNumPresets] = {
    &kTimpaniRecipe,
    &kTaikoRecipe,
    &kOdaikoRecipe,
    &kGranCassaRecipe,
    &kFloorTomRecipe,
    &kTenorRecipe,
    &kDarkTenorRecipe
};
