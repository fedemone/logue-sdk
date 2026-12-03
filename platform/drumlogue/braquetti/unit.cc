/**
 * @file unit.cc
 * @brief drumlogue SDK unit interface — Braquetti
 *
 * A two-lane step sequencer playing Brachetti's instruments (PLAN.md has the
 * design and the hardware findings it rests on):
 *
 *   - seq_core.h: the lanes, their steps (instrument, level, occurrence),
 *     the knobs that edit them, the clock;
 *   - catalog.h:  Brachetti's family table, i.e. its twelve family engines
 *     (one ring-over pair each), one family per lane;
 *   - limits.h:   what each instrument costs, the CPU budget, the step
 *     limits that refuse a step too heavy for it.
 *
 * Every Multi-part gate is one step.  Its hits go through a lock-free queue
 * to the audio thread, each with its delay in frames after the gate: 0, a
 * ratchet's repeats (a half or a third of the step later, the step's length
 * measured between gates), a flam's grace note (20 ms before the next
 * gate).  The audio thread strikes a hit when it is due, at most one per
 * audio block: it sets the family's Program (when the instrument changes),
 * then the lane's Tone, the lane's Decay (an offset on the instrument's own)
 * and the step's Punch, then gates it at the step's velocity, as Brachetti's
 * knobs and gate do.
 * Every engine call happens there, whatever thread the drumlogue's callbacks
 * come on.  Each family sounding is rendered and summed at its lane's level,
 * then a soft limiter.  Each family's Poly is 1: one voice per lane.
 *
 * The presets: Pause 0-4 (the start pause), four built-in test patterns
 * (test_patterns.h), and eight pattern files, braquetti_pattern_0.json …
 * _7.json in the drumlogue's Programs folder, read when the unit loads
 * (pattern_file.h reads them).
 *
 * The CPU (limits.h): every live voice counts at its instrument's measured
 * cost, and before a strike that would go over the budget, the other lane's
 * older voices fade (~10 ms) — never a hit of the same step, which the step
 * limits keep within the budget.  A strike is the costliest moment of a
 * voice (a Timpani strike block costs about twice its next ones), so a block
 * carries at most one strike.  The CPU meter (page 6) times every block on
 * the drumlogue itself: its wall time, the audio thread's CPU time in it and
 * between blocks, late blocks, and how the audio thread is scheduled.
 */

#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "unit.h"
#include "catalog.h"
#include "limits.h"
#include "seq_core.h"
#include "pattern_file.h"
#include "test_patterns.h"

// The Programs folder seen over USB, where the pattern files are.  Not a
// subfolder: FileProbe showed the drumlogue does not keep one in step with
// what USB shows (PLAN.md, finding 20).
#ifndef BRQ_PATTERNS_DIR
#define BRQ_PATTERNS_DIR "/var/lib/drumlogued/userfs/Programs"
#endif

// Optional: a weak undefined symbol resolves to null instead of failing the
// load; without it the clock falls back to the audio frame count.
#pragma weak clock_gettime

namespace {

using brachetti::Family;
using brachetti::kFamilies;
using brachetti::kNumFamilies;

constexpr size_t   kChunk       = 64;         // frames per family render (stack buffer)
constexpr float    kKnee        = 0.9f;       // the soft limiter starts here
constexpr uint32_t kGraceUs     = 20000;      // a flam's grace note, before the beat
constexpr uint32_t kStepMinUs   = 20000;      // a gate interval outside these is not a step length
constexpr uint32_t kStepMaxUs   = 2000000;
constexpr uint32_t kStepInitUs  = 125000;     // 16ths at 120 BPM, before anything is known
// (The step is measured in audio frames rendered between two gates: on the
// drumlogue the audio runs in real time, so it is the time to a block; in a
// test or a CPU trace it does not depend on how fast the host runs.)
constexpr int      kPending     = 24;         // hits waiting for their time (audio thread)
constexpr uint8_t  kNoKnob      = 0xFF;

// The presets (header.c's num_presets):
//   0-4    Pause 0-4: the start pause, bars; the lanes stay as they are
//   5-8    the built-in test patterns: T-BarCrd, T-Timpni, T-Ratch3, T-Poly
//   9-16   the pattern files braquetti_pattern_0.json … _7.json, by their
//          names; "Empty X" (no file) clears the lanes, "Bad X ..." (a file
//          the reader refuses, with its reason) changes nothing
// A pattern preset replaces both lanes and the Fill switch; the pause stays.
constexpr int kPausePresets   = brq::kPauseMax + 1;
constexpr int kFilePresets    = 8;
constexpr int kPatternPresets = brq::kTestPatterns + kFilePresets;
constexpr int kPresets        = kPausePresets + kPatternPresets;

brq::Sequencer<brq::BrachettiCatalog, brq::CpuLimits> s_seq;
brq::HitQueue s_hits;

uint32_t s_sr = 48000;
std::atomic<uint32_t> s_frames;               // frames rendered: the audio thread's clock

uint64_t now_ns() {
    if (&clock_gettime == nullptr) return 0;
    timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return uint64_t(ts.tv_sec) * 1000000000u + uint64_t(ts.tv_nsec);
}

uint64_t now_us() {
    const uint64_t ns = now_ns();
    return ns ? ns / 1000u : uint64_t(s_frames.load(std::memory_order_relaxed)) * 1000000u / s_sr;
}

// The calling thread's CPU time: what it ran, without the time it waited,
// was preempted or was held back (now_ns() counts all of that).
uint64_t cpu_ns() {
    if (&clock_gettime == nullptr) return 0;
    timespec ts;
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) return 0;
    return uint64_t(ts.tv_sec) * 1000000000u + uint64_t(ts.tv_nsec);
}

