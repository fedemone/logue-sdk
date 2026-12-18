/**
 * @file header.c
 * @brief drumlogue SDK unit header — Brachetti Pizzico
 *
 * Copyright (c) 2020-2022 KORG Inc. All rights reserved.
 *
 */

#include "unit.h"
#include "../../brachetti_common/user_files_header.h"
#include "../../brachetti_common/panel_knobs.h"

// The instruments (presets.h's kNumPresets; equiv_driver and
// user_files_check fail a unit where they differ): Program's range, before
// the player's files.
#define BRC_NUM_PROGRAMS 5

const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target = UNIT_TARGET_PLATFORM | k_unit_module_synth,
    .api = UNIT_API_VERSION,
    .dev_id = 0x46654465U,                                 // 'FeDe'
    .unit_id = 0x4272507AU,                                // 'BrPz' (Brachetti Pizzico)
    .version = 0x00010000U,
    .name = "BrcPizzico",
    // No presets: Program picks the instrument, then the player's files.  The
    // knobs a Program change sets are offsets on the panel, which shows each
    // one's real value as text (BRC_INSTRUMENT_KNOB, panel_knobs.h): the
    // drumlogue reads a synth unit's knob numbers back only after a preset or
    // program load, never on a Program turn, but asks for a text at every draw.
    .num_presets = 0,
    .num_params = 24,
    .params = {

        // Format: min, max, center, default, type, frac_digits, frac_type, <reserved>, name

        // Page 1 — common: performance
        // Program: the instrument, then the player's eight files ("3 Vibrph",
        // "Empty 3"): turned onto a file, it loads that file's instrument and
        // knobs, the panel's offsets on top (brachetti_common/user_files.h)
        {0, BRC_NUM_PROGRAMS - 1 + BRC_USER_FILES, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"Program"}},
        // Pitch: semitones from the preset's root note (sequencer path)
        {-24, 24, 0, 0, k_unit_param_type_semi, 0, 0, 0, {"Pitch"}},
        // File: which of the eight files Action saves into ("3 Kick2",
        // "Empty 3").  Action: "Saved" · "Save?" · "--": turned down to Saved,
        // it saves the instrument and every knob's real value into File's
        // file; Program, past the instruments, loads the files
        // (brachetti_common/user_files.h).  (Before: Touch and Velocity, then
        // blank.)
        BRC_USER_FILE_PARAMS,

        // Page 2 — common: master
        {-10, 30, 0, 0, k_unit_param_type_none, 1, 0, 0, {"Tone"}},
        // Cutoff: master low-pass in 0.1 kHz steps (the engine stores /10:
        // slot x 10 - 1, knob_steps.h), 200 = open
        {1, 200, 50, 200, k_unit_param_type_strings, 0, 0, 0, {"Cutoff"}},
        // Resnc: master low-pass Q, stored /10 (displayed 710-4000)
        {71, 400, 0, 71, k_unit_param_type_strings, 0, 0, 0, {"Resnc"}},
        // Gain: master drive
        BRC_INSTRUMENT_KNOB(0, 100, 0, 0, k_unit_param_type_none, 0, 0, "Gain"),

        // Page 3 — dedicated
        BRC_INSTRUMENT_KNOB(0, 1000, 500, 800, k_unit_param_type_none, 1, 1, "MlltRes"),
        // MlltStif: stored /100, displayed x100 (0-5000)
        BRC_INSTRUMENT_KNOB(0, 50, 0, 30, k_unit_param_type_strings, 0, 0, "MlltStif"),
        // Bend (the unit's own, in VlMllRes' slot): the glide's depth — how far
        // above the note a hard pluck starts.  − less (× ¼), + more (× 4, and
        // a glide added where a preset has none)
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "Bend"),
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "VlMllStf"),

        // Page 4 — dedicated
        // BendTm (the unit's own, in Partls' slot): the glide's time, × ¼ .. × 4
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "BendTm"),
        // Buzz (the unit's own, in Model's slot): BrcLippa's snares on the
        // string's motion, a buzzing bridge.  − quieter (× ¼), + louder (× 4,
        // and added where a preset has none: every string here)
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "Buzz"),
        // Dkay: stored /10, displayed x10 (0-2000)
        BRC_INSTRUMENT_KNOB(0, 200, 25, 160, k_unit_param_type_strings, 0, 0, "Dkay"),
        // Punch (the family's own, in Rel's slot): the transient shaper.  + the
        // attack passes and the body drops after it (up to −15 dB), − a softer,
        // rounder attack.  0 = off
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "Punch"),

        // Page 5 — dedicated
        BRC_INSTRUMENT_KNOB(-10, 30, 0, 0, k_unit_param_type_none, 1, 1, "Mterl"),
        // HitPos: bipolar; on the loop, the pluck position: towards the bridge, thinner
        BRC_INSTRUMENT_KNOB(-98, 98, 0, 0, k_unit_param_type_none, 2, 0, "HitPos"),
        // Inharm: bipolar; on the loop, the all-pass gain (the inharmonicity)
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "Inharm"),
        // ApDelay (TubRad's role): the all-pass delay against the period
        BRC_INSTRUMENT_KNOB(0, 20, 0, 10, k_unit_param_type_none, 1, 0, "ApDelay"),

        // Page 6 — dedicated
        // NzMix: the noise burst's, and the noise in the loop's excitation
        BRC_INSTRUMENT_KNOB(0, 100, 50, 10, k_unit_param_type_percent, 0, 0, "NzMix"),
        // Blend (the unit's own, in NzRes' slot): Karplus & Strong's drum —
        // each trip round the loop flips sign at random, up to half the time
        BRC_INSTRUMENT_KNOB(0, 100, 0, 0, k_unit_param_type_percent, 0, 0, "Blend"),
        // BuzzTon (the unit's own, in NzFltr's slot): the buzz's band, ± 1 octave
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "BuzzTon"),
        // NzFltFrq: 0.1 kHz steps (the engine stores /10: slot x 10, knob_steps.h); the noise burst's filter, and
        // the corner of the loop excitation's noise
        BRC_INSTRUMENT_KNOB(1, 200, 120, 80, k_unit_param_type_strings, 0, 0, "NzFltFrq")
    }
};
