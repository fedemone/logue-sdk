/**
 * @file header.c
 * @brief drumlogue SDK unit header for NeonLabirinto reverb
 */

#include "unit.h"

// Struct layout: min, max, center, init, type, frac, frac_mode, reserved, name

/*
 * Build stamp: which optimisation level and compiler built this unit, so a
 * shipped .drmlgunit can be checked without its build log:
 *
 *     strings neon_labirinto_reverb.drmlgunit | grep "build:"
 *
 * config.mk sets OPTIM = -O3.  Objects now depend on config.mk (see the
 * object rules in the Makefile), but a tree built before that relinks its
 * old size-optimised objects unless it is cleaned once.  GCC defines
 * __OPTIMIZE_SIZE__ only at -Os, and this file is compiled with the same
 * flags as the rest of the unit; `used` keeps the string through LTO and
 * strip.
 */
#if defined(__OPTIMIZE_SIZE__)
#define UNIT_BUILD_OPT "-Os (size: rebuild clean for -O3)"
#elif defined(__OPTIMIZE__)
#define UNIT_BUILD_OPT "-O2/-O3 (speed)"
#else
#define UNIT_BUILD_OPT "-O0 (debug)"
#endif
__attribute__((used)) static const char unit_build_stamp[] =
    "build: " UNIT_BUILD_OPT ", gcc " __VERSION__;

const __unit_header unit_header_t unit_header = {
    .header_size = sizeof(unit_header_t),
    .target      = UNIT_TARGET_PLATFORM | k_unit_module_revfx,
    .api         = UNIT_API_VERSION,
    .dev_id      = 0x46654465U,   // 'FeDe' - https://github.com/fedemone/logue-sdk
    .unit_id     = 0x00010000U,
    .version     = 0x00010300U,   // v1.3.0 - adds the cinema preset and PILL=5 (hall)
    .name        = "NeonLabirinto",
    .num_presets = 0,
    .num_params  = 13,
    .params = {
        // Page 1: Main reverb controls
        // ID 0: Preset name
        { 0, 5, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"Preset"} },
        // ID 1: TIME mid RT60 x0.1 s  (1=0.1s .. 100=10.0s)
        { 1, 100, 20, 50, k_unit_param_type_none, 0, 0, 0, {"TIME"} },
        // ID 2: LOW  low-freq RT60 x0.1 s
        { 1, 100, 20, 50, k_unit_param_type_none, 0, 0, 0, {"LOW"} },
        // ID 3: HIGH high-freq RT60 x0.1 s
        { 1, 100, 50, 70, k_unit_param_type_none, 0, 0, 0, {"HIGH"} },

        // Page 2: Advanced controls
        // ID 4: DAMP damping crossover  20..1000 (unit.cc multiplies by 10 → 200..10000 Hz)
        { 20, 1000, 250, 250, k_unit_param_type_none, 0, 0, 0, {"DAMP"} },
        // ID 5: WIDE stereo width  0%-200%
        { 0, 200, 100, 100, k_unit_param_type_percent, 0, 0, 0, {"WIDE"} },
        // ID 6: DFSN diffusion/complexity  0%-100%
        { 0, 100, 50, 100, k_unit_param_type_percent, 0, 0, 0, {"DFSN"} },
        // ID 7: PILL routing mode  0=sparse(2ch), 1=ping-pong(bank swap), 2=stone(6ch), 3=full(8ch), 4=shimmer(8ch+),
        //                          5=hall(8ch + early reflections and input diffusion: the cinema preset)
        { 0, 5, 3, 3, k_unit_param_type_none, 0, 0, 0, {"PILL"} },

        // Page 3:
        // ID 8: SHMR shimmer frequency for microtonal low pitch shimmer (PILL=4)
        { 0, 100, 50, 35, k_unit_param_type_strings, 0, 0, 0, {"SHMR"} },
        // ID 9: PDLY  pre-delay time 0..200 ms
        { 0, 200, 0, 0, k_unit_param_type_none, 0, 0, 0, {"PDLY"} },
        // ID 10: VIBR  LFO speed for random modulation (0.1-3.0 Hz, stored as 1-30)
        { 1, 30, 10, 10, k_unit_param_type_none, 0, 0, 0, {"VIBR"} },
        // ID 11: BNCE  ping-pong bounce time in ms (PILL=1, ignored when SYNC is on)
        { 60, 500, 180, 180, k_unit_param_type_msec, 0, 0, 0, {"BNCE"} },

        // Page 4:
        // ID 12: SYNC  lock the bounce to the host tempo
        //              0=off, 1=1/16, 2=1/8T, 3=1/8, 4=1/8., 5=1/4
        { 0, 5, 0, 0, k_unit_param_type_strings, 0, 0, 0, {"SYNC"} },

        // Rest of page 4, and pages 5-6: blank padding
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
        { 0, 0, 0, 0, k_unit_param_type_none, 0, 0, 0, {""} },
    }
};
