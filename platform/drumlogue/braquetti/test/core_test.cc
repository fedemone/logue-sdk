// Braquetti sequencer core: host test.
//
//   ./run_tests.sh          host, address + undefined sanitizers (all three tests)
//   ARM=1 ./run_tests.sh    ARM build (the SDK's -march/-mfpu), qemu-arm
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include "../seq_core.h"
#include "../limits.h"

using namespace brq;

// A small catalog of its own, so this test needs no engines: Brachetti's
// first eight families as the family units first shipped them, with the
// same indices and first instruments as Brachetti (so limits.h's costs
// apply).  The real catalog is checked by catalog_test.cc.
static const char* const kKickNames[]   = {"Kick2", "808Sub", "Kick"};
static const char* const kTomNames[]    = {"Djambe", "Ac Tom", "DeepBs", "Conga", "Handpn", "Bongo", "RackTom"};
static const char* const kKernelNames[] = {"Timpni", "Taiko"};
static const char* const kSnareNames[]  = {"AcSnre", "MrchSnr", "BrshSnr", "RimShot"};
static const char* const kBarNames[]    = {"Marmba", "TblrBel", "Vibrph", "Wodblk", "Kalimba",
                                           "StelPan", "Claves", "GlsBwl", "SltDrm", "GlsBotl"};
static const char* const kPlateNames[]  = {"Cowbel", "Trngle", "BelTre", "Tick"};
static const char* const kCymbalNames[] = {"Cymbal", "Gong", "HHat-O", "Ride", "RidBel", "Splash"};
static const char* const kNoiseNames[]  = {"Clap", "Shaker", "HHat-C"};
struct TestFamily { const char* name; int count; const char* const* programs; };
static const TestFamily kTestFamilies[] = {
    {"Kick", 3, kKickNames},     {"Tom", 7, kTomNames},     {"Kernel", 2, kKernelNames},
    {"Snare", 4, kSnareNames},   {"Bar", 10, kBarNames},    {"Plate", 4, kPlateNames},
    {"Cymbal", 6, kCymbalNames}, {"Noise", 3, kNoiseNames},
};
struct TestCatalog {
    static constexpr int kFamilies = 8;
    static constexpr int kMaxPrograms = 10;
    static const char* family_name(int f) { return kTestFamilies[f].name; }
    static int programs(int f) { return kTestFamilies[f].count; }
    static const char* program_name(int f, int p) { return kTestFamilies[f].programs[p]; }
    static int default_family(int lane) { return lane == 0 ? 0 : 3; }
};
using Seq = Sequencer<TestCatalog>;

// A Policy for the test: refuses Bar's 3rd instrument (Vibrph) on any step,
// anything on step 9 of lane B, and a flam on Bar.
struct TestPolicy {
    template <class S>
    static bool allows(const S&, int lane, int step, int family, int code, int occ) {
        return !(family == 4 && code == 3) && !(lane == 1 && step == 8) && !(family == 4 && occ == O_FLAM);
    }
};
using PolicySeq = Sequencer<TestCatalog, TestPolicy>;
using LimitSeq = Sequencer<TestCatalog, CpuLimits>;

static int s_fail = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++s_fail; std::printf("FAIL %s:%d  ", __FILE__, __LINE__); \
    std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

// A sequencer driven as the panel drives it: knob turns 20 ms apart.
template <class S>
struct Panel {
    S& seq;
    uint64_t& t;
    int32_t v[kNumParams];
    Panel(S& s, uint64_t& clock) : seq(s), t(clock) {
        for (int i = 0; i < kNumParams; ++i) v[i] = is_relative(uint8_t(i)) ? kRelInit : 0;
    }
    void turn(uint8_t id, int clicks) {
        while (clicks) {
            const int c = clicks > 16 ? 16 : clicks < -16 ? -16 : clicks;
            t += 20000;
            v[id] += c;
            seq.set_param(id, v[id], t);
            clicks -= c;
        }
    }
    void set(uint8_t id, int32_t value) { t += 20000; v[id] = value; seq.set_param(id, value, t); }
    std::string text(uint8_t id) { return seq.param_text(id, v[id]); }
    std::string steps(int from, int to) {   // texts of steps from..to (1-based), space-separated
        std::string s;
        for (int i = from; i <= to; ++i) s += text(uint8_t(P_STEP1 + i - 1)) + (i < to ? " " : "");
        return s;
    }
};

