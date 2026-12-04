#pragma once
// Braquetti — the sequencer core: two lanes of up to 16 steps, the knobs that
// edit them, the clock that plays them.  No sound, no SDK calls, no clock of
// its own (the caller passes the time), no heap: host-testable, and a unit
// wraps it (PLAN.md has the design and the hardware findings it rests on).
//
//   Knobs (the order header.c declares):
//     P00-P15  steps 1-16 of the lane in view (pages 1-4, a beat per page),
//              in the view's layer: instrument, level or occurrence
//     P16      View: Lane A, Lane B, Vlane A, Vlane B, Occ A, Occ B
//     P17      Family of the lane in view
//     P18      Slots: how many of its 16 steps the lane plays (1-16)
//     P19      Fill: the switch for the FillON occurrences (Off, On)
//     P20      Decay of the lane in view (an offset on each instrument's own)
//     P21      Tone of the lane in view; in the Vlane views, its level
//     P22-P23  the unit's (its CPU meter and Limit, later Pattern and Action)
//     P20-P23  with BRQ_OVERVIEW (unit.cc, header.c): the overview, four
//              bitmaps of both lanes, steps 1-4 … 13-16
//
//   Steps, Family, Slots, Decay and Tone are read as turns: the change from
//   the number the panel last knew, applied to what the lane holds.  The
//   panel keeps its own number and re-reads the unit's only after a program
//   or preset load (PLAN.md, finding 3), so its number is never the lane's
//   content, and one knob can edit one lane's value, then the other's.
//   View and Fill are absolute: their number is what they show.
//
//   A program load sets every knob in a row.  A group of sets touching 3+
//   knobs within 5 ms, or any set within 50 ms of a preset load, is a
//   restore: it edits nothing, and an edit made at the start of the group is
//   undone (finding 4).
//
//   Clock: one gate per step; the drumlogue's bar is 16 gates and an
//   accented gate (velocity >= 100: the drumlogue sends 127 for an accent,
//   64 otherwise) marks its first, so the count re-aligns there; the first
//   gate after a reset (stop sends one) is the first of all.  Finding 5, 6.
//   The start pause (the unit's preset) keeps Braquetti silent for 0-4
//   bars, then both lanes start.  A lane loops over its Slots steps: its
//   passes (a pass every Slots gates) are what its steps' occurrences count.
//
//   A step strikes at its level (a velocity, and a punch at the top), as
//   often as its occurrence says: once, as a ratchet of 2 or 3 hits evenly in
//   the step, or with a flam's grace note, which the gate before it sends
//   ahead (Hit::grace) so the main hit stays on the grid.
//
//   Limits (hardware tests: two lanes on one family stopped the audio; a
//   Policy, limits.h, for the CPU):
//   - One family per lane.  The Family knob browses every family; one that
//     the other lane plays shows "!!!" and the lane keeps the family it has.
//   - A Policy may refuse an instrument on a step, or an occurrence on a
//     step's instrument.  The knob still points at it, but the step plays
//     nothing (or plays plain, for a refused occurrence) and shows "!!!";
//     the next click is checked again.  A lane's steps are checked again, in
//     order, when its family changes, and every step when Slots changes.
//
// Threads: knob calls, gates and render may each come on their own thread
// (finding 7).  What gates read is atomic; knobs write it.  gate_on()
// returns the hits; the unit hands them to the audio thread through a
// HitQueue.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace brq {

constexpr int kLanes    = 2;
constexpr int kSteps    = 16;
constexpr int kBarGates = 16;          // the drumlogue's bar, the accent on its first gate

enum : uint8_t {
    P_STEP1 = 0,
    P_STEP16 = 15,
    P_VIEW = 16,
    P_FAMILY = 17,
    P_SLOTS = 18,
    P_FILL = 19,
    P_DECAY = 20,
    P_TONE = 21,               // Tone; in the Vlane views, the lane's level
    P_UNIT1 = 22,              // the unit's two knobs
    P_UNIT2 = 23,
    P_OVERVIEW = 20,           // with BRQ_OVERVIEW: the first of four, steps 1-4 ... 13-16
    kNumParams = 24,
};

// The views: what the step knobs show and edit, and the lane they belong to.
enum : uint8_t { V_LANE_A = 0, V_LANE_B, V_VLANE_A, V_VLANE_B, V_OCC_A, V_OCC_B, kViews };
enum : uint8_t { K_INST = 0, K_LEVEL, K_OCC };
inline int view_lane(int v) { return v & 1; }
inline int view_kind(int v) { return v >> 1; }
static const char* const kViewNames[kViews] = {"Lane A", "Lane B", "Vlane A", "Vlane B", "Occ A", "Occ B"};

