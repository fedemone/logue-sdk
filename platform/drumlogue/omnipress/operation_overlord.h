// New file: operation_overlord.h

#pragma once
/**
 * @file operation_overlord.h
 * @brief EHX Operation Overlord drum machine overdrive emulation
 *
 * Features:
 * - Tube-like asymmetric clipping
 * - Bass/Treble EQ (pre-drive)
 * - Blend control (parallel drive)
 * - Presence control (post-drive high-end)
 */

#include <arm_neon.h>
#include <filters.h>
#include <cmath>
#include "drive_slam.h"

// Stage 2's operating point and its negative-side shape.  Named because
// overlord_clear_state() needs the triode's idle output, not only the
// processing loop.
#define OVERLORD_STAGE2_BIAS      TUBE_STAGE2_BIAS   // shared with Multiband, constants.h
#define OVERLORD_STAGE2_SHAPE_POS 4.8f
#define OVERLORD_STAGE2_SHAPE_NEG 1.5f

// dc_blocker_state_t, dc_block_process() and vmeanq_f32() now live in
// filters.h: the Distressor's slam stage needs the same DC blocker, and one
// copy shared by both beats two that can drift apart.

typedef struct {
    // BASS / TREBLE / PRESENCE, both channels in one stack (filters.h)
    tone_stack_t tone;
    int32_t tone_knob[SHELF_COUNT];      // as the panel set them, 0..100 (setParameter)
    int32_t tone_designed[SHELF_COUNT];  // what the stack's coefficients are for (audio thread)
    uint32_t tone_rev;                   // bumped with every knob write (setParameter)
    uint32_t tone_rev_seen;              // the write the audio thread last looked at

    // Vectorized DC Blocker States
    dc_blocker_state_t dc_l;
    dc_blocker_state_t dc_r;

    // Pirkle Triode State Variables (Dynamic Bias Excursion Capacitors)
    float dyn_bias_l1; // Stage 1 Dynamic Bias Tracking (Left)
    float dyn_bias_r1; // Stage 1 Dynamic Bias Tracking (Right)
    float dyn_bias_l2; // Stage 2 Dynamic Bias Tracking (Left)
    float dyn_bias_r2; // Stage 2 Dynamic Bias Tracking (Right)

    // Level matching behind the tube (DRIVE_LEVEL_* in constants.h)
    level_match_t level;

    // The input transformer (XFMR_* in constants.h): the core's flux, [L R]
    float32x2_t xf_flux;
    float xf_inv_sat;     // 1 / the knee's flux: 2 pi XFMR_FSAT, from DRIVE
    float xf_low_cut;     // c: the core's linear corner, 2 pi XFMR_LOW_CUT_HZ
    float xf_dt;          // 1 / fs

    // Parameters
    float drive;          // 0.0 to 1.0
    float slam_gain;      // extra preamp push above the slam knee (1.0 = off)
    float blend;          // 0.0 to 1.0
} overlord_t;

/**
 * BASS, TREBLE or PRESENCE (0..100, 50 = flat), from setParameter.  Only the
 * knob is stored here; overlord_refresh_tone() redesigns the shelf on the
 * audio thread, so a knob turn can never land half a set of coefficients
 * under a running filter.  The check there is one integer compare per block:
 * the shelves used to compare float frequencies and gains every block, and on
 * the A7 each float compare that steers a branch is a flags transfer (VMRS).
 */
fast_inline void overlord_set_tone(overlord_t* ov, int shelf, int32_t knob) {
    if (shelf >= 0 && shelf < SHELF_COUNT) {
        ov->tone_knob[shelf] = knob;
        ++ov->tone_rev;
    }
}

static inline void overlord_design_shelf(overlord_t* ov, int k, int32_t knob, float sample_rate) {
    // The gain laws and the float steps the old per-block code used, so the
    // coefficients come out as they did: -12..+12 dB, flat at 50.
    const float pos = knob * 0.01f;
    switch (k) {
        case SHELF_BASS:
            tone_stack_design(&ov->tone, k, TONE_BASS_HZ, -TONE_RANGE_DB + pos * (2.0f * TONE_RANGE_DB),
                              true, sample_rate);
            break;
        case SHELF_TREBLE:
            tone_stack_design(&ov->tone, k, TONE_TREBLE_HZ, -TONE_RANGE_DB + pos * (2.0f * TONE_RANGE_DB),
                              false, sample_rate);
            break;
        default:
            tone_stack_design(&ov->tone, k, TONE_PRESENCE_HZ, (pos - 0.5f) * (2.0f * TONE_RANGE_DB),
                              false, sample_rate);
            break;
    }
}

