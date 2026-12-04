/**
 * @file header.c
 * @brief drumlogue SDK unit header — FileProbe (a test unit, makes no music)
 *
 * Copyright (c) 2020-2022 KORG Inc. All rights reserved.
 *
 */

#include "unit.h"

// The parameter order must match the P_* indices in unit.cc.  Every knob is
// a strings knob with a range from 0 (the drumlogue passes a strings knob's
// value unsigned, so a negative range would arrive as 65535 and below).
const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target = UNIT_TARGET_PLATFORM | k_unit_module_synth,
    .api = UNIT_API_VERSION,
    .dev_id = 0x46654465U,                                 // 'FeDe'
    .unit_id = 0x46507262U,                                // 'FPrb'
    .version = 0x00010100U,
    .name = "FileProbe",
    .num_presets = 0,
    .num_params = 10,
    .params = {
        // Format: min, max, center, default, type, frac_digits, frac_type, <reserved>, name

        // Page 1: the test
        {0, 1, 0, 1, k_unit_param_type_strings, 0, 0, 0, {"Folder"}},
        {0, 4, 2, 2, k_unit_param_type_strings, 0, 0, 0, {"Action"}},
        {0, 100, 0, 50, k_unit_param_type_strings, 0, 0, 0, {"Result"}},
        {0, 100, 0, 50, k_unit_param_type_strings, 0, 0, 0, {"Audio"}},

        // Page 2: what goes with it
        {0, 100, 0, 50, k_unit_param_type_strings, 0, 0, 0, {"Seq"}},
        {0, 100, 0, 50, k_unit_param_type_strings, 0, 0, 0, {"Time"}},
        {0, 100, 0, 50, k_unit_param_type_strings, 0, 0, 0, {"Boot"}},
        {0, 1, 0, 1, k_unit_param_type_strings, 0, 0, 0, {"Tone"}},

        // Page 3: what the drumlogue delivered (turning them edits nothing)
        {0, 100, 0, 50, k_unit_param_type_strings, 0, 0, 0, {"Knobs"}},
        {0, 100, 0, 50, k_unit_param_type_strings, 0, 0, 0, {"Events"}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}},
        {0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""}}
    }
};