// A step's level: how hard the hit is (PLAN.md, "Level").  A harder strike
// is not only louder: from the velocity alone every family's engine already
// strikes brighter and sharper (a stiffer mallet, more snap, a longer buzz).
// The level adds two of the family's own knobs for that hit, as offsets on
// the instrument's shipped values: Punch (the transient shaper: the attack
// stands further out of the body) from Vel 80 up, and Decay steps (a soft hit
// rings shorter, a hard one longer; the lane's Decay steps add to them).
// Vel 64, the default, moves neither; the three Punch levels are Vel 127 with
// more Punch.  Turning right is harder.
constexpr int     kLevels       = 11;
constexpr uint8_t kLevelDefault = 3;                     // Vel 64, the drumlogue's normal trig
constexpr uint8_t kLevelVel[kLevels]   = {16, 32, 48, 64, 80, 96, 112, 127, 127, 127, 127};
constexpr uint8_t kLevelPunch[kLevels] = {0, 0, 0, 0, 5, 10, 15, 20, 40, 70, 100};
constexpr int8_t  kLevelDecay[kLevels] = {-4, -3, -1, 0, 0, 1, 1, 2, 2, 2, 2};   // steps of 1/40 of Dkay's range
constexpr int     kLevelVelocities     = 8;              // levels 0-7: velocity only up to Vel 127
static const char* const kLevelNames[kLevels] = {"Vel 16", "Vel 32", "Vel 48", "Vel 64", "Vel 80", "Vel 96",
                                                 "Vel 112", "Vel 127", "Punch 1", "Punch 2", "Punch 3"};
// The velocity level nearest a velocity (a flam's grace note, struck at half
// its main hit's velocity, takes that level's Punch and Decay).
inline int level_of(int velocity) {
    int best = 0;
    for (int i = 1; i < kLevelVelocities; ++i) {
        const int d = kLevelVel[i] > velocity ? kLevelVel[i] - velocity : velocity - kLevelVel[i];
        const int db = kLevelVel[best] > velocity ? kLevelVel[best] - velocity : velocity - kLevelVel[best];
        if (d < db) best = i;
    }
    return best;
}

// A step's occurrence: when it plays (which passes of its lane), and how
// (a flam, a ratchet).  PLAN.md, "Occurrence".
enum : uint8_t {
    O_ALWAYS = 0, O_FLAM, O_RATCH2, O_RATCH3,
    O_1OF2, O_2OF3, O_1OF4, O_2OF4, O_3OF4, O_7OF8, O_15OF16,
    O_FILL2, O_FILL4, O_FILL8, O_FILL16, O_FILLON,
    kOccs
};
static const char* const kOccNames[kOccs] = {"Always", "Flam", "Ratch2", "Ratch3", "1 of 2", "2 of 3", "1 of 4",
                                             "2 of 4", "3 of 4", "7 of 8", "15 of 16", "Fill2", "Fill4", "Fill8",
                                             "Fill16", "FillON"};
inline bool is_ornament(int o) { return o == O_FLAM || o == O_RATCH2 || o == O_RATCH3; }
inline int ratchet_hits(int o) { return o == O_RATCH2 ? 2 : o == O_RATCH3 ? 3 : 1; }
// Whether a step plays on its lane's pass `pass` (0 = the first), the Fill
// switch at `fill`: N of M plays the first N passes of every M, FillM the
// last of every M.
inline bool occurs(int o, uint32_t pass, bool fill) {
    switch (o) {
    case O_1OF2:   return pass % 2 < 1;
    case O_2OF3:   return pass % 3 < 2;
    case O_1OF4:   return pass % 4 < 1;
    case O_2OF4:   return pass % 4 < 2;
    case O_3OF4:   return pass % 4 < 3;
    case O_7OF8:   return pass % 8 < 7;
    case O_15OF16: return pass % 16 < 15;
    case O_FILL2:  return pass % 2 == 1;
    case O_FILL4:  return pass % 4 == 3;
    case O_FILL8:  return pass % 8 == 7;
    case O_FILL16: return pass % 16 == 15;
    case O_FILLON: return fill;
    default:       return true;                     // Always, Flam, the ratchets
    }
}

// Relative knobs: range 0..kRelMax in the header, starting at kRelInit.
constexpr int32_t  kRelMax          = 4095;
constexpr int32_t  kRelInit         = 2048;
constexpr int32_t  kRelSwing        = 512;     // how far an answer sits from the panel's number
constexpr int32_t  kMaxTurn         = 16;      // a bigger jump is a resync, not a turn
constexpr uint64_t kBurstGapUs      = 5000;
constexpr int      kBurstKnobs      = 3;
constexpr uint64_t kPresetRestoreUs = 50000;
constexpr uint8_t  kAccent          = 100;
constexpr int      kLevelMax        = 100;     // a lane's level, per cent
constexpr int      kLevelInit       = 80;
constexpr int      kDecayMax        = 20;      // a lane's Decay, ± steps of 1/40 of the knob's range
constexpr int      kToneMin         = -10;     // a lane's Tone, Brachetti's, in tenths
constexpr int      kToneMax         = 30;
constexpr int      kPauseMax        = 4;       // the start pause, bars
constexpr uint8_t  kGraceMinVel     = 16;
constexpr size_t   kTextLen         = 16;      // the panel shows about 8 characters
constexpr int      kMaxHits         = kLanes * 4;   // per gate: a ratchet of 3 and a grace, per lane