/** Redesign any shelf whose knob moved since its coefficients were made. */
fast_inline void overlord_refresh_tone(overlord_t* ov, float sample_rate) {
    if (ov->tone_rev == ov->tone_rev_seen) return;
    ov->tone_rev_seen = ov->tone_rev;
    for (int k = 0; k < SHELF_COUNT; ++k) {
        const int32_t knob = ov->tone_knob[k];
        if (knob != ov->tone_designed[k]) {
            overlord_design_shelf(ov, k, knob, sample_rate);
            ov->tone_designed[k] = knob;
        }
    }
}

/**
 * Return the tone stack, DC blockers and grid-bias trackers to silence,
 * keeping the EQ settings, drive and the cached shelf coefficients.
 */
fast_inline void overlord_clear_state(overlord_t* ov) {
    tone_stack_clear(&ov->tone);

    // Start the DC blockers where they settle with no signal.  The triode
    // idles at OVERLORD_STAGE2_BIAS, so its output carries a constant of
    // about -0.176 (stage2 inverts, overlord_process inverts back); from a
    // zeroed state the blocker turned that into a 5 ms DC transient every
    // time the tube first engaged -- a thump under the first DRIVE click --
    // and the level matching behind it, which remembers loud for 200 ms,
    // then turned quiet material down for a second or two.  With x_prev at
    // the idle value the step never happens.
    const float b = OVERLORD_STAGE2_BIAS;
    const float idle = b / sqrtf(1.0f + OVERLORD_STAGE2_SHAPE_NEG * b * b);
    ov->dc_l.x_prev = idle; ov->dc_l.y_prev = 0.0f;
    ov->dc_r.x_prev = idle; ov->dc_r.y_prev = 0.0f;

    // Tubes back at their quiescent state (no dynamic bias shift)
    ov->dyn_bias_l1 = 0.0f; ov->dyn_bias_r1 = 0.0f;
    ov->dyn_bias_l2 = 0.0f; ov->dyn_bias_r2 = 0.0f;

    // The transformer's core demagnetised
    ov->xf_flux = vdup_n_f32(0.0f);

    level_match_clear(&ov->level);
}

// Initialize state-space coefficients
fast_inline void overlord_init(overlord_t* ov, float sample_rate) {
    ov->drive = 0.0f;
    ov->slam_gain = 1.0f;
    ov->blend = 0.0f;   // matches drive = 0 under the fade-in law in overlord_set_drive

    // Every shelf flat, and its coefficients designed for flat
    tone_stack_init(&ov->tone);
    for (int k = 0; k < SHELF_COUNT; ++k)
        ov->tone_knob[k] = ov->tone_designed[k] = TONE_KNOB_FLAT;
    ov->tone_rev_seen = ov->tone_rev;

    level_match_init(&ov->level, sample_rate);
    ov->xf_low_cut = 2.0f * (float)M_PI * XFMR_LOW_CUT_HZ;
    ov->xf_dt = 1.0f / sample_rate;
    ov->xf_inv_sat = 2.0f * (float)M_PI * XFMR_FSAT_MIN_HZ;
    overlord_clear_state(ov);
}

/**
 * Set drive amount (0-100%) and slam amount (0-1, see drive_slam.h).
 *
 * The tube is the Distressor's drive stage whenever DstrDist is None -- the
 * factory default -- so it gets the slam region too.  `slam` arrives as 0 from
 * Standard mode, which keeps that mode's drive law exactly as it was.
 */
fast_inline void overlord_set_drive(overlord_t* ov, float drive_percent, float slam) {
    float drive = drive_percent * 0.01f;
    ov->drive = drive;
    // Applied to the preamp only: the triode behind it is already deep in
    // saturation by the knee, and doubling up there just costs headroom.
    ov->slam_gain = drive_slam_gain(slam, drive_slam_voicing[SLAM_FAMILY_TUBE].gain_max);

    // The tube stages had ~2 dB of insertion loss even as drive approaches
    // zero, so engaging them produced an audible step at the first click of the
    // knob.  Level matching now takes that loss out too, but the bottom tenth
    // of the range still fades the parallel blend in, so the tube's character
    // arrives as a ramp rather than at the first click.
    ov->blend = (drive < 0.1f) ? (drive * 10.0f) : 1.0f;

    // The transformer's knee moves up with DRIVE, the same number of octaves
    // per step all the way: XFMR_FSAT is where a full-scale sine just reaches
    // it, so the knee's flux is 1 / (2 pi f).
    ov->xf_inv_sat = 2.0f * (float)M_PI * XFMR_FSAT_MIN_HZ *
                     powf(XFMR_FSAT_MAX_HZ / XFMR_FSAT_MIN_HZ, drive);
}

