/**
 * @file header.c
 * @brief drumlogue SDK unit header — Brachetti Epico
 *
 * Copyright (c) 2020-2022 KORG Inc. All rights reserved.
 *
 */

#include "unit.h"

const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target = UNIT_TARGET_PLATFORM | k_unit_module_synth,
    .api = UNIT_API_VERSION,
    .dev_id = 0x46654465U,                                 // 'FeDe'
    .unit_id = 0x42724570U,                                // 'BrEp' (Brachetti Epico)
    .version = 0x00010000U,
    .name = "BrcEpico",
    // Zero on purpose: the Program parameter
    // is the preset control (stored with the pattern, automatable), and a
    // non-zero count would draw a second, competing preset UI.
    .num_presets = 0,
    .num_params = 24,
    .params = {

        // Format: min, max, center, default, type, frac_digits, frac_type, <reserved>, name
        // The defaults are preset 0's row (Taikos), Cutoff and NzFltFrq in
        // the panel's 0.1 kHz steps.

        // Page 1 — common: performance
        // Program: the preset (this family's presets only)
        {0, 4, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"Program"}},
        // Pitch: semitones from the preset's root note (sequencer path)
        {-24, 24, 0, 0, k_unit_param_type_semi, 0, 0, 0, {"Pitch"}},
        // Poly: voice cap 1-3, 2 by default (an Epico voice is a whole ensemble: the CPU stops it at 3)
        {1, 3, 1, 2, k_unit_param_type_strings, 0, 0, 0, {"Poly"}},
        // Velocity: velocity bias: -100 ghost .. 0 as played .. +100 wham
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Velocity"}},

        // Page 2 — common: master
        {-10, 30, 0, 0, k_unit_param_type_none, 1, 0, 0, {"Tone"}},
        // Cutoff: master low-pass in 0.1 kHz steps (the engine stores /10:
        // slot x 10 - 1, knob_steps.h), 200 = open
        {1, 200, 50, 200, k_unit_param_type_strings, 0, 0, 0, {"Cutoff"}},
        // Resnc: master low-pass Q, stored /10 (displayed 710-4000)
        {71, 400, 0, 71, k_unit_param_type_strings, 0, 0, 0, {"Resnc"}},
        // Gain: master drive
        {0, 100, 0, 5, k_unit_param_type_none, 0, 0, 0, {"Gain"}},

        // Page 3 — dedicated: the strike
        {0, 1000, 500, 300, k_unit_param_type_none, 1, 1, 0, {"MlltRes"}},
        // MlltStif: stored /100, displayed x100 (0-5000)
        {0, 50, 0, 30, k_unit_param_type_strings, 0, 0, 0, {"MlltStif"}},
        // VlMllRes (host-owned): velocity -> a faster noise attack
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"VlMllRes"}},
        // VlMllStf: velocity -> a stiffer, brighter stick
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"VlMllStf"}},

        // Page 4 — dedicated: the ensemble
        // Players (the family's own, in Partls' slot): how many drummers strike
        {1, 6, 1, 5, k_unit_param_type_none, 0, 0, 0, {"Players"}},
        // Spread (the family's own, in Model's slot): how far apart they land,
        // 0-120 ms, shown in ms
        {0, 100, 0, 30, k_unit_param_type_strings, 0, 0, 0, {"Spread"}},
        // Dkay: stored /10, displayed x10 (0-2000): every drum's ring and the sub's
        {0, 200, 25, 180, k_unit_param_type_strings, 0, 0, 0, {"Dkay"}},
        // Punch (the family's own, in Rel's slot): the transient shaper.  + the
        // attack passes and the body drops after it (up to −15 dB), − a softer,
        // rounder attack.  0 = off
        {-100, 100, 0, 0, k_unit_param_type_none, 0, 0, 0, {"Punch"}},

        // Page 5 — dedicated: the drums
        {-10, 30, 0, 0, k_unit_param_type_none, 1, 1, 0, {"Mterl"}},
        // HitPos: bipolar
        {-98, 98, 0, 30, k_unit_param_type_none, 2, 0, 0, {"HitPos"}},
        // Inharm: bipolar
        {-100, 100, 0, 1, k_unit_param_type_none, 0, 0, 0, {"Inharm"}},
        {0, 20, 0, 12, k_unit_param_type_none, 1, 0, 0, {"TubRad"}},

        // Page 6 — dedicated: the air and the sub
        {0, 100, 50, 18, k_unit_param_type_percent, 0, 0, 0, {"NzMix"}},
        // Detune (the family's own, in NzRes' slot): how far the drums are
        // tuned apart, 0-40 cents, shown in cents
        {0, 100, 0, 30, k_unit_param_type_strings, 0, 0, 0, {"Detune"}},
        // Sub (the family's own, in NzFltr's slot): the diving sub boom's level
        {0, 100, 0, 50, k_unit_param_type_percent, 0, 0, 0, {"Sub"}},
        // NzFltFrq: 0.1 kHz steps (the engine stores /10: slot x 10, knob_steps.h)
        {1, 200, 120, 14, k_unit_param_type_strings, 0, 0, 0, {"NzFltFrq"}}
    }
};