// Requests for the audio thread
std::atomic<bool> s_reset_req;
std::atomic<bool> s_all_off_req;

// The families the last gate struck, for its gate-off, and the families
// released, for the audio thread.  Gate-on and gate-off may come on two
// threads (PLAN.md, finding 7), so a release does not go through the hit
// queue (one producer): it is a mask, applied once the gate's own hits are
// struck (a ratchet's last one included).
std::atomic<uint32_t> s_gate_families;
std::atomic<uint32_t> s_released;

// The step's length (gate thread): the audio frames between the last two
// gates, or the tempo's 16th before that (unit_set_tempo: 16.16 BPM).
uint32_t s_last_gate_frame;
bool     s_have_gate;
uint32_t s_step_frames;
std::atomic<uint32_t> s_tempo;
std::atomic<bool> s_gate_restart;             // a Stop: the next gate measures no step

// The preset last loaded.
uint8_t s_preset;
static const char* const kPauseNames[kPausePresets] = {"Pause 0", "Pause 1", "Pause 2", "Pause 3", "Pause 4"};

// The pattern presets, read at unit_init.
enum : uint8_t { PS_EMPTY = 0, PS_OK, PS_BAD };
struct PatternPreset {
    brq::Pattern pattern;
    uint8_t state;
    char name[brq::kTextLen];
};
using PatternFile = brq::PatternFile<brq::BrachettiCatalog>;
PatternPreset s_pattern_presets[kPatternPresets];
char s_file_text[brq::kPatternFileMax];
const char* s_patterns_dir = BRQ_PATTERNS_DIR;

// The CPU meter (page 6): every block timed on the drumlogue, three ways,
// in per mille of a block's period (64 frames, 1.33 ms):
//   wall  from entering the render to leaving it (now_ns);
//   own   the audio thread's CPU time in the render (cpu_ns): the wall time
//         less any time the thread was preempted or held back;
//   all   the audio thread's CPU time from one block's entry to the next:
//         this render and whatever else the drumlogue runs on that thread
//         between two blocks.  Over the period, the thread cannot keep up.
// Each as the last second's mean and the heaviest block since Stop.  Also:
// the blocks called over half a period late, since Stop; the renders that
// went wrong, since the unit loaded (a family whose output is not a finite
// number is reset and silenced for that block, so it never reaches the
// drumlogue's mix); and how the audio thread is scheduled (SeqProbe saw
// SCHED_DEADLINE: a runtime the kernel grants it in every period).
constexpr uint32_t kMeterBlocks = 750;        // a second of 64-frame blocks
std::atomic<uint64_t> s_last_entry_ns;        // written by the audio thread
enum { M_WALL, M_OWN, M_ALL, kMeters };
struct MeterWindow { uint64_t ns[kMeters]; uint64_t span_all; uint32_t blocks; };
MeterWindow s_win;                            // the audio thread's
uint64_t s_last_cpu_ns;                       // the thread's CPU time at the last block's entry
std::atomic<uint32_t> s_mean_pm[kMeters];
std::atomic<uint32_t> s_peak_pm[kMeters];
std::atomic<uint32_t> s_late;
std::atomic<uint32_t> s_bad;
// The audio thread's scheduling, read on it at its first block: the policy
// (kSchedUnread: not yet; kSchedError: the call failed), its priority, and
// for SCHED_DEADLINE the runtime and period in µs.
constexpr int32_t kSchedUnread = -1, kSchedError = -2, kSchedDeadline = 6;
std::atomic<int32_t>  s_sched_policy;
std::atomic<uint32_t> s_sched_prio;
std::atomic<uint32_t> s_sched_runtime_us;
std::atomic<uint32_t> s_sched_period_us;

// Page 6's last two knobs: the meter and the Limit (per cent of the budget).
constexpr uint8_t P_CPU = brq::P_UNIT1, P_LIMIT = brq::P_UNIT2;

// A NaN or an infinity, by its bits: -ffast-math may fold std::isfinite away.
inline bool not_finite(float x) {
    uint32_t u;
    std::memcpy(&u, &x, sizeof(u));
    return (u & 0x7F800000u) == 0x7F800000u;
}

// Hits waiting for their time (audio thread): due at frame `due`.
struct Pending { brq::Hit hit; uint32_t due; };
Pending s_pending[kPending];
int     s_npending;
uint32_t s_release_wait;                      // families released, waiting for their gate's hits