/**
 * Standard's input transformer, ahead of overlord_process() and called from
 * process_block() in Standard mode only.  It sits outside the tube's dry tap
 * on purpose: the tube's level matching would otherwise answer the core's
 * low-end sag with broadband gain, pumping the whole bus up on every kick and
 * undoing the character it is there for.  And the Distressor's fall-through
 * to this tube never sees it, because the slam bias that region adds ahead of
 * the tube is DC, which the core's low cut would strip.
 *
 * Both channels in the lanes of one D register.  Per sample: the voltage
 * left across the primary once the magnetising current has taken its share,
 * v = x - c flux - (K3 u^3 + K5 u^5) with u = flux / knee, and the core
 * integrates it, flux += v / fs.  Below the knee this is a first-order
 * high-pass at XFMR_LOW_CUT_HZ; past it the voltage sags at the flux peaks,
 * which a low tone reaches and a high one never does (XFMR_* in constants.h).
 *
 * u is clamped at XFMR_U_MAX knees, which keeps the explicit step from
 * ringing however hard it is driven (constants.h asserts the bound); past it
 * the core is a wall no bus level pushes through.  A semi-implicit step --
 * v divided by 1 + dt times the curve's slope -- needs no clamp that low, and
 * was tried: it agrees with this one to 0.03 dB on the fundamental and
 * 0.1-0.6 dB on H3-H7 at the top of DRIVE, up to twice full scale, but its
 * reciprocal sits in the per-sample chain and cost 24 of its 64 cycles.
 * The output fades in with the tube's blend (overlord_set_drive).
 */
fast_inline void overlord_transformer(overlord_t* ov, float32x4_t* l, float32x4_t* r) {
    const float32x4x2_t lr = vzipq_f32(*l, *r);
    float32x2_t f[NEON_LANES] = {
        vget_low_f32(lr.val[0]), vget_high_f32(lr.val[0]),
        vget_low_f32(lr.val[1]), vget_high_f32(lr.val[1]) };
    const float32x2_t umax = vdup_n_f32(XFMR_U_MAX), umin = vdup_n_f32(-XFMR_U_MAX);
    const float32x2_t k3 = vdup_n_f32(XFMR_K3);
    const float inv_sat = ov->xf_inv_sat, low_cut = ov->xf_low_cut, dt = ov->xf_dt;
    float32x2_t flux = ov->xf_flux;
    for (int t = 0; t < NEON_LANES; ++t) {
        const float32x2_t u  = vmin_f32(vmax_f32(vmul_n_f32(flux, inv_sat), umin), umax);
        const float32x2_t u2 = vmul_f32(u, u);
        const float32x2_t knee = vmul_f32(vmul_f32(u, u2), vmla_n_f32(k3, u2, XFMR_K5));
        const float32x2_t v = vsub_f32(vmls_n_f32(f[t], flux, low_cut), knee);
        flux = vmla_n_f32(flux, v, dt);
        f[t] = v;
    }
    // Silence decays the flux into the subnormal range otherwise (G9)
    ov->xf_flux = flush_denormal_neon_d(flux);
    const float32x4x2_t u = vuzpq_f32(vcombine_f32(f[0], f[1]), vcombine_f32(f[2], f[3]));
    // Faded in across the bottom tenth of DRIVE with the tube's own blend,
    // so the first click is a ramp here too
    *l = vmlaq_n_f32(*l, vsubq_f32(u.val[0], *l), ov->blend);
    *r = vmlaq_n_f32(*r, vsubq_f32(u.val[1], *r), ov->blend);
}


// EQ-only path (no tube saturation): BASS, TREBLE and PRESENCE.  Standard and
// Multiband with DRIVE at 0, Multiband always, the Distressor's own shapers.
//
// This used to bypass whenever all three knobs sat within 0.01 of centre --
// 49 and 51 included -- so the first click either side of 50 on BASS, TREBLE
// or PRESENCE did nothing until DRIVE came up (the tube path never had that
// gate).  It now bypasses only when every shelf is flat, the same test the
// shelves themselves always applied.
fast_inline float32x4x2_t overlord_apply_eq(overlord_t* ov,
                                             float32x4_t in_l,
                                             float32x4_t in_r,
                                             float sample_rate) {
    overlord_refresh_tone(ov, sample_rate);
    tone_stack_process(&ov->tone, &in_l, &in_r);
    float32x4x2_t out;
    out.val[0] = in_l;
    out.val[1] = in_r;
    return out;
}

