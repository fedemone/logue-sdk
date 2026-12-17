#pragma once
/**
 * @file constants.h
 * @brief Central constants for the NeonLabirinto reverb.
 *
 * Every number the engine's code uses that is not a factory preset's own
 * value (those are k_presets[], NeonAdvancedLabirinto.h) lives here, named for
 * what it is.  Look here before writing a number into the code; add it here
 * if it is missing.  See CODING_GUIDE.md at the repository root.
 */

// ============================================================================
// Routing modes (the PILL parameter)
// ============================================================================
// Size every table indexed by the mode with k_pillar_count and bound PILL with
// it, so a new mode is one line here (plus its row in each table, which the
// compiler then asks for).
enum pillar_t : int {
    k_pillar_sparse = 0,   // 2 channels reach the output, folded to mono
    k_pillar_pingpong,     // the banks swap every bounce
    k_pillar_stone,        // 6 channels
    k_pillar_full,         // all 8 channels
    k_pillar_shimmer,      // all 8 + frequency-shifted re-injection
    k_pillar_hall,         // all 8 + early reflections and input diffusion (cinema)
    k_pillar_count
};

// Number of FDN channels (must be multiple of 4 for NEON)
#define FDN_CHANNELS 8

// Delay line ring buffer; a power of two so wrapping is a mask.
// It costs BUFFER_SIZE * FDN_CHANNELS * 4 bytes, so the size is worth being
// honest about: 2^16 spent 2 MB holding a delay nothing could reach. 2^15 is
// 0.68 s at 48 kHz, against a longest reachable delay of one ping-pong bank at
// PINGPONG_MAX_MS * PINGPONG_MAX_SPREAD = 0.57 s. See the static assert below.
#define BUFFER_SIZE 32768  // 2^15
#define BUFFER_MASK (BUFFER_SIZE - 1)
#define FREQ_MAX_DIV_MIN (18.333f)
#define PREDELAY_BUFFER_SIZE 16384  // ~341ms at 48kHz
#define PREDELAY_MASK (PREDELAY_BUFFER_SIZE - 1)
#define NEON_LANES  (4)

// Mid-band RT60 range that TIME maps onto (seconds, exponential).
#define RT60_MIN_S   (0.25f)
#define RT60_MAX_S   (10.0f)
#define RT60_RATIO   (RT60_MAX_S / RT60_MIN_S)

// Ping-pong (PILL=1) bounce time range in milliseconds, set by BNCE. The
// bounce period is the delay-line length of one bank, so this directly sets how
// fast the tail jumps between speakers.
#define PINGPONG_MIN_MS   (60.0f)
#define PINGPONG_MAX_MS   (500.0f)
// Longest multiplier in the per-bank spread table in updateDelayTimes(), i.e.
// the longest delay line the engine can ever ask for is
// PINGPONG_MAX_MS * PINGPONG_MAX_SPREAD.
#define PINGPONG_MAX_SPREAD (1.147f)

// Limiter knee. Below this level the transfer is exactly y = x; above it the
// excess is soft-clipped, saturating at kLimitThreshold + (2/3)*(1-threshold).
// A knee matters here: the previous x/(1+|x|) limiter had no linear region at
// all, so it shortened the reverb tail in proportion to how loud it was.
#define kLimitThreshold (0.8f)
#define kLimitCeiling   (kLimitThreshold + 0.6666667f * (1.0f - kLimitThreshold))

// Delay-time slew coefficient, applied once per 4-sample block (~40 ms glide).
// Retuning the ping-pong bounce time therefore bends pitch like tape instead of
// clicking, matching the pre-delay behaviour.
#define DELAY_SLEW_COEFF (0.002f)

// Gain slew coefficient, also applied once per 4-sample block (~10 ms time
// constant, settling in ~50 ms). Gains reach their target faster than delay
// lengths because a gain change carries no pitch artifact to hide — the glide
// only has to outrun the ear's click threshold.
#define GAIN_SLEW_COEFF (0.008f)