// Per family (audio thread): its output level now and where it goes; the
// instrument it was struck with last and the one before (step codes:
// program + 1), whose ring-over copy may ring for its fade; the blocks since
// its last strike; struck since it last fell silent (so rendered); the
// shipped Decay and Punch of its instrument; its Decay, Punch and Tone
// knobs, found by name in the family's header (kNoKnob: none).
float   s_gain[kNumFamilies];
float   s_gain_target[kNumFamilies];
uint8_t s_code[kNumFamilies];
uint8_t s_prev_code[kNumFamilies];
uint8_t s_age[kNumFamilies];
constexpr uint8_t kAgeMax = 255;
bool    s_active[kNumFamilies];
int32_t s_base_decay[kNumFamilies];
int32_t s_base_punch[kNumFamilies];
uint8_t s_knob_decay[kNumFamilies];
uint8_t s_knob_punch[kNumFamilies];
uint8_t s_knob_tone[kNumFamilies];
// The families whose Decay a step's level moves (seq_core.h, kLevelDecay):
// not the Kernel, where a Dkay change rebuilds the bank of modes over the
// next blocks, on the costliest instrument there is (PLAN.md, finding 25),
// nor the Cymbal, whose velocity already lengthens and brightens its ring.
// By Brachetti's family names.
static const char* const kLevelDecaySkip[] = {"Kernel", "Cymbal"};
bool    s_level_decay[kNumFamilies];
// Whether the family's last hit carries Punch (its knob not at 0): its voice
// then costs brq::kPunchCost more.
bool    s_punch_on[kNumFamilies];

#ifdef BRAQUETTI_HOST_TEST
// The strikes, for test/unit_test.cc: each hit and the frame it struck at.
struct Logged { brq::Hit hit; uint32_t frame; };
constexpr int kLog = 256;
Logged s_log[kLog];
int s_nlog;
#endif

uint8_t find_knob(const unit_header_t* h, const char* name) {
    for (uint32_t i = 0; h && i < h->num_params && i < 24; ++i)
        if (std::strncmp(h->params[i].name, name, UNIT_PARAM_NAME_LEN) == 0) return uint8_t(i);
    return kNoKnob;
}

int live(int i) { return kFamilies[i].live_voices(kFamilies[i].engine); }

int total_live_voices() {
    int n = 0;
    for (int i = 0; i < kNumFamilies; ++i) n += live(i);
    return n;
}

// A voice of family i counts at its instrument's cost, or at the costlier
// of the two while the previous instrument may still ring: one voice per
// lane fades it within ~10 ms of the strike (8 blocks).  Its hit's Punch
// adds brq::kPunchCost.
constexpr uint8_t kFadeBlocks = 8;
int voice_cost(int i) {
    const int punch = s_punch_on[i] ? brq::kPunchCost : 0;
    const int a = brq::cost(i, s_code[i]);
    if (s_age[i] >= kFadeBlocks) return a + punch;
    const int b = brq::cost(i, s_prev_code[i]);
    return (a > b ? a : b) + punch;
}

// The voices sounding, at their instruments' cost.
int load() {
    int n = 0;
    for (int i = 0; i < kNumFamilies; ++i) n += live(i) * voice_cost(i);
    return n;
}

// A family struck in the last kLanes blocks holds a hit of this step: its
// newest voice.  Its other voices are older.
int older_voices(int i) {
    const int n = live(i);
    return (s_age[i] < brq::kLanes && n > 0) ? n - 1 : n;
}

// Before a strike: until the other families' voices and the strike fit the
// budget, the family whose older voices cost the most fades its oldest
// (the ~10 ms preset-change fade, which no longer counts as a live voice).
// The struck family's own voice is replaced by the strike (Poly 1), so it
// is not counted.  A hit of this step is never faded: the step limits keep
// the step within the budget, so if only those sound the strike goes ahead.
void make_room(int family, int code, bool punch) {
    const int need = brq::cost(family, code) + (punch ? brq::kPunchCost : 0);
    for (int guard = 0; guard < 24; ++guard) {
        const int others = load() - live(family) * voice_cost(family);
        if (others + need <= brq::budget()) break;
        int victim = -1, most = 0;
        for (int i = 0; i < kNumFamilies; ++i) {
            if (i == family) continue;
            const int c = older_voices(i) * voice_cost(i);
            if (c > most) { most = c; victim = i; }
        }
        if (victim < 0) break;
        kFamilies[victim].fade_oldest(kFamilies[victim].engine);
    }
}