inline bool is_step(uint8_t id) { return id <= P_STEP16; }
inline bool is_relative(uint8_t id) {
    return is_step(id) || id == P_FAMILY || id == P_SLOTS || id == P_DECAY || id == P_TONE;
}
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
constexpr int kOverviewKnobs = 4;
inline bool is_overview(uint8_t id) { return id >= P_OVERVIEW && id < P_OVERVIEW + kOverviewKnobs; }

// One strike for the audio thread.
struct Hit {
    uint8_t lane, family, program;
    uint8_t velocity;          // MIDI velocity
    uint8_t punch;             // the level's Punch: added to the family's shipped Punch for this hit
    int8_t  decay;             // the level's Decay steps: added to the lane's (kLevelDecay)
    uint8_t sub, of;           // the sub-th of `of` hits evenly in the step (0 of 1: one hit)
    uint8_t grace;             // 1: a flam's grace note, due just before the next gate
    uint16_t delay;            // frames after the gate (the unit sets it; 0 here)
};

// Gates in, audio out: one producer, one consumer, no locks.
class HitQueue {
public:
    bool push(const Hit& h) {
        const uint32_t w = m_w.load(std::memory_order_relaxed);
        if (w - m_r.load(std::memory_order_acquire) >= kSize) return false;
        m_hits[w & (kSize - 1)] = h;
        m_w.store(w + 1, std::memory_order_release);
        return true;
    }
    // The next hit without taking it (consumer side).
    bool peek(Hit& h) const {
        const uint32_t r = m_r.load(std::memory_order_relaxed);
        if (r == m_w.load(std::memory_order_acquire)) return false;
        h = m_hits[r & (kSize - 1)];
        return true;
    }
    bool pop(Hit& h) {
        const uint32_t r = m_r.load(std::memory_order_relaxed);
        if (r == m_w.load(std::memory_order_acquire)) return false;
        h = m_hits[r & (kSize - 1)];
        m_r.store(r + 1, std::memory_order_release);
        return true;
    }

private:
    static constexpr uint32_t kSize = 32;
    Hit m_hits[kSize];
    std::atomic<uint32_t> m_w;
    std::atomic<uint32_t> m_r;
};

// 16x16 1-bpp, the drumlogue format: pixel x of row y is bit (x & 7) of byte
// y * 2 + (x >> 3), 1 = lit.
struct Bitmap {
    uint8_t px[32];
    void clear() { std::memset(px, 0, sizeof(px)); }
    void set(int x, int y) {
        if (x >= 0 && x < 16 && y >= 0 && y < 16) px[y * 2 + (x >> 3)] |= uint8_t(1u << (x & 7));
    }
    bool get(int x, int y) const { return (px[y * 2 + (x >> 3)] >> (x & 7)) & 1u; }
    void fill(int x0, int y0, int x1, int y1) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) set(x, y);
    }
};

// The text a refused step or an unavailable family shows, and a step past
// the lane's Slots.
static const char kBlocked[] = "!!!";
static const char kNoSlot[]  = "X";

// A whole pattern, as a file or a preset holds it (pattern_file.h reads it):
// per lane its family (a Catalog index), Slots, level, Decay, Tone and its
// 16 steps; the Fill switch.
struct LanePattern {
    int8_t  family;
    uint8_t slots;                 // 1-16
    uint8_t level;                 // the lane's level, per cent
    int8_t  decay;                 // -kDecayMax..kDecayMax
    int8_t  tone;                  // kToneMin..kToneMax
    uint8_t code[kSteps];          // program + 1, 0 = off
    uint8_t vel[kSteps];           // the step's level, 0-10
    uint8_t occ[kSteps];           // its occurrence, 0-15
};
struct Pattern {
    LanePattern lane[kLanes];
    bool fill;
};

// A Policy decides whether a lane may play an instrument (code: program + 1)
// with an occurrence on a step, given what the lanes hold now:
//   template <class Seq> static bool allows(const Seq&, int lane, int step, int family, int code, int occ);
// This one allows everything (the core's own tests).
struct NoLimits {
    template <class Seq>
    static bool allows(const Seq&, int, int, int, int, int) { return true; }
};

