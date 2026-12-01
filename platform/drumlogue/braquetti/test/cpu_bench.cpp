// cpu_bench.cpp — Braquetti's render cost through its drumlogue callbacks, for
// cpu_cycles.sh, cpu_blocks.sh and instrument_costs.sh (the method of
// tools/brachetti_equiv/unit_cycles.sh, with gates instead of notes).
//
//   cpu_bench <render|setup> <famA> <progA> <famB> <progB> <gap> <frames> [settle]
//   cpu_bench names          every family's instruments: "<family> <program> <name>" per line
//
// A <prog> is one instrument on all 16 steps, or 16 comma-separated step
// tokens: `code`, `code:occ` or `code:occ:level` (code 0 = off, n = the
// family's instrument n-1; occ and level as seq_core.h numbers them: occ 1
// Flam, 2 Ratch2, 3 Ratch3 …, level 0-10, 3 = Vel 64).  Sets each lane to its
// family and steps (knob turns, as the panel sends them), plays 4 gates
// <gap> frames apart to settle, then — in render mode only — <frames> more
// frames with a gate every <gap> frames: the part measured (<settle> gates
// instead of 4: 0 measures from step 1, where a pattern may be heaviest)
// (setup mode stops before it, so the two runs' difference is that playing).
// A family of -1 leaves the lane empty; the two lanes cannot play one family
// (exit code 3 if asked to).  A step the unit refuses ("!!!", limits.h) plays
// nothing, as on the drumlogue.
//
// <gap> 0: one strike instead — after a reset, a single gate at the start of
// the measured part, then <frames> frames: the cost of one voice of each
// lane's instrument as it sounds and decays.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <time.h>
#include "unit.h"
#include "../catalog.h"   // the names (this file's own copy of the engines stays idle)
#include "lane_setup.h"

static uint8_t nb() { return 0; }
static uint8_t ns(uint8_t) { return 0; }
static const sample_wrapper_t* sm(uint8_t, uint8_t) { return nullptr; }

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "names") == 0) {
        for (int f = 0; f < brq::BrachettiCatalog::kFamilies; ++f)
            for (int p = 0; p < brq::BrachettiCatalog::programs(f); ++p)
                std::printf("%s %d %s\n", brq::BrachettiCatalog::family_name(f), p,
                            brq::BrachettiCatalog::program_name(f, p));
        return 0;
    }
    if (argc < 8) return 1;
    const bool rend = std::strcmp(argv[1], "render") == 0;
    const int gap = std::atoi(argv[6]), frames = std::atoi(argv[7]);
    const int settle = (argc > 8) ? std::atoi(argv[8]) : 4;
    unit_runtime_desc_t d = {}; d.target = unit_header.target; d.api = unit_header.api; d.samplerate = 48000;
    d.frames_per_buffer = 64; d.output_channels = 2; d.get_num_sample_banks = nb;
    d.get_num_samples_for_bank = ns; d.get_sample = sm;
    if (unit_init(&d)) return 2;
    if (const int err = lane_setup::setup_lanes(argv[2], argv[3], argv[4], argv[5])) return err;

    float buf[128];
    int until_gate = 0, step = 0;
    auto play = [&](int n) {
        for (int f = 0; f < n; f += 64) {
            if (until_gate <= 0) {
                unit_gate_on(step++ % 16 == 0 ? 127 : 64);
                until_gate += gap;
            }
            unit_render(nullptr, buf, 64);
            until_gate -= 64;
            if (until_gate <= gap / 2 && until_gate + 64 > gap / 2) unit_gate_off();
        }
    };
    if (gap <= 0) {
        unit_reset();
        unit_render(nullptr, buf, 64);   // the reset itself, outside the measure
        if (rend) {
            unit_gate_on(64);
            for (int f = 0; f < frames; f += 64) unit_render(nullptr, buf, 64);
        }
        return 0;
    }
    unit_reset();
    play(settle * gap);
    if (rend) play(frames);
    return 0;
}
