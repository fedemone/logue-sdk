/**
 * @file header.c
 * @brief drumlogue SDK unit header — Brachetti (all twelve families)
 *
 * Copyright (c) 2020-2022 KORG Inc. All rights reserved.
 *
 */

#include "unit.h"
#include "../brachetti_common/user_files_header.h"

const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target = UNIT_TARGET_PLATFORM | k_unit_module_synth,
    .api = UNIT_API_VERSION,
    .dev_id = 0x46654465U,                                 // 'FeDe'
    .unit_id = 0x4272416CU,                                // 'BrAl' (Brachetti, all families)
    .version = 0x00010000U,
    .name = "Brachetti",
    // The presets are the twelve families (brachetti_synth.h, kFamilies):
    // Kick Tom Kernel Snare Bar Plate Cymbal Noise World Lippa Pizzico
    // Cordiera.  Loading one switches the engine and puts that family's own
    // values on the panel; Program then picks the instrument in it.  After
    // them the player's eight files: selecting one loads its family, its
    // instrument and its knobs (brachetti_common/user_files.h).
    .num_presets = 12 + BRC_USER_FILE_PRESETS,
    .num_params = 24,
    .params = {

        // Format: min, max, center, default, type, frac_digits, frac_type, <reserved>, name
        //
        // Pages 1-2 are the common knobs of every family unit, with their
        // ranges (Cutoff steps 0.1 kHz here).  Gain and pages 3-6 are offset
        // slots (brachetti_synth.h, panel_knobs.h): strings knobs, 0 .. 2·S,
        // the middle the instrument's own value, the text the family knob's
        // real value.  A slot where every family's knob has the same panel
        // row takes it; the others run 0 .. 2·S, S the widest family knob's
        // span there, and a narrower knob turns step for step around the
        // middle (README.md has the table).  The drumlogue passes a strings
        // knob's value unsigned (16 bits), so no strings slot goes negative.
        // The defaults are what the first preset (Kick, on Kick2) loads: the
        // middle, or Kick's velocity knob's value.  With -DBRC_ABSOLUTE_KNOBS
        // (the check tools) each slot is the absolute row it was before
        // offsets: a family knob narrower than its slot is spread over it.

        // Page 1 — common: performance
        // Program: the instrument, within the selected family (Tom has 32,
        // the most; beyond a family's last, its last)
        {0, 31, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"Program"}},
        // Pitch: semitones from the instrument's root note (no Pitch on Noise)
        {-24, 24, 0, 0, k_unit_param_type_semi, 0, 0, 0, {"Pitch"}},
        // File: which of the eight files Action saves into ("3 Kick2",
        // "Empty 3").  Action: "Saved" · "Save?" · "--": turned down to Saved,
        // it saves the family and every knob into File's file (user_files.h).
        // The presets after the families load the files.  (Before: Touch and
        // Velocity, then blank.)
        BRC_USER_FILE_PARAMS,

        // Page 2 — common: master
        {-10, 30, 0, 0, k_unit_param_type_none, 1, 0, 0, {"Tone"}},
        // Cutoff: master low-pass in 0.1 kHz steps, as on the family units
        // (the engine stores /10: slot x 10 - 1, knob_steps.h), 200 = open
        {1, 200, 50, 200, k_unit_param_type_strings, 0, 0, 0, {"Cutoff"}},
        // Resnc: master low-pass Q, stored /10 (displayed 710-4000)
        {71, 400, 0, 71, k_unit_param_type_strings, 0, 0, 0, {"Resnc"}},
        // Gain: master drive (loads with the instrument)
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 100, 0, 4, k_unit_param_type_none, 0, 0, 0, {"Gain"}},
#else
        {0, 200, 100, 100, k_unit_param_type_strings, 0, 0, 0, {"Gain"}},
#endif

        // Page 3 — dedicated: the strike
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 1000, 500, 360, k_unit_param_type_none, 1, 1, 0, {"MlltRes"}},
#else
        {0, 2000, 1000, 1000, k_unit_param_type_strings, 0, 0, 0, {"MlltRes"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 50, 0, 30, k_unit_param_type_strings, 0, 0, 0, {"MlltStif"}},
#else
        {0, 100, 50, 50, k_unit_param_type_strings, 0, 0, 0, {"MlltStif"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"VlMllRes"}},
#else
        {0, 400, 200, 200, k_unit_param_type_strings, 0, 0, 0, {"VlMllRes"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {-100, 100, 0, 40, k_unit_param_type_none, 0, 0, 0, {"VlMllStf"}},
#else
        {0, 400, 200, 200, k_unit_param_type_strings, 0, 0, 0, {"VlMllStf"}},
#endif

        // Page 4 — dedicated: the body and its length
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 200, 100, 100, k_unit_param_type_strings, 0, 0, 0, {"Partls"}},
#else
        {0, 400, 200, 200, k_unit_param_type_strings, 0, 0, 0, {"Partls"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 200, 100, 100, k_unit_param_type_strings, 0, 0, 0, {"Model"}},
#else
        {0, 400, 200, 200, k_unit_param_type_strings, 0, 0, 0, {"Model"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 200, 25, 200, k_unit_param_type_strings, 0, 0, 0, {"Dkay"}},
#else
        {0, 400, 200, 200, k_unit_param_type_strings, 0, 0, 0, {"Dkay"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 200, 100, 180, k_unit_param_type_strings, 0, 0, 0, {"Rel"}},
#else
        {0, 400, 200, 200, k_unit_param_type_strings, 0, 0, 0, {"Rel"}},
#endif

        // Page 5 — dedicated: the body
#ifdef BRC_ABSOLUTE_KNOBS
        {-10, 30, 0, 10, k_unit_param_type_none, 1, 1, 0, {"Mterl"}},
#else
        {0, 80, 40, 40, k_unit_param_type_strings, 0, 0, 0, {"Mterl"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {-98, 98, 0, 36, k_unit_param_type_none, 2, 0, 0, {"HitPos"}},
#else
        {0, 392, 196, 196, k_unit_param_type_strings, 0, 0, 0, {"HitPos"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {-100, 100, 0, 1, k_unit_param_type_none, 0, 0, 0, {"Inharm"}},
#else
        {0, 400, 200, 200, k_unit_param_type_strings, 0, 0, 0, {"Inharm"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 20, 0, 0, k_unit_param_type_none, 1, 0, 0, {"TubRad"}},
#else
        {0, 40, 20, 20, k_unit_param_type_strings, 0, 0, 0, {"TubRad"}},
#endif

        // Page 6 — dedicated: the noise burst
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 100, 50, 1, k_unit_param_type_percent, 0, 0, 0, {"NzMix"}},
#else
        {0, 200, 100, 100, k_unit_param_type_strings, 0, 0, 0, {"NzMix"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 1000, 300, 420, k_unit_param_type_strings, 0, 0, 0, {"NzRes"}},
#else
        {0, 2000, 1000, 1000, k_unit_param_type_strings, 0, 0, 0, {"NzRes"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {0, 200, 100, 0, k_unit_param_type_strings, 0, 0, 0, {"NzFltr"}},
#else
        {0, 400, 200, 200, k_unit_param_type_strings, 0, 0, 0, {"NzFltr"}},
#endif
#ifdef BRC_ABSOLUTE_KNOBS
        {1, 200, 120, 38, k_unit_param_type_strings, 0, 0, 0, {"NzFltFrq"}}
#else
        {0, 398, 199, 199, k_unit_param_type_strings, 0, 0, 0, {"NzFltFrq"}}
#endif
    }
};
