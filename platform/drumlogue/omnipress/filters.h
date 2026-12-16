#pragma once

/**
 * @file filters.h
 * @brief NEON-optimized filters for sidechain processing
 *
 * Includes:
 * - Sidechain HPF (Biquad, Transposed Direct Form II)
 * - Envelope detector (Peak / RMS / Blend, sample-accurate ballistics)
 * - Shelving filters for the Overlord tone stack
 * - linear_to_db for the threshold comparisons
 */

#include <arm_neon.h>
#include <math.h>
#include "constants.h"
#include "float_math.h"

/* ---------------------------------------------------------------------------
 * 0. A BIQUAD FOUR SAMPLES AT A TIME
 *
 * A biquad is recursive, so the obvious code runs its four samples one after
 * the other -- twenty scalar operations in a chain, each waiting for the one
 * before, and on the A7 every value round-trips through memory to get from
 * the NEON registers to the VFP ones and back.  But over a block the filter is
 * linear in what goes in: each output is a fixed combination of the four
 * inputs (the impulse response, h) and of the two state values it starts from
 * (the response to the state alone, g).  So
 *
 *     y[n] = sum_k h[n-k] x[k]  +  g1[n] z1  +  g2[n] z2,      n = 0..3
 *
 * is six vector multiply-accumulates with no chain between the samples, and
 * the state the next block starts from is the transposed direct form II's own
 * update applied to the last two samples.  This is the same filter, not an
 * approximation: the two forms differ only in the order the rounding happens.
 * --------------------------------------------------------------------------- */

typedef struct {
    float32x4_t x_col[NEON_LANES];  // y[0..3] from x[k]: columns of the Toeplitz matrix of h
    float32x4_t z_col[2];           // y[0..3] from the incoming z1 and z2
    float32x2_t x3_to_z;            // [b1 b2]: the last input into the outgoing [z1 z2]
    float32x2_t y3_to_z;            // [a1 a2]: the last output into it
    float32x2_t x2_to_z1;           // [b2 0]:  the input before it, into z1 only
    float32x2_t y2_to_z1;           // [a2 0]:  the output before it, into z1 only
} biquad_block_t;

/**
 * The block matrices of the transposed-direct-form-II biquad (b0 b1 b2 a1 a2,
 * a0 = 1).  The responses are run in double, so the coefficients that reach
 * the filter are the exact products of the float coefficients, rounded once.
 */
static inline void biquad_block_design(biquad_block_t* k, float b0, float b1, float b2,
                                       float a1, float a2) {
    double h[NEON_LANES], g[NEON_LANES];
    {   // impulse response: x = [1 0 0 0], state at rest
        double z1 = 0.0, z2 = 0.0;
        for (int n = 0; n < NEON_LANES; ++n) {
            const double x = (n == 0) ? 1.0 : 0.0;
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            h[n] = y;
        }
    }
    {   // response to z1 = 1 alone; the response to z2 = 1 is the same, a sample later
        double z1 = 1.0, z2 = 0.0;
        for (int n = 0; n < NEON_LANES; ++n) {
            const double y = z1;
            z1 = -a1 * y + z2;
            z2 = -a2 * y;
            g[n] = y;
        }
    }
    for (int col = 0; col < NEON_LANES; ++col) {
        float c[NEON_LANES];
        for (int n = 0; n < NEON_LANES; ++n) c[n] = (n >= col) ? (float)h[n - col] : 0.0f;
        k->x_col[col] = vld1q_f32(c);
    }
    const float g1[NEON_LANES] = { (float)g[0], (float)g[1], (float)g[2], (float)g[3] };
    const float g2[NEON_LANES] = { 0.0f, (float)g[0], (float)g[1], (float)g[2] };
    k->z_col[0] = vld1q_f32(g1);
    k->z_col[1] = vld1q_f32(g2);
    const float xz[2] = { b1, b2 }, yz[2] = { a1, a2 }, xz1[2] = { b2, 0.0f }, yz1[2] = { a2, 0.0f };
    k->x3_to_z  = vld1_f32(xz);
    k->y3_to_z  = vld1_f32(yz);
    k->x2_to_z1 = vld1_f32(xz1);
    k->y2_to_z1 = vld1_f32(yz1);
}

/** Four consecutive samples through the biquad; *z is [z1 z2], carried between blocks. */
fast_inline float32x4_t biquad_block_tick(const biquad_block_t* k, float32x2_t* z, float32x4_t x) {
    const float32x2_t xl = vget_low_f32(x), xh = vget_high_f32(x);
    float32x4_t y = vmulq_lane_f32(k->x_col[0], xl, 0);
    y = vmlaq_lane_f32(y, k->x_col[1], xl, 1);
    y = vmlaq_lane_f32(y, k->x_col[2], xh, 0);
    y = vmlaq_lane_f32(y, k->x_col[3], xh, 1);
    y = vmlaq_lane_f32(y, k->z_col[0], *z, 0);
    y = vmlaq_lane_f32(y, k->z_col[1], *z, 1);
    // z2' = b2 x3 - a2 y3;  z1' = b1 x3 - a1 y3 + (b2 x2 - a2 y2)
    const float32x2_t yh = vget_high_f32(y);
    float32x2_t s = vmul_lane_f32(k->x3_to_z, xh, 1);
    s = vmls_lane_f32(s, k->y3_to_z, yh, 1);
    s = vmla_lane_f32(s, k->x2_to_z1, xh, 0);
    s = vmls_lane_f32(s, k->y2_to_z1, yh, 0);
    *z = flush_denormal_neon_d(s);
    return y;
}

