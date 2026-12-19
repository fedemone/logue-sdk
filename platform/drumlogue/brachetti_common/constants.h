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
// kPunchHoldMs, kPunchBodyMs, kHumanTouchSeed, kInvHalfU24, kTouch*, kPlayAsBefore, kHumanTouchOn,
// kRollGlue*, kRollTouch*, kRollHand*, kRollLag*, kStrikeKeep, kAccent*, kClip*,
// kUserBurstUs, kUserQuietUs, kKnobTextFit.
#include <cstddef>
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

// ── Punch: the transient shaper's defaults (voice_layers.h) ─────────────────
constexpr float kPunchHoldMs = 5.0f;    // the attack passes untouched this long
constexpr float kPunchBodyMs = 15.0f;   // then the body drops with this time constant

// ── Human touch (voice_layers.h) ────────────────────────────────────────────
constexpr uint32_t kHumanTouchSeed = 0x2545F491u;    // any non-zero xorshift32 seed
constexpr float    kInvHalfU24     = 2.0f / 16777216.0f;   // 24 random bits -> [0, 2)
// Every family's strike, within these ranges (triangular: most strikes near
// the middle): its velocity, its level and its hit position (HitPos units).
constexpr float    kTouchVel       = 0.06f;    // ± 6 %
constexpr float    kTouchGainDb    = 0.6f;     // ± 0.6 dB
constexpr float    kTouchHit       = 0.05f;    // ± 0.05

// ── The strike's feel: merge, human touch, accent (voice_layers.h) ─────────
// BRC_PLAY_AS_BEFORE builds the units as they played before the three came:
// no merge of a restrike into a ringing voice, no human touch where a family
// had none, no accent.  Only the equivalence checks set it (run_equiv.sh,
// arm_equiv.sh: they compare with the original, which has none of the
// three); the drumlogue build never does.
#ifdef BRC_PLAY_AS_BEFORE
constexpr bool kPlayAsBefore = true;
#else
constexpr bool kPlayAsBefore = false;
#endif
// BRC_NO_TOUCH builds every strike alike (no human touch) for the tools
// that compare two strikes (restrike_check.py); the drumlogue build never
// sets it.
#ifdef BRC_NO_TOUCH
constexpr bool kHumanTouchOn = false;
#else
constexpr bool kHumanTouchOn = true;
#endif
// A stroke on the same note within kRollGlueSec of the one before is a
// roll's (a ratchet's): its attack is GLUED, driven into the master stage's
// soft clip (MasterStage::accent, at kRollGlue), so the master limiter does
// not duck the ring under every stroke — the ratchet's cut.  0.1 s holds a
// two-hit ratchet from 75 bpm up, and leaves a 16th-note groove (0.107 s
// at 140 bpm) as it was.  The first stroke of a roll keeps its full crest.
constexpr float    kRollGlueSec     = 0.1f;
constexpr uint32_t kRollGlueSamples = (uint32_t)(kRollGlueSec * kSampleRate);
constexpr float    kRollGlue        = 1.0f;
constexpr float    kRollClip        = 2.0f;
// A ratchet's strokes after its first (RollClock::stroke) vary more than
// single strikes, as a player's fast strokes do (strike_feel): a wider human
// touch, triangular as the single strike's ...
constexpr float    kRollTouchVel    = 0.15f;   // ± 15 %
constexpr float    kRollTouchGainDb = 1.5f;    // ± 1.5 dB (the most exp2_near0 takes: HumanTouch::roll)
constexpr float    kRollTouchHit    = 0.10f;   // ± 0.10 (HitPos units)
// ... from two hands: the second hand's strokes (the odd ones) land
// kRollHandHit off the first hand's spot, kRollHandVel as hard ...
constexpr float    kRollHandHit     = 0.05f;
constexpr float    kRollHandVel     = 0.92f;
// ... and a little late: 0 to kRollLagSec after the sequencer's tick, most
// near the middle (RingOver holds the stroke back).
constexpr float    kRollLagSec      = 0.003f;
constexpr float    kRollLagSamples  = kRollLagSec * kSampleRate;
// Of a ring struck again, this share of its motion goes on under the new
// stroke (the stick's contact damps the rest), and the two add as energies:
// a roll of even strokes settles at most 1 / sqrt(1 - kStrikeKeep^2) above
// one stroke (+2.9 dB at 0.7), whatever the strokes' timing against the
// ring's own period.
constexpr float kStrikeKeep = 0.7f;
// The accent: a strike above kAccentFrom (the incoming velocity, 0..1; MIDI
// 100 is 0.79, so a plain hit is no accent) is a harder
// hit, growing as the square of the way to 1.  At full accent: kAccentGainDb
// louder, kAccentTone brighter (Tone-knob units), and its attack driven into
// the master stage's soft clip (MasterStage::accent): the master limiter
// would take a louder attack straight back off, and duck the body under it
// for longer, so the hit would only get quieter where it should smash.  The
// clip holds the attack's peak at about kAccentClip at the limiter's input
// for kAccentDriveMs, then fades back to clean over kAccentFadeMs.
constexpr float kAccentFrom    = 0.8f;
constexpr float kAccentSpan    = 1.0f / (1.0f - kAccentFrom);
constexpr float kAccentGainDb  = 6.0f;
constexpr float kAccentTone    = 6.0f;
constexpr float kAccentClip    = 1.0f;
constexpr float kAccentDriveMs = 10.0f;
constexpr float kAccentFadeMs  = 5.0f;
// A unit whose voices share one Tone stage (BrcKernel's kettles) fades the
// accent's brightness out over this, and drops it once under kAccentToneOff.
constexpr float kAccentToneSec = 0.5f;
constexpr float kAccentToneOff = 0.01f;
// The accent's clip curve, tanh(u) ≈ u·(kClipPadeA + u²) / (kClipPadeA +
// kClipPadeB·u²): the rational (Padé) fit, which reaches exactly 1, with zero
// slope, at u = ±kClipRange, and is held at ±1 beyond it.
constexpr float kClipPadeA = 27.0f;
constexpr float kClipPadeB = 9.0f;
constexpr float kClipRange = 3.0f;

// ── The player's files (user_files.h) ───────────────────────────────────────
// A program load sets every knob in a row (the drumlogue does: Braquetti's
// PLAN.md, finding 4).  A set that comes within kUserBurstUs of a set of
// another knob is part of such a burst, not a player's turn, so Action does
// not save on it.  Within kUserQuietUs after a burst a file preset's load is
// skipped (the program's own knobs win), and within kUserQuietUs after a
// preset load Action does not save.
constexpr uint64_t kUserBurstUs = 5000;     // µs
constexpr uint64_t kUserQuietUs = 250000;   // µs

// ── The panel's texts (offset_text.h) ───────────────────────────────────────
// The drumlogue shows about 8 characters of a knob's text, fewer of wide
// ones: it cuts by width (Braquetti's PLAN.md, finding 2: eight capitals
// were cut to five and ".."; on the offset knobs "ClsTub+1" showed whole,
// "ClsTub+3" and "4300+100" were cut).  An offset knob's text keeps to
// kKnobTextFit characters ("--- +25"), which every 7-character text tried
// showed whole.
constexpr size_t kKnobTextFit = 7;

}  // namespace brc
