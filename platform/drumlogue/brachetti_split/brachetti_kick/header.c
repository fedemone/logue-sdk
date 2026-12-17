/**
 * @file header.c
 * @brief drumlogue SDK unit header — Brachetti Kick
 *
 * Copyright (c) 2020-2022 KORG Inc. All rights reserved.
 *
 */

#include "unit.h"
#include "../../brachetti_common/user_files_header.h"

// The instruments (presets.h's kNumPresets; equiv_driver and
// user_files_check fail a unit where they differ): Program's range, and the
// unit's own presets.
#define BRC_NUM_PROGRAMS 4

const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target = UNIT_TARGET_PLATFORM | k_unit_module_synth,
    .api = UNIT_API_VERSION,
    .dev_id = 0x46654465U,                                 // 'FeDe'
    .unit_id = 0x42724B6BU,                                // 'BrKk' (Brachetti Kick)
    .version = 0x00010000U,
    .name = "BrcKick",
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
        {0, 100, 0, 4, k_unit_param_type_none, 0, 0, 0, {"Gain"}},

        // Page 3 — dedicated
        // Thump (the MlltRes role): the beater punch over the boom, 0 at the shipped value
        {0, 1000, 500, 360, k_unit_param_type_none, 1, 1, 0, {"Thump"}},
        // Snap (the MlltStif role): the thump's pitch and snap; below the shipped
        // value a felt-mallet boom onset.  Stored /100, displayed x100 (0-5000)
        {0, 50, 0, 30, k_unit_param_type_strings, 0, 0, 0, {"Snap"}},
        // VelThmp (the VlMllRes role, host-owned): velocity-weighted punch, trades boom for it
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"VelThmp"}},
        // VelSnap (the VlMllStf role): velocity-weighted beater knock; down = rounder
        {-100, 100, 0, 40, k_unit_param_type_none, 0, 0, 0, {"VelSnap"}},

        // Page 4 — dedicated
        // DiveTm (a kick knob, in Partls' slot): how fast the pitch dive falls,
        // ×1/4 .. ×4 around the shipped time
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"DiveTm"}},
        // Punch (a kick knob, in Model's slot): the transient.  + a harder
        // beater: its thump, a faster boom rise, the boom tightened after a
        // 25 ms hit; − softer and slower
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Punch"}},
        // Dkay: stored /10, displayed x10 (0-2000)
        {0, 200, 25, 200, k_unit_param_type_strings, 0, 0, 0, {"Dkay"}},
        {0, 20, 0, 18, k_unit_param_type_none, 1, 0, 0, {"Rel"}},

        // Page 5 — dedicated
        // Weight (the Mterl role): how much boom; down to silence at the floor
        {-10, 30, 0, 10, k_unit_param_type_none, 1, 1, 0, {"Weight"}},
        // Click (the HitPos role): a beater click above the shipped value
        {-98, 98, 0, 36, k_unit_param_type_none, 2, 0, 0, {"Click"}},
        // Dive (the Inharm role): pitch-dive depth; on Kick2 it also spreads the
        // body's overtones
        {-100, 100, 0, 1, k_unit_param_type_none, 0, 0, 0, {"Dive"}},
        // Tune (the TubRad role): the boom's base pitch (bigger shell = lower)
        {0, 20, 0, 0, k_unit_param_type_none, 1, 0, 0, {"Tune"}},

        // Page 6 — dedicated
        {0, 100, 50, 1, k_unit_param_type_percent, 0, 0, 0, {"NzMix"}},
        {0, 1000, 300, 420, k_unit_param_type_percent, 1, 1, 0, {"NzRes"}},
        {0, 2, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"NzFltr"}},
        // NzFltFrq: 0.1 kHz steps (the engine stores /10: slot x 10, knob_steps.h)
        {1, 200, 120, 38, k_unit_param_type_strings, 0, 0, 0, {"NzFltFrq"}}
    }
};