/* ---------------------------------------------------------------------------
 * 1. SIDECHAIN HPF - 12dB/oct Bessel for clean sidechain
 * --------------------------------------------------------------------------- */

typedef struct {
    float32x2_t z;             // [z1 z2], transposed direct form II
    biquad_block_t blk;        // the filter, four samples at a time
    float b0, b1, b2, a1, a2; // Biquad coefficients
    float cutoff_hz;
    float sample_rate;
} sidechain_hpf_t;


/**
 * Initialize sidechain HPF (Bessel for clean phase response)
 * Called also at setParameter()
 */
fast_inline void sidechain_hpf_init(sidechain_hpf_t* f, float cutoff, float sr) {
    f->cutoff_hz = cutoff;
    f->sample_rate = sr;
    f->z = vdup_n_f32(0.0f);

    // Digital angular frequency for coefficient calculation
    float w0 = 2.0f * M_PI * cutoff / sr;
    float cos_w0 = cosf(w0);
    float sin_w0 = sinf(w0);
    float Q = 0.5f;  // Bessel Q

    // Calculate alpha
    float alpha = sin_w0 / (2.0f * Q);  // TODO: review this, as with current settings this division is doing nothing (2.0 * 0.5)

    // Biquad coefficients (normalized)
    f->b0 = (1.0f + cos_w0) * 0.5f;
    f->b1 = -(1.0f + cos_w0);
    f->b2 = f->b0;
    f->a1 = -2.0f * cos_w0;
    f->a2 = 1.0f - alpha;

    // Normalize by a0 = 1 + alpha
    float a0 = 1.0f + alpha;
    f->b0 /= a0;
    f->b1 /= a0;
    f->b2 /= a0;
    f->a1 /= a0;
    f->a2 /= a0;
    biquad_block_design(&f->blk, f->b0, f->b1, f->b2, f->a1, f->a2);
}

// Process 4 consecutive mono samples through the sidechain HPF.  This used to
// run them one after the other in scalar code (store, four dependent biquad
// steps, two compare-and-branch denormal flushes, reload); the block form
// computes the same four outputs at once -- see biquad_block_t.
fast_inline float32x4_t sidechain_hpf_process(sidechain_hpf_t* f, float32x4_t in) {
    return biquad_block_tick(&f->blk, &f->z, in);
}

/** Zero the filter's delay line, keeping its coefficients. */
fast_inline void sidechain_hpf_clear(sidechain_hpf_t* f) {
    f->z = vdup_n_f32(0.0f);
}

/**
 * Update cutoff frequency (recalculates coefficients for smooth transition)
 */
fast_inline void sidechain_hpf_set_cutoff(sidechain_hpf_t* f, float cutoff) {
    if (fabsf(cutoff - f->cutoff_hz) > 1.0f) {
        // Recompute coefficients only; preserve filter state to avoid click.
        float sr = f->sample_rate;
        f->cutoff_hz = cutoff;
        float w0 = 2.0f * M_PI * cutoff / sr;
        float cos_w0 = cosf(w0);
        float sin_w0 = sinf(w0);
        float Q = 0.5f;
        float alpha = sin_w0 / (2.0f * Q);
        float a0 = 1.0f + alpha;
        f->b0 = (1.0f + cos_w0) * 0.5f / a0;
        f->b1 = -(1.0f + cos_w0) / a0;
        f->b2 = f->b0;
        f->a1 = -2.0f * cos_w0 / a0;
        f->a2 = (1.0f - alpha) / a0;
        biquad_block_design(&f->blk, f->b0, f->b1, f->b2, f->a1, f->a2);
    }
}

/* ---------------------------------------------------------------------------
 * 2. ENVELOPE DETECTOR - Peak/RMS with selectable mode
 * --------------------------------------------------------------------------- */

#define DETECT_MODE_PEAK 0
#define DETECT_MODE_RMS  1
#define DETECT_MODE_BLEND 2

// Scalar state: the histories below are updated once per sample, in order.
// They used to be float32x4_t, which gave each of the 4 lanes its own detector
// advanced once per block — so a coefficient derived for 48 kHz was applied at
// 12 kHz and every time constant ran 4x long, with the lanes free to diverge.
typedef struct {
    float rms_accum;             // Running mean square
    float env_state;             // Smoothed envelope (linear)
    float rms_alpha;             // Per-sample coefficient of the RMS window
    float rms_keep, rms_keep2;   // 1 - rms_alpha, and its square (one_pole_prefix)
    float32x4_t rms_keep_pow;    // [k k^2 k^3 k^4]: what the block keeps of the last mean square
    uint32_t hold_counter;       // Samples left to hold before releasing
    uint32_t hold_samples;       // Hold length in samples
    uint8_t mode;                // Detection mode
    float attack_coeff;          // Attack smoothing
    float release_coeff;         // Release smoothing
    float sample_rate;
} envelope_detector_t;

/**
 * Four steps of a one-pole recursion at once: y[n] = u[n] + k y[n-1], from
 * y[-1] = lane 3 of y_prev.  Recursive doubling -- add k times the input one
 * sample back, then k^2 times that two samples back -- leaves
 * u[n] + k u[n-1] + k^2 u[n-2] + k^3 u[n-3], and the history comes in through
 * k_pow = [k k^2 k^3 k^4].  Five vector operations instead of four dependent
 * scalar steps; the same recursion, rounded in a different order.
 */
fast_inline float32x4_t one_pole_prefix(float32x4_t u, float k, float k2, float32x4_t k_pow,
                                        float32x4_t y_prev) {
    const float32x4_t zero = vdupq_n_f32(0.0f);
    u = vmlaq_n_f32(u, vextq_f32(zero, u, 3), k);
    u = vmlaq_n_f32(u, vextq_f32(zero, u, 2), k2);
    return vmlaq_lane_f32(u, k_pow, vget_high_f32(y_prev), 1);
}

