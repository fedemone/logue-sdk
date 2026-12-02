#pragma once
// Brachetti common library — the constants: every number the library's code
// uses that is not one preset's own value (those live in each family's
// presets.h tables).  Before writing a number into code, look for it here (and
// in the family's own constants.h); if it is missing, add it here, named for
// what it is, with its unit.  See CODING_GUIDE.md at the repository root.
//
// dsp_math.h includes this file, so every unit that includes the library has
// these.  Brachetti's families.h must keep it in its pre-include list.
//
// Provides: kSampleRate, kInvSampleRate, kMsToSec, kPi, kNyquistGuard,
// kLn0001, kSilence, kInvDbPerDoubling, kSqrt3, kLn2, kInv6, kHitPos*, kContact*,
// kHumanTouchSeed, kInvHalfU24.
#include <cstdint>

namespace brc {

// ── The platform ────────────────────────────────────────────────────────────
constexpr float kSampleRate    = 48000.0f;          // the drumlogue runs at 48 kHz only
constexpr float kInvSampleRate = 1.0f / 48000.0f;   // multiply by this; do not divide by kSampleRate
constexpr float kMsToSec       = 0.001f;
constexpr float kPi            = 3.14159265f;
constexpr float kNyquistGuard  = 0.45f;             // the highest frequency a layer is tuned to, × kSampleRate

// ── Levels and decays ───────────────────────────────────────────────────────
constexpr float kLn0001           = -6.907755279f;          // ln(0.001): a T60 is a -60 dB decay
constexpr float kSilence          = 1e-5f;                  // below this a layer counts as finished
constexpr float kInvDbPerDoubling = 1.0f / 6.0205999f;      // dB -> log2 of a gain (20 log10 2 dB per doubling)
constexpr float kSqrt3            = 1.7320508f;             // a uniform [-1, 1) draw's RMS is 1 / sqrt(3)
constexpr float kLn2              = 0.69314718f;            // ln 2: 2^x = e^(x ln 2)
constexpr float kInv6             = 1.0f / 6.0f;            // the cubic term of a Taylor series

// ── Strike position (nudge_hit_pos; strike_modal's HitPos) ──────────────────
// How far a strike off its position may scale the fundamental and the upper
// modes (the feed per mode is kHitPosFeed, modal_bank.h).
constexpr float kHitPosFundMin = 0.08f;
constexpr float kHitPosFundMax = 2.4f;
constexpr float kHitPosModeMin = 0.05f;
constexpr float kHitPosModeMax = 9.0f;

// ── Contact: a physical strike (voice_layers.h) ─────────────────────────────
constexpr float kContactMinSamples  = 2.0f;         // the shortest force pulse
constexpr float kContactDcCoef      = 0.00522232f;  // 1 - e^(-2 pi 40 / 48000): the thud's 40 Hz DC blocker
constexpr float kContactDcTailSec   = 0.020f;       // the DC blocker settles (5 tau) before the layer stops
constexpr float kContactRingTail    = 1.2f;         // the layer runs this many knock T60s past the pulse
constexpr float kContactGrainHzMs   = 4000.0f;      // the grain's low-pass sits at 4 / contact time: 4000 Hz·ms
constexpr float kContactMinMs       = 0.05f;        // the shortest contact the grain's cutoff is computed for
constexpr float kContactSoftStretch = 0.3f;         // the softest strike touches 1 + this times longer than the hardest

// ── Human touch (voice_layers.h) ────────────────────────────────────────────
constexpr uint32_t kHumanTouchSeed = 0x2545F491u;    // any non-zero xorshift32 seed
constexpr float    kInvHalfU24     = 2.0f / 16777216.0f;   // 24 random bits -> [0, 2)

}  // namespace brc
