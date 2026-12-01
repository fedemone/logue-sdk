// Braquetti: the catalog read from Brachetti's family table, with Brachetti's
// engines compiled in (as the unit will have them).  Checks the families and
// instruments the lanes offer, that every name fits the panel, that the
// core drives the largest family (Tom, 32 instruments) to its end, and that
// limits.h has a cost for every instrument (and what README.md says of them).
#include <cstdio>
#include <cstring>
#include <string>

#include "../catalog.h"
#include "../limits.h"
#include "../seq_core.h"

using namespace brq;
using Cat = BrachettiCatalog;

static int s_fail = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++s_fail; std::printf("FAIL %s:%d  ", __FILE__, __LINE__); \
    std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static Sequencer<Cat> s_seq;
static uint64_t s_t = 1000000;
static int32_t s_panel[kNumParams];
static void turn(uint8_t id, int clicks) {
    s_t += 20000;
    s_panel[id] += clicks;
    s_seq.set_param(id, s_panel[id], s_t);
}
static std::string text(uint8_t id) { return s_seq.param_text(id, s_panel[id]); }

int main() {
    // The twelve families and their instrument counts (brachetti/README.md).
    static const char* const kNames[] = {"Kick", "Tom", "Kernel", "Snare", "Bar", "Plate", "Cymbal",
                                         "Noise", "World", "Lippa", "Pizzico", "Cordiera"};
    static const int kCounts[] = {3, 32, 2, 8, 19, 7, 6, 8, 9, 8, 5, 7};
    CHECK(Cat::kFamilies == 12, "families: %d", Cat::kFamilies);
    int total = 0, most = 0;
    for (int f = 0; f < Cat::kFamilies && f < 12; ++f) {
        CHECK(std::strcmp(Cat::family_name(f), kNames[f]) == 0, "family %d: %s", f, Cat::family_name(f));
        CHECK(Cat::programs(f) == kCounts[f], "%s: %d instruments", kNames[f], Cat::programs(f));
        CHECK(std::strlen(Cat::family_name(f)) <= 8, "%s fits the panel", Cat::family_name(f));
        total += Cat::programs(f);
        if (Cat::programs(f) > most) most = Cat::programs(f);
        for (int p = 0; p < Cat::programs(f); ++p) {
            const char* n = Cat::program_name(f, p);
            CHECK(n && n[0] && std::strlen(n) <= 8, "%s %d: '%s'", kNames[f], p, n ? n : "(null)");
        }
    }
    CHECK(total == 114, "instruments: %d", total);
    CHECK(most == Cat::kMaxPrograms, "kMaxPrograms is the largest family: %d", most);
    CHECK(std::strcmp(Cat::program_name(1, 0), "Djambe") == 0 && std::strcmp(Cat::program_name(1, 31), "UduBass") == 0 &&
          std::strcmp(Cat::program_name(11, 6), "Gopichd") == 0, "names come from the family units");

    // The core over the real catalog: lane A Kick, B Snare; lane A step 1
    // Kick2; lane B to Tom, step 1 through all 32 instruments.
    s_seq.init();
    for (int i = 0; i < kNumParams; ++i) s_panel[i] = is_relative(uint8_t(i)) ? kRelInit : 0;
    CHECK(text(P_FAMILY) == "Kick", "lane A: %s", text(P_FAMILY).c_str());
    turn(P_STEP1, +1);
    CHECK(text(P_STEP1) == "Kick2", "lane A step 1: %s", text(P_STEP1).c_str());
    s_panel[P_VIEW] = V_LANE_B;
    s_t += 20000;
    s_seq.set_param(P_VIEW, V_LANE_B, s_t);
    CHECK(text(P_FAMILY) == "Snare", "lane B: %s", text(P_FAMILY).c_str());
    turn(P_FAMILY, -2);
    CHECK(text(P_FAMILY) == "Tom", "lane B to Tom: %s", text(P_FAMILY).c_str());
    turn(P_STEP1, +16);
    turn(P_STEP1, +16);
    CHECK(text(P_STEP1) == "UduBass", "Tom's 32nd: %s", text(P_STEP1).c_str());
    turn(P_STEP1, +1);
    CHECK(text(P_STEP1) == "UduBass", "and no further: %s", text(P_STEP1).c_str());
    turn(P_FAMILY, +10);   // Tom -> Cordiera (7 instruments): position kept, on its last
    CHECK(text(P_FAMILY) == "Cordiera" && text(P_STEP1) == "Gopichd", "family change keeps the step: %s %s",
          text(P_FAMILY).c_str(), text(P_STEP1).c_str());
    Hit hits[kMaxHits];
    const int n = s_seq.gate_on(127, hits);
    CHECK(n == 2 && hits[0].lane == 0 && hits[0].family == 0 && hits[0].program == 0 &&
          hits[1].lane == 1 && hits[1].family == 11 && hits[1].program == 6, "step 1 strikes Kick2 and Gopichd");

    // limits.h: a cost for every instrument, measured (test/instrument_costs.sh).
    CHECK(kCostFamilies == Cat::kFamilies && kCostPrograms == Cat::kMaxPrograms, "the cost table's size");
    int missing = 0, extra = 0, heavies = 0;
    for (int f = 0; f < Cat::kFamilies && f < kCostFamilies; ++f)
        for (int p = 0; p < kCostPrograms; ++p) {
            if (p < Cat::programs(f) && kCost[f][p] == 0) ++missing;
            if (p >= Cat::programs(f) && kCost[f][p] != 0) ++extra;
            if (p < Cat::programs(f) && heavy(f, p + 1)) {
                ++heavies;
                CHECK(std::strcmp(Cat::program_name(f, p), "Timpni") == 0, "heavy: %s", Cat::program_name(f, p));
            }
        }
    CHECK(missing == 0 && extra == 0, "every instrument measured, nothing else (%d missing, %d extra)", missing, extra);
    CHECK(heavies == 1, "one heavy instrument, the Timpani: %d", heavies);
    // README.md, "When the panel shows !!!": with two lanes, any two
    // instruments of two families fit one step together but the Gong with Riq
    // or Pandeir (the Timpani plays alone, its own rule).  Every pair tried.
    std::string over;
    for (int f1 = 0; f1 < Cat::kFamilies; ++f1)
        for (int f2 = f1 + 1; f2 < Cat::kFamilies; ++f2)
            for (int p1 = 0; p1 < Cat::programs(f1); ++p1)
                for (int p2 = 0; p2 < Cat::programs(f2); ++p2) {
                    if (heavy(f1, p1 + 1) || heavy(f2, p2 + 1)) continue;
                    if (cost(f1, p1 + 1) + cost(f2, p2 + 1) > kCpuBudget)
                        over += std::string(Cat::program_name(f1, p1)) + "+" + Cat::program_name(f2, p2) + " ";
                }
    CHECK(over == "Gong+Riq Gong+Pandeir ", "the pairs over the budget: %s", over.c_str());

    if (s_fail) { std::printf("%d check(s) FAILED\n", s_fail); return 1; }
    std::printf("catalog: all checks passed (%d families, %d instruments)\n", Cat::kFamilies, total);
    return 0;
}