/**
 * [k k^2 k^3 k^4], for one_pole_prefix().  A vector literal, not a load from
 * an array: with a constant k (the DC blockers' poles) the compiler folds it
 * to a constant, where an array read back with vld1q was rebuilt every call.
 */
fast_inline float32x4_t one_pole_powers(float k) {
    return (float32x4_t){ k, k * k, k * k * k, (k * k) * (k * k) };
}

/**
 * Initialize envelope detector
 */
fast_inline void envelope_detector_init(envelope_detector_t* env, float sr) {
    env->rms_accum = 0.0f;
    env->env_state = 0.0f;
    env->hold_counter = 0;
    env->hold_samples = (uint32_t)(ENV_HOLD_MS * 0.001f * sr);
    env->mode = DETECT_MODE_PEAK;
    env->sample_rate = sr;

    // Default 10ms attack, 100ms release
    env->attack_coeff = ballistics_coeff(10.0f, sr);
    env->release_coeff = ballistics_coeff(100.0f, sr);
    env->rms_alpha = 1.0f - ballistics_coeff(ENV_RMS_WINDOW_MS, sr);
    env->rms_keep  = 1.0f - env->rms_alpha;
    env->rms_keep2 = env->rms_keep * env->rms_keep;
    env->rms_keep_pow = one_pole_powers(env->rms_keep);
}

/** Return the detector to silence, keeping its mode and time constants. */
fast_inline void envelope_detector_clear(envelope_detector_t* env) {
    env->rms_accum = 0.0f;
    env->env_state = 0.0f;
    env->hold_counter = 0;
}

// Set attack/release times
fast_inline void envelope_set_attack_release(envelope_detector_t* env,
                                             float attack_ms,
                                             float release_ms) {
    env->attack_coeff = ballistics_coeff(attack_ms, env->sample_rate);
    env->release_coeff = ballistics_coeff(release_ms, env->sample_rate);
}

/**
 * Make the detector a plain level follower (see DETECTOR_ATTACK_MS): ATTACK
 * and RELEASE are the Distressor's gain smoother's business, not the
 * detector's.  (Standard reads envelope_level(), which has no ballistics.)
 */
fast_inline void envelope_set_level_follower(envelope_detector_t* env) {
    envelope_set_attack_release(env, DETECTOR_ATTACK_MS, DETECTOR_RELEASE_MS);
}

// Process 4 samples through the envelope detector.  The follower runs one
// sample at a time so the attack/release coefficients mean what they say.
//
// Peak mode used to latch: a hold counter incremented once per block, so the
// "10ms hold" was really 417 ms, and when it expired it applied a single 0.999
// step before resetting — about 0.009 dB of decay per 417 ms. The envelope
// could rise but effectively never fell, so gain reduction never recovered
// after a transient and the RELEASE control did nothing. Peak now rectifies and
// lets the attack/release one-pole below provide the ballistics, which is what
// makes RELEASE audible.
//
// Blend mode read peak_hold, which only the peak branch ever wrote — and a
// switch runs one branch, so it was stuck at 0 and the "blend" was 0.3x RMS,
// i.e. 10.5 dB low. It now derives peak locally like the other modes.
//
// Cost.  This was a scalar loop with the mode switch and two compare-and-branch
// steps inside it -- on the A7 each float compare that steers a branch moves
// the VFP flags to the core (VMRS) and waits for them -- and a VSQRT per
// sample in RMS and Blend.  Now the targets are found for all four samples at
// once (the mean square as one_pole_prefix, its root as one NEON estimate),
// and the follower picks attack, hold or release with NEON selects instead of
// branches.  neon_sqrtq_f32 is one Newton step past the estimate: about 2e-5
// low, 0.0002 dB, a fortieth of the 0.005 dB neon_log2q_f32 already allows
// on the same level.
fast_inline float32x4_t envelope_detect(envelope_detector_t* env,
                                        float32x4_t sidechain) {
    float32x4_t target = vabsq_f32(sidechain);
    if (env->mode == DETECT_MODE_RMS || env->mode == DETECT_MODE_BLEND) {
        // rms += a (x^2 - rms), i.e. rms[n] = a x[n]^2 + (1 - a) rms[n-1]
        const float32x4_t ms = one_pole_prefix(
            vmulq_n_f32(vmulq_f32(sidechain, sidechain), env->rms_alpha),
            env->rms_keep, env->rms_keep2, env->rms_keep_pow, vdupq_n_f32(env->rms_accum));
        env->rms_accum = flush_denormal_neon(vgetq_lane_f32(ms, 3));
        const float32x4_t root = neon_sqrtq_f32(ms);
        // Blend: peak and RMS in the SSL proportion
        target = (env->mode == DETECT_MODE_RMS)
               ? root
               : vmlaq_n_f32(vmulq_n_f32(target, ENV_BLEND_PEAK), root, ENV_BLEND_RMS);
    }

    // Rising: attack, and re-arm the hold. Falling: sit still for the hold
    // period, then release. Without the hold a peak detector sags between
    // waveform peaks, and at fast release settings that ripple modulates the
    // VCA at audio rate. This is the 10 ms hold the old code documented but
    // never actually applied.  Both lanes of each register carry the same
    // value; the selects are the old if / else if / else.
    const float32x2_t att = vdup_n_f32(env->attack_coeff);
    const float32x2_t rel = vdup_n_f32(env->release_coeff);
    const uint32x2_t hold_len = vdup_n_u32(env->hold_samples);
    float32x2_t state = vdup_n_f32(env->env_state);
    uint32x2_t hold = vdup_n_u32(env->hold_counter);
    float32x2_t out[NEON_LANES];
    const float32x2_t tl = vget_low_f32(target), th = vget_high_f32(target);
    for (int i = 0; i < NEON_LANES; ++i) {
        const float32x2_t t = (i == 0) ? vdup_lane_f32(tl, 0) : (i == 1) ? vdup_lane_f32(tl, 1)
                            : (i == 2) ? vdup_lane_f32(th, 0) : vdup_lane_f32(th, 1);
        const float32x2_t d = vsub_f32(state, t);
        const uint32x2_t rising  = vcgt_f32(t, state);
        const uint32x2_t holding = vtst_u32(hold, hold);          // hold > 0
        const float32x2_t released = vmla_f32(t, d, rel);
        state = vbsl_f32(rising, vmla_f32(t, d, att), vbsl_f32(holding, state, released));
        // holding is all ones, i.e. -1: hold - 1 while it runs, 0 stays 0
        hold = vbsl_u32(rising, hold_len, vadd_u32(hold, holding));
        out[i] = state;
    }
    env->env_state = flush_denormal_neon(vget_lane_f32(state, 0));
    env->hold_counter = vget_lane_u32(hold, 0);
    return vcombine_f32(vext_f32(out[0], out[1], 1), vext_f32(out[2], out[3], 1));
}