static uint8_t step_id(int s) { return uint8_t(P_STEP1 + s - 1); }   // steps 1-16

// limits.h's rules, over the whole pattern, with the steps that sound
// together found by playing the gates of one whole cycle.
static bool rules_hold(LimitSeq& s) {
    for (int l = 0; l < kLanes; ++l)
        for (int st = 0; st < s.slots(l); ++st) {
            const int c = s.step(l, st);
            if (c && heavy(s.family(l), c) && is_ornament(s.occ(l, st))) return false;
        }
    const int cycle = s.slots(0) * s.slots(1) / gcd(s.slots(0), s.slots(1));
    for (int t = 0; t < cycle; ++t) {
        int sum = 0, hits = 0, heavies = 0;
        for (int l = 0; l < kLanes; ++l) {
            const int c = s.step(l, t % s.slots(l));
            if (!c) continue;
            ++hits;
            sum += cost(s.family(l), c);
            if (heavy(s.family(l), c)) ++heavies;
        }
        if ((hits > 1 && sum > budget()) || (heavies && hits > 1)) return false;
    }
    for (int l = 0; l < kLanes; ++l) {
        const int n = s.slots(l);
        int run = 0, longest = 0;
        for (int k = 0; k < 3 * n; ++k) {   // round the loop: runs across its end
            run = heavy(s.family(l), s.step(l, k % n)) ? run + 1 : 0;
            if (run > longest) longest = run;
        }
        if (longest > kHeavyRun) return false;
    }
    return true;
}