// One hit, on the audio thread: Program, the lane's Tone, the lane's and the
// level's Decay, the level's Punch, then the gate at the level's velocity.
void strike(const brq::Hit& h) {
    const int fi = h.family;
    const Family& f = kFamilies[fi];
    const float target = float(s_seq.level(h.lane)) / float(brq::kLevelMax);
    const uint8_t code = uint8_t(h.program + 1);
    const bool fresh = !f.sounding(f.engine) && live(fi) == 0;
    if (fresh) {
        s_gain[fi] = target;                  // nothing to glide from
        s_prev_code[fi] = 0;                  // nor anything ringing on
    }
    s_gain_target[fi] = target;
    make_room(fi, code, s_base_punch[fi] + h.punch != 0);   // the base: the last instrument's (0 on every one)
    const bool changed = code != s_code[fi];
    if (changed) {
        s_prev_code[fi] = s_code[fi];
        s_code[fi] = code;
    }
    s_age[fi] = 0;
    s_active[fi] = true;
    // The Program only when the instrument changes, as the drumlogue's own
    // sequencer plays Brachetti: a repeat strikes the instrument the engine
    // already holds.  Sent again, it would load the preset again, and the
    // Kernel's load rebuilds its whole bank of modes and silences both
    // kettles at once: on every repeated Timpani, the costliest block of
    // all and a ring cut dead (PLAN.md, finding 25).  s_code starts at 0,
    // so the first strike after the unit loads always sends it.
    if (changed) {
        f.set(f.engine, f.slot[brc::CommonLayout::k_paramProgram], h.program);
        // The instrument's shipped Decay and Punch, as its Program just
        // loaded them: the lane's offsets apply to these, never to their
        // own last values.
        if (s_knob_decay[fi] != kNoKnob) s_base_decay[fi] = f.get(f.engine, s_knob_decay[fi]);
        if (s_knob_punch[fi] != kNoKnob) s_base_punch[fi] = f.get(f.engine, s_knob_punch[fi]);
    }
    if (s_knob_tone[fi] != kNoKnob) f.set(f.engine, s_knob_tone[fi], s_seq.tone(h.lane));
    if (s_knob_decay[fi] != kNoKnob) {
        const unit_param_t& p = f.hdr->params[s_knob_decay[fi]];
        const int span = int(p.max) - int(p.min);
        const int steps = s_seq.decay(h.lane) + (s_level_decay[fi] ? h.decay : 0);
        const int v = s_base_decay[fi] + steps * span / (2 * brq::kDecayMax);
        f.set(f.engine, s_knob_decay[fi], brq::clampi(v, p.min, p.max));
    }
    if (s_knob_punch[fi] != kNoKnob) {
        const unit_param_t& p = f.hdr->params[s_knob_punch[fi]];
        const int v = brq::clampi(s_base_punch[fi] + h.punch, p.min, p.max);
        f.set(f.engine, s_knob_punch[fi], v);
        s_punch_on[fi] = v != 0;
    }
    f.gate_on(f.engine, h.velocity);
#ifdef BRAQUETTI_HOST_TEST
    if (s_nlog < kLog) s_log[s_nlog++] = {h, s_frames.load(std::memory_order_relaxed)};
#endif
}

inline float soft_limit(float x) {
    const float a = std::fabs(x);
    if (a <= kKnee) return x;
    const float y = kKnee + (1.0f - kKnee) * std::tanh((a - kKnee) / (1.0f - kKnee));
    return x < 0.0f ? -y : y;
}

// The hits due: from the queue into the waiting list, then the earliest
// due one struck (one per block).  A release waits for its gate's hits.
void play_hits(uint32_t now) {
    brq::Hit h;
    while (s_npending < kPending && s_hits.pop(h)) s_pending[s_npending++] = {h, now + h.delay};
    int first = -1;
    for (int i = 0; i < s_npending; ++i)
        if (int32_t(now - s_pending[i].due) >= 0 && (first < 0 || int32_t(s_pending[first].due - s_pending[i].due) > 0))
            first = i;
    if (first >= 0) {
        strike(s_pending[first].hit);
        for (int i = first; i + 1 < s_npending; ++i) s_pending[i] = s_pending[i + 1];
        --s_npending;
    }
    s_release_wait |= s_released.exchange(0, std::memory_order_acquire);
    for (int fi = 0; fi < kNumFamilies && s_release_wait; ++fi) {
        if (!(s_release_wait & (1u << fi))) continue;
        bool waiting = false;
        for (int i = 0; i < s_npending; ++i)
            if (s_pending[i].hit.family == fi && !s_pending[i].hit.grace) waiting = true;
        if (waiting) continue;
        kFamilies[fi].gate_off(kFamilies[fi].engine);
        s_release_wait &= ~(1u << fi);
    }
}

// ── The pattern presets ─────────────────────────────────────────────────────
// A file's text into s_file_text: its length (kPatternFileMax: too long), or
// -errno.
long read_text(const char* path) {
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -errno;
    size_t n = 0;
    while (n < sizeof(s_file_text)) {
        const ssize_t got = read(fd, s_file_text + n, sizeof(s_file_text) - n);
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) { const int e = errno; close(fd); return -e; }
        if (got == 0) break;
        n += size_t(got);
    }
    close(fd);
    return long(n);
}

void preset_bad(PatternPreset& pp, int number, brq::PatternError e) {
    pp.state = PS_BAD;
    snprintf(pp.name, sizeof(pp.name), "Bad%d %.3s", number % 10, brq::kPatternErrorCodes[e]);
}

void preset_from_text(PatternPreset& pp, const char* text, size_t n, int number, bool test) {
    char name[brq::kPatternNameLen];
    int got;
    const brq::PatternError e = PatternFile::read(text, n, number, pp.pattern, name, got);
    if (e != brq::PE_NONE) { preset_bad(pp, number, e); return; }
    pp.state = PS_OK;
    snprintf(pp.name, sizeof(pp.name), "%s%.13s", test ? "T-" : "", name);
}

void read_pattern_presets() {
    for (int i = 0; i < brq::kTestPatterns; ++i)
        preset_from_text(s_pattern_presets[i], brq::kTestPatternText[i], std::strlen(brq::kTestPatternText[i]), i, true);
    for (int x = 0; x < kFilePresets; ++x) {
        PatternPreset& pp = s_pattern_presets[brq::kTestPatterns + x];
        char path[256];
        snprintf(path, sizeof(path), "%.200s/braquetti_pattern_%d.json", s_patterns_dir, x);
        const long n = read_text(path);
        if (n == -ENOENT || n == -ENOTDIR) {
            pp.state = PS_EMPTY;
            snprintf(pp.name, sizeof(pp.name), "Empty %d", x);
        } else if (n < 0) {
            preset_bad(pp, x, brq::PE_READ);
        } else if (size_t(n) >= sizeof(s_file_text)) {
            preset_bad(pp, x, brq::PE_SIZE);
        } else {
            preset_from_text(pp, s_file_text, size_t(n), x, false);
        }
    }
}

}  // namespace