/**
 * What the Omnipressor detector listens to, per sample, before any ballistics:
 * the rectified key (Peak), its 50 ms RMS (RMS), or the two in the SSL
 * proportion (Blend).  The first half of envelope_detect(), without the
 * follower: the 2830's ballistics run on the dB level (omni_detect).
 */
fast_inline float32x4_t envelope_level(envelope_detector_t* env, float32x4_t sidechain) {
    const float32x4_t peak = vabsq_f32(sidechain);
    if (env->mode != DETECT_MODE_RMS && env->mode != DETECT_MODE_BLEND) return peak;
    const float32x4_t ms = one_pole_prefix(
        vmulq_n_f32(vmulq_f32(sidechain, sidechain), env->rms_alpha),
        env->rms_keep, env->rms_keep2, env->rms_keep_pow, vdupq_n_f32(env->rms_accum));
    env->rms_accum = flush_denormal_neon(vgetq_lane_f32(ms, 3));
    const float32x4_t root = neon_sqrtq_f32(ms);
    return (env->mode == DETECT_MODE_RMS)
         ? root
         : vmlaq_n_f32(vmulq_n_f32(peak, ENV_BLEND_PEAK), root, ENV_BLEND_RMS);
}

/* ---------------------------------------------------------------------------
 * THE OMNIPRESSOR DETECTOR (Eventide 2830, see OMNI_* in constants.h)
 *
 * Log first, ballistics after.  Each sample's level in dB (floored at the log
 * detector's range) charges the detector towards itself through the ATTACK
 * time constant while it is above it, and while it is below, the detector
 * falls at a constant OMNI_STEP_DB per RELEASE ms.  There is no hold.  What
 * that does:
 *
 *  - On a steady tone the detector settles where the charge it gets at each
 *    crest balances the fall between crests: on a 1 kHz sine 0.7 dB under the
 *    peak at the default 15 ms / 200 ms, 2.2 dB under at 100 ms, towards the
 *    RMS (3 dB under; the manual calls the detector "RMS responding"), and on
 *    the peak at 0.1 ms ("at 100 us ... it follows peaks").
 *  - The fall between crests is ripple on the gain, and it grows with the
 *    period: at fast RELEASE settings, compressing bass grows a grit of its
 *    own, as the hardware's does ("near-instant attack and release will
 *    generate distortion on anything with low-frequency content").
 *  - Recovery takes a time proportional to the gain change: a light dip comes
 *    back sooner than a deep one.
 * --------------------------------------------------------------------------- */
typedef struct {
    float level_db;      // the detector's capacitor, dB
    float charge;        // per sample, while the level is above it: 1 - exp(-1 / (tau fs))
    float fall_db;       // per sample, while it is below: OMNI_STEP_DB per RELEASE
} omni_detector_t;

/** The charge coefficient for ATTACK ms (90% of a step in that time). */
fast_inline float omni_charge(float attack_ms, float sr) {
    return 1.0f - ballistics_coeff(attack_ms / OMNI_ATTACK_SETTLE, sr);
}

/** The fall per sample for RELEASE ms (OMNI_STEP_DB in that time). */
fast_inline float omni_fall(float release_ms, float sr) {
    return OMNI_STEP_DB / (release_ms * 0.001f * sr);
}

fast_inline void omni_detector_set(omni_detector_t* d, float attack_ms, float release_ms, float sr) {
    d->charge  = omni_charge(attack_ms, sr);
    d->fall_db = omni_fall(release_ms, sr);
}

/** At rest the detector sits on its floor: nothing has charged it. */
fast_inline void omni_detector_clear(omni_detector_t* d) {
    d->level_db = OMNI_DET_FLOOR_DB;
}

/** A linear level in dB, floored at the detector's range. */
/**
 * dB to linear gain, four at a time, for every gain path: neon_expq_f32,
 * (1 + x/1024)^1024, which reads low by 0.05 dB at 30 dB of gain change.
 *
 * It is a chain of eleven dependent multiplies, so a shorter-chained exp2 was
 * tried here: the exponent field for 2^n and a cubic for the fraction, 0.0009
 * dB from exact, about 50 cycles end to end on the A7 against 60.  The
 * latency model (bench/a7_latency.py) put Standard 2% faster with it and
 * Multiband 6% slower -- its constants crowd the band loop's registers -- so
 * the squarings stay.
 */
