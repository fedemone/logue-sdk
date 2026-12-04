// Braquetti, the whole unit through its drumlogue callbacks.
//
// This file includes catalog.h too, which gives it a second, independent set
// of Brachetti's family engines (they are file-scope statics): the
// reference.  A lane must play an instrument exactly as that engine plays it
// when struck by a gate, scaled by the lane's level.
#include <atomic>
#include <initializer_list>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>

#include "unit.h"
#include "../catalog.h"
#include "../limits.h"   // kCpuBudget (the unit has its own Limit)
#include "../seq_core.h"
#include "../test_patterns.h"

#ifndef BRQ_DIR
#define BRQ_DIR ".."                     // the braquetti folder (run_tests.sh passes it)
#endif

int braquetti_test_live_voices();   // unit.cc, BRAQUETTI_HOST_TEST
int braquetti_test_load();
int braquetti_test_budget();
int braquetti_test_bad_renders();
int braquetti_test_knob(int family, const char* which);
int32_t braquetti_test_engine_knob(int family, int knob);
int braquetti_test_strikes(uint32_t* frame, brq::Hit* hit, int max);
uint32_t braquetti_test_frames();
uint32_t braquetti_test_step_frames();
void braquetti_test_read_patterns(const char* dir);

using namespace brq;

static int s_fail = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++s_fail; std::printf("FAIL %s:%d  ", __FILE__, __LINE__); \
    std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static unit_runtime_desc_t s_desc;
static int32_t s_panel[kNumParams];

static void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// A knob turn as the panel makes it: its own number plus clicks.  Knobs are
// turned 10 ms apart, so no three of them make a burst (seq_core.h).
static void turn(uint8_t id, int clicks) {
    sleep_ms(10);
    while (clicks) {
        const int c = clicks > 16 ? 16 : clicks < -16 ? -16 : clicks;
        s_panel[id] += c;
        unit_set_param_value(id, s_panel[id]);
        clicks -= c;
        if (clicks) sleep_ms(10);
    }
}
static void set_abs(uint8_t id, int32_t v) {
    sleep_ms(10);
    s_panel[id] = v;
    unit_set_param_value(id, v);
}
static std::string text(uint8_t id) {
    const char* s = unit_get_param_str_value(id, s_panel[id]);
    return s ? s : "(null)";
}

static std::vector<float> render(int blocks) {
    std::vector<float> v(size_t(blocks) * 128);
    for (int b = 0; b < blocks; ++b) unit_render(nullptr, v.data() + size_t(b) * 128, 64);
    return v;
}

// The reference: one family engine of this file's own pool, struck as
// Brachetti's gate strikes it, with the same history as the unit's engine:
// initialised once, reset before each strike (as unit_reset does).  A reset
// does not rewind an engine's voice rotation or a voice's noise, so only an
// engine with the same history renders the same samples.
static bool s_ref_ready[brachetti::kNumFamilies];
// knobs: family knobs set after the Program, {knob, value} in order, as the
// unit sets the level's Decay and Punch.
struct KnobSet { int knob; int32_t value; };
static std::vector<float> reference(int family, int program, uint8_t velocity, int blocks,
                                    std::initializer_list<KnobSet> knobs = {}) {
    const brachetti::Family& f = brachetti::kFamilies[family];
    if (!s_ref_ready[family]) {
        f.set_header(f.engine, f.hdr);
        f.init(f.engine, &s_desc);
        const uint8_t poly = f.slot[brc::CommonLayout::k_paramPoly];   // one voice per lane, as the unit
        if (poly != brachetti::kNone) f.set(f.engine, poly, 1);
        s_ref_ready[family] = true;
    }
    f.reset(f.engine);
    f.set(f.engine, f.slot[brc::CommonLayout::k_paramProgram], program);
    for (const KnobSet& k : knobs) f.set(f.engine, uint8_t(k.knob), k.value);
    f.gate_on(f.engine, velocity);
    std::vector<float> v(size_t(blocks) * 128);
    for (int b = 0; b < blocks; ++b) f.render(f.engine, v.data() + size_t(b) * 128, 64);
    return v;
}

// out must be gain x ref wherever that is below the limiter's knee, and
// within +-1 everywhere.  On the host: sample for sample.  Built for ARM with
// -ffast-math (BRQ_TOLERANCE_DB), two source files may round a float
// differently, so the render's difference must stay that far below its
// signal, as tools/brachetti_equiv/arm_brachetti_check.sh judges Brachetti.
static void check_scaled(const std::vector<float>& out, const std::vector<float>& ref, float gain,
                         const char* what) {
    int diff = 0, compared = 0;
    float peak = 0.0f;
    double err2 = 0.0, sig2 = 0.0;
    for (size_t k = 0; k < out.size(); ++k) {
        const float want = gain * ref[k];
        if (std::fabs(ref[k]) > peak) peak = std::fabs(ref[k]);
        if (!(std::fabs(out[k]) <= 1.0f)) ++diff;
        if (std::fabs(want) > 0.9f) continue;
        ++compared;
        err2 += double(out[k] - want) * double(out[k] - want);
        sig2 += double(want) * double(want);
#ifndef BRQ_TOLERANCE_DB
        if (out[k] != want) ++diff;
#endif
    }
    CHECK(peak > 0.05f, "%s: the reference sounds (peak %.3f)", what, peak);
#ifdef BRQ_TOLERANCE_DB
    const double db = err2 > 0.0 ? 10.0 * std::log10(err2 / sig2) : -400.0;
    CHECK(diff == 0 && db <= BRQ_TOLERANCE_DB, "%s: difference %.1f dB below the signal (limit %d), %d out of range",
          what, -db, -(BRQ_TOLERANCE_DB), diff);
#else
    (void)err2; (void)sig2;
    CHECK(diff == 0, "%s: %d of %d samples differ from %.2f x the engine", what, diff, compared, gain);
#endif
    if (diff && std::getenv("BRQ_DEBUG"))
        for (size_t k = 0, shown = 0; k < out.size() && shown < 6; ++k)
            if (std::fabs(gain * ref[k]) <= 0.9f && out[k] != gain * ref[k]) {
                std::printf("  sample %zu (frame %zu): out %.6f, %.2f x ref %.6f, ratio out/ref %.4f\n", k, k / 2,
                            out[k], gain, gain * ref[k], ref[k] != 0.0f ? out[k] / ref[k] : 0.0f);
                ++shown;
            }
}

