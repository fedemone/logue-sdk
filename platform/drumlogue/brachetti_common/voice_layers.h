#pragma once
// Brachetti common library — voice layers shared by more than one family.
// A unit's voice includes the ones it uses; each is plain state plus its
// per-sample step, idle (a no-op) until a strike triggers it.
//
//   MetalChirp  metallic FM chirp on the strike          kick tom bar plate
//   Onset       attack ramp over the first milliseconds  kick tom snare bar plate
//   PitchEnv    pitch envelope the boom sweeps read      kick tom snare
//   Boom        low sine body ("boom") with its own env  kick tom snare
//   Transient   band-passed noise burst: click / slap    kick tom
//   NoiseGate   enveloped-LFO gate on the noise          snare noise
//   GlideCurve  held, then S-shaped 1 → 0 bend envelope   tom world
//   Punch       the transient shaper (the Punch knob)    all twelve
#include "attributes.h"   // force_inline: per-sample code stays inline in every unit
#include <cmath>
#include <cstdint>
#include "dsp_math.h"
#include "noise.h"
#include "small_filters.h"

namespace brc {

// ── Metallic FM chirp ───────────────────────────────────────────────────────
// A short sine sweep added to the exciter: its rate is highest at the strike
// and relaxes as the envelope decays, a recognisable metallic "ping".  While
// it sounds it also opens the modal bank's level (modal_mix).
struct MetalChirp {
    float phase = 0.0f;
    float inc   = 0.0f;
    float env   = 0.0f;
    float decay = 1.0f;
    float depth = 0.0f;

    void reset() { phase = 0.0f; inc = 0.0f; env = 0.0f; decay = 1.0f; depth = 0.0f; }

    void trigger(float base_hz) {
        phase = 0.0f;
        inc   = phase_inc(base_hz);
        env   = 1.0f;
        decay = 0.9978f;
        depth = 0.16f;
    }

    force_inline bool active() const { return depth > 0.0f && env > kSilence; }

    force_inline float process() {
        const float fm = fastersinfullf(phase) * depth * env;
        phase += inc * (1.0f + (2.4f * env));
        wrap_phase(phase);
        env *= decay;
        return fm;
    }

    // The modal bank's level while the chirp sounds.
    force_inline float open_modal(float modal_mix) const {
        return (env > kSilence) ? modal_mix * (1.0f + (0.35f * env)) : modal_mix;
    }
};

// ── Onset ramp ──────────────────────────────────────────────────────────────
// A linear fade-in over attack_ms (0 = none), applied to the whole voice.
struct Onset {
    float env = 1.0f;
    float inc = 0.0f;

    void reset() { env = 1.0f; inc = 0.0f; }

    void trigger(float attack_ms) {
        if (attack_ms > 0.001f) {
            env = 0.0f;
            inc = 1000.0f / (attack_ms * kSampleRate);
        } else {
            env = 1.0f;
            inc = 0.0f;
        }
    }

    force_inline float apply(float x) {
        if (inc > 0.0f && env < 1.0f) {
            env = fminf(1.0f, env + inc);
            x *= env;
        }
        return x;
    }
};

// ── Pitch envelope ──────────────────────────────────────────────────────────
// Decays per sample; the swept booms read it (sweep = base + amount · env).
struct PitchEnv {
    float env    = 0.0f;
    float decay  = 1.0f;
    float amount = 0.0f;

    void reset() { env = 0.0f; decay = 1.0f; amount = 0.0f; }
    void set(float e, float d, float a) { env = e; decay = d; amount = a; }
    force_inline void process() {
        if (amount > 0.0f && env > kSilence) env *= decay;
    }
};

// ── Boom ────────────────────────────────────────────────────────────────────
// A low sine body under the strike, with its own decay and a short attack
// ramp.  A fixed boom keeps the inc it was loaded with; a swept one has its
// frequency set every sample by the unit (set_freq) before process().  tune
// is a base-tune multiplier for those sweeps (1.0 = as shipped).
struct Boom {
    float phase      = 0.0f;
    float inc        = 0.0f;
    float env        = 0.0f;
    float decay      = 1.0f;
    float mix        = 0.0f;
    float attack_env = 1.0f;
    float attack_inc = 1.0f;
    float tune       = 1.0f;

    void reset() {
        phase = 0.0f; inc = 0.0f; env = 0.0f; decay = 1.0f; mix = 0.0f;
        attack_env = 1.0f; attack_inc = 1.0f; tune = 1.0f;
    }