// No constructor and no member initialisers: a global Sequencer is
// zero-initialised and needs no code at load.  Call init() from unit_init.
template <class Catalog, class Policy = NoLimits>
class Sequencer {
    static_assert(Catalog::kMaxPrograms <= 254, "a step stores program + 1 in a byte");
    static_assert(Catalog::kFamilies <= 255, "a family fits a byte");

public:
    void init() {
        for (int l = 0; l < kLanes; ++l) {
            m_family[l].store(uint8_t(Catalog::default_family(l)), std::memory_order_relaxed);
            m_family_cursor[l] = uint8_t(Catalog::default_family(l));
            m_level[l].store(kLevelInit, std::memory_order_relaxed);
            m_slots[l].store(kSteps, std::memory_order_relaxed);
            m_decay[l].store(0, std::memory_order_relaxed);
            m_tone[l].store(0, std::memory_order_relaxed);
            for (int s = 0; s < kSteps; ++s) {
                m_steps[l][s].store(0, std::memory_order_relaxed);
                m_vel[l][s].store(kLevelDefault, std::memory_order_relaxed);
                m_occ[l][s].store(O_ALWAYS, std::memory_order_relaxed);
                m_cursor[l][s] = 0;
                m_occ_cursor[l][s] = O_ALWAYS;
            }
        }
        for (int i = 0; i < kNumParams; ++i) {
            m_last_set[i] = is_relative(uint8_t(i)) ? kRelInit : 0;
            m_last_get[i] = 0;
            m_asked[i] = false;
        }
        m_view = V_LANE_A;
        m_fill.store(false, std::memory_order_relaxed);
        m_pause.store(0, std::memory_order_relaxed);
        m_set_last_us = m_preset_us = m_group_start_us = 0;
        m_group_knobs = 0;
        m_group_restore = false;
        m_snapshot_taken = false;
        m_restart.store(true, std::memory_order_relaxed);
        m_gate = 0;
        for (int l = 0; l < kLanes; ++l) m_pos[l] = 0;
    }

    // ── Knobs ───────────────────────────────────────────────────────────────
    void set_param(uint8_t id, int32_t value, uint64_t now_us) {
        if (id >= kNumParams) return;
        const bool restore = in_restore(id, now_us);
        const int32_t last = m_last_set[id];
        const bool asked = m_asked[id];
        m_last_set[id] = value;
        m_asked[id] = false;
        if (id == P_VIEW) {
            m_view = uint8_t(clampi(value, 0, kViews - 1));
            m_family_cursor[lane()] = uint8_t(family(lane()));   // back on the family it plays
            return;
        }
        if (id == P_FILL) { m_fill.store(value != 0, std::memory_order_relaxed); return; }
        if (!is_relative(id) || restore) return;
        // If the panel asked since its last set, it may count from the
        // unit's answer; the reference closer to the new value is the one.
        int32_t ref = last;
        if (asked && std::abs(value - m_last_get[id]) < std::abs(value - last)) ref = m_last_get[id];
        const int32_t d = value - ref;
        if (d == 0 || d > kMaxTurn || d < -kMaxTurn) return;
        if (!m_snapshot_taken) { take_snapshot(); m_snapshot_taken = true; }
        turn(id, d);
    }

    int32_t get_param(uint8_t id) {
        if (id >= kNumParams) return 0;
        int32_t v = m_last_set[id];
        if (id == P_VIEW) v = m_view;
        else if (id == P_FILL) v = m_fill.load(std::memory_order_relaxed) ? 1 : 0;
        else if (is_relative(id)) v = (v < kRelInit) ? v + kRelSwing : v - kRelSwing;
        m_last_get[id] = v;
        m_asked[id] = true;
        return v;
    }

    void preset_loaded(uint64_t now_us) { m_preset_us = now_us; }
    void set_pause(int bars) { m_pause.store(uint8_t(clampi(bars, 0, kPauseMax)), std::memory_order_relaxed); }

    // What the panel shows: the lane's content, not the knob's number.
    const char* param_text(uint8_t id, int32_t value) {
        if (id >= kNumParams) return "";
        char* t = m_text[id];
        const int l = lane();
        const int f = family(l);
        if (is_step(id)) {
            const int s = id - P_STEP1;
            if (s >= slots(l)) return kNoSlot;
            if (!m_cursor[l][s]) return "---";
            const int code = step(l, s);
            if (!code) return kBlocked;                          // refused by the Policy
            switch (kind()) {
            case K_LEVEL: return kLevelNames[clampi(step_level(l, s), 0, kLevels - 1)];
            case K_OCC:   return occ_refused(l, s) ? kBlocked : kOccNames[clampi(occ(l, s), 0, kOccs - 1)];
            default:      return Catalog::program_name(f, code - 1);
            }
        }
        switch (id) {
        case P_VIEW:   return kViewNames[clampi(value, 0, kViews - 1)];
        case P_FAMILY: return m_family_cursor[l] == f ? Catalog::family_name(f) : kBlocked;
        case P_SLOTS:  snprintf(t, kTextLen, slots(l) == 1 ? "%d step" : "%d steps", slots(l)); return t;
        case P_FILL:   return value ? "On" : "Off";
        case P_DECAY:  snprintf(t, kTextLen, decay(l) ? "Dcy %+d" : "Dcy %d", decay(l)); return t;
        case P_TONE:
            if (kind() == K_LEVEL) snprintf(t, kTextLen, "Lvl %d%%", level(l));
            else if (tone(l) == 0) snprintf(t, kTextLen, "Tone 0");
            else snprintf(t, kTextLen, "Tone%+.1f", double(tone(l)) / 10.0);
            return t;
        default: return "-";
        }
    }

