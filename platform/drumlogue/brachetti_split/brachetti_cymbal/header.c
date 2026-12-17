/**
 * @file header.c
 * @brief drumlogue SDK unit header — Brachetti Cymbal
 *
 * Copyright (c) 2020-2022 KORG Inc. All rights reserved.
 *
 */

#include "unit.h"
#include "../../brachetti_common/user_files_header.h"

const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target = UNIT_TARGET_PLATFORM | k_unit_module_synth,
    .api = UNIT_API_VERSION,
    .dev_id = 0x46654465U,                                 // 'FeDe'
    .unit_id = 0x42724379U,                                // 'BrCy' (Brachetti Cymbal)
    .version = 0x00010000U,
    .name = "BrcCymbal",
    // Zero on purpose: the Program parameter is the preset control (stored
    // with the pattern, automatable), and the player's files load from the
    // Action knob (brachetti_common/user_files.h).  On the drumlogue a synth
    // unit with presets had its knobs re-read only after a preset or program
    // load, never when a page was entered (SeqProbe; BrcBar with file
    // presets); NeonLabirinto, with none, is re-read on every page.
    .num_presets = 0,
    .num_params = 20,
    .params = {

        // Format: min, max, center, default, type, frac_digits, frac_type, <reserved>, name

        // Page 1 — common: performance
        // Program: the preset (this family's presets only)
        {0, 5, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"Program"}},
        // Pitch: semitones from the preset's root note (sequencer path)
        {-24, 24, 0, 0, k_unit_param_type_semi, 0, 0, 0, {"Pitch"}},
        // File: which of the eight files Action saves into or loads from
        // ("3 Kick2", "Empty 3").  Action: "Saved" · "Save?" · "--" · "Load?" ·
        // "Loaded": turned down to Saved, it saves every knob into File's file;
        // up to Loaded, it loads it (brachetti_common/user_files.h).  (Before:
        // Touch and Velocity, then blank.)
        BRC_USER_FILE_PARAMS,

        // Page 2 — common: master
        {-10, 30, 0, 0, k_unit_param_type_none, 1, 0, 0, {"Tone"}},
        // Cutoff: master low-pass in 0.1 kHz steps (the engine stores /10:
        // slot x 10 - 1, knob_steps.h), 200 = open
        {1, 200, 50, 200, k_unit_param_type_strings, 0, 0, 0, {"Cutoff"}},
        // Resnc: master low-pass Q, stored /10 (displayed 710-4000)
        {71, 400, 0, 71, k_unit_param_type_strings, 0, 0, 0, {"Resnc"}},
        // Gain: master drive
        {0, 100, 0, 5, k_unit_param_type_none, 0, 0, 0, {"Gain"}},

        // Page 3 — dedicated
        {0, 1000, 500, 800, k_unit_param_type_none, 1, 1, 0, {"MlltRes"}},
        // MlltStif: stored /100, displayed x100 (0-5000)
        {0, 50, 0, 45, k_unit_param_type_strings, 0, 0, 0, {"MlltStif"}},
        // Tang (was VlMllRes, host-owned): the stick hit's "tang", level and attack
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Tang"}},
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"VlMllStf"}},

        // Page 4 — dedicated
        // Density (was Partls): resonator-bank density 25-60 % (25 + 5 x the knob)
        {0, 7, 0, 3, k_unit_param_type_strings, 0, 0, 0, {"Density"}},
        // Dkay: stored /10, displayed x10 (0-2000)
        {0, 200, 25, 200, k_unit_param_type_strings, 0, 0, 0, {"Dkay"}},
        {0, 20, 0, 18, k_unit_param_type_none, 1, 0, 0, {"Rel"}},
        {-10, 30, 0, 28, k_unit_param_type_none, 1, 1, 0, {"Mterl"}},

        // Page 5 — dedicated
        // HitPos: bipolar
        {-98, 98, 0, 0, k_unit_param_type_none, 2, 0, 0, {"HitPos"}},
        // Inharm: bipolar
        {-100, 100, 0, 1, k_unit_param_type_none, 0, 0, 0, {"Inharm"}},
        {0, 20, 0, 15, k_unit_param_type_none, 1, 0, 0, {"TubRad"}},
        // Punch: the transient shaper.  + the attack passes and the body drops
        // after it (up to −15 dB), − a softer, rounder attack.  0 = off
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Punch"}}
    }
};