    void load(float inc_, float env_, float decay_, float mix_, float attack_env_, float attack_inc_) {
        inc = inc_; env = env_; decay = decay_; mix = mix_;
        attack_env = attack_env_; attack_inc = attack_inc_;
    }

    force_inline bool active() const { return mix > 0.0f && env > kSilence; }

    void set_freq(float hz) { inc = phase_inc(hz); }

    force_inline float process() {
        attack_env = fminf(1.0f, attack_env + attack_inc);
        const float b = fastersinfullf(phase) * env * mix * attack_env;
        phase += inc;
        wrap_phase(phase);
        env *= decay;
        return b;
    }
};

// ── Strike transient ────────────────────────────────────────────────────────
// The broadband attack a modal bank cannot make — a beater click, a stick or
// hand slap: white noise through a difference-of-one-poles band-pass
// (LP(a_hi) − LP(a_lo)), decaying in ~10-30 ms.  It draws from the voice's
// own noise generator.
struct Transient {
    float env   = 0.0f;   // 0 = layer off
    float decay = 1.0f;
    float gain  = 0.0f;
    float a_lo  = 0.0f;   // low corner one-pole coefficient
    float a_hi  = 0.0f;   // high corner one-pole coefficient
    float lp_lo = 0.0f;
    float lp_hi = 0.0f;

    void reset() {
        env = 0.0f; decay = 1.0f; gain = 0.0f; a_lo = 0.0f; a_hi = 0.0f;
        lp_lo = lp_hi = 0.0f;
    }

    void trigger(float env_, float decay_, float gain_, float a_lo_, float a_hi_) {
        env = env_; decay = decay_; gain = gain_; a_lo = a_lo_; a_hi = a_hi_;
        lp_lo = lp_hi = 0.0f;
    }

    force_inline bool active() const { return env > kSilence; }

    force_inline float process(FastNoise& noise) {
        const float wn = noise.process();
        const float lo = one_pole_lp(wn, a_lo, lp_lo);
        const float band = one_pole_lp(wn, a_hi, lp_hi) - lo;
        const float out = band * env * gain;
        env *= decay;
        return out;
    }
};

// ── Noise gate ──────────────────────────────────────────────────────────────
// An enveloped LFO on the noise level: gate = 1 − depth·(0.5 + 0.5·sin), with
// the depth decaying each sample so the modulation fades into the plain tail
// (decay 1.0 = it never fades).  Clap bursts, shaker grains, a brush swirl.
struct NoiseGate {
    float phase = 0.0f;
    float inc   = 0.0f;
    float depth = 0.0f;
    float decay = 1.0f;

    void reset() { phase = 0.0f; inc = 0.0f; depth = 0.0f; decay = 1.0f; }

    force_inline bool active() const { return depth > kSilence; }

    // This sample's gain on the noise.
    force_inline float gain() {
        const float am = 1.0f - depth * (0.5f + 0.5f * fastersinfullf(phase));
        phase += inc;
        wrap_phase(phase);
        depth *= decay;
        return fmaxf(0.0f, am);
    }
};

// ── S-curve glide ───────────────────────────────────────────────────────────
// A bend a hand or an arm makes: held at 1 for hold samples, then an S-shaped
// (smoothstep) fall to 0 over len samples.  An exponential envelope starts
// moving at once and moves fastest at the start; a squeezed talking drum or a
// pressed bayan holds, then eases in and out.  A unit reads env as its bend
// amount (freq = base ± depth · env).
struct GlideCurve {
    uint32_t n       = 0;
    uint32_t hold    = 0;
    uint32_t len     = 0;      // 0 = off
    float    inv_len = 0.0f;
    float    env     = 0.0f;

    void reset() { n = 0; hold = 0; len = 0; inv_len = 0.0f; env = 0.0f; }

    void trigger(float hold_ms, float len_ms) {
        n       = 0;
        hold    = (uint32_t)(hold_ms * 0.001f * kSampleRate);
        len     = (uint32_t)(len_ms * 0.001f * kSampleRate);
        if (len < 1) len = 1;
        inv_len = 1.0f / (float)len;
        env     = 1.0f;
    }

    force_inline bool active() const { return len > 0; }