    // Overview (P20-P23 with BRQ_OVERVIEW): each knob shows four steps of
    // both lanes, one cell of 3x3 pixels per step (lane rows at y 0 and 5):
    // a step that plays is filled, one refused ("!!!") an outline, an empty
    // one a dot (a dash on the lane in view), one past Slots nothing.
    const uint8_t* param_bitmap(uint8_t id) {
        if (!is_overview(id)) return nullptr;
        Bitmap& b = m_overview[id - P_OVERVIEW];
        b.clear();
        const int first = (id - P_OVERVIEW) * 4;
        for (int l = 0; l < kLanes; ++l) {
            const int y = l * 5;
            for (int k = 0; k < 4; ++k) {
                const int s = first + k, x = k * 4;
                if (s >= slots(l)) continue;
                if (step(l, s)) {
                    b.fill(x, y, x + 2, y + 2);
                } else if (blocked(l, s)) {
                    b.fill(x, y, x + 2, y + 2);
                    b.px[(y + 1) * 2 + ((x + 1) >> 3)] &= uint8_t(~(1u << ((x + 1) & 7)));   // hollow
                } else if (l == lane()) {
                    b.fill(x, y + 1, x + 2, y + 1);
                } else {
                    b.set(x + 1, y + 1);
                }
            }
        }
        return b.px;
    }

    // ── Clock ───────────────────────────────────────────────────────────────
    // One gate: advance (or restart), write the hits into hits[] (room for
    // kMaxHits), return how many.  The gate's velocity only marks the bar.
    int gate_on(uint8_t velocity, Hit* hits) {
        if (m_restart.exchange(false, std::memory_order_relaxed)) {
            m_gate = 0;
        } else {
            ++m_gate;
            if (velocity >= kAccent) {                  // the bar's first gate: re-align
                const uint32_t r = m_gate % kBarGates;
                if (r) m_gate = (r < kBarGates / 2) ? m_gate - r : m_gate + (kBarGates - r);
            }
        }
        const uint32_t pause = uint32_t(m_pause.load(std::memory_order_relaxed)) * kBarGates;
        if (m_gate < pause) return 0;                   // the start pause
        const uint32_t t = m_gate - pause;
        const bool fill = m_fill.load(std::memory_order_relaxed);
        int n = 0;
        for (int l = 0; l < kLanes; ++l) {
            // Family first, then the steps clamped to it: a family change on
            // the knob thread may not have clamped them yet.
            const int f = family(l), nprog = Catalog::programs(f), sl = slots(l);
            const int pos = int(t % uint32_t(sl));
            m_pos[l] = uint8_t(pos);
            const int code = clampi(step(l, pos), 0, nprog);
            if (code) {
                const int o = occ(l, pos);
                if (occurs(o, t / uint32_t(sl), fill)) {
                    const int lv = clampi(step_level(l, pos), 0, kLevels - 1);
                    const int k = ratchet_hits(o);
                    for (int i = 0; i < k; ++i)
                        hits[n++] = {uint8_t(l), uint8_t(f), uint8_t(code - 1), kLevelVel[lv], kLevelPunch[lv],
                                     kLevelDecay[lv], uint8_t(i), uint8_t(k), 0, 0};
                }
            }
            // A flam on the lane's next step: its grace note goes now, due just
            // before the next gate, so the flam's main hit stays on the grid.
            const uint32_t t1 = t + 1;
            const int pos1 = int(t1 % uint32_t(sl));
            const int code1 = clampi(step(l, pos1), 0, nprog);
            if (code1 && occ(l, pos1) == O_FLAM) {
                const int lv = clampi(step_level(l, pos1), 0, kLevels - 1);
                const uint8_t v = kLevelVel[lv] / 2 > kGraceMinVel ? uint8_t(kLevelVel[lv] / 2) : kGraceMinVel;
                const int gl = level_of(v);   // a grace is struck as the level of its velocity
                hits[n++] = {uint8_t(l), uint8_t(f), uint8_t(code1 - 1), v, kLevelPunch[gl], kLevelDecay[gl],
                             0, 1, 1, 0};
            }
        }
        return n;
    }

    void reset() { m_restart.store(true, std::memory_order_relaxed); }   // the next gate is the first