// ============================================================================
// SDK callbacks
// ============================================================================
__unit_callback int8_t unit_init(const unit_runtime_desc_t* desc) {
    if (!desc) return k_unit_err_undef;
    if (desc->target != unit_header.target) return k_unit_err_target;
    if (!UNIT_API_IS_COMPAT(desc->api)) return k_unit_err_api_version;
    if (desc->output_channels != 2) return k_unit_err_geometry;
    s_sr = desc->samplerate ? desc->samplerate : 48000;
    for (int i = 0; i < kNumFamilies; ++i) {
        const Family& f = kFamilies[i];
        f.set_header(f.engine, f.hdr);   // the family unit's knob steps, as Brachetti does
        const int8_t err = f.init(f.engine, desc);
        if (err != k_unit_err_none) return err;
        // One voice per lane: a lane's new hit fades its previous one, as
        // Brachetti's own Poly 1 does (the Kernel has no Poly: one kettle).
        const uint8_t poly = f.slot[brc::CommonLayout::k_paramPoly];
        if (poly != brachetti::kNone) f.set(f.engine, poly, 1);
        // The lane's sound knobs: Decay is the family's Dkay (Noise's Rel).
        s_knob_decay[i] = find_knob(f.hdr, "Dkay");
        if (s_knob_decay[i] == kNoKnob) s_knob_decay[i] = find_knob(f.hdr, "Rel");
        s_knob_punch[i] = find_knob(f.hdr, "Punch");
        s_knob_tone[i] = find_knob(f.hdr, "Tone");
        s_level_decay[i] = true;
        s_punch_on[i] = false;
        for (const char* skip : kLevelDecaySkip)
            if (std::strcmp(f.name, skip) == 0) s_level_decay[i] = false;
        s_gain[i] = s_gain_target[i] = 1.0f;
        s_code[i] = s_prev_code[i] = 0;
        s_age[i] = kAgeMax;
        s_active[i] = false;
        s_base_decay[i] = s_base_punch[i] = 0;
    }
    s_seq.init();
    s_seq.set_pause(s_preset < kPausePresets ? s_preset : 0);
    read_pattern_presets();
    brq::Hit h;
    while (s_hits.pop(h)) {}
    s_npending = 0;
    s_release_wait = 0;
    s_gate_families.store(0);
    s_released.store(0);
    s_have_gate = false;
    s_step_frames = 0;
    s_gate_restart.store(false);
    s_last_entry_ns.store(0);
    s_win = MeterWindow{};
    s_last_cpu_ns = 0;
    for (int m = 0; m < kMeters; ++m) { s_mean_pm[m].store(0); s_peak_pm[m].store(0); }
    s_late.store(0);
    s_bad.store(0);
    s_sched_policy.store(kSchedUnread);
    brq::s_limit_pct.store(brq::kLimitMax);
    s_reset_req.store(false);
    s_all_off_req.store(false);
    s_frames.store(0);
    return k_unit_err_none;
}

__unit_callback void unit_teardown() { for (const Family& f : kFamilies) f.teardown(f.engine); }
__unit_callback void unit_resume()   { for (const Family& f : kFamilies) f.resume(f.engine); }
__unit_callback void unit_suspend()  { for (const Family& f : kFamilies) f.suspend(f.engine); }

// Stop sends a reset: the next gate is the first, and the engines are flushed.
__unit_callback void unit_reset() {
    s_seq.reset();
    s_sched_policy.store(kSchedUnread, std::memory_order_relaxed);   // asked again at the next block
    s_gate_restart.store(true, std::memory_order_relaxed);
    s_reset_req.store(true, std::memory_order_release);
}

// The audio thread's scheduling (s_sched_*), asked of the kernel on that
// thread.  sched_getattr has no libc wrapper on older toolchains: the
// system call, with the kernel's struct sched_attr (its first version).
void read_sched() {
#ifdef SYS_sched_getattr
    struct {
        uint32_t size, policy;
        uint64_t flags;
        int32_t  nice;
        uint32_t priority;
        uint64_t runtime, deadline, period;   // ns, SCHED_DEADLINE only
    } a;
    std::memset(&a, 0, sizeof(a));
    if (syscall(SYS_sched_getattr, 0, &a, unsigned(sizeof(a)), 0u) != 0) { s_sched_policy.store(kSchedError); return; }
    const uint64_t period = a.period ? a.period : a.deadline;   // a period of 0 is the deadline
    s_sched_prio.store(a.priority);
    s_sched_runtime_us.store(uint32_t(a.runtime / 1000u));
    s_sched_period_us.store(uint32_t(period / 1000u));
    s_sched_policy.store(int32_t(a.policy));
#else
    s_sched_policy.store(kSchedError);
#endif
}

