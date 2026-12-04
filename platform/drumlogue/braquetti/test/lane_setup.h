// lane_setup.h — set Braquetti's two lanes up through its knobs, as the panel
// would: for cpu_bench.cpp and soak.cc.
//
//   setup_lanes(famA, specA, famB, specB)   0, or 3 if both lanes want one family
//
// A spec is one instrument (its program) on all 16 steps, or 16
// comma-separated step tokens `code`, `code:occ` or `code:occ:level` (code
// 0 = off, n = the family's instrument n-1; occ and level as seq_core.h
// numbers them: occ 1 Flam, 2 Ratch2, 3 Ratch3 …, level 0-10, 3 = Vel 64).
// A family of -1 leaves the lane empty.  Knobs are set 6 ms apart: three in
// a row closer than 5 ms would be a program load.
#pragma once
#include <cstdlib>
#include <cstring>
#include <time.h>
#include "unit.h"

namespace lane_setup {

enum { P_STEP1 = 0, P_VIEW = 16, P_FAMILY = 17 };
static int32_t s_panel[24];

static void knob(uint8_t id, int32_t v) {
    timespec ts = {0, 6 * 1000 * 1000};
    nanosleep(&ts, nullptr);
    s_panel[id] = v;
    unit_set_param_value(id, v);
}
static void turn(uint8_t id, int clicks) {
    while (clicks) {
        const int c = clicks > 16 ? 16 : clicks < -16 ? -16 : clicks;
        knob(id, s_panel[id] + c);
        clicks -= c;
    }
}

static int setup_lanes(const char* fam_a, const char* spec_a, const char* fam_b, const char* spec_b) {
    for (int i = 0; i < 24; ++i) s_panel[i] = unit_header.params[i].init;
    const char* spec[2] = {spec_a, spec_b};
    // The families first.  A lane cannot take the family the other plays
    // (seq_core.h): a swap goes through a family neither wants.
    int family[2] = {0, 3};                            // catalog.h's defaults
    const int want[2] = {std::atoi(fam_a), std::atoi(fam_b)};
    if (want[0] >= 0 && want[0] == want[1]) return 3;
    auto move = [&](int lane, int f) {
        knob(P_VIEW, lane);                            // Lane A, Lane B
        turn(P_FAMILY, f - family[lane]);
        family[lane] = f;
    };
    for (int pass = 0; pass < 3; ++pass)
        for (int lane = 0; lane < 2; ++lane) {
            if (want[lane] < 0 || family[lane] == want[lane]) continue;
            const int other = 1 - lane;
            if (family[other] == want[lane]) {         // the other holds it: step it aside
                int spare = 0;
                while (spare == want[0] || spare == want[1] || spare == family[lane]) ++spare;
                move(other, spare);
            }
            move(lane, want[lane]);
        }
    for (int lane = 0; lane < 2; ++lane) {
        if (want[lane] < 0) continue;
        if (family[lane] != want[lane]) return 3;
        int code[16], occ[16], level[16];
        const char* s = spec[lane];
        const bool pattern = std::strchr(s, ',') != nullptr;
        for (int i = 0; i < 16; ++i) {
            code[i] = pattern ? 0 : std::atoi(s) + 1;
            occ[i] = 0;
            level[i] = 3;
        }
        for (int i = 0; pattern && i < 16 && *s; ++i) {   // code[:occ[:level]]
            code[i] = std::atoi(s);
            const char* end = std::strchr(s, ',');
            const char* c1 = std::strchr(s, ':');
            if (c1 && (!end || c1 < end)) {
                occ[i] = std::atoi(c1 + 1);
                const char* c2 = std::strchr(c1 + 1, ':');
                if (c2 && (!end || c2 < end)) level[i] = std::atoi(c2 + 1);
            }
            if (!end) break;
            s = end + 1;
        }
        knob(P_VIEW, lane);                            // Lane: the instruments
        for (int i = 0; i < 16; ++i) if (code[i]) turn(uint8_t(P_STEP1 + i), code[i]);
        knob(P_VIEW, 4 + lane);                        // Occ: the occurrences
        for (int i = 0; i < 16; ++i) if (code[i] && occ[i]) turn(uint8_t(P_STEP1 + i), occ[i]);
        knob(P_VIEW, 2 + lane);                        // Vlane: the levels
        for (int i = 0; i < 16; ++i) if (code[i] && level[i] != 3) turn(uint8_t(P_STEP1 + i), level[i] - 3);
    }
    knob(P_VIEW, 0);
    return 0;
}

}  // namespace lane_setup