    // ── State ───────────────────────────────────────────────────────────────
    int step(int lane, int s) const { return m_steps[lane][s].load(std::memory_order_relaxed); }
    // What the step knob points at: the step's code, or the one refused ("!!!").
    int step_cursor(int lane, int s) const { return m_cursor[lane][s]; }
    bool blocked(int lane, int s) const { return m_cursor[lane][s] && !step(lane, s); }
    int step_level(int lane, int s) const { return m_vel[lane][s].load(std::memory_order_relaxed); }   // 0-10
    int occ(int lane, int s) const { return m_occ[lane][s].load(std::memory_order_relaxed); }
    int occ_cursor(int lane, int s) const { return m_occ_cursor[lane][s]; }
    bool occ_refused(int lane, int s) const { return occ(lane, s) != m_occ_cursor[lane][s]; }
    int family(int lane) const { return m_family[lane].load(std::memory_order_relaxed); }
    int level(int lane) const { return m_level[lane].load(std::memory_order_relaxed); }
    int slots(int lane) const { return m_slots[lane].load(std::memory_order_relaxed); }
    int decay(int lane) const { return m_decay[lane].load(std::memory_order_relaxed); }
    int tone(int lane) const { return m_tone[lane].load(std::memory_order_relaxed); }
    bool fill() const { return m_fill.load(std::memory_order_relaxed); }
    int pause() const { return m_pause.load(std::memory_order_relaxed); }
    int view() const { return m_view; }
    int selected_lane() const { return lane(); }
    int position(int lane) const { return m_pos[lane]; }   // the lane's step at the last gate
    uint32_t gate_count() const { return m_gate; }          // gates since the first, re-aligned on bars
    bool lane_empty(int lane) const {
        for (int s = 0; s < kSteps; ++s) if (m_cursor[lane][s]) return false;
        return true;
    }

    // Every step checked again against the Policy, from what its knob points
    // at, lane A first and step 1 first: after a change of what the Policy
    // allows (the unit's Limit knob, a lane's Slots).  Refused steps come
    // back if they fit.
    void recheck_all() {
        for (int l = 0; l < kLanes; ++l)
            for (int s = 0; s < kSteps; ++s) m_steps[l][s].store(0, std::memory_order_relaxed);
        for (int l = 0; l < kLanes; ++l)
            for (int s = 0; s < kSteps; ++s) check_inst(l, s);
    }

    // A pattern in place of the lanes (a preset or a file).  Both lanes must
    // be on two families, each step within its family.  Every step is then
    // checked against the Policy: an instrument refused plays nothing, an
    // occurrence refused (a flam on a Timpani) plays plain.  false: nothing
    // changed.
    bool load_pattern(const Pattern& p) {
        if (p.lane[0].family == p.lane[1].family) return false;
        for (int l = 0; l < kLanes; ++l) {
            const LanePattern& lp = p.lane[l];
            if (lp.family < 0 || lp.family >= Catalog::kFamilies || lp.slots < 1 || lp.slots > kSteps) return false;
            for (int s = 0; s < kSteps; ++s)
                if (lp.code[s] > Catalog::programs(lp.family) || lp.vel[s] >= kLevels || lp.occ[s] >= kOccs) return false;
        }
        for (int l = 0; l < kLanes; ++l)              // silent while it changes: a gate plays nothing
            for (int s = 0; s < kSteps; ++s) m_steps[l][s].store(0, std::memory_order_relaxed);
        for (int l = 0; l < kLanes; ++l) {
            const LanePattern& lp = p.lane[l];
            m_family[l].store(uint8_t(lp.family), std::memory_order_relaxed);
            m_family_cursor[l] = uint8_t(lp.family);
            m_slots[l].store(lp.slots, std::memory_order_relaxed);
            m_level[l].store(uint8_t(clampi(lp.level, 0, kLevelMax)), std::memory_order_relaxed);
            m_decay[l].store(int8_t(clampi(lp.decay, -kDecayMax, kDecayMax)), std::memory_order_relaxed);
            m_tone[l].store(int8_t(clampi(lp.tone, kToneMin, kToneMax)), std::memory_order_relaxed);
            for (int s = 0; s < kSteps; ++s) {
                m_cursor[l][s] = lp.code[s];
                m_vel[l][s].store(lp.vel[s], std::memory_order_relaxed);
                m_occ_cursor[l][s] = lp.occ[s];
                m_occ[l][s].store(O_ALWAYS, std::memory_order_relaxed);
            }
        }
        m_fill.store(p.fill, std::memory_order_relaxed);
        recheck_all();                                // the instruments, played plain
        for (int l = 0; l < kLanes; ++l)
            for (int s = 0; s < kSteps; ++s) check_occ(l, s);   // then their occurrences
        m_snapshot_taken = false;                     // a turn before it is not undone into it
        return true;
    }