    force_inline float process() {
        if (n > hold) {
            const uint32_t k = n - hold;
            if (k >= len) {
                env = 0.0f;
            } else {
                const float u = (float)k * inv_len;
                env = 1.0f - u * u * (3.0f - 2.0f * u);
            }
        }
        if (n <= hold + len) ++n;
        return env;
    }
};

// ── Punch: the transient shaper ─────────────────────────────────────────────
// A gain curve over the voice, started by the strike — a drum synth knows the
// exact sample its transient starts on, so there is nothing to detect.  One
// bipolar knob (−1 .. +1, 0 = off):
//   + PUNCH: the attack passes untouched for hold_ms, then the body is pulled
//     down (τ = body_ms) to knob_exp2(−2.5·amount): −15 dB at the top.  The
//     attack is not boosted: every unit ends in a peak limiter that already
//     takes 5-25 dB off its hard strikes, and would take a boost straight back
//     off.  Lowering the body is the contrast the limiter cannot undo; the
//     part gets quieter (the drumlogue's part level gives it back).
//   − SOFTER: the voice fades in from 1 − 0.95·|amount| over τ = 2-20 ms, a
//     rounder strike under a full body.
// At 0 trigger() leaves it inactive and apply() returns x untouched, so a
// preset renders byte-identically.  While active it costs ~30 instructions
// per frame and voice on the drumlogue's ARM build (the curve, the ring's
// level, the attack's edge).
//
// A strike on a voice that still rings (Braquetti plays every family at Poly
// 1, so every hit re-strikes the ringing voice) starts the curve over on the
// ring too, and a step in a ringing voice's gain is a click: from a Punch
// hit's lowered body (−15 dB) back to 1 is a jump of ×5.6.  So every strike
// first calls restrike(), and the gain glides from where it was to the new
// curve (`lead`).  The glide also softens the new hit's first samples, and
// the unit's limiter, which a sharp attack's first sample sets, then holds
// the rest of that attack back less (a Pandeiro restrike came out 8 dB
// hotter).  So it is only as long as the step needs to be covered by the new
// hit's own attack: the step's spike (the gain step × the ring's level) over
// a tenth of the new attack's top end, × 0.027 ms — what brings the step's
// top end (6 kHz) under it — up to 1 ms (a loud ring under a soft mallet:
// Timpani).
// The new attack's top end is the last attack's sharpest second difference
// (|x[n] − 2·x[n−1] + x[n−2]|, `edge`: a mallet's mid frequencies count far
// less than in a first difference) scaled by the square of the velocities'
// ratio (a softer strike is also a darker one), never above the last
// attack's.  A ring the attack covers steps.  The curve measures ring and
// attack itself while it runs (`level`, `edge`: the attack only over its
// first 10 ms, where nearly every attack has its sharpest sample; the few
// that swell later — the cymbals, shakers and brushes, Cuica, Daf, Rainstk —
// read lower and glide longer, the safe side.  Over the whole ring the edge
// cost as much again as the rest of the shaper).  With no step (the shaper
// idle and the new curve starting at 1, as at Punch 0) nothing glides: the
// same samples as before.
constexpr float kPunchLeadEnd  = 1e-5f;      // a lead this small is gone
constexpr float kPunchMaskRel  = 0.1f;       // the share of the attack's top end that covers a step
constexpr float kPunchGlideMax = 48.0f;      // the longest glide's τ, samples (1 ms)
constexpr float kPunchGlidePer = 1.27f;      // τ in samples per unit of spike / covered edge: 1 / (2π · 6 kHz)
constexpr uint32_t kPunchEdgeLen = uint32_t(0.010f * kSampleRate);   // the attack whose edge is measured: 10 ms

struct Punch {
    float    gain     = 1.0f;
    float    target   = 1.0f;
    float    coef     = 0.0f;    // one-pole step toward target
    uint32_t hold     = 0;       // samples left before the gain starts to move
    bool     active   = false;
    float    lead     = 0.0f;    // the gain a ringing voice played at, over the curve's: fades out
    float    lead_mul = 0.0f;    // the lead's decay per sample (the glide's τ)
    float    level    = 0.0f;    // the input's mean |x| while active (τ ≈ 2 ms)
    float    edge     = 0.0f;    // the sharpest |x[n] − 2·x[n−1] + x[n−2]| of the curve's attack (0: unknown)
    uint32_t watch    = 0;       // samples left of the attack edge measures (from its third)
    float    last     = 0.0f;    // the previous input sample
    float    last2    = 0.0f;    // the one before
    float    vel      = 0.0f;    // the velocity this curve's strike was struck at
    float    cover    = -1.0f;   // restrike(): the new attack's covered edge (−1: unknown, glide in full)
    bool     ringing  = false;   // restrike(): the voice sounds, so trigger() glides