fast_inline float32x4_t db_to_gain(float32x4_t db) {
    return neon_expq_f32(vmulq_n_f32(db, INV_DB_COEFF));
}

/**
 * 4x4 transpose: four vectors of [a b c d] across time into four of one lane
 * each, or back (it is its own inverse).  Two VTRNs and the D-register
 * shuffles, which cost nothing once the compiler allocates registers to suit.
 */
fast_inline float32x4x4_t transpose4_f32(const float32x4_t v[NEON_LANES]) {
    const float32x4x2_t a = vtrnq_f32(v[0], v[1]);   // [v00 v10 v02 v12] [v01 v11 v03 v13]
    const float32x4x2_t b = vtrnq_f32(v[2], v[3]);   // [v20 v30 v22 v32] [v21 v31 v23 v33]
    float32x4x4_t r;
    r.val[0] = vcombine_f32(vget_low_f32(a.val[0]),  vget_low_f32(b.val[0]));
    r.val[1] = vcombine_f32(vget_low_f32(a.val[1]),  vget_low_f32(b.val[1]));
    r.val[2] = vcombine_f32(vget_high_f32(a.val[0]), vget_high_f32(b.val[0]));
    r.val[3] = vcombine_f32(vget_high_f32(a.val[1]), vget_high_f32(b.val[1]));
    return r;
}

fast_inline void transpose4_f32(const float32x4x4_t& m, float32x4_t out[NEON_LANES]) {
    const float32x4x4_t r = transpose4_f32(m.val);
    for (int k = 0; k < NEON_LANES; ++k) out[k] = r.val[k];
}

fast_inline float32x4_t omni_level_db(float32x4_t level) {
    return vmulq_n_f32(neon_log2q_f32(vmaxq_f32(level, vdupq_n_f32(OMNI_DET_FLOOR_LIN))),
                       DB_PER_LOG2);
}

/**
 * Four samples of the detector, one at a time (it is an IIR), in a D register
 * whose two lanes carry the same value; charge or fall is a select.
 */
fast_inline float32x4_t omni_detect(omni_detector_t* d, float32x4_t level_db) {
    const float32x2_t charge = vdup_n_f32(d->charge);
    const float32x2_t fall   = vdup_n_f32(d->fall_db);
    const float32x2_t floor_ = vdup_n_f32(OMNI_DET_FLOOR_DB);
    const float32x2_t zero2  = vdup_n_f32(0.0f);
    const float32x2_t ll = vget_low_f32(level_db), lh = vget_high_f32(level_db);
    float32x2_t v = vdup_n_f32(d->level_db);
    float32x2_t out[NEON_LANES];
    for (int i = 0; i < NEON_LANES; ++i) {
        const float32x2_t l = (i == 0) ? vdup_lane_f32(ll, 0) : (i == 1) ? vdup_lane_f32(ll, 1)
                            : (i == 2) ? vdup_lane_f32(lh, 0) : vdup_lane_f32(lh, 1);
        const float32x2_t over = vsub_f32(l, v);
        const uint32x2_t rising = vcgt_f32(over, zero2);
        v = vbsl_f32(rising, vmla_f32(v, over, charge), vmax_f32(vsub_f32(v, fall), floor_));
        out[i] = v;
    }
    d->level_db = vget_lane_f32(v, 0);
    return vcombine_f32(vext_f32(out[0], out[1], 1), vext_f32(out[2], out[3], 1));
}

/**
 * The function control and the limits: the gain, in dB, for a detector level.
 * curve = [slope thresh atten_limit gain_limit], each already glided.
 */
fast_inline float32x4_t omni_gain_db(float32x4_t det_db, float32x4_t curve) {
    const float32x2_t lo = vget_low_f32(curve), hi = vget_high_f32(curve);
    float32x4_t g = vmulq_lane_f32(vsubq_f32(det_db, vdupq_lane_f32(lo, 1)), lo, 0);
    g = vmaxq_f32(g, vdupq_lane_f32(hi, 0));
    return vminq_f32(g, vdupq_lane_f32(hi, 1));
}

/* ---------------------------------------------------------------------------
 * 3. OPERATION OVERLORD TONE STACK - three shelves, both channels at once
 *
 * The standalone gain computer and attack/release smoother that used to live
 * here were never called: every mode computes its own curve inline and smooths
 * in the dB domain. The knee logic they carried now lives in
 * distressor_knee(), where it is actually reachable.
 *
 * BASS, TREBLE and PRESENCE are three RBJ shelves in series.  They used to be
 * six scalar biquads -- each channel's three, one after the other -- each
 * storing its four samples to memory, running them in a dependent scalar
 * chain, flushing its state with two compare-and-branch steps and checking its
 * coefficients with three float compares, every block: 43% of Standard's
 * render with the EQ off centre.  Left and right share every coefficient, so
 * they now run side by side in the two lanes of a NEON register, three
 * biquads instead of six, with no round trip through memory.
 * --------------------------------------------------------------------------- */

typedef enum {
    SHELF_BASS,        // low shelf,  TONE_BASS_HZ
    SHELF_TREBLE,      // high shelf, TONE_TREBLE_HZ
    SHELF_PRESENCE,    // high shelf, TONE_PRESENCE_HZ
    SHELF_COUNT,
} ShelfId;