    // The lanes as a pattern (what a save would write).
    void to_pattern(Pattern& p) const {
        for (int l = 0; l < kLanes; ++l) {
            LanePattern& lp = p.lane[l];
            lp.family = int8_t(family(l));
            lp.slots = uint8_t(slots(l));
            lp.level = uint8_t(level(l));
            lp.decay = int8_t(decay(l));
            lp.tone = int8_t(tone(l));
            for (int s = 0; s < kSteps; ++s) {
                lp.code[s] = m_cursor[l][s];
                lp.vel[s] = uint8_t(step_level(l, s));
                lp.occ[s] = m_occ_cursor[l][s];
            }
        }
        p.fill = fill();
    }

    // Every step of the lane off, at the default level, always; its family,
    // Slots, Decay, Tone and level stay.
    void clear_lane(int lane) {
        for (int s = 0; s < kSteps; ++s) {
            m_steps[lane][s].store(0, std::memory_order_relaxed);
            m_vel[lane][s].store(kLevelDefault, std::memory_order_relaxed);
            m_occ[lane][s].store(O_ALWAYS, std::memory_order_relaxed);
            m_cursor[lane][s] = 0;
            m_occ_cursor[lane][s] = O_ALWAYS;
        }
    }

private:
    int lane() const { return view_lane(m_view); }
    int kind() const { return view_kind(m_view); }

    void turn(uint8_t id, int d) {
        const int l = lane();
        if (is_step(id)) {
            const int s = id - P_STEP1;
            if (s >= slots(l)) return;                      // "X": not a step of the lane now
            switch (kind()) {
            case K_LEVEL:                                   // a step without an instrument has no level
                if (m_cursor[l][s])
                    m_vel[l][s].store(uint8_t(clampi(step_level(l, s) + d, 0, kLevels - 1)), std::memory_order_relaxed);
                break;
            case K_OCC:                                     // nor an occurrence
                if (m_cursor[l][s]) {
                    m_occ_cursor[l][s] = uint8_t(clampi(m_occ_cursor[l][s] + d, 0, kOccs - 1));
                    check_occ(l, s);
                }
                break;
            default:
                m_cursor[l][s] = uint8_t(clampi(m_cursor[l][s] + d, 0, Catalog::programs(family(l))));
                check_inst(l, s);
            }
        } else if (id == P_FAMILY) {
            const int f = clampi(m_family_cursor[l] + d, 0, Catalog::kFamilies - 1);
            m_family_cursor[l] = uint8_t(f);
            if (!family_taken(l, f) && f != family(l)) set_family(l, f);
        } else if (id == P_SLOTS) {
            const int n = clampi(slots(l) + d, 1, kSteps);
            if (n != slots(l)) {
                m_slots[l].store(uint8_t(n), std::memory_order_relaxed);
                recheck_all();                              // which steps sound together changed
            }
        } else if (id == P_DECAY) {
            m_decay[l].store(int8_t(clampi(decay(l) + d, -kDecayMax, kDecayMax)), std::memory_order_relaxed);
        } else if (id == P_TONE) {
            if (kind() == K_LEVEL)
                m_level[l].store(uint8_t(clampi(level(l) + d, 0, kLevelMax)), std::memory_order_relaxed);
            else
                m_tone[l].store(int8_t(clampi(tone(l) + d, kToneMin, kToneMax)), std::memory_order_relaxed);
        }
    }

    // The step plays what its knob points at, if the Policy allows it with
    // the step's occurrence.
    void check_inst(int lane, int s) {
        const int code = m_cursor[lane][s];
        const bool ok = !code || Policy::allows(*this, lane, s, family(lane), code, occ(lane, s));
        m_steps[lane][s].store(uint8_t(ok ? code : 0), std::memory_order_relaxed);
    }

    // The step takes the occurrence its knob points at, if the Policy allows
    // it with the step's instrument; refused, the step plays plain.
    void check_occ(int lane, int s) {
        const int o = m_occ_cursor[lane][s], code = step(lane, s);
        const bool ok = !code || Policy::allows(*this, lane, s, family(lane), code, o);
        m_occ[lane][s].store(uint8_t(ok ? o : O_ALWAYS), std::memory_order_relaxed);
    }

    bool family_taken(int lane, int f) const {
        for (int l = 0; l < kLanes; ++l)
            if (l != lane && family(l) == f) return true;
        return false;
    }

    // A new family keeps the steps' positions: a step that is on stays on,
    // on the same program number if the family has it, else its last; each
    // is checked again against the Policy.  The steps are switched off while
    // the family changes, so a gate meanwhile plays nothing rather than a
    // program of the wrong family.
    void set_family(int lane, int f) {
        for (int s = 0; s < kSteps; ++s) m_steps[lane][s].store(0, std::memory_order_relaxed);
        m_family[lane].store(uint8_t(f), std::memory_order_relaxed);
        const int n = Catalog::programs(f);
        for (int s = 0; s < kSteps; ++s) {
            if (m_cursor[lane][s] > n) m_cursor[lane][s] = uint8_t(n);
            check_inst(lane, s);
        }
    }