// ============================================================================
// HYBRID ARCHITECTURE: FIXED CONTINUOUS PRE-AMP CASCADED INTO DYNAMIC TRIODE
// ============================================================================
// Optimized continuous asymmetric tube saturation stage
// Stage 1: Continuous Rational Shaper (Fixed Bias, High Headroom)
fast_inline float32x4_t stage1_continuous_preamp(float32x4_t in, float32x4_t v_drive, float bias) {
    float32x4_t v_bias = vdupq_n_f32(bias);
    float32x4_t v_one  = vdupq_n_f32(1.0f);

    float32x4_t biased = vaddq_f32(vmulq_f32(in, v_drive), v_bias);
    float32x4_t abs_biased = vabsq_f32(biased);
    float32x4_t denom = vaddq_f32(v_one, abs_biased);

    // NEON Newton-Raphson Reciprocal Approximation
    float32x4_t rec_est  = vrecpeq_f32(denom);
    float32x4_t rec_step = vrecpsq_f32(denom, rec_est);
    float32x4_t rec      = vmulq_f32(rec_est, rec_step);

    float32x4_t saturated = vmulq_f32(biased, rec);
    float32x4_t v_offset  = vdupq_n_f32(bias / (1.0f + fabsf(bias)));

    // Returns a native phase (+) saturated signal
    return vsubq_f32(saturated, v_offset);
}

// Stage 2: Pirkle Triode Shaper (Dynamic Bias, Phase Inverting)
fast_inline float32x4_t stage2_pirkle_triode(float32x4_t v_gk, float shape_pos, float shape_neg) {
    float32x4_t v_zero = vdupq_n_f32(0.0f);
    float32x4_t v_one  = vdupq_n_f32(1.0f);

    float32x4_t v_pos = vmaxq_f32(v_gk, v_zero);
    float32x4_t v_neg = vminq_f32(v_gk, v_zero);

    float32x4_t v_shp_pos = vmulq_f32(vmulq_f32(v_pos, v_pos), vdupq_n_f32(shape_pos));
    float32x4_t v_shp_neg = vmulq_f32(vmulq_f32(v_neg, v_neg), vdupq_n_f32(shape_neg));
    float32x4_t denom = vaddq_f32(v_one, vaddq_f32(v_shp_pos, v_shp_neg));

    // NEON Reciprocal Square Root Engine
    float32x4_t rsq_est  = vrsqrteq_f32(denom);
    float32x4_t rsq_step = vrsqrtsq_f32(vmulq_f32(rsq_est, rsq_est), denom);
    float32x4_t rec_sqrt = vmulq_f32(rsq_est, rsq_step);

    float32x4_t out = vmulq_f32(v_gk, rec_sqrt);

    // CRITICAL: Mimics common-cathode inversion (-)
    return vnegq_f32(out);
}

/**
 * @brief models into a Cascaded Dual-Stage Hybrid Architecture, you gain the best of both worlds
 * (a clean, high-headroom JFET booster feeding into a saggy, high-gain 12AX7 vacuum tube stage):
 * Stage 1 (Continuous Rational Shaper): Acts as a warm, fixed-bias input amplifier.
 * It softly rounds off sharp drum transients (like the initial transient spike of a snare or kick)
 * and adds a consistent baseline of low-order even harmonics without choking.
 * Stage 2 (Pirkle Dynamic Triode): Receives the pre-compressed, harmonically dense signal from Stage 1.
 * Because the signal is already dense, it drives Pirkle's grid-current envelope tracker harder and more uniformly,
 * yielding a highly reactive, breathing "blocking distortion" that thickens the sustain of the drums.
 *
 * @param ov
 * @param in_l
 * @param in_r
 * @param sample_rate
 * @return float32x4x2_t
 */