typedef struct {
    float32x2_t z1[SHELF_COUNT], z2[SHELF_COUNT];  // [L R] delay lines (transposed DF II)
    // The coefficients in NEON registers, used by lane: as plain floats each
    // multiply-by-scalar went core register -> NEON lane (VMOV), which stalls
    // the A7, and the compiler spilled the results.
    float32x4_t b012a1[SHELF_COUNT];   // [b0 b1 b2 a1]
    float32x2_t a2[SHELF_COUNT];       // [a2 a2]
    bool  active[SHELF_COUNT];   // false: flat, so bypassed with its delay line at zero
    bool  any_active;
} tone_stack_t;

/** Zero the delay lines, keeping the coefficients. */
fast_inline void tone_stack_clear(tone_stack_t* ts) {
    for (int k = 0; k < SHELF_COUNT; ++k)
        ts->z1[k] = ts->z2[k] = vdup_n_f32(0.0f);
}

/**
 * Design one shelf -- Audio EQ Cookbook (RBJ), S = 1 -- for gain_db at freq.
 *
 * A flat shelf (|gain| under TONE_FLAT_DB) is bypassed, and its delay line
 * cleared rather than left stale: moving the knob back off flat used to resume
 * the filter from whatever the state held when it was last active, which
 * lands as a click.  Zero is not an approximation here -- at 0 dB the shelf's
 * b coefficients equal its a coefficients exactly, so the filter is an
 * identity whose steady-state z1 and z2 are both zero.  Resuming from zero is
 * therefore continuous, not merely tidy.  A shelf that stays active keeps its
 * delay line across a redesign.
 *
 * Not forced inline: it runs only when a knob moves.  (On the unit's
 * fast-math build its coefficients come out bit-identical to the old
 * per-block code's.)
 */
static inline void tone_stack_design(tone_stack_t* ts, int k, float freq, float gain_db,
                                     bool low_shelf, float sr) {
    if (fabsf(gain_db) < TONE_FLAT_DB) {
        ts->active[k] = false;
        ts->z1[k] = ts->z2[k] = vdup_n_f32(0.0f);
    } else {
        // A = 10^(dB/40) = exp(dB * ln(10)/40).  fasterpowf is only good to a
        // few percent here, which is a visible shelf-gain error; e_expff holds
        // well under 0.01 dB across the +/-12 dB range, and this runs only
        // when a knob moves.
        const float A      = e_expff(gain_db * (INV_DB_COEFF * 0.5f));
        const float sqrtA  = fasterSqrt(A);
        const float w0     = 2.0f * M_PI * freq / sr;
        const float cos_w0 = fastercosfullf(w0);
        const float sin_w0 = fastersinfullf(w0);
        const float alpha  = sin_w0 * 0.70711f;   // sin(w0) / sqrt(2)

        float b0, b1, b2, a0, a1, a2;
        if (low_shelf) {
            b0 =    A * ((A+1) - (A-1)*cos_w0 + 2.0f*sqrtA*alpha);
            b1 =  2*A * ((A-1) - (A+1)*cos_w0);
            b2 =    A * ((A+1) - (A-1)*cos_w0 - 2.0f*sqrtA*alpha);
            a0 =        ((A+1) + (A-1)*cos_w0 + 2.0f*sqrtA*alpha);
            a1 =  -2  * ((A-1) + (A+1)*cos_w0);
            a2 =        ((A+1) + (A-1)*cos_w0 - 2.0f*sqrtA*alpha);
        } else {
            b0 =    A * ((A+1) + (A-1)*cos_w0 + 2.0f*sqrtA*alpha);
            b1 = -2*A * ((A-1) + (A+1)*cos_w0);
            b2 =    A * ((A+1) + (A-1)*cos_w0 - 2.0f*sqrtA*alpha);
            a0 =        ((A+1) - (A-1)*cos_w0 + 2.0f*sqrtA*alpha);
            a1 =   2  * ((A-1) - (A+1)*cos_w0);
            a2 =        ((A+1) - (A-1)*cos_w0 - 2.0f*sqrtA*alpha);
        }
        const float inv_a0 = 1.0f / a0;
        ts->b012a1[k] = (float32x4_t){ b0 * inv_a0, b1 * inv_a0, b2 * inv_a0, a1 * inv_a0 };
        ts->a2[k] = vdup_n_f32(a2 * inv_a0);
        ts->active[k] = true;
    }
    ts->any_active = ts->active[SHELF_BASS] || ts->active[SHELF_TREBLE] ||
                     ts->active[SHELF_PRESENCE];
}

fast_inline void tone_stack_init(tone_stack_t* ts) {
    for (int k = 0; k < SHELF_COUNT; ++k) {
        ts->active[k] = false;
        ts->b012a1[k] = (float32x4_t){ 1.0f, 0.0f, 0.0f, 0.0f };   // identity
        ts->a2[k] = vdup_n_f32(0.0f);
    }
    ts->any_active = false;
    tone_stack_clear(ts);
}

/** One shelf over the block's four [L R] frames, in place. */
fast_inline void tone_shelf_run(tone_stack_t* ts, int k, float32x2_t f[NEON_LANES]) {
    const float32x2_t b01 = vget_low_f32(ts->b012a1[k]);    // [b0 b1]
    const float32x2_t b2a1 = vget_high_f32(ts->b012a1[k]);  // [b2 a1]
    const float32x2_t a2 = ts->a2[k];
    float32x2_t z1 = ts->z1[k], z2 = ts->z2[k];
    for (int t = 0; t < NEON_LANES; ++t) {
        const float32x2_t x = f[t];
        const float32x2_t y = vmla_lane_f32(z1, x, b01, 0);                          // z1 + b0 x
        z1 = vmls_lane_f32(vmla_lane_f32(z2, x, b01, 1), y, b2a1, 1);                // z2 + b1 x - a1 y
        z2 = vmls_lane_f32(vmul_lane_f32(x, b2a1, 0), y, a2, 0);                     // b2 x - a2 y
        f[t] = y;
    }
    ts->z1[k] = flush_denormal_neon_d(z1);
    ts->z2[k] = flush_denormal_neon_d(z2);
}