    // A person turns one knob at a time; a program load sets them all.
    bool in_restore(uint8_t id, uint64_t t) {
        if (t - m_set_last_us > kBurstGapUs) {
            m_group_start_us = t;
            m_group_knobs = 0;
            m_group_restore = false;
            m_snapshot_taken = false;
        }
        m_set_last_us = t;
        m_group_knobs |= 1u << id;
        int knobs = 0;
        for (uint32_t m = m_group_knobs; m; m &= m - 1) ++knobs;
        const bool after_preset = t - m_preset_us < kPresetRestoreUs;
        if (!m_group_restore && (knobs >= kBurstKnobs || after_preset)) {
            m_group_restore = true;
            if (m_snapshot_taken) restore_snapshot();   // that first "turn" was the restore
        }
        return m_group_restore;
    }

    void take_snapshot() {
        for (int l = 0; l < kLanes; ++l) {
            m_snap.family[l] = uint8_t(family(l));
            m_snap.family_cursor[l] = m_family_cursor[l];
            m_snap.level[l] = uint8_t(level(l));
            m_snap.slots[l] = uint8_t(slots(l));
            m_snap.decay[l] = int8_t(decay(l));
            m_snap.tone[l] = int8_t(tone(l));
            for (int s = 0; s < kSteps; ++s) {
                m_snap.steps[l][s] = uint8_t(step(l, s));
                m_snap.cursor[l][s] = m_cursor[l][s];
                m_snap.vel[l][s] = uint8_t(step_level(l, s));
                m_snap.occ[l][s] = uint8_t(occ(l, s));
                m_snap.occ_cursor[l][s] = m_occ_cursor[l][s];
            }
        }
    }

    void restore_snapshot() {
        for (int l = 0; l < kLanes; ++l) {
            m_family[l].store(m_snap.family[l], std::memory_order_relaxed);
            m_family_cursor[l] = m_snap.family_cursor[l];
            m_level[l].store(m_snap.level[l], std::memory_order_relaxed);
            m_slots[l].store(m_snap.slots[l], std::memory_order_relaxed);
            m_decay[l].store(m_snap.decay[l], std::memory_order_relaxed);
            m_tone[l].store(m_snap.tone[l], std::memory_order_relaxed);
            for (int s = 0; s < kSteps; ++s) {
                m_steps[l][s].store(m_snap.steps[l][s], std::memory_order_relaxed);
                m_cursor[l][s] = m_snap.cursor[l][s];
                m_vel[l][s].store(m_snap.vel[l][s], std::memory_order_relaxed);
                m_occ[l][s].store(m_snap.occ[l][s], std::memory_order_relaxed);
                m_occ_cursor[l][s] = m_snap.occ_cursor[l][s];
            }
        }
    }

    // The lanes (written by knob calls, read by gates and displays)
    std::atomic<uint8_t> m_steps[kLanes][kSteps];   // what plays: program + 1, 0 = off
    std::atomic<uint8_t> m_vel[kLanes][kSteps];     // the step's level, 0-10
    std::atomic<uint8_t> m_occ[kLanes][kSteps];     // the occurrence it plays with
    std::atomic<uint8_t> m_family[kLanes];
    std::atomic<uint8_t> m_level[kLanes];           // the lane's level, per cent
    std::atomic<uint8_t> m_slots[kLanes];
    std::atomic<int8_t>  m_decay[kLanes];
    std::atomic<int8_t>  m_tone[kLanes];
    std::atomic<bool>    m_fill;
    std::atomic<uint8_t> m_pause;                   // the start pause, bars
    uint8_t m_view;

    // What the knobs point at (knob thread only): a step's chosen code and
    // occurrence, even when the Policy refused them (m_steps then 0, m_occ
    // Always: "!!!"); the family browsed, even when the other lane plays it.
    uint8_t m_cursor[kLanes][kSteps];
    uint8_t m_occ_cursor[kLanes][kSteps];
    uint8_t m_family_cursor[kLanes];

    // Knob reading
    int32_t m_last_set[kNumParams];
    int32_t m_last_get[kNumParams];
    bool    m_asked[kNumParams];

    // The restore guard
    uint64_t m_set_last_us, m_preset_us, m_group_start_us;
    uint32_t m_group_knobs;
    bool     m_group_restore, m_snapshot_taken;
    struct Snapshot {
        uint8_t steps[kLanes][kSteps], cursor[kLanes][kSteps], vel[kLanes][kSteps];
        uint8_t occ[kLanes][kSteps], occ_cursor[kLanes][kSteps];
        uint8_t family[kLanes], family_cursor[kLanes], level[kLanes], slots[kLanes];
        int8_t  decay[kLanes], tone[kLanes];
    } m_snap;

    // The clock (gate thread; reset may come from the audio thread)
    std::atomic<bool> m_restart;
    uint32_t m_gate;
    uint8_t  m_pos[kLanes];

    // Displays
    char   m_text[kNumParams][kTextLen];
    Bitmap m_overview[kOverviewKnobs];
};

}  // namespace brq
