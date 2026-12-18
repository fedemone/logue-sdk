/**
 * @file header.c
 * @brief drumlogue SDK unit header — Brachetti Noise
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
#define BRC_NUM_PROGRAMS 8

const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target = UNIT_TARGET_PLATFORM | k_unit_module_synth,
    .api = UNIT_API_VERSION,
    .dev_id = 0x46654465U,                                 // 'FeDe'
    .unit_id = 0x42724E7AU,                                // 'BrNz' (Brachetti Noise)
    .version = 0x00010000U,
    .name = "BrcNoise",
    // No presets: Program picks the instrument, then the player's files.  The
    // knobs a Program change sets are offsets on the panel, which shows each
    // one's real value as text (BRC_INSTRUMENT_KNOB, panel_knobs.h): the
    // drumlogue reads a synth unit's knob numbers back only after a preset or
    // program load, never on a Program turn, but asks for a text at every draw.
    .num_presets = 0,
    .num_params = 20,
    .params = {

        // Format: min, max, center, default, type, frac_digits, frac_type, <reserved>, name

        // Page 1 — common: performance
        // Program: the instrument, then the player's eight files ("3 Vibrph",
        // "Empty 3"): turned onto a file, it loads that file's instrument and
        // knobs, the panel's offsets on top (brachetti_common/user_files.h)
        {0, BRC_NUM_PROGRAMS - 1 + BRC_USER_FILES, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"Program"}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},   // blank: this unit has no Pitch (nothing in a noise voice follows the note)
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
        BRC_INSTRUMENT_KNOB(0, 100, 0, 5, k_unit_param_type_none, 0, 0, "Gain"),

        // Page 3 — dedicated
        // GrnRate (was MlltStif): the grain / burst rate, ±2 octaves.
        // Stored /100, displayed x100 (0-5000)
        BRC_INSTRUMENT_KNOB(0, 50, 0, 27, k_unit_param_type_strings, 0, 0, "GrnRate"),
        // GrnDpth (was MlltRes): the grains' contrast; above the shipped value it adds
        // grains to the presets that ship none
        BRC_INSTRUMENT_KNOB(0, 1000, 500, 500, k_unit_param_type_none, 1, 1, "GrnDpth"),
        // GrnFade (new, in HitPos' slot): how fast the grains melt into a
        // plain hiss: − slower (×1/8), + faster (it makes the shakers fade too)
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "GrnFade"),
        // Swell (new, in VlMllStf's slot): the noise's rise, − snappier, + slower (×1/32 .. ×32)
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "Swell"),

        // Page 4 — dedicated
        BRC_INSTRUMENT_KNOB(0, 100, 50, 95, k_unit_param_type_percent, 0, 0, "NzMix"),
        BRC_INSTRUMENT_KNOB(0, 1000, 300, 950, k_unit_param_type_percent, 1, 1, "NzRes"),
        BRC_INSTRUMENT_KNOB(0, 2, 0, 1, k_unit_param_type_strings, 0, 0, "NzFltr"),
        // NzFltFrq: 0.1 kHz steps (the engine stores /10: slot x 10, knob_steps.h)
        BRC_INSTRUMENT_KNOB(1, 200, 120, 20, k_unit_param_type_strings, 0, 0, "NzFltFrq"),

        // Page 5 — dedicated
        // Band (new, in Model's slot): the noise's balance, − the soft body
        // band, + the bright click band
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "Band"),
        BRC_INSTRUMENT_KNOB(0, 20, 0, 19, k_unit_param_type_none, 1, 0, "Rel"),
        // VelTone (new, in VlMllRes' slot): velocity → brightness: + a harder
        // stroke opens the noise filter (a soft one closes it), − the reverse
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "VelTone"),
        // Punch: the transient shaper.  + the attack passes and the body drops
        // after it (up to −15 dB), − a softer, rounder attack.  0 = off
        BRC_INSTRUMENT_KNOB(-100, 100, 0, 0, k_unit_param_type_none, 0, 0, "Punch")
    }
};