/**
 * Four samples of [L R] through the active shelves, in the old order: bass,
 * treble, presence.  Each shelf runs its four samples on [Ln Rn] in one NEON
 * register; a flat shelf is skipped, as it always was.  The three are written
 * out with constant indices rather than looped over, so each keeps its
 * coefficients and states in registers.
 */
fast_inline void tone_stack_process(tone_stack_t* ts, float32x4_t* l, float32x4_t* r) {
    if (!ts->any_active) return;
    const float32x4x2_t lr = vzipq_f32(*l, *r);     // [L0 R0 L1 R1], [L2 R2 L3 R3]
    float32x2_t f[NEON_LANES] = { vget_low_f32(lr.val[0]), vget_high_f32(lr.val[0]),
                                  vget_low_f32(lr.val[1]), vget_high_f32(lr.val[1]) };
    if (ts->active[SHELF_BASS])     tone_shelf_run(ts, SHELF_BASS, f);
    if (ts->active[SHELF_TREBLE])   tone_shelf_run(ts, SHELF_TREBLE, f);
    if (ts->active[SHELF_PRESENCE]) tone_shelf_run(ts, SHELF_PRESENCE, f);
    const float32x4x2_t u = vuzpq_f32(vcombine_f32(f[0], f[1]), vcombine_f32(f[2], f[3]));
    *l = u.val[0];
    *r = u.val[1];
}

// Convert linear to dB.  The bare mantissa interpolation this used to inline
// was good to only 0.52 dB, which showed up directly as threshold error in
// Standard and Distressor modes; neon_log2q_f32 is the shared 0.005 dB version.
fast_inline float32x4_t linear_to_db(float32x4_t linear) {
  return vmulq_n_f32(neon_log2q_f32(linear), 6.0206f); // 20 * log10(2)
}

/* ---------------------------------------------------------------------------
 * 5. DC BLOCKER - 1-pole IIR, shared by every asymmetric drive stage
 *
 * Any stage that clips or biases one half of the waveform differently from the
 * other leaves a DC offset behind.  This used to live in operation_overlord.h,
 * where the tube stage was the only asymmetric shaper; the Distressor's slam
 * region needs the same thing, so it moved to the shared header rather than
 * being written twice.
 * --------------------------------------------------------------------------- */

typedef struct {
    float x_prev;
    float y_prev;
} dc_blocker_state_t;

fast_inline void dc_blocker_init(dc_blocker_state_t* s) {
    s->x_prev = 0.0f;
    s->y_prev = 0.0f;
}

// y[n] = x[n] - x[n-1] + R y[n-1], four samples at once: the differences in
// one vector operation, then the recursion through one_pole_prefix().  It
// used to store the block, run the four steps as a dependent scalar chain and
// flush both states with a compare-and-branch each.  Every caller passes a
// constexpr pole, so once this is inlined R's powers fold to constants.
fast_inline float32x4_t dc_block_process(dc_blocker_state_t* state, float32x4_t in, float R) {
    const float32x4_t x_prev = vextq_f32(vdupq_n_f32(state->x_prev), in, 3);   // [x[-1] x0 x1 x2]
    const float32x4_t y = one_pole_prefix(vsubq_f32(in, x_prev), R, R * R, one_pole_powers(R),
                                          vdupq_n_f32(state->y_prev));
    state->x_prev = flush_denormal_neon(vgetq_lane_f32(in, 3));
    state->y_prev = flush_denormal_neon(vgetq_lane_f32(y, 3));
    return y;
}

// Helper to extract the mean of a 4-sample vector for envelope sidechains
fast_inline float vmeanq_f32(float32x4_t vec) {
    float32x2_t sum2 = vadd_f32(vget_low_f32(vec), vget_high_f32(vec));
    return (vget_lane_f32(sum2, 0) + vget_lane_f32(sum2, 1)) * 0.25f;
}

/* ---------------------------------------------------------------------------
 * 6. DRIVE STAGE LEVEL MATCHING - see DRIVE_LEVEL_* in constants.h
 *
 * Shared by the Overlord tube and the Distressor's shapers, so the two cannot
 * drift apart.  Runs once per 4-sample block.
 * --------------------------------------------------------------------------- */

typedef struct {
    float in;        // fast follower (attack/release) on what enters the stage
    float out;       // ...and on what leaves it
    float in_slow;   // slow symmetric average of the same two powers
    float out_slow;
    float gain;      // what was applied last block
    float attack;    // per-block coefficients
    float release;
    float slow;
} level_match_t;

fast_inline void level_match_clear(level_match_t* lm) {
    lm->in       = 0.0f;
    lm->out      = 0.0f;
    lm->in_slow  = 0.0f;
    lm->out_slow = 0.0f;
    lm->gain     = 1.0f;
}

fast_inline void level_match_init(level_match_t* lm, float sample_rate) {
    const float block_rate = sample_rate * (1.0f / NEON_LANES);
    lm->attack  = ballistics_coeff(DRIVE_LEVEL_ATTACK_MS,  block_rate);
    lm->release = ballistics_coeff(DRIVE_LEVEL_RELEASE_MS, block_rate);
    lm->slow    = ballistics_coeff(DRIVE_LEVEL_SLOW_MS,    block_rate);
    level_match_clear(lm);
}