static bool silent(const std::vector<float>& v) {
    for (float x : v) if (x != 0.0f) return false;
    return true;
}

// The strikes since the last call.
struct Strike { uint32_t frame; Hit hit; };
static std::vector<Strike> strikes() {
    uint32_t f[256];
    Hit h[256];
    const int n = braquetti_test_strikes(f, h, 256);
    std::vector<Strike> v;
    for (int i = 0; i < n; ++i) v.push_back({f[i], h[i]});
    return v;
}

static void view(int v) { set_abs(P_VIEW, v); }

// The lanes as the panel shows them: every view's family, Slots and steps.
static std::string panel_pattern() {
    std::string s;
    for (int v = 0; v < kViews; ++v) {
        view(v);
        s += text(P_VIEW) + " " + text(P_FAMILY) + " " + text(P_SLOTS) + " " + text(P_DECAY) + " " + text(P_TONE) + ":";
        for (int i = 0; i < kSteps; ++i) s += " " + text(uint8_t(P_STEP1 + i));
        s += "\n";
    }
    s += "Fill " + text(P_FILL) + "\n";
    view(V_LANE_A);
    return s;
}
static std::string steps_text(int from, int to) {   // the view's steps from..to (1-based)
    std::string s;
    for (int i = from; i <= to; ++i) s += text(uint8_t(P_STEP1 + i - 1)) + (i < to ? " " : "");
    return s;
}
static void load_preset(int idx) {
    unit_load_preset(uint8_t(idx));
    sleep_ms(60);                        // past the preset load's knob guard
}
static std::string slurp(const std::string& path) {
    std::string t;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        char b[4096];
        size_t n;
        while ((n = std::fread(b, 1, sizeof(b), f)) > 0) t.append(b, n);
        std::fclose(f);
    }
    return t;
}
static void spit(const std::string& path, const std::string& text) {
    if (FILE* f = std::fopen(path.c_str(), "wb")) {
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
    }
}
static std::string replaced(std::string t, const std::string& what, const std::string& with) {
    const size_t at = t.find(what);
    if (at != std::string::npos) t.replace(at, what.size(), with);
    return t;
}