// How fast the ping-pong input hands over from one bank to the other, applied
// once per 4-sample block. This one has to settle well inside a single bounce —
// at the fastest bounce (60 ms) that is 720 blocks, so a ~4 ms handover spends
// 93% of the period committed to one side. Slower and both banks are fed at
// once and the alternation washes out; faster and the handover is a step.
#define BANK_SWING_COEFF (0.02f)

// Bounce times per input-bank handover, redrawn at every handover. The range is
// centred a little above one bounce and is wide enough that no note grid can
// stay in step with it. See slewGains().
#define BANK_SWING_MIN (0.7f)
#define BANK_SWING_MAX (1.6f)

// Ceiling on how fast a delay length may move, in samples per sample. The read
// pointer runs at (1 - this) to (1 + this) times normal speed while a delay
// glides, so 0.5 bounds the tape bend to an octave down / a fifth up and keeps
// the pointer from ever stalling or reversing. See slewDelayTimes().
#define DELAY_MAX_RATE (0.5f)

// How much of the crystal bandpass is summed onto the unity dry path. The
// stage peaks at 1 + this, and the whole feedback loop is then scaled by
// 1/(1 + this) so the peak's round trip stays at unity — so this is not a
// character knob, it is a trade of broadband decay against resonant contrast,
// and the contrast is the half that compounds. See CRYSTAL_RESONANCE in
// colourPeakGain() and applyColour4().
#define CRYSTAL_RESONANCE (0.12f)

// How quickly the glide rate itself may change, per block. Ramps the tape bend
// in and out over ~4 ms so its start and end are not kinks.
#define DELAY_RATE_EASE (0.02f)

// ============================================================================
// Hall routing (PILL = k_pillar_hall)
// ============================================================================
#define HALL_ER_SIZE  8192              // 170 ms of pre-delayed input, a power of two
#define HALL_ER_MASK  (HALL_ER_SIZE - 1)
#define HALL_ER_TAPS  16
#define HALL_AP_SIZE  1024              // each diffuser's line (the longest is 611 samples)
#define HALL_AP_MASK  (HALL_AP_SIZE - 1)
#define HALL_AP_COUNT 12                // 2 per side on the reflections, 4 on the tail's input,
                                        // 2 per side on the tail's output
// The reflections' level against the tail, and their air absorption
// (1 - e^(-2 pi 5500 / 48000)).  0.6: the reflections fuse the hit into the
// room, the tail carries it (0.8 put the reflections ahead, a hall heard
// from the front row).
#define HALL_ER_LEVEL (0.6f)
// cinema's wet trim (its colour is wood's, but its level is its own): puts its
// peak on a hit where the other presets' are (the level check in the tests).
#define CINEMA_MAKEUP (3.07f)
#define HALL_ER_LP    (0.51324f)
// How the network's input is made in hall routing: the source, and the
// reflections (which is what makes the tail bloom).  Fed this hot, the tail
// fills the gaps between the hits and glues them into one performance
// (0.6 / 0.25 left them standing apart, the hall far behind them).
#define HALL_SRC_SEND (1.2f)
#define HALL_ER_SEND  (0.9f)
// The hall's input, before the reflections and the tail: a high-pass at
// 150 Hz (second-order Butterworth, the coefficients of the bilinear
// transform at 48 kHz: K = tan(pi 150 / 48000), b0 = 1 / (1 + sqrt(2) K + K^2),
// b1 = -2 b0, b2 = b0, a1 = 2 (K^2 - 1) b0, a2 = (1 - sqrt(2) K + K^2) b0).
// A mixing engineer's reverb send cuts the lows (150-250 Hz) for the same
// reason: fed a kick's or a taiko's 40-100 Hz, the hall rang it for
// seconds under every hit, which is a long, muddy, dark tail rather than
// a warm one.  150 keeps the drums' 125-500 Hz body in the room.
#define HALL_IN_HP_B0 (0.98621190f)
#define HALL_IN_HP_B1 (-1.97242379f)
#define HALL_IN_HP_A1 (-1.97223377f)
#define HALL_IN_HP_A2 (0.97261399f)
// Below this the hall blend counts as off and the stage does not run.
#define HALL_BLEND_OFF (0.0001f)