/** Any follower gone non-finite?  See the watchdog in MasterFX::Process(). */
fast_inline bool level_match_is_nonfinite(const level_match_t* lm) {
    return is_nonfinite(lm->in) || is_nonfinite(lm->out) ||
           is_nonfinite(lm->in_slow) || is_nonfinite(lm->out_slow) ||
           is_nonfinite(lm->gain);
}

/**
 * sqrt(num / den) in both lanes, clamped to the matcher's range: reciprocal
 * and reciprocal square root estimates with two Newton steps each, good to a
 * couple of float ulps, where the scalar code paid a VDIV and a VSQRT (14
 * cycles apiece on the A7) per ratio.  Lanes with nothing to divide come out
 * as garbage or NaN; level_match_process() never selects them.
 */
fast_inline float32x2_t level_match_ratio(float32x2_t num, float32x2_t den) {
    float32x2_t inv = vrecpe_f32(num);
    inv = vmul_f32(inv, vrecps_f32(num, inv));
    inv = vmul_f32(inv, vrecps_f32(num, inv));
    const float32x2_t q = vmul_f32(den, inv);            // den / num
    float32x2_t g = vrsqrte_f32(q);                       // sqrt(num / den)
    g = vmul_f32(g, vrsqrts_f32(vmul_f32(q, g), g));
    g = vmul_f32(g, vrsqrts_f32(vmul_f32(q, g), g));
    return vmax_f32(vmin_f32(g, vdup_n_f32(DRIVE_LEVEL_GAIN_MAX)), vdup_n_f32(DRIVE_LEVEL_GAIN_MIN));
}

/**
 * Scale *l / *r (the drive stage's output) back to the level of ref_l / ref_r
 * (its input).
 *
 * Two estimates, and the smaller wins.  The slow one is the ratio of the two
 * sides' average power over ~half a second: that is what loudness follows,
 * and it is the one in charge while the knob sits still.  It cannot be the
 * only one, because it takes that half second to notice DRIVE going up, and
 * the bus would swell for as long.  The fast one -- peak followers on the raw
 * 4-sample block power, 1 ms attack -- notices within a couple of ms, but it
 * matches peak power: a saturating stage lowers the peak-to-average ratio,
 * and a block's power swings with the waveform (0 to twice the average on a
 * sine, much less on the squared-off wave a shaper makes), so on its own it
 * left drums 4-5 dB and sines 1.5-2 dB louder than they went in.  Both of
 * those bias it upwards, so as a ceiling on the slow one it costs nothing in
 * steady state and still catches every turn of the knob.
 */
fast_inline void level_match_process(level_match_t* lm,
                                     float32x4_t ref_l, float32x4_t ref_r,
                                     float32x4_t* l, float32x4_t* r) {
    // [in, out] mean square: half of each side's L and R block power
    const float32x4_t p_in  = vmlaq_f32(vmulq_f32(ref_l, ref_l), ref_r, ref_r);
    const float32x4_t p_out = vmlaq_f32(vmulq_f32(*l, *l), *r, *r);
    const float32x2_t ms = vmul_n_f32(vpadd_f32(vadd_f32(vget_low_f32(p_in),  vget_high_f32(p_in)),
                                                vadd_f32(vget_low_f32(p_out), vget_high_f32(p_out))),
                                      0.5f / NEON_LANES);

    // The followers, [in out] and [in_slow out_slow] side by side (adjacent
    // fields): the fast peak followers attack while their power rises, the
    // slow averages are symmetric
    float32x2_t peak = vld1_f32(&lm->in);
    float32x2_t avg = vld1_f32(&lm->in_slow);
    const float32x2_t c = vbsl_f32(vcgt_f32(ms, peak), vdup_n_f32(lm->attack), vdup_n_f32(lm->release));
    peak = flush_denormal_neon_d(vmla_f32(ms, c, vsub_f32(peak, ms)));
    avg = flush_denormal_neon_d(vmla_n_f32(ms, vsub_f32(avg, ms), lm->slow));
    vst1_f32(&lm->in, peak);
    vst1_f32(&lm->in_slow, avg);

    // Below the floor there is nothing to match, and a ratio of two noise
    // floors is not a gain anyone wants applied, so hold the last one.  A NaN
    // follower fails these tests too and freezes the gain without ever
    // reaching the output, which is why the watchdog asks
    // level_match_is_nonfinite() directly.  Lane 0 is the fast estimate,
    // lane 1 the slow one; the smaller wins where the slow one is valid.
    const float32x2_t floor_v = vdup_n_f32(DRIVE_LEVEL_FLOOR);
    const uint32x2_t ok_peak = vcgt_f32(peak, floor_v), ok_avg = vcgt_f32(avg, floor_v);
    const uint32x2x2_t ok = vtrn_u32(ok_peak, ok_avg);  // [in out] tests -> [fast slow] pairs
    const uint32x2_t ok_both = vand_u32(ok.val[0], ok.val[1]);   // [fast valid, slow valid]
    const float32x2x2_t io = vtrn_f32(peak, avg);       // [in in_slow], [out out_slow]
    const float32x2_t g = level_match_ratio(io.val[0], io.val[1]);
    const float32x2_t g_peak = vdup_lane_f32(g, 0), g_avg = vdup_lane_f32(g, 1);
    const uint32x2_t take_avg = vand_u32(vdup_lane_u32(ok_both, 1), vcgt_f32(g_peak, g_avg));
    const float32x2_t g_new = vbsl_f32(take_avg, g_avg, g_peak);
    const float32x2_t gain = vbsl_f32(vdup_lane_u32(ok_both, 0), g_new, vdup_n_f32(lm->gain));
    lm->gain = vget_lane_f32(gain, 0);
    *l = vmulq_lane_f32(*l, gain, 0);
    *r = vmulq_lane_f32(*r, gain, 0);
}