int main() {
    std::memset(&s_desc, 0, sizeof(s_desc));
    s_desc.target = unit_header.target;
    s_desc.api = UNIT_API_VERSION;
    s_desc.samplerate = 48000;
    s_desc.frames_per_buffer = 64;
    s_desc.input_channels = 2;
    s_desc.output_channels = 2;
    unit_set_tempo(120u << 16);          // the tempo's 16th, 6000 frames, is the step until gates tell
    CHECK(unit_init(&s_desc) == k_unit_err_none, "unit_init");
    for (int i = 0; i < kNumParams; ++i) s_panel[i] = unit_header.params[i].init;

    // ── The panel ───────────────────────────────────────────────────────────
    CHECK(std::strcmp(unit_header.name, "Braquetti") == 0 && unit_header.num_presets == 17, "name, presets");
    for (int i = 0; i < 5; ++i)
        CHECK(unit_get_preset_name(uint8_t(i)) && unit_get_preset_name(uint8_t(i)) == "Pause " + std::to_string(i),
              "preset %d: %s", i, unit_get_preset_name(uint8_t(i)));
    CHECK(text(P_VIEW) == "Lane A" && text(P_FAMILY) == "Kick" && text(P_SLOTS) == "16 steps" &&
          text(P_FILL) == "Off" && text(P_DECAY) == "Dcy 0" && text(P_TONE) == "Tone 0" &&
          text(P_UNIT2) == "100%" && text(P_STEP1) == "---",
          "defaults: %s %s %s %s %s %s %s %s", text(P_VIEW).c_str(), text(P_FAMILY).c_str(), text(P_SLOTS).c_str(),
          text(P_FILL).c_str(), text(P_DECAY).c_str(), text(P_TONE).c_str(), text(P_UNIT2).c_str(),
          text(P_STEP1).c_str());
    for (int i = 0; i < kNumParams; ++i) {
        const unit_param_t& p = unit_header.params[i];
        CHECK(p.init >= p.min && p.init <= p.max && p.min >= 0, "P%02d default inside its range, from 0", i);
        CHECK(p.type == k_unit_param_type_strings, "P%02d is text (the overview is hidden)", i);
        CHECK(text(uint8_t(i)).size() <= 8, "P%02d '%s' fits the panel", i, text(uint8_t(i)).c_str());
    }
    for (int k = 0; k < kOverviewKnobs; ++k)
        CHECK(unit_get_param_bmp_value(uint8_t(P_OVERVIEW + k), 0) != nullptr, "the overview's code stays (%d)", k);

    // ── Empty lanes: a gate plays nothing ───────────────────────────────────
    unit_gate_on(64);
    CHECK(silent(render(20)), "empty lanes are silent");

    // ── One step: exactly the engine, at the lane's level ───────────────────
    turn(P_STEP1, +1);                   // lane A step 1: Kick2 at Vel 64
    CHECK(text(P_STEP1) == "Kick2", "step 1: %s", text(P_STEP1).c_str());
    unit_reset();
    unit_gate_on(127);                   // the bar's accent: still Vel 64
    check_scaled(render(60), reference(0, 0, 64, 60), 0.8f, "Kick2 at Vel 64, 80%");

    // Its level: the velocity, and the Kick's Punch and Decay for that hit
    // (seq_core.h, kLevelPunch and kLevelDecay): Vel 127, then Punch 3, then
    // Vel 16, each exactly the engine with those knobs.
    view(V_VLANE_A);
    CHECK(text(P_STEP1) == "Vel 64" && text(P_TONE) == "Lvl 80%", "Vlane A: %s %s", text(P_STEP1).c_str(),
          text(P_TONE).c_str());
    const int punch = braquetti_test_knob(0, "punch"), dkay = braquetti_test_knob(0, "decay");
    const int32_t shipped_punch = braquetti_test_engine_knob(0, punch);
    const int32_t shipped_dkay = braquetti_test_engine_knob(0, dkay);
    const unit_param_t& dp = brachetti::kFamilies[0].hdr->params[dkay];
    CHECK(kLevelPunch[7] > 0 && kLevelDecay[7] > 0 && kLevelPunch[3] == 0 && kLevelDecay[3] == 0 &&
          kLevelDecay[0] < 0, "Vel 127 adds Punch and Decay, Vel 64 neither, Vel 16 less Decay");
    turn(P_STEP1, +4);
    CHECK(text(P_STEP1) == "Vel 127", "step 1: %s", text(P_STEP1).c_str());
    unit_reset();
    unit_gate_on(64);
    {
        const KnobSet k0 = {dkay, clampi(shipped_dkay + kLevelDecay[7] * (dp.max - dp.min) / (2 * kDecayMax),
                                         dp.min, dp.max)};
        const KnobSet k1 = {punch, clampi(shipped_punch + kLevelPunch[7], -100, 100)};
        check_scaled(render(60), reference(0, 0, 127, 60, {k0, k1}), 0.8f, "Kick2 at Vel 127");
        CHECK(braquetti_test_live_voices() == 1 && braquetti_test_load() == cost(0, 1) + kPunchCost,
              "its voice counts its Punch: load %d, %d voices", braquetti_test_load(), braquetti_test_live_voices());
    }
    turn(P_STEP1, +3);
    CHECK(text(P_STEP1) == "Punch 3", "step 1: %s", text(P_STEP1).c_str());
    unit_reset();
    unit_gate_on(64);
    {
        const KnobSet k0 = {dkay, clampi(shipped_dkay + kLevelDecay[10] * (dp.max - dp.min) / (2 * kDecayMax),
                                         dp.min, dp.max)};
        const KnobSet k1 = {punch, clampi(shipped_punch + 100, -100, 100)};
        check_scaled(render(60), reference(0, 0, 127, 60, {k0, k1}), 0.8f, "Kick2 at Punch 3");
    }
    turn(P_STEP1, -10);
    CHECK(text(P_STEP1) == "Vel 16", "step 1: %s", text(P_STEP1).c_str());
    unit_reset();
    unit_gate_on(64);
    {
        const KnobSet k0 = {dkay, clampi(shipped_dkay + kLevelDecay[0] * (dp.max - dp.min) / (2 * kDecayMax),
                                         dp.min, dp.max)};
        const KnobSet k1 = {punch, shipped_punch};
        check_scaled(render(60), reference(0, 0, 16, 60, {k0, k1}), 0.8f, "Kick2 at Vel 16");
        CHECK(braquetti_test_live_voices() == 1 && braquetti_test_load() == cost(0, 1),
              "its voice, without Punch: load %d, %d voices", braquetti_test_load(), braquetti_test_live_voices());
    }
    turn(P_STEP1, +3);                   // back to Vel 64
    CHECK(text(P_STEP1) == "Vel 64", "step 1: %s", text(P_STEP1).c_str());
    unit_reset();
    unit_gate_on(64);
    render(4);
    reference(0, 0, 64, 4);              // the same history for the reference
    CHECK(braquetti_test_engine_knob(0, punch) == shipped_punch && braquetti_test_engine_knob(0, dkay) == shipped_dkay,
          "the next hit at the shipped Punch and Decay: %d %d", braquetti_test_engine_knob(0, punch),
          braquetti_test_engine_knob(0, dkay));

    // The lane's level (Tone/Lvl in a Vlane view).
    turn(P_TONE, -30);
    CHECK(text(P_TONE) == "Lvl 50%", "level: %s", text(P_TONE).c_str());
    unit_reset();
    unit_gate_on(64);
    check_scaled(render(60), reference(0, 0, 64, 60), 0.5f, "Kick2 at 50%");
    turn(P_TONE, +30);

    // Decay and Tone: the lane's, on the family's own knobs, from the next hit;
    // Decay an offset on the instrument's shipped value that never builds up.
    view(V_LANE_A);
    const int tone = braquetti_test_knob(0, "tone");
    CHECK(dkay >= 0 && dkay < 24 && tone >= 0 && tone < 24 && punch >= 0 && punch < 24, "the Kick's knobs found");
    turn(P_DECAY, -4);
    turn(P_TONE, +7);
    CHECK(text(P_DECAY) == "Dcy -4" && text(P_TONE) == "Tone+0.7", "decay, tone: %s %s", text(P_DECAY).c_str(),
          text(P_TONE).c_str());
    const int32_t want_dkay = clampi(shipped_dkay - 4 * (dp.max - dp.min) / (2 * kDecayMax), dp.min, dp.max);
    for (int k = 0; k < 3; ++k) {
        unit_reset();
        unit_gate_on(64);
        render(2);
    }
    CHECK(braquetti_test_engine_knob(0, dkay) == want_dkay && braquetti_test_engine_knob(0, tone) == 7,
          "the engine: Dkay %d (want %d, shipped %d), Tone %d", braquetti_test_engine_knob(0, dkay), want_dkay,
          shipped_dkay, braquetti_test_engine_knob(0, tone));
    turn(P_DECAY, +4);
    turn(P_TONE, -7);
    unit_reset();
    unit_gate_on(64);
    render(2);
    CHECK(braquetti_test_engine_knob(0, dkay) == shipped_dkay && braquetti_test_engine_knob(0, tone) == 0,
          "back to the shipped values");

    // An instrument that starts silent (the Rainstk's first 9 ms) still starts.
    turn(P_FAMILY, +8);                  // Kick -> World: step 1 on its first, Cuica
    turn(P_STEP1, +8);                   // its ninth, Rainstk
    CHECK(text(P_STEP1) == "Rainstk", "step 1: %s", text(P_STEP1).c_str());
    unit_reset();
    unit_gate_on(64);
    check_scaled(render(60), reference(8, 8, 64, 60), 0.8f, "Rainstk at 80%");
    turn(P_STEP1, -8);
    turn(P_FAMILY, -8);                  // back to Kick: Kick2

    // One voice per lane: a lane's new hit fades its previous one.  (After
    // the comparisons: these strikes are history the reference does not share.)
    turn(uint8_t(P_STEP1 + 1), +1);      // Kick2 on step 2 too
    unit_reset();
    unit_gate_on(127);
    render(20);
    unit_gate_on(64);
    render(20);                          // past the ~10 ms fade
    CHECK(braquetti_test_live_voices() == 1, "one voice per lane: %d", braquetti_test_live_voices());
    turn(uint8_t(P_STEP1 + 1), -1);

    // Reset (sent on stop) silences at once.
    unit_reset();
    unit_gate_on(64);
    render(10);
    unit_reset();
    CHECK(silent(render(4)), "silent right after a reset");

    // ── One family per lane; both lanes on one step, neither faded ──────────
    view(V_LANE_B);
    turn(P_FAMILY, -3);                  // lane B: Snare -> Kick, lane A's
    CHECK(text(P_FAMILY) == "!!!", "lane B on Kick: %s", text(P_FAMILY).c_str());
    turn(P_FAMILY, +3);
    turn(P_STEP1, +1);                   // lane B step 1: AcSnre
    unit_reset();
    unit_gate_on(127);
    render(3);                           // one strike per block
    CHECK(braquetti_test_live_voices() == 2, "Kick2 and AcSnre both sound: %d", braquetti_test_live_voices());
    turn(P_STEP1, -1);

    // ── Hits inside a step: ratchets and the flam's grace ──────────────────
    // The step's length is the audio between two gates: 94 blocks here (6016
    // frames, 16ths at about 120 BPM).  Gates closer than 20 ms do not change it.
    unit_reset();
    unit_gate_on(127);
    render(94);
    unit_gate_on(64);
    const uint32_t step = braquetti_test_step_frames();
    CHECK(step == 6016, "the step measured: %u frames", step);
    // Lane A step 1 Ratch3: three hits, a third of the step apart.
    view(V_OCC_A);
    turn(P_STEP1, +3);
    CHECK(text(P_STEP1) == "Ratch3", "step 1: %s", text(P_STEP1).c_str());
    unit_reset();
    render(1);
    strikes();
    unit_gate_on(127);
    uint32_t g0 = braquetti_test_frames();
    render(130);
    std::vector<Strike> st = strikes();
    auto near = [](uint32_t at, uint32_t want) { return at >= want && at < want + 64; };   // the next block
    CHECK(st.size() == 3 && st[0].frame == g0 && near(st[1].frame, g0 + step / 3) && near(st[2].frame, g0 + 2 * step / 3),
          "Ratch3 at 0, %u, %u frames (%zu strikes: +%u +%u +%u)", step / 3, 2 * step / 3, st.size(),
          st.size() > 0 ? st[0].frame - g0 : 0, st.size() > 1 ? st[1].frame - g0 : 0, st.size() > 2 ? st[2].frame - g0 : 0);
    // Flam: step 16 sends step 1's grace, at half its velocity, due 20 ms
    // (960 frames) before the next gate; step 1 then strikes plain.
    turn(P_STEP1, -2);                   // Ratch3 -> Flam
    CHECK(text(P_STEP1) == "Flam", "step 1: %s", text(P_STEP1).c_str());
    unit_reset();
    for (int g = 0; g < 15; ++g) unit_gate_on(g == 0 ? 127 : 64);
    render(10);
    strikes();
    unit_gate_on(64);                    // step 16
    g0 = braquetti_test_frames();
    render(130);
    st = strikes();
    CHECK(st.size() == 1 && st[0].hit.grace && st[0].hit.velocity == 32 && near(st[0].frame, g0 + step - 960),
          "step 16 strikes step 1's grace at +%u (want +%u), vel %d (%zu)", st.empty() ? 0 : st[0].frame - g0,
          step - 960, st.empty() ? 0 : st[0].hit.velocity, st.size());
    unit_gate_on(127);                   // step 1: the main hit, plain
    render(2);
    st = strikes();
    CHECK(st.size() == 1 && !st[0].hit.grace && st[0].hit.velocity == 64, "then step 1 (%zu)", st.size());
    turn(P_STEP1, -1);                   // Flam -> Always

    // ── The start pause: preset 2, two bars of silence ──────────────────────
    unit_load_preset(2);
    CHECK(unit_get_preset_index() == 2, "preset 2");
    sleep_ms(60);                        // past the preset load's knob guard
    unit_reset();
    render(1);
    strikes();
    int first = -1;
    for (int g = 0; g < 40 && first < 0; ++g) {
        unit_gate_on(g % 16 == 0 ? 127 : 64);
        render(1);
        if (!strikes().empty()) first = g;
    }
    CHECK(first == 32, "after Pause 2, the first hit at gate 32 (%d)", first);
    unit_load_preset(0);
    sleep_ms(60);

    // ── A busy pattern: both lanes on every step ────────────────────────────
    view(V_LANE_A);
    for (int s = 1; s < kSteps; ++s) turn(uint8_t(P_STEP1 + s), +1);   // Kick2 on all 16
    view(V_LANE_B);
    for (int s = 0; s < kSteps; ++s) turn(uint8_t(P_STEP1 + s), +1);   // AcSnre on all 16
    CHECK(text(P_STEP16) == "AcSnre", "lane B step 16: %s", text(P_STEP16).c_str());
    // Plays 48 gates; the load (each voice at its instrument's cost) must stay
    // within the budget after every strike (one per block).
    auto busy = [](const char* what, int min_voices) {
        unit_reset();
        int over = 0, most_load = 0, most = 0;
        bool bounded = true, heard = false;
        for (int g = 0; g < 48; ++g) {
            unit_gate_on(g % 16 == 0 ? 127 : 64);
            for (int b = 0; b < 4; ++b) {
                const std::vector<float> out = render(1);
                const int load = braquetti_test_load(), live = braquetti_test_live_voices();
                if (load > braquetti_test_budget()) ++over;
                if (load > most_load) most_load = load;
                if (live > most) most = live;
                for (float x : out) {
                    if (!(std::fabs(x) <= 1.0f)) bounded = false;
                    if (x != 0.0f) heard = true;
                }
            }
            unit_gate_off();
        }
        CHECK(over == 0, "%s: the load stays within the budget %d (most %d)", what, braquetti_test_budget(), most_load);
        CHECK(most >= min_voices, "%s: %d+ voices sound together (most %d)", what, min_voices, most);
        CHECK(heard && bounded, "%s: it sounds, every sample finite and within +-1", what);
    };
    busy("Kick2, AcSnre", 2);

    // The Limit (page 6): 5-10, tens of per cent; every step checked again.
    set_abs(P_UNIT2, 5);
    CHECK(text(P_UNIT2).rfind("50%", 0) == 0 && braquetti_test_budget() == kCpuBudget / 2, "Limit 50%%: %s %d",
          text(P_UNIT2).c_str(), braquetti_test_budget());
    CHECK(text(P_STEP1) == "!!!", "Kick2 with AcSnre over 900: lane B refused: %s", text(P_STEP1).c_str());
    busy("Kick2 alone at Limit 50%", 1);
    set_abs(P_UNIT2, 10);
    CHECK(text(P_STEP1) == "AcSnre", "Limit 100%%: back: %s", text(P_STEP1).c_str());
    // The CPU knob: one reading per click (unit.cc, meter_text), each within
    // 8 characters.  After seconds of audio the wall and own clocks have
    // timed blocks; the scheduling has been asked on the audio thread (a
    // host or qemu may refuse the call: "pol err").
    {
        const char* const lead[] = {"w", "u", "a", "L", ""};
        std::string seen;
        for (int v = 0; v < 5; ++v) {
            s_panel[P_UNIT1] = 500 + v;   // the header's 500 is reading 0
            const std::string m = text(P_UNIT1);
            seen += " " + m;
            CHECK(m.size() <= 8 && m.rfind(lead[v], 0) == 0, "CPU reading %d: %s", v, m.c_str());
            if (v < 3) CHECK(m.find('/') != std::string::npos && m.substr(m.find('/')) != "/0",
                             "CPU reading %d times blocks: %s", v, m.c_str());
            if (v == 3) CHECK(m.find(" N0") != std::string::npos, "CPU reading 3, no NaN: %s", m.c_str());
            if (v == 4) CHECK(m != "pol ?", "CPU reading 4, the scheduling asked: %s", m.c_str());
        }
        s_panel[P_UNIT1] = 505;
        CHECK(text(P_UNIT1)[0] == 'w', "CPU: the readings go round: %s", text(P_UNIT1).c_str());
        s_panel[P_UNIT1] = 500;
        std::printf("CPU readings:%s\n", seen.c_str());
    }

    // ── The Timpani, under the step limits (limits.h) ───────────────────────
    // Lane A to Kernel: its Kick2 steps become Timpani, every one refused, as
    // lane B plays every step.
    view(V_LANE_A);
    turn(P_FAMILY, +2);
    CHECK(text(P_FAMILY) == "Kernel" && text(P_STEP1) == "!!!" && text(P_STEP16) == "!!!",
          "lane A: %s, steps %s %s", text(P_FAMILY).c_str(), text(P_STEP1).c_str(), text(P_STEP16).c_str());
    view(V_LANE_B);
    turn(P_FAMILY, +3);                  // Snare -> Cymbal: Cymbal on every step
    busy("Cymbal, the Timpani refused", 1);
    // Lane B rests on steps 1-6; lane A's steps there chosen again: four in a
    // row, the fifth refused, and no ratchet on a Timpani.
    for (int s = 0; s < 6; ++s) turn(uint8_t(P_STEP1 + s), -1);
    view(V_LANE_A);
    for (int s = 0; s < 6; ++s) {
        turn(uint8_t(P_STEP1 + s), -1);
        turn(uint8_t(P_STEP1 + s), +1);
    }
    std::string lane_a;
    for (int s = 0; s < 7; ++s) lane_a += text(uint8_t(P_STEP1 + s)) + " ";
    CHECK(lane_a == "Timpni Timpni Timpni Timpni !!! Timpni !!! ", "lane A steps 1-7: %s", lane_a.c_str());
    view(V_OCC_A);
    turn(P_STEP1, +2);                   // Ratch2 on a Timpani
    CHECK(text(P_STEP1) == "!!!", "no ratchet on the Timpani: %s", text(P_STEP1).c_str());
    turn(P_STEP1, -2);
    busy("Timpni, Cymbal", 1);

    // A level's Decay leaves the Kernel and the Cymbal alone (unit.cc,
    // kLevelDecaySkip); its Punch reaches them.  Lane A's step 1 (the Timpani)
    // and lane B's step 8 (the Cymbal), struck at Vel 64 and then at Vel 127.
    {
        const int kd = braquetti_test_knob(2, "decay"), kp = braquetti_test_knob(2, "punch");
        const int cd = braquetti_test_knob(6, "decay"), cp = braquetti_test_knob(6, "punch");
        CHECK(kd >= 0 && kd < 24 && kp >= 0 && kp < 24 && cd >= 0 && cd < 24 && cp >= 0 && cp < 24,
              "the Kernel's and the Cymbal's Decay and Punch found");
        auto after = [](int gates, int family, int knob) {
            unit_reset();
            for (int g = 0; g < gates; ++g) {
                unit_gate_on(64);
                render(4);
                unit_gate_off();
            }
            return braquetti_test_engine_knob(family, knob);
        };
        auto level = [](int lane, int step, int want) {   // to level `want` (kLevelNames), from the one shown
            view(lane == 0 ? V_VLANE_A : V_VLANE_B);
            const uint8_t id = uint8_t(P_STEP1 + step);
            int now = -1;
            for (int i = 0; i < kLevels; ++i)
                if (text(id) == kLevelNames[i]) now = i;
            if (now >= 0) turn(id, want - now);
            return text(id);
        };
        CHECK(level(0, 0, 3) == "Vel 64" && level(1, 7, 3) == "Vel 64", "the Timpani and the Cymbal at Vel 64");
        const int32_t kd0 = after(1, 2, kd), kp0 = after(1, 2, kp), cd0 = after(8, 6, cd), cp0 = after(8, 6, cp);
        CHECK(level(0, 0, 7) == "Vel 127" && level(1, 7, 7) == "Vel 127", "the Timpani and the Cymbal at Vel 127");
        const unit_param_t& kpp = brachetti::kFamilies[2].hdr->params[kp];
        const unit_param_t& cpp = brachetti::kFamilies[6].hdr->params[cp];
        const int32_t kd1 = after(1, 2, kd), kp1 = after(1, 2, kp), cd1 = after(8, 6, cd), cp1 = after(8, 6, cp);
        CHECK(kd1 == kd0 && cd1 == cd0, "Vel 127 leaves the Decay: Kernel %d (%d at Vel 64), Cymbal %d (%d)", kd1, kd0,
              cd1, cd0);
        CHECK(kp1 == clampi(kp0 + kLevelPunch[7], kpp.min, kpp.max) &&
                  cp1 == clampi(cp0 + kLevelPunch[7], cpp.min, cpp.max) && kp1 != kp0 && cp1 != cp0,
              "Vel 127 adds Punch: Kernel %d (%d at Vel 64), Cymbal %d (%d)", kp1, kp0, cp1, cp0);
        level(0, 0, 3);
        level(1, 7, 3);
    }

    // ── The pattern presets: the built-in tests, the files ──────────────────
    {
        const char* const tests[] = {"T-BarCrd", "T-Timpni", "T-Ratch3", "T-Poly"};
        for (int i = 0; i < 4; ++i)
            CHECK(unit_get_preset_name(uint8_t(5 + i)) && std::string(unit_get_preset_name(uint8_t(5 + i))) == tests[i],
                  "preset %d: %s", 5 + i, unit_get_preset_name(uint8_t(5 + i)));
        for (int x = 0; x < 8; ++x)             // the drumlogue's folder is not on this host
            CHECK(unit_get_preset_name(uint8_t(9 + x)) &&
                  std::string(unit_get_preset_name(uint8_t(9 + x))) == "Empty " + std::to_string(x),
                  "preset %d: %s", 9 + x, unit_get_preset_name(uint8_t(9 + x)));
        CHECK(unit_get_preset_name(17) == nullptr, "17 presets");

        // Each built-in pattern loads whole: the step limits refuse nothing of it.
        for (int i = 0; i < 4; ++i) {
            load_preset(5 + i);
            const std::string p = panel_pattern();
            CHECK(p.find("!!!") == std::string::npos && unit_get_preset_index() == 5 + i, "%s: nothing refused:\n%s",
                  tests[i], p.c_str());
        }
        // T-Poly, as the panel shows it, and its first gate.
        CHECK(text(P_FAMILY) == "Kick" && steps_text(1, 5) == "Kick2 --- --- --- Kick2" && text(P_FILL) == "Off",
              "T-Poly lane A: %s %s", text(P_FAMILY).c_str(), steps_text(1, 5).c_str());
        view(V_LANE_B);
        CHECK(text(P_FAMILY) == "Noise" && text(P_SLOTS) == "12 steps" && steps_text(11, 14) == "HHat-C Clap X X",
              "T-Poly lane B: %s %s %s", text(P_FAMILY).c_str(), text(P_SLOTS).c_str(), steps_text(11, 14).c_str());
        view(V_OCC_A);
        CHECK(steps_text(9, 16) == "3 of 4 --- Fill4 --- Flam --- --- Ratch2", "T-Poly Occ A: %s",
              steps_text(9, 16).c_str());
        view(V_VLANE_B);
        CHECK(steps_text(1, 4) == "Vel 96 Vel 48 Vel 80 Vel 112" && text(P_TONE) == "Lvl 80%", "T-Poly Vlane B: %s %s",
              steps_text(1, 4).c_str(), text(P_TONE).c_str());
        view(V_LANE_A);
        unit_reset();
        render(1);
        strikes();
        unit_gate_on(127);
        render(4);
        std::vector<Strike> st = strikes();
        CHECK(st.size() == 2 && st[0].hit.lane == 0 && st[0].hit.velocity == 127 && st[1].hit.lane == 1 &&
              st[1].hit.velocity == 96 && st[1].hit.program == 2, "T-Poly's first gate: Kick2 127, HHat-C 96 (%zu)",
              st.size());
        unit_gate_off();
        // T-Ratch3: three hits on each lane in one step.
        load_preset(7);
        unit_reset();
        render(1);
        strikes();
        unit_gate_on(127);
        render(94);
        st = strikes();
        CHECK(st.size() == 6, "T-Ratch3: 6 hits in the step (%zu)", st.size());
        unit_gate_off();
        render(200);

        // The files, in the folder itself; a subfolder is not read.
        char tmpl[] = "/tmp/brq_patterns_XXXXXX";
        const std::string dir = mkdtemp(tmpl) ? tmpl : "";
        const std::string sub = dir + "/Braquetti";
        mkdir(sub.c_str(), 0755);
        const std::string repo = BRQ_DIR "/patterns/braquetti_pattern_";
        std::string text_of[4];
        for (int i = 0; i < 4; ++i) {
            text_of[i] = slurp(repo + std::to_string(i) + ".json");
            CHECK(text_of[i] == kTestPatternText[i], "patterns/braquetti_pattern_%d.json is test_patterns.h's text", i);
        }
        spit(dir + "/braquetti_pattern_0.json", text_of[0]);
        spit(dir + "/braquetti_pattern_1.json", text_of[1]);
        spit(dir + "/braquetti_pattern_2.json",
             replaced(replaced(text_of[0], "\"number\": 0", "\"number\": 2"), "\"TblrBel\"", "\"Tubular\""));
        spit(dir + "/braquetti_pattern_3.json", replaced(text_of[3], "\"number\": 3", "\"number\": 5"));
        const std::string four = replaced(text_of[1], "\"number\": 1", "\"number\": 4");
        spit(sub + "/braquetti_pattern_4.json", replaced(four, "\"name\": \"Timpni\"", "\"name\": \"Sub\""));
        spit(dir + "/braquetti_pattern_4.json", replaced(four, "\"name\": \"Timpni\"", "\"name\": \"Root\""));
        spit(dir + "/braquetti_pattern_5.json", std::string(9000, ' ') + text_of[0]);
        spit(dir + "/braquetti_pattern_6.json", "{");
        spit(sub + "/braquetti_pattern_7.json", text_of[0]);   // in the subfolder only
        braquetti_test_read_patterns(dir.c_str());
        const char* const files[] = {"BarCrd", "Timpni", "Bad2 ins", "Bad3 num", "Root", "Bad5 big", "Bad6 jsn", "Empty 7"};
        for (int x = 0; x < 8; ++x)
            CHECK(unit_get_preset_name(uint8_t(9 + x)) && std::string(unit_get_preset_name(uint8_t(9 + x))) == files[x],
                  "file preset %d: %s (want %s)", x, unit_get_preset_name(uint8_t(9 + x)), files[x]);
        // A file plays what the built-in test of the same text plays.
        load_preset(5);
        const std::string builtin = panel_pattern();
        load_preset(9);
        CHECK(panel_pattern() == builtin, "braquetti_pattern_0.json is T-BarCrd:\n%s", panel_pattern().c_str());
        load_preset(10);
        load_preset(6);
        const std::string timpani = panel_pattern();
        load_preset(10);
        CHECK(panel_pattern() == timpani, "braquetti_pattern_1.json is T-Timpni");
        // A bad file changes nothing; a Pause keeps the lanes; an empty one clears the steps.
        load_preset(11);
        CHECK(panel_pattern() == timpani && unit_get_preset_index() == 11, "a bad file changes nothing");
        load_preset(1);
        CHECK(panel_pattern() == timpani && unit_get_preset_index() == 1, "Pause 1 keeps the lanes");
        load_preset(16);
        view(V_LANE_A);
        const std::string a = steps_text(1, 16);
        view(V_LANE_B);
        const std::string b = steps_text(1, 16);
        CHECK(a.find_first_not_of("- ") == std::string::npos && b.find_first_not_of("- ") == std::string::npos &&
              text(P_FAMILY) == "Cymbal", "Empty 7 clears the steps, the families stay: %s | %s", a.c_str(), b.c_str());
        view(V_LANE_A);
        load_preset(0);
        for (const char* f : {"/braquetti_pattern_4.json", "/braquetti_pattern_7.json"}) unlink((sub + f).c_str());
        for (int x = 0; x < 7; ++x) unlink((dir + "/braquetti_pattern_" + std::to_string(x) + ".json").c_str());
        rmdir(sub.c_str());
        rmdir(dir.c_str());

        // The repository's own files, as they are copied to the drumlogue: the
        // four tests again (0-3) and T-Timpni taken apart (4-7), every step loaded.
        braquetti_test_read_patterns(BRQ_DIR "/patterns");
        const char* const names[] = {"BarCrd", "Timpni", "Ratch3", "Poly", "KrnOnly", "CymOnly", "TimpOnly", "TimpCym"};
        for (int x = 0; x < 8; ++x) {
            CHECK(unit_get_preset_name(uint8_t(9 + x)) && std::string(unit_get_preset_name(uint8_t(9 + x))) == names[x],
                  "patterns/ file %d: %s (want %s)", x, unit_get_preset_name(uint8_t(9 + x)), names[x]);
            load_preset(9 + x);
            const std::string p = panel_pattern();
            CHECK(p.find("!!!") == std::string::npos && unit_get_preset_index() == 9 + x, "patterns/ file %d (%s): nothing refused:\n%s",
                  x, names[x], p.c_str());
            if (x < 4) {
                load_preset(5 + x);
                CHECK(panel_pattern() == p, "patterns/ file %d plays as %s", x, tests[x]);
            }
        }
        load_preset(0);
    }

    // ── Gates, knobs and audio on three threads ─────────────────────────────
    std::atomic<bool> run{true};
    std::atomic<bool> bad{false};
    std::thread audio([&] {
        float buf[128];
        while (run.load()) {
            unit_render(nullptr, buf, 64);
            for (float x : buf) if (!(std::fabs(x) <= 1.0f)) bad = true;
            std::this_thread::sleep_for(std::chrono::microseconds(300));
        }
    });
    std::thread gates([&] {
        int g = 0;
        while (run.load()) {
            unit_gate_on(g++ % 16 == 0 ? 127 : 64);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            unit_gate_off();
        }
    });
    for (int i = 0; i < 80; ++i) {
        view(i % kViews);
        turn(uint8_t(P_STEP1 + i % 16), (i % 5) - 2);
        if (i % 7 == 0) turn(P_FAMILY, (i % 2) ? 1 : -1);
        if (i % 9 == 0) turn(P_SLOTS, (i % 2) ? 3 : -3);
        if (i % 11 == 0) unit_all_note_off();
    }
    run = false;
    gates.join();
    audio.join();
    CHECK(!bad.load(), "threads: every sample finite and within +-1");
    CHECK(braquetti_test_bad_renders() == 0, "no render needed the NaN guard: %d", braquetti_test_bad_renders());

    unit_teardown();
    if (s_fail) { std::printf("%d check(s) FAILED\n", s_fail); return 1; }
    std::printf("unit: all checks passed\n");
    return 0;
}