int main() {
    uint64_t clock = 1000000;

    // ── Defaults ────────────────────────────────────────────────────────────
    static Seq seq;   // a global's storage, as in the unit: zero-initialised, then init()
    seq.init();
    Panel<Seq> p(seq, clock);
    CHECK(p.text(P_VIEW) == "Lane A" && p.text(P_FAMILY) == "Kick" && p.text(P_SLOTS) == "16 steps" &&
          p.text(P_FILL) == "Off" && p.text(P_DECAY) == "Dcy 0" && p.text(P_TONE) == "Tone 0",
          "defaults: %s %s %s %s %s %s", p.text(P_VIEW).c_str(), p.text(P_FAMILY).c_str(), p.text(P_SLOTS).c_str(),
          p.text(P_FILL).c_str(), p.text(P_DECAY).c_str(), p.text(P_TONE).c_str());
    CHECK(p.text(P_STEP1) == "---" && seq.family(1) == 3, "empty steps; lane B Snare");
    for (int i = 0; i < kNumParams; ++i)
        CHECK(p.text(uint8_t(i)).size() <= 8, "P%02d text '%s' fits", i, p.text(uint8_t(i)).c_str());

    // ── Instruments: one per click, clamped at the family's ends ────────────
    p.turn(P_STEP1, +1);
    CHECK(p.text(P_STEP1) == "Kick2", "one click: %s", p.text(P_STEP1).c_str());
    p.turn(P_STEP1, +5);
    CHECK(p.text(P_STEP1) == "Kick", "clamped at the last: %s", p.text(P_STEP1).c_str());
    p.turn(P_STEP1, -5);
    CHECK(p.text(P_STEP1) == "---", "clamped at off: %s", p.text(P_STEP1).c_str());
    for (int s : {1, 5, 9, 13}) p.turn(step_id(s), +1);
    CHECK(p.steps(1, 5) == "Kick2 --- --- --- Kick2", "four on the floor: %s", p.steps(1, 5).c_str());

    // Turns counted from the unit's answer, or from the panel's own number; a jump resyncs.
    clock += 20000;
    const int32_t answer = seq.get_param(P_STEP1);
    CHECK(answer == p.v[P_STEP1] - kRelSwing || answer == p.v[P_STEP1] + kRelSwing, "answer %d away", kRelSwing);
    p.v[P_STEP1] = answer;
    p.turn(P_STEP1, +1);
    CHECK(p.text(P_STEP1) == "808Sub", "counted from the answer: %s", p.text(P_STEP1).c_str());
    seq.get_param(P_STEP1);
    p.turn(P_STEP1, -1);
    CHECK(p.text(P_STEP1) == "Kick2", "counted from its own number: %s", p.text(P_STEP1).c_str());
    p.set(P_STEP1, p.v[P_STEP1] + 300);
    CHECK(p.text(P_STEP1) == "Kick2", "resync: %s", p.text(P_STEP1).c_str());

    // ── The views ───────────────────────────────────────────────────────────
    p.set(P_VIEW, V_LANE_B);
    CHECK(p.text(P_VIEW) == "Lane B" && p.text(P_FAMILY) == "Snare" && p.text(P_STEP1) == "---", "lane B");
    p.turn(step_id(5), +1);                       // AcSnre on 5 and 13
    p.turn(step_id(13), +1);
    p.set(P_VIEW, V_VLANE_A);                     // lane A's levels
    CHECK(p.text(P_VIEW) == "Vlane A" && p.steps(1, 2) == "Vel 64 ---", "Vlane A: %s", p.steps(1, 2).c_str());
    p.turn(step_id(1), +4);
    CHECK(p.text(step_id(1)) == "Vel 127", "louder: %s", p.text(step_id(1)).c_str());
    p.turn(step_id(1), +5);
    CHECK(p.text(step_id(1)) == "Punch 3" && seq.step_level(0, 0) == kLevels - 1, "to the top: %s",
          p.text(step_id(1)).c_str());
    p.turn(step_id(2), +1);                       // an empty step has no level
    CHECK(seq.step_level(0, 1) == kLevelDefault && p.text(step_id(2)) == "---", "empty step untouched");
    p.turn(step_id(5), -3);                       // step 5 to Vel 16
    CHECK(p.text(step_id(5)) == "Vel 16", "softer: %s", p.text(step_id(5)).c_str());
    p.set(P_VIEW, V_OCC_A);                       // lane A's occurrences
    CHECK(p.text(P_VIEW) == "Occ A" && p.steps(1, 2) == "Always ---", "Occ A: %s", p.steps(1, 2).c_str());
    std::string all;
    for (int i = 0; i < kOccs; ++i) { all += p.text(step_id(9)) + ","; p.turn(step_id(9), +1); }
    CHECK(all == "Always,Flam,Ratch2,Ratch3,1 of 2,2 of 3,1 of 4,2 of 4,3 of 4,7 of 8,15 of 16,Fill2,Fill4,"
                 "Fill8,Fill16,FillON,", "the occurrences in order: %s", all.c_str());
    CHECK(p.text(step_id(9)) == "FillON", "clamped at the last: %s", p.text(step_id(9)).c_str());
    p.set(P_VIEW, V_LANE_A);
    CHECK(p.steps(1, 1) == "Kick2", "the views edit the same steps");

    // Tone/Lvl: Tone in the Lane and Occ views, the lane's level in the Vlane views.
    p.turn(P_TONE, +5);
    CHECK(p.text(P_TONE) == "Tone+0.5" && seq.tone(0) == 5, "tone: %s", p.text(P_TONE).c_str());
    p.set(P_VIEW, V_VLANE_A);
    CHECK(p.text(P_TONE) == "Lvl 80%", "level in Vlane: %s", p.text(P_TONE).c_str());
    p.turn(P_TONE, -30);
    CHECK(p.text(P_TONE) == "Lvl 50%" && seq.level(0) == 50 && seq.tone(0) == 5, "level 50%%, tone kept: %s",
          p.text(P_TONE).c_str());
    p.set(P_VIEW, V_OCC_A);
    CHECK(p.text(P_TONE) == "Tone+0.5", "tone in Occ: %s", p.text(P_TONE).c_str());
    p.turn(P_TONE, -40);
    CHECK(seq.tone(0) == kToneMin && p.text(P_TONE) == "Tone-1.0", "tone clamps: %s", p.text(P_TONE).c_str());
    p.turn(P_TONE, +10);
    p.turn(P_DECAY, +3);
    CHECK(p.text(P_DECAY) == "Dcy +3" && seq.decay(0) == 3, "decay: %s", p.text(P_DECAY).c_str());
    p.turn(P_DECAY, -16);
    p.turn(P_DECAY, -16);
    CHECK(seq.decay(0) == -kDecayMax, "decay clamps: %d", seq.decay(0));
    p.turn(P_DECAY, +kDecayMax);
    p.set(P_VIEW, V_LANE_B);
    CHECK(p.text(P_DECAY) == "Dcy 0" && p.text(P_TONE) == "Tone 0", "lane B's own: %s %s", p.text(P_DECAY).c_str(),
          p.text(P_TONE).c_str());

    // ── Slots ───────────────────────────────────────────────────────────────
    p.turn(P_SLOTS, -4);                          // lane B: 12 steps
    CHECK(p.text(P_SLOTS) == "12 steps" && p.steps(12, 14) == "--- X X", "12 slots: %s", p.steps(12, 14).c_str());
    p.turn(step_id(14), +1);
    CHECK(seq.step_cursor(1, 13) == 0, "an X step takes no turn");
    CHECK(seq.step(1, 12) == 1 && p.text(step_id(13)) == "X", "step 13 keeps AcSnre behind its X");
    p.turn(P_SLOTS, -16);
    CHECK(p.text(P_SLOTS) == "1 step", "at least one: %s", p.text(P_SLOTS).c_str());
    p.turn(P_SLOTS, +16);
    CHECK(p.text(P_SLOTS) == "16 steps" && p.text(step_id(13)) == "AcSnre", "back: %s", p.text(step_id(13)).c_str());
    p.turn(P_SLOTS, -4);

    // ── One family per lane; a family change keeps the steps ───────────────
    p.turn(P_FAMILY, -3);                         // Snare -> Kick, lane A's
    CHECK(p.text(P_FAMILY) == "!!!" && seq.family(1) == 3, "Kick in use: %s", p.text(P_FAMILY).c_str());
    p.set(P_VIEW, V_LANE_A);
    p.set(P_VIEW, V_LANE_B);                      // back on the family it plays
    CHECK(p.text(P_FAMILY) == "Snare", "Snare again: %s", p.text(P_FAMILY).c_str());
    p.turn(P_FAMILY, +3);                         // Snare -> Cymbal
    CHECK(p.text(P_FAMILY) == "Cymbal" && p.text(step_id(5)) == "Cymbal", "Cymbal keeps program 1: %s",
          p.text(step_id(5)).c_str());
    p.turn(P_FAMILY, -3);
    int distinct = 1;
    for (int i = 0; i < 200; ++i) {
        p.set(P_VIEW, uint8_t(i % 2));
        p.turn(P_FAMILY, (i * 7) % 11 - 5);
        if (seq.family(0) == seq.family(1)) distinct = 0;
    }
    CHECK(distinct, "random browsing never shares a family");
    p.set(P_VIEW, V_LANE_A);
    while (seq.family(0) != 0) p.turn(P_FAMILY, seq.family(0) > 0 ? -1 : 1);
    p.set(P_VIEW, V_LANE_B);
    while (seq.family(1) != 3) p.turn(P_FAMILY, seq.family(1) > 3 ? -1 : 1);

    // ── A program load edits nothing; a turn that starts it is undone ───────
    const int before_a1 = seq.step(0, 0), before_b5 = seq.step(1, 4);
    clock += 20000;
    seq.preset_loaded(clock);
    for (uint8_t i = 0; i < kNumParams; ++i) {
        clock += 100;
        seq.set_param(i, p.v[i] + (is_relative(i) ? 7 : 0), clock);
    }
    for (int i = 0; i < kNumParams; ++i) p.v[i] += is_relative(uint8_t(i)) ? 7 : 0;
    CHECK(seq.step(0, 0) == before_a1 && seq.step(1, 4) == before_b5 && seq.slots(1) == 12, "the load edited nothing");
    clock += 100000;
    seq.set_param(P_FAMILY, p.v[P_FAMILY] + 1, clock);       // lane B: Snare -> Bar...
    CHECK(seq.family(1) == 4, "...which applied");
    seq.set_param(P_STEP1, 999, clock + 100);
    seq.set_param(P_SLOTS, 999, clock + 200);
    CHECK(seq.family(1) == 3 && seq.step(1, 4) == before_b5, "undone when the burst showed");
    p.v[P_FAMILY] += 1; p.v[P_STEP1] = 999; p.v[P_SLOTS] = 999;

    // ── The clock: lane A 16 steps, lane B 12 (a polyrhythm) ───────────────
    // Lane A: Kick2 on 1 (Punch 3), 5 (Vel 16), 9 (FillON), 13.  Lane B: AcSnre on 5.
    Hit hits[kMaxHits];
    std::string seen;
    for (int g = 0; g < 48; ++g) {
        const int n = seq.gate_on(g % 16 == 0 ? 127 : 64, hits);
        for (int i = 0; i < n; ++i)
            if (hits[i].lane == 1) seen += std::to_string(g) + " ";
    }
    CHECK(seen == "4 16 28 40 ", "lane B's step 5 every 12 gates: %s", seen.c_str());
    seq.reset();
    int n = seq.gate_on(127, hits);
    CHECK(seq.position(0) == 0 && n == 1 && hits[0].velocity == 127 && hits[0].punch == 100 && hits[0].of == 1,
          "step 1: Kick2 at Punch 3 (%d hits, vel %d punch %d)", n, hits[0].velocity, hits[0].punch);
    for (int g = 1; g < 4; ++g) seq.gate_on(64, hits);
    n = seq.gate_on(64, hits);
    CHECK(n == 2 && hits[0].lane == 0 && hits[0].velocity == 16 && hits[1].lane == 1 && hits[1].velocity == 64,
          "step 5: the kick at Vel 16, the snare at Vel 64");
    for (int g = 5; g < 8; ++g) seq.gate_on(64, hits);
    CHECK(seq.gate_on(64, hits) == 0, "step 9: FillON, the Fill switch off");
    p.set(P_FILL, 1);
    CHECK(p.text(P_FILL) == "On" && seq.fill(), "Fill on");
    for (int g = 9; g < 24; ++g) seq.gate_on(g % 16 == 0 ? 127 : 64, hits);
    CHECK(seq.gate_on(64, hits) >= 1 && hits[0].lane == 0, "step 9 of bar 2: FillON plays");
    p.set(P_FILL, 0);

    // The accent re-aligns a bar that lost a gate.
    seq.reset();
    for (int g = 0; g < 15; ++g) seq.gate_on(g == 0 ? 127 : 64, hits);   // step 16 never came
    n = seq.gate_on(127, hits);
    CHECK(seq.position(0) == 0 && seq.gate_count() == 16 && n >= 1, "bar 2 starts on its accent: gate %u",
          unsigned(seq.gate_count()));

    // ── Occurrences, counted in the lane's passes ───────────────────────────
    // Lane A, 16 steps: step 1 only; each occurrence over 16 bars.
    {
        static Seq q;
        q.init();
        Panel<Seq> o(q, clock);
        o.turn(step_id(1), +1);
        o.set(P_VIEW, V_OCC_A);
        struct Case { int occ; const char* bars; };
        const Case cases[] = {
            {O_ALWAYS, "1111111111111111"}, {O_1OF2, "1010101010101010"}, {O_2OF3, "1101101101101101"},
            {O_1OF4, "1000100010001000"},   {O_2OF4, "1100110011001100"}, {O_3OF4, "1110111011101110"},
            {O_7OF8, "1111111011111110"},   {O_15OF16, "1111111111111110"}, {O_FILL2, "0101010101010101"},
            {O_FILL4, "0001000100010001"},  {O_FILL8, "0000000100000001"}, {O_FILL16, "0000000000000001"},
        };
        for (const Case& c : cases) {
            o.turn(step_id(1), c.occ - q.occ_cursor(0, 0));
            q.reset();
            std::string bars;
            for (int g = 0; g < 16 * 16; ++g) {
                const int k = q.gate_on(g % 16 == 0 ? 127 : 64, hits);
                if (g % 16 == 0) bars += k ? "1" : "0";
            }
            CHECK(bars == c.bars, "%s: %s (want %s)", kOccNames[c.occ], bars.c_str(), c.bars);
        }
        // Ratchets: the step's hits, a half or a third of the step apart.
        o.turn(step_id(1), O_RATCH3 - q.occ_cursor(0, 0));
        q.reset();
        n = q.gate_on(127, hits);
        CHECK(n == 3 && hits[0].sub == 0 && hits[1].sub == 1 && hits[2].sub == 2 && hits[2].of == 3 && !hits[1].grace,
              "Ratch3: three hits (%d)", n);
        o.turn(step_id(1), -1);
        q.reset();
        n = q.gate_on(127, hits);
        CHECK(n == 2 && hits[1].sub == 1 && hits[1].of == 2, "Ratch2: two hits (%d)", n);
        // Flam: the gate before sends the grace, at half the velocity; the step strikes plain.
        o.turn(step_id(1), O_FLAM - q.occ_cursor(0, 0));
        o.set(P_VIEW, V_VLANE_A);
        o.turn(step_id(1), +4);                   // Vel 127
        q.reset();
        n = q.gate_on(127, hits);
        CHECK(n == 1 && !hits[0].grace && hits[0].velocity == 127, "flam step: the main hit (%d)", n);
        for (int g = 1; g < 15; ++g) CHECK(q.gate_on(64, hits) == 0, "nothing on steps 2-15");
        n = q.gate_on(64, hits);                  // step 16 sends step 1's grace
        CHECK(n == 1 && hits[0].grace && hits[0].velocity == 63 && hits[0].program == 0,
              "step 16 sends the grace (%d, vel %d)", n, n ? hits[0].velocity : 0);
        // The start pause: two bars of silence, then step 1.
        q.set_pause(2);
        q.reset();
        int heard = -1;
        for (int g = 0; g < 48 && heard < 0; ++g)
            if (q.gate_on(g % 16 == 0 ? 127 : 64, hits) && !hits[0].grace) heard = g;
        CHECK(heard == 32, "after Pause 2, step 1 at gate 32 (%d)", heard);
        q.set_pause(9);
        CHECK(q.pause() == kPauseMax, "the pause clamps: %d", q.pause());
    }

    // ── A Policy refusing an instrument or an occurrence ────────────────────
    {
        static PolicySeq ps;
        ps.init();
        Panel<PolicySeq> o(ps, clock);
        o.set(P_VIEW, V_LANE_B);
        o.turn(P_FAMILY, +1);                     // lane B: Snare -> Bar
        o.turn(step_id(1), +3);                   // Vibrph: refused
        CHECK(o.text(step_id(1)) == "!!!" && ps.step(1, 0) == 0 && ps.blocked(1, 0), "refused: %s",
              o.text(step_id(1)).c_str());
        o.set(P_VIEW, V_VLANE_B);
        CHECK(o.text(step_id(1)) == "!!!", "refused in every view");
        o.set(P_VIEW, V_LANE_B);
        o.turn(step_id(1), -1);                   // TblrBel: allowed
        CHECK(o.text(step_id(1)) == "TblrBel", "the next click checked again: %s", o.text(step_id(1)).c_str());
        o.set(P_VIEW, V_OCC_B);
        o.turn(step_id(1), +1);                   // Flam on Bar: refused, plays plain
        CHECK(o.text(step_id(1)) == "!!!" && ps.occ(1, 0) == O_ALWAYS && ps.step(1, 0) == 2,
              "a refused occurrence plays plain: %s", o.text(step_id(1)).c_str());
        o.turn(step_id(1), +1);                   // Ratch2: allowed
        CHECK(o.text(step_id(1)) == "Ratch2" && ps.occ(1, 0) == O_RATCH2, "Ratch2: %s", o.text(step_id(1)).c_str());
        o.set(P_VIEW, V_LANE_B);
        o.turn(step_id(9), +1);                   // lane B step 9: refused whatever it is
        CHECK(o.text(step_id(9)) == "!!!", "lane B step 9: %s", o.text(step_id(9)).c_str());
    }

    // ── Braquetti's limits (limits.h) ───────────────────────────────────────
    {
        static LimitSeq ls;
        ls.init();
        Panel<LimitSeq> o(ls, clock);
        CHECK(heavy(2, 1) && !heavy(2, 2) && !heavy(6, 2), "heavy: the Timpani only");
        o.turn(P_FAMILY, +2);                     // lane A: Kick -> Kernel
        o.turn(step_id(1), +1);                   // a Timpani alone: plays
        CHECK(o.text(step_id(1)) == "Timpni", "a Timpani alone: %s", o.text(step_id(1)).c_str());
        o.set(P_VIEW, V_LANE_B);
        o.turn(step_id(1), +1);                   // a snare on its step
        CHECK(o.text(step_id(1)) == "!!!", "a snare with the Timpani: %s", o.text(step_id(1)).c_str());
        o.turn(step_id(2), +1);
        o.set(P_VIEW, V_LANE_A);
        o.turn(step_id(2), +1);                   // a Timpani where the snare plays
        CHECK(o.text(step_id(2)) == "!!!", "a Timpani with the snare: %s", o.text(step_id(2)).c_str());
        o.turn(step_id(2), +1);                   // the Taiko: not heavy
        CHECK(o.text(step_id(2)) == "Taiko", "a Taiko with the snare: %s", o.text(step_id(2)).c_str());
        for (int s = 9; s <= 12; ++s) o.turn(step_id(s), +1);
        o.turn(step_id(13), +1);
        CHECK(ls.step(0, 11) == 1 && o.text(step_id(13)) == "!!!", "four Timpani in a row, not five");
        o.turn(step_id(13), -1);
        // No flam or ratchet on the Timpani.
        o.set(P_VIEW, V_OCC_A);
        o.turn(step_id(1), +1);
        CHECK(o.text(step_id(1)) == "!!!" && ls.occ(0, 0) == O_ALWAYS, "no flam on the Timpani: %s",
              o.text(step_id(1)).c_str());
        o.turn(step_id(1), +1);
        CHECK(o.text(step_id(1)) == "!!!", "no ratchet either");
        o.turn(step_id(1), +2);                   // 1 of 2: fine
        CHECK(o.text(step_id(1)) == "1 of 2", "1 of 2 on the Timpani: %s", o.text(step_id(1)).c_str());
        o.set(P_VIEW, V_OCC_A);
        o.turn(step_id(2), +2);                   // the Taiko ratchets
        o.set(P_VIEW, V_LANE_A);
        o.turn(step_id(2), -1);                   // the Taiko -> a Timpani with a ratchet: refused
        CHECK(o.text(step_id(2)) == "!!!", "a ratchet step to a Timpani: %s", o.text(step_id(2)).c_str());
        o.turn(step_id(2), +1);
        // Slots move what sounds together: lane B at 12 steps, its step 6
        // meets lane A's steps 2, 6, 10, 14 (≡ 2 mod 4); A plays a Timpani on 10.
        o.set(P_VIEW, V_LANE_B);
        o.turn(P_SLOTS, -4);
        o.turn(step_id(6), +1);
        CHECK(o.text(step_id(6)) == "!!!", "lane B step 6 meets lane A's Timpani on 10: %s", o.text(step_id(6)).c_str());
        o.turn(step_id(6), -1);
        o.turn(step_id(7), +1);                   // step 7 meets 3, 7, 11, 15: A's Timpani on 11
        o.turn(step_id(8), +1);                   // 8 meets 4, 8, 12, 16: A's Timpani on 12
        o.turn(step_id(5), +1);                   // 5 meets 1, 5, 9, 13: Timpani on 1 and 9
        CHECK(o.steps(5, 8) == "!!! --- !!! !!!", "the Timpani's coincidences: %s", o.steps(5, 8).c_str());
        CHECK(rules_hold(ls), "the rules hold on the whole pattern");
        // The budget, at Limit 50 %: a Gong and a snare do not fit 900.
        o.set(P_VIEW, V_LANE_A);
        o.turn(P_FAMILY, +4);                     // Kernel -> Cymbal: step 1 Cymbal ...
        o.turn(step_id(3), +2);                   // a Gong on 3
        s_limit_pct.store(kLimitMin);
        ls.recheck_all();
        o.set(P_VIEW, V_LANE_B);
        o.turn(step_id(3), +1);                   // with a snare (lane B step 3 meets A's 3)
        CHECK((ls.step(1, 2) != 0) == (cost(6, 2) + cost(3, 1) <= budget()) && ls.step(1, 2) == 0,
              "Gong and AcSnre at 50%% (%d against %d)", cost(6, 2) + cost(3, 1), budget());
        s_limit_pct.store(kLimitMax);
        ls.recheck_all();
        CHECK(ls.step(1, 2) == 1, "at 100%%: fits (%d)", ls.step(1, 2));
        CHECK(rules_hold(ls), "the rules hold after the Limit's re-check");
        // Any edit keeps them: random turns of steps, views, families, Slots.
        uint32_t rnd = 12345;
        auto next = [&](int k) { rnd = rnd * 1103515245u + 12345u; return int((rnd >> 16) % uint32_t(k)); };
        int broken = 0;
        for (int i = 0; i < 600; ++i) {
            o.set(P_VIEW, uint8_t(next(kViews)));
            const int what = next(12);
            if (what == 0) o.turn(P_FAMILY, next(5) - 2);
            else if (what == 1) o.turn(P_SLOTS, next(7) - 3);
            else o.turn(step_id(1 + next(kSteps)), next(7) - 3);
            if (!rules_hold(ls)) ++broken;
        }
        CHECK(broken == 0, "600 random edits: the rules always hold (%d broken)", broken);
    }

    // ── The overview (BRQ_OVERVIEW builds) ──────────────────────────────────
    {
        static Seq q;
        q.init();
        Panel<Seq> o(q, clock);
        o.turn(step_id(1), +1);
        o.set(P_VIEW, V_LANE_B);
        o.turn(P_SLOTS, -14);                     // lane B: 2 steps
        const uint8_t* b = q.param_bitmap(P_OVERVIEW);
        // Pixel x of row y is bit x & 7 of byte y * 2 + x / 8.  Lane A (rows 0-2): step 1 filled
        // (0,0), step 2 a dot (5,1).  Lane B (rows 5-7, in view): steps 1 and 2 dashes on row 6
        // (x 0-2, 4-6); step 3, past its two Slots, blank (x 8-10).
        CHECK(b && (b[0] & 1) && (b[2] & 0x20) && (b[12] & 0x77) == 0x77 && !(b[10] & 0x77),
              "the overview draws both lanes");
        CHECK(!(b[11] & 0x07) && !(b[13] & 0x07) && !(b[15] & 0x07), "a step past Slots is blank");
        CHECK(q.param_bitmap(P_STEP1) == nullptr, "only the overview knobs draw");
    }

    // ── The queue ───────────────────────────────────────────────────────────
    {
        static HitQueue q;   // static, as in the unit: zero-initialised
        int pushed = 0;
        Hit h = {};
        while (q.push(h)) ++pushed;
        int popped = 0;
        while (q.pop(h)) ++popped;
        CHECK(pushed == 32 && popped == 32, "queue holds 32: %d %d", pushed, popped);
    }

    // ── Gates on one thread, knobs on another ───────────────────────────────
    {
        static Seq q;
        q.init();
        Panel<Seq> o(q, clock);
        std::atomic<bool> run{true};
        std::atomic<int> bad{0};
        std::thread gates([&] {
            Hit hh[kMaxHits];
            int g = 0;
            while (run.load()) {
                const int k = q.gate_on(g++ % 16 == 0 ? 127 : 64, hh);
                if (k > kMaxHits) ++bad;
                for (int i = 0; i < k; ++i)
                    if (hh[i].program >= TestCatalog::programs(hh[i].family) || hh[i].lane >= kLanes) ++bad;
            }
        });
        for (int i = 0; i < 3000; ++i) {
            o.set(P_VIEW, uint8_t(i % kViews));
            o.turn(step_id(1 + i % 16), (i % 3) - 1);
            if (i % 50 == 0) o.turn(P_FAMILY, (i % 100) ? 1 : -1);
            if (i % 70 == 0) o.turn(P_SLOTS, (i % 140) ? -3 : 3);
        }
        run = false;
        gates.join();
        CHECK(bad.load() == 0, "no hit out of its family while editing (%d)", bad.load());
    }

    if (s_fail) { std::printf("%d check(s) FAILED\n", s_fail); return 1; }
    std::printf("all checks passed\n");
    return 0;
}