uint32_t per_mille(uint64_t ns, uint64_t period_ns) {
    const uint64_t pm = ns * 1000u / period_ns;
    return pm > 0xFFFFu ? 0xFFFFu : uint32_t(pm);
}
void peak(std::atomic<uint32_t>& p, uint32_t pm) {
    if (pm > p.load(std::memory_order_relaxed)) p.store(pm, std::memory_order_relaxed);
}

// One block on the meter: t0/c0 the wall and CPU clocks at its entry, t1/c1
// at its end, last_t0 the last block's entry; a block that flushed the
// engines after a Stop (reset) is not playing, so it sets no peak.
void meter_block(uint64_t t0, uint64_t c0, uint64_t t1, uint64_t c1, uint64_t last_t0, uint64_t period_ns,
                 bool reset) {
    if (!t0 || !period_ns) return;
    const uint64_t wall = t1 - t0, own = (c0 && c1 > c0) ? c1 - c0 : 0;
    s_win.ns[M_WALL] += wall;
    s_win.ns[M_OWN] += own;
    // The thread's CPU time since the last block's entry: one turn of the
    // drumlogue's audio loop.  Not across a gap of several periods (the
    // audio was stopped, or the thread was a different one).
    const bool turn = c0 && s_last_cpu_ns && c0 >= s_last_cpu_ns && last_t0 && t0 > last_t0 &&
                      t0 - last_t0 < 4 * period_ns;
    if (turn) {
        s_win.ns[M_ALL] += c0 - s_last_cpu_ns;
        s_win.span_all += t0 - last_t0;
    }
    if (!reset) {
        peak(s_peak_pm[M_WALL], per_mille(wall, period_ns));
        peak(s_peak_pm[M_OWN], per_mille(own, period_ns));
        if (turn) peak(s_peak_pm[M_ALL], per_mille(c0 - s_last_cpu_ns, period_ns));
    }
    s_last_cpu_ns = c0;
    if (++s_win.blocks >= kMeterBlocks) {
        const uint64_t span = uint64_t(s_win.blocks) * period_ns;
        s_mean_pm[M_WALL].store(per_mille(s_win.ns[M_WALL], span), std::memory_order_relaxed);
        s_mean_pm[M_OWN].store(per_mille(s_win.ns[M_OWN], span), std::memory_order_relaxed);
        s_mean_pm[M_ALL].store(s_win.span_all ? per_mille(s_win.ns[M_ALL], s_win.span_all) : 0,
                               std::memory_order_relaxed);
        s_win = MeterWindow{};
    }
}

__unit_callback void unit_render(const float* in, float* out, uint32_t frames) {
    (void)in;
    const uint64_t t0 = now_ns();
    const uint64_t c0 = cpu_ns();
    const uint64_t period_ns = uint64_t(frames) * 1000000000u / s_sr;
    if (s_sched_policy.load(std::memory_order_relaxed) == kSchedUnread) read_sched();
    const uint64_t last = s_last_entry_ns.load(std::memory_order_relaxed);
    if (t0 && last && t0 - last > period_ns + period_ns / 2) s_late.fetch_add(1, std::memory_order_relaxed);
    s_last_entry_ns.store(t0, std::memory_order_relaxed);
    // A reset flushes the engines and the hits waiting, then the queue
    // plays: a gate after the reset (Play right after Stop) is not lost.
    const bool reset = s_reset_req.exchange(false, std::memory_order_acquire);
    if (reset) {
        for (const Family& f : kFamilies) f.reset(f.engine);
        s_npending = 0;
        s_release_wait = 0;
        for (int m = 0; m < kMeters; ++m) s_peak_pm[m].store(0, std::memory_order_relaxed);
        s_late.store(0, std::memory_order_relaxed);
    }
    if (s_all_off_req.exchange(false, std::memory_order_acquire))
        for (const Family& f : kFamilies) f.all_note_off(f.engine);
    for (int i = 0; i < kNumFamilies; ++i)
        if (s_age[i] < kAgeMax) ++s_age[i];
    const uint32_t now = s_frames.load(std::memory_order_relaxed);
    play_hits(now);

    std::memset(out, 0, sizeof(float) * 2 * frames);
    float tmp[kChunk * 2];
    for (int i = 0; i < kNumFamilies; ++i) {
        const Family& f = kFamilies[i];
        // A family struck renders while it sounds or holds a live voice.
        // "Sounding" is measured on the output (brachetti_common/ring_over.h),
        // and an instrument may start silent (the Rainstk's first 9 ms):
        // skipped then, it would never start.
        if (!s_active[i]) continue;
        if (!f.sounding(f.engine) && live(i) == 0) { s_active[i] = false; continue; }
        for (uint32_t done = 0; done < frames; done += kChunk) {
            const uint32_t n = (frames - done < kChunk) ? frames - done : uint32_t(kChunk);
            f.render(f.engine, tmp, n);
            bool bad = false;
            for (uint32_t k = 0; k < 2 * n; ++k) bad |= not_finite(tmp[k]);
            if (bad) {                        // silenced, and the family starts afresh
                std::memset(tmp, 0, sizeof(float) * 2 * n);
                f.reset(f.engine);
                s_bad.fetch_add(1, std::memory_order_relaxed);
            }
            // A level change glides over one chunk.
            const float g0 = s_gain[i], g1 = s_gain_target[i];
            if (g0 == g1) {
                for (uint32_t k = 0; k < 2 * n; ++k) out[2 * done + k] += g0 * tmp[k];
            } else {
                const float step = (g1 - g0) / float(n);
                for (uint32_t k = 0; k < n; ++k) {
                    const float g = g0 + step * float(k + 1);
                    out[2 * (done + k)]     += g * tmp[2 * k];
                    out[2 * (done + k) + 1] += g * tmp[2 * k + 1];
                }
                s_gain[i] = g1;
            }
        }
    }
    for (uint32_t k = 0; k < 2 * frames; ++k) out[k] = soft_limit(out[k]);
    s_frames.fetch_add(frames, std::memory_order_relaxed);

    const uint64_t c1 = cpu_ns();
    meter_block(t0, c0, now_ns(), c1, last, period_ns, reset);
}