// Main Processing Entry Point.  Only reached with DRIVE above 0 (a bypass
// for DRIVE under 0.5% that sat here could therefore never fire).
fast_inline float32x4x2_t overlord_process(overlord_t* ov, float32x4_t in_l, float32x4_t in_r, float sample_rate) {
    float32x4_t dry_l = in_l;
    float32x4_t dry_r = in_r;

    // Macro Gain Staging
    float drive_sq = ov->drive * ov->drive;
    float32x4_t v_drive_stage1 = vdupq_n_f32((1.0f + (drive_sq * TUBE_STAGE1_GAIN)) * ov->slam_gain); // Warm preamp push
    float32x4_t v_drive_stage2 = vdupq_n_f32(1.0f + (ov->drive * TUBE_STAGE2_GAIN)); // Harder triode slam

    float32x4_t v_static_bias2 = vdupq_n_f32(OVERLORD_STAGE2_BIAS); // Triode operating cutoff point
    const float alpha_bias = TUBE_BIAS_ALPHA;         // Capacitor discharge tracker

    // ==========================================
    // CHANNEL LEFT HYBRID LAYER
    // ==========================================

    // 1. Run through smooth, non-inverting rational preamp stage
    float32x4_t pre_l = stage1_continuous_preamp(in_l, v_drive_stage1, TUBE_STAGE1_BIAS); // Mild asymmetric warming

    // 2. Cascade into the dynamic-bias Pirkle triode stage
    float32x4_t v_gk_l = vaddq_f32(vmulq_f32(pre_l, v_drive_stage2), vaddq_f32(v_static_bias2, vdupq_n_f32(ov->dyn_bias_l1)));
    float32x4_t wet_l  = stage2_pirkle_triode(v_gk_l, OVERLORD_STAGE2_SHAPE_POS, OVERLORD_STAGE2_SHAPE_NEG);

    // Track grid current envelope from Stage 2 input
    float grid_curr_l = vmeanq_f32(vmaxq_f32(v_gk_l, vdupq_n_f32(0.0f)));
    ov->dyn_bias_l1 = flush_denormal(
        ov->dyn_bias_l1 + alpha_bias * (grid_curr_l * -TUBE_GRID_BIAS - ov->dyn_bias_l1));

    // 3. PHASE ALIGNMENT CORRECTION
    // Stage 2 inverted the phase. We must multiply by -1 to bring it back in-phase with dry_l
    wet_l = vnegq_f32(wet_l);

    // 4. Clear accumulated offset shifts via IIR DC Blocker
    wet_l = dc_block_process(&ov->dc_l, wet_l, TUBE_DC_POLE);

    // ==========================================
    // CHANNEL RIGHT HYBRID LAYER
    // ==========================================

    float32x4_t pre_r = stage1_continuous_preamp(in_r, v_drive_stage1, TUBE_STAGE1_BIAS);

    float32x4_t v_gk_r = vaddq_f32(vmulq_f32(pre_r, v_drive_stage2), vaddq_f32(v_static_bias2, vdupq_n_f32(ov->dyn_bias_r1)));
    float32x4_t wet_r  = stage2_pirkle_triode(v_gk_r, OVERLORD_STAGE2_SHAPE_POS, OVERLORD_STAGE2_SHAPE_NEG);

    float grid_curr_r = vmeanq_f32(vmaxq_f32(v_gk_r, vdupq_n_f32(0.0f)));
    ov->dyn_bias_r1 = flush_denormal(
        ov->dyn_bias_r1 + alpha_bias * (grid_curr_r * -TUBE_GRID_BIAS - ov->dyn_bias_r1));

    wet_r = vnegq_f32(wet_r); // Phase correction step
    wet_r = dc_block_process(&ov->dc_r, wet_r, TUBE_DC_POLE);

    // ==========================================
    // LEVEL MATCHING
    // ==========================================
    // Hand the tube's output back at the level that went into it, so DRIVE
    // buys harmonics and not loudness: unmatched, the two stages' gain took a
    // -20 dBFS bus up 18.7 dB by DRIVE 100.  Matched on the wet path alone,
    // before the blend, so the fade-in at the bottom of the knob crossfades
    // between two signals at the same level, and before the tone stack, so
    // BASS/TREBLE/PRESENCE still change the level they are meant to.
    level_match_process(&ov->level, dry_l, dry_r, &wet_l, &wet_r);

    // ==========================================
    // POST FILTERS & LINEAR PARALLEL BLEND
    // ==========================================

    // Blend the saturation against dry BEFORE the tone stack.  Blending after it
    // would fade the EQ out along with the drive, and the blend now ramps up
    // across the bottom of the DRIVE range — the tone controls must stay at full
    // strength there.  Phase vectors match, so this is a safe linear crossfade.
    float32x4_t wet_gain = vdupq_n_f32(ov->blend);
    float32x4_t dry_gain = vdupq_n_f32(1.0f - ov->blend);
    float32x4_t mix_l = vaddq_f32(vmulq_f32(dry_l, dry_gain), vmulq_f32(wet_l, wet_gain));
    float32x4_t mix_r = vaddq_f32(vmulq_f32(dry_r, dry_gain), vmulq_f32(wet_r, wet_gain));

    // Run the blended signal into the tone stack
    overlord_refresh_tone(ov, sample_rate);
    tone_stack_process(&ov->tone, &mix_l, &mix_r);

    float32x4x2_t out;
    out.val[0] = mix_l;
    out.val[1] = mix_r;

    return out;
}
