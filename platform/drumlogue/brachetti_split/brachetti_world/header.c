/**
 * @file header.c
 * @brief drumlogue SDK unit header — Brachetti World
 *
 * Copyright (c) 2020-2022 KORG Inc. All rights reserved.
 *
 */

#include "unit.h"
#include "../../brachetti_common/user_files_header.h"

// The instruments (presets.h's kNumPresets; equiv_driver and
// user_files_check fail a unit where they differ): Program's range, and the
// unit's own presets.
#define BRC_NUM_PROGRAMS 9

const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target = UNIT_TARGET_PLATFORM | k_unit_module_synth,
    .api = UNIT_API_VERSION,
    .dev_id = 0x46654465U,                                 // 'FeDe'
    .unit_id = 0x42725764U,                                // 'BrWd' (Brachetti World)
    .version = 0x00010000U,
    .name = "BrcWorld",
    // The instruments, then the player's files.  A preset load is how the
    // panel gets an instrument's values: the drumlogue reads a synth unit's
    // knobs back only after a preset or program load, never on entering a
    // page nor on a Program turn (BrcBar and Brachetti, on hardware).
    .num_presets = BRC_NUM_PROGRAMS + BRC_USER_FILE_PRESETS,
    .num_params = 24,
    .params = {

        // Format: min, max, center, default, type, frac_digits, frac_type, <reserved>, name

        // Page 1 — common: performance
        // Program: the preset (this family's presets only)
        {0, BRC_NUM_PROGRAMS - 1, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"Program"}},
        // Pitch: semitones from the preset's root note (sequencer path)
        {-24, 24, 0, 0, k_unit_param_type_semi, 0, 0, 0, {"Pitch"}},
        // File: which of the eight files Action saves into ("3 Kick2",
        // "Empty 3").  Action: "Saved" · "Save?" · "--": turned down to Saved,
        // it saves every knob into File's file; the presets after the
        // instruments load the files (brachetti_common/user_files.h).
        // (Before: Touch and Velocity, then blank.)
        BRC_USER_FILE_PARAMS,

        // Page 2 — common: master
        {-10, 30, 0, 0, k_unit_param_type_none, 1, 0, 0, {"Tone"}},
        // Cutoff: master low-pass in 0.1 kHz steps (the engine stores /10:
        // slot x 10 - 1, knob_steps.h), 200 = open
        {1, 200, 50, 200, k_unit_param_type_strings, 0, 0, 0, {"Cutoff"}},
        // Resnc: master low-pass Q, stored /10 (displayed 710-4000)
        {71, 400, 0, 71, k_unit_param_type_strings, 0, 0, 0, {"Resnc"}},
        // Gain: master drive
        {0, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Gain"}},

        // Page 3 — dedicated
        {0, 1000, 500, 800, k_unit_param_type_none, 1, 1, 0, {"MlltRes"}},
        // MlltStif: stored /100, displayed x100 (0-5000)
        {0, 50, 0, 30, k_unit_param_type_strings, 0, 0, 0, {"MlltStif"}},
        // Rattle (BrcWorld's own, in VlMllRes' slot): the layers' contact noise —
        // the balafon's buzz, the jingles' clash, the beads' and the wire's dry
        // contact, the cuica stick's rub; − cleaner, + rattlier
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Rattle"}},
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"VlMllStf"}},

        // Page 4 — dedicated
        // Partls: mode-count offset around the preset's own count; shows the count
        {0, 4, 0, 2, k_unit_param_type_strings, 0, 0, 0, {"Partls"}},
        // Model: physical-model template
        {0, 8, 0, 1, k_unit_param_type_strings, 0, 0, 0, {"Model"}},
        // Dkay: stored /10, displayed x10 (0-2000)
        {0, 200, 25, 160, k_unit_param_type_strings, 0, 0, 0, {"Dkay"}},
        // Punch (the family's own, in Rel's slot): the transient shaper.  + the
        // attack passes and the body drops after it (up to −15 dB), − a softer,
        // rounder attack.  0 = off
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Punch"}},

        // Page 5 — dedicated
        {-10, 30, 0, 0, k_unit_param_type_none, 1, 1, 0, {"Mterl"}},
        // HitPos: bipolar
        {-98, 98, 0, 0, k_unit_param_type_none, 2, 0, 0, {"HitPos"}},
        // Inharm: bipolar
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Inharm"}},
        {0, 20, 0, 10, k_unit_param_type_none, 1, 0, 0, {"TubRad"}},

        // Page 6 — dedicated
        {0, 100, 50, 10, k_unit_param_type_percent, 0, 0, 0, {"NzMix"}},
        {0, 1000, 300, 300, k_unit_param_type_percent, 1, 1, 0, {"NzRes"}},
        {0, 2, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"NzFltr"}},
        // NzFltFrq: 0.1 kHz steps (the engine stores /10: slot x 10, knob_steps.h)
        {1, 200, 120, 80, k_unit_param_type_strings, 0, 0, 0, {"NzFltFrq"}}
    }
};