// ── The sequencer ───────────────────────────────────────────────────────────
// The gate's hits, each with its delay in frames: a ratchet's repeats
// spread over the step, a flam's grace 20 ms before the next gate.  The
// step's length is the frames rendered since the last gate when that is one
// (the Multi part may run 16ths, 8ths, triplets, swing), else the last
// known, else the tempo's 16th.
__unit_callback void unit_gate_on(uint8_t velocity) {
    const uint32_t now = s_frames.load(std::memory_order_relaxed);
    if (s_gate_restart.exchange(false, std::memory_order_relaxed)) s_have_gate = false;   // not since before Stop
    if (s_have_gate) {
        const uint32_t d = now - s_last_gate_frame;
        if (d >= kStepMinUs * s_sr / 1000000u && d <= kStepMaxUs / 1000u * s_sr / 1000u) s_step_frames = d;
    }
    s_last_gate_frame = now;
    s_have_gate = true;
    uint32_t step_frames = s_step_frames;
    if (!step_frames) {
        const uint32_t tempo = s_tempo.load(std::memory_order_relaxed);   // 16.16 BPM
        const uint32_t step_us = tempo ? uint32_t(uint64_t(15000000) * 65536u / tempo) : kStepInitUs;
        step_frames = uint32_t(uint64_t(step_us) * s_sr / 1000000u);
    }
    const uint32_t grace_frames = kGraceUs * s_sr / 1000000u;

    brq::Hit hits[brq::kMaxHits];
    const int n = s_seq.gate_on(velocity, hits);
    uint32_t families = 0;
    for (int i = 0; i < n; ++i) {
        brq::Hit& h = hits[i];
        uint32_t d = h.of > 1 ? step_frames * h.sub / h.of : 0;
        if (h.grace) d = step_frames > 2 * grace_frames ? step_frames - grace_frames : step_frames / 2;
        h.delay = uint16_t(d > 65535u ? 65535u : d);
        s_hits.push(h);
        if (!h.grace) families |= 1u << h.family;
    }
    s_gate_families.store(families, std::memory_order_relaxed);
}

// The gate's release goes to the families it struck, as on Brachetti.
__unit_callback void unit_gate_off() {
    s_released.fetch_or(s_gate_families.exchange(0, std::memory_order_relaxed), std::memory_order_release);
}

__unit_callback void unit_all_note_off() { s_all_off_req.store(true, std::memory_order_release); }

// MIDI notes, pitch bend, pressure: not used (the lanes play the gates).
__unit_callback void unit_note_on(uint8_t note, uint8_t velocity) { (void)note; (void)velocity; }
__unit_callback void unit_note_off(uint8_t note) { (void)note; }
__unit_callback void unit_pitch_bend(uint16_t bend) { (void)bend; }
__unit_callback void unit_channel_pressure(uint8_t pressure) { (void)pressure; }
__unit_callback void unit_aftertouch(uint8_t note, uint8_t aftertouch) { (void)note; (void)aftertouch; }
__unit_callback void unit_set_tempo(uint32_t tempo) { s_tempo.store(tempo, std::memory_order_relaxed); }

// ── The knobs ───────────────────────────────────────────────────────────────
__unit_callback void unit_set_param_value(uint8_t id, int32_t value) {
#ifndef BRQ_OVERVIEW
    if (id == P_LIMIT) {   // absolute: 5-10, tens of per cent; every step checked again
        const int pct = brq::clampi(int(value) * 10, brq::kLimitMin, brq::kLimitMax);
        if (pct != brq::s_limit_pct.load(std::memory_order_relaxed)) {
            brq::s_limit_pct.store(pct, std::memory_order_relaxed);
            s_seq.recheck_all();
        }
    }
#endif
    s_seq.set_param(id, value, now_us());
}
__unit_callback int32_t unit_get_param_value(uint8_t id) { return s_seq.get_param(id); }

