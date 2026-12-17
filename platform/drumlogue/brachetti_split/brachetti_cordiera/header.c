/**
 * @file header.c
 * @brief drumlogue SDK unit header — Brachetti Cordiera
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
    .unit_id = 0x42724364U,                                // 'BrCd' (Brachetti Cordiera)
    .version = 0x00010000U,
    .name = "BrcCordiera",
    // Zero on purpose: the Program parameter is the preset control (stored
    // with the pattern, automatable), and the player's files load from the
    // Action knob (brachetti_common/user_files.h).  On the drumlogue a synth
    // unit with presets had its knobs re-read only after a preset or program
    // load, never when a page was entered (SeqProbe; BrcBar with file
    // presets); NeonLabirinto, with none, is re-read on every page.
    .num_presets = 0,
    .num_params = 24,
    .params = {

        // Format: min, max, center, default, type, frac_digits, frac_type, <reserved>, name

        // Page 1 — common: performance
        // Program: the preset (this family's presets only)
        {0, 6, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"Program"}},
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
        // Buzz (the MlltRes role): the wire rattle vs plain filtered noise
        {0, 1000, 500, 400, k_unit_param_type_none, 1, 1, 0, {"Buzz"}},
        // BuzzTon (the MlltStif role): the brightness of all three wire bands.
        // Stored /100, displayed x100 (0-5000)
        {0, 50, 0, 20, k_unit_param_type_strings, 0, 0, 0, {"BuzzTon"}},
        // Crack (the VlMllRes role, host-owned): the broadband crack before the
        // wires engage; up also lengthens it, and adds one where a preset has none
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Crack"}},
        // Tight (the VlMllStf role): the wires' Q, loose .. zingy
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Tight"}},

        // Page 4 — dedicated
        // Punch (the family's own, in Partls' slot): the transient shaper.  + the
        // attack passes and the body drops after it (up to −15 dB), − a softer,
        // rounder attack.  0 = off
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Punch"}},
        // Model: physical-model template
        {0, 8, 0, 5, k_unit_param_type_strings, 0, 0, 0, {"Model"}},
        // Dkay: stored /10, displayed x10 (0-2000)
        {0, 200, 25, 168, k_unit_param_type_strings, 0, 0, 0, {"Dkay"}},
        // BuzzLen (the Rel role): the buzz tail's length
        {0, 20, 0, 9, k_unit_param_type_none, 1, 0, 0, {"BuzzLen"}},

        // Page 5 — dedicated
        {-10, 30, 0, 0, k_unit_param_type_none, 1, 1, 0, {"Mterl"}},
        // HitPos: bipolar
        {-98, 98, 0, 30, k_unit_param_type_none, 2, 0, 0, {"HitPos"}},
        // Inharm: bipolar
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Inharm"}},
        {0, 20, 0, 8, k_unit_param_type_none, 1, 0, 0, {"TubRad"}},

        // Page 6 — dedicated
        {0, 100, 50, 50, k_unit_param_type_percent, 0, 0, 0, {"NzMix"}},
        {0, 1000, 300, 920, k_unit_param_type_percent, 1, 1, 0, {"NzRes"}},
        {0, 2, 0, 2, k_unit_param_type_strings, 0, 0, 0, {"NzFltr"}},
        // NzFltFrq: 0.1 kHz steps (the engine stores /10: slot x 10, knob_steps.h)
        {1, 200, 120, 30, k_unit_param_type_strings, 0, 0, 0, {"NzFltFrq"}}
    }
};