    void reset() {
        gain = 1.0f; target = 1.0f; coef = 0.0f; hold = 0; active = false;
        lead = 0.0f; lead_mul = 0.0f; level = 0.0f; edge = 0.0f; watch = 0; vel = 0.0f;
        cover = -1.0f; ringing = false;
    }

    // A strike on this voice (its reset at every strike calls it, before
    // trigger()), with whether the voice still sounds and the strike's
    // velocity: the curve starts over, as reset(), but a sounding voice
    // glides from the gain it plays at (glide_from), to 1 until trigger()
    // says where the new curve starts.  How loud the ring is and how sharp
    // the last attack was are known only while a curve ran; an idle shaper's
    // gain is 1, which only a softened curve (one starting below 1) steps
    // from, and that glides in full.
    void restrike(bool sounding, float velocity) {
        const float now  = gain + lead;
        const float ring = 1.5708f * level;   // mean |x| → a sine's peak
        float c = -1.0f;
        if (active && edge > 0.0f && vel > 0.0f) {
            const float r = clampf(velocity / vel, 0.0f, 1.0f);
            c = kPunchMaskRel * edge * r * r;
        }
        reset();
        vel = velocity;
        if (!sounding) return;
        ringing = true;
        cover   = (c < 0.0f) ? -1.0f : c;
        level   = ring;    // held for trigger(); apply() starts it over
        glide_from(now, 1.0f);
    }

    // amount: the knob, −1 .. +1.  hold_ms / body_ms: how long the attack
    // stays untouched and how fast the body then drops (a unit picks them for
    // its family; the defaults suit a stick or hand strike).
    void trigger(float amount, float hold_ms = 5.0f, float body_ms = 15.0f) {
        amount = clampf(amount, -1.0f, 1.0f);
        const float now   = gain + lead;   // the gain the voice plays at
        const bool  glide = ringing;
        const float ring  = level, c = cover, v = vel;
        if (amount == 0.0f) {
            reset();
        } else if (amount > 0.0f) {
            gain   = 1.0f;
            target = knob_exp2(-2.5f * amount);
            hold   = (uint32_t)(hold_ms * 0.001f * kSampleRate);
            coef   = 1.0f - expf(-1.0f / (body_ms * 0.001f * kSampleRate));
            active = true;
        } else {
            gain   = 1.0f + 0.95f * amount;
            target = 1.0f;
            hold   = 0;
            coef   = 1.0f - expf(-1.0f / ((2.0f - 18.0f * amount) * 0.001f * kSampleRate));
            active = true;
        }
        vel = v;
        lead = 0.0f;
        if (glide) { level = ring; cover = c; glide_from(now, gain); }
        level   = 0.0f;   // the new hit's own, from here
        edge    = 0.0f;
        watch   = kPunchEdgeLen;
        cover   = -1.0f;
        ringing = false;
    }

    // The glide from `now` to a curve starting at `start` (level: the ring's
    // peak; cover: what the new attack covers, −1 unknown).
    void glide_from(float now, float start) {
        const float step = fabsf(now - start);
        if (step == 0.0f) return;
        const float tau = (cover < 0.0f) ? kPunchGlideMax
                        : fminf(kPunchGlideMax, kPunchGlidePer * step * level / fmaxf(cover, 1e-9f));
        if (tau <= 1.0f) return;   // under a sample: the attack covers a step
        lead     = now - start;
        lead_mul = expf(-1.0f / tau);
        active   = true;
    }

    force_inline float apply(float x) {
        if (!active) return x;
        level = (fabsf(x) * 0.01f) + (level * 0.99f);
        if (watch > 0) {   // the attack
            const float d = fabsf(x - 2.0f * last + last2);
            last2 = last;
            last  = x;
            if (--watch < kPunchEdgeLen - 2) edge = fmaxf(edge, d);   // from the curve's third sample
        }
        if (hold > 0) {
            --hold;
        } else {
            gain += (target - gain) * coef;
            // A softened attack is done once it is back at full level.
            if (target == 1.0f && gain > 0.9999f && lead == 0.0f) { active = false; gain = 1.0f; return x; }
        }
        if (lead == 0.0f) return x * gain;
        const float g = gain + lead;       // a restrike's glide
        lead *= lead_mul;
        if (fabsf(lead) < kPunchLeadEnd) lead = 0.0f;
        return x * g;
    }
};

// The Punch knob's raw value (−100 .. 100) → the shaper's amount.
inline float punch_amount(int32_t knob) { return clampf((float)knob * 0.01f, -1.0f, 1.0f); }

}  // namespace brc