#ifndef BRQ_OVERVIEW
// Page 6's CPU knob shows one of five readings, chosen by its value: each
// click shows the next.  The panel reads a knob's text when a knob of its
// page turns or the page is entered, so paging away and back reads the same
// one again.  Per cent of a block's period (s_mean_pm, s_peak_pm):
//   0  w25/194   wall: the last second's mean / the heaviest block since Stop
//   1  u20/60    own: the same, in the audio thread's CPU time
//   2  a50/95    all: the audio thread's CPU time per turn of its loop
//   3  L41 N0    blocks late since Stop / renders gone wrong since the load
//   4  600/1333  SCHED_DEADLINE's runtime / period, µs (another policy:
//                `pol 1 50`, the policy and its priority)
// `stalled` (no block for 0.2 s) and `noclk` take reading 0's place; the
// others keep their last values, so after a stall they show what led to it.
// The Limit knob shows the Limit.  The panel cuts a text it cannot fit
// (`L..`): these stay within 8 characters, mostly digits.
constexpr int kMeterViews = 5;
static char s_meter_text[2][16];
static unsigned pct(uint32_t pm) { const unsigned p = (pm + 5) / 10; return p > 999 ? 999 : p; }
static unsigned cap99(uint32_t n) { return n > 99 ? 99 : n; }
static const char* meter_text(uint8_t id, int32_t value) {
    char* t = s_meter_text[id - P_CPU];
    if (id == P_LIMIT) {
        snprintf(t, 16, "%d%%", brq::clampi(int(value) * 10, brq::kLimitMin, brq::kLimitMax));
        return t;
    }
    const int view = int(uint32_t(value) % kMeterViews);
    switch (view) {
    case 0: {
        const uint64_t now = now_ns();
        if (!now) return "noclk";
        if (now - s_last_entry_ns.load(std::memory_order_relaxed) > 200000000u) return "stalled";
        snprintf(t, 16, "w%u/%u", pct(s_mean_pm[M_WALL].load()), pct(s_peak_pm[M_WALL].load()));
        return t;
    }
    case 1: snprintf(t, 16, "u%u/%u", pct(s_mean_pm[M_OWN].load()), pct(s_peak_pm[M_OWN].load())); return t;
    case 2: snprintf(t, 16, "a%u/%u", pct(s_mean_pm[M_ALL].load()), pct(s_peak_pm[M_ALL].load())); return t;
    case 3: snprintf(t, 16, "L%u N%u", cap99(s_late.load()), cap99(s_bad.load())); return t;
    default: {
        const int32_t policy = s_sched_policy.load();
        if (policy == kSchedUnread) return "pol ?";
        if (policy == kSchedError) return "pol err";
        if (policy == kSchedDeadline) {
            snprintf(t, 16, "%u/%u", s_sched_runtime_us.load() % 100000u, s_sched_period_us.load() % 100000u);
            return t;
        }
        snprintf(t, 16, "pol %d %u", int(policy) % 100, s_sched_prio.load() % 1000u);
        return t;
    }
    }
}
#endif

__unit_callback const char* unit_get_param_str_value(uint8_t id, int32_t value) {
#ifndef BRQ_OVERVIEW
    if (id == P_CPU || id == P_LIMIT) return meter_text(id, value);
#endif
    return s_seq.param_text(id, value);
}
__unit_callback const uint8_t* unit_get_param_bmp_value(uint8_t id, int32_t value) {
    (void)value;
    return s_seq.param_bitmap(id);
}

// The presets (kPresets above): a Pause sets the start pause (Braquetti
// waits 0-4 bars after Play), a pattern replaces the lanes.  A preset load
// also marks the knobs' restore (seq_core.h): the panel sets every knob next.
__unit_callback void unit_load_preset(uint8_t idx) {
    if (idx < kPausePresets) {
        s_seq.set_pause(idx);
    } else if (idx < kPresets) {
        const PatternPreset& pp = s_pattern_presets[idx - kPausePresets];
        if (pp.state == PS_OK) s_seq.load_pattern(pp.pattern);
        else if (pp.state == PS_EMPTY) for (int l = 0; l < brq::kLanes; ++l) s_seq.clear_lane(l);
    }
    if (idx < kPresets) s_preset = idx;
    s_seq.preset_loaded(now_us());
}
__unit_callback uint8_t unit_get_preset_index() { return s_preset; }
__unit_callback const char* unit_get_preset_name(uint8_t idx) {
    if (idx < kPausePresets) return kPauseNames[idx];
    return idx < kPresets ? s_pattern_presets[idx - kPausePresets].name : nullptr;
}

#ifdef BRAQUETTI_HOST_TEST
// For test/unit_test.cc: the voices sounding across the unit's families,
// their cost, the budget, the NaN guard, the strikes (frame, hit).
int braquetti_test_live_voices() { return total_live_voices(); }
int braquetti_test_load() { return load(); }
int braquetti_test_budget() { return brq::budget(); }
int braquetti_test_bad_renders() { return int(s_bad.load()); }
int braquetti_test_knob(int family, const char* which) {
    return which[0] == 'd' ? s_knob_decay[family] : which[0] == 'p' ? s_knob_punch[family] : s_knob_tone[family];
}
int32_t braquetti_test_engine_knob(int family, int knob) { return kFamilies[family].get(kFamilies[family].engine, uint8_t(knob)); }
uint32_t braquetti_test_frames() { return s_frames.load(); }
uint32_t braquetti_test_step_frames() { return s_step_frames; }
// The pattern files from another folder, read again now.
void braquetti_test_read_patterns(const char* dir) {
    s_patterns_dir = dir;
    read_pattern_presets();
}
// The strikes logged since the last call: up to max, as (frame, lane, family, program, velocity, punch, grace).
int braquetti_test_strikes(uint32_t* frame, brq::Hit* hit, int max) {
    const int n = s_nlog < max ? s_nlog : max;
    for (int i = 0; i < n; ++i) { frame[i] = s_log[i].frame; hit[i] = s_log[i].hit; }
    s_nlog = 0;
    return n;
}
#endif
