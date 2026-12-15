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
//   Contact     a physical strike: force pulse, knock    kick (Boom)
//   HumanTouch  per-strike velocity / level / hit jitter all twelve
//   StrikeFeel  one strike's touch and accent            all twelve
//   RollClock   which strokes are a ratchet's, numbered  all twelve
//   carry_boom  a restruck boom keeps ringing            kick tom snare cordiera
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

// A boom struck again while it still rings (a ratchet, a roll): `b` is loaded
// for the new strike, `old` is the boom as it rang.  The waveform goes on
// from where it was (the old phase: no click), at the level of the two rings
// added as energies, the old one damped to kStrikeKeep by the stroke
// (carry_ring); the boom's attack ramp starts at the old ring's share, so
// the ring does not dip under the new attack.  old_scale and new_scale put
// the two on the voice's new output gain (StrikeFeel: the louder of the two
// strikes'), so neither jumps.
inline void carry_boom(Boom& b, const Boom& old, float old_scale, float new_scale) {
    if (!(b.mix > 0.0f)) return;
    const float an = b.env * new_scale;
    b.env = an;
    if (!old.active()) return;
    const float ao = kStrikeKeep * old.env * old.mix * old.attack_env * old_scale / b.mix;
    const float a  = sqrtf(ao * ao + an * an);
    if (!(a > 0.0f)) return;
    b.phase      = old.phase;
    b.env        = a;
    b.attack_env = fmaxf(b.attack_env, ao / a);
}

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
// preset renders byte-identically.  One multiply per sample while active.
struct Punch {
    float    gain   = 1.0f;
    float    target = 1.0f;
    float    coef   = 0.0f;   // one-pole step toward target
    uint32_t hold   = 0;      // samples left before the gain starts to move
    bool     active = false;

    void reset() { gain = 1.0f; target = 1.0f; coef = 0.0f; hold = 0; active = false; }

    // amount: the knob, −1 .. +1.  hold_ms / body_ms: how long the attack
    // stays untouched and how fast the body then drops (a unit picks them for
    // its family; the defaults suit a stick or hand strike).
    void trigger(float amount, float hold_ms = kPunchHoldMs, float body_ms = kPunchBodyMs) {
        amount = clampf(amount, -1.0f, 1.0f);
        if (amount == 0.0f) { reset(); return; }
        active = true;
        if (amount > 0.0f) {
            gain   = 1.0f;
            target = knob_exp2(-2.5f * amount);
            hold   = (uint32_t)(hold_ms * 0.001f * kSampleRate);
            coef   = 1.0f - expf(-1.0f / (body_ms * 0.001f * kSampleRate));
        } else {
            gain   = 1.0f + 0.95f * amount;
            target = 1.0f;
            hold   = 0;
            coef   = 1.0f - expf(-1.0f / ((2.0f - 18.0f * amount) * 0.001f * kSampleRate));
        }
    }

    force_inline float apply(float x) {
        if (!active) return x;
        if (hold > 0) {
            --hold;
        } else {
            gain += (target - gain) * coef;
            // A softened attack is done once it is back at full level.
            if (target == 1.0f && gain > 0.9999f) { active = false; gain = 1.0f; return x; }
        }
        return x * gain;
    }
};

// The Punch knob's raw value (−100 .. 100) → the shaper's amount.
inline float punch_amount(int32_t knob) { return clampf((float)knob * 0.01f, -1.0f, 1.0f); }

// ── Contact: a physical strike ──────────────────────────────────────────────
// What a beater or a stick sounds like as it meets a head.  The exciter's
// mallet is an impulse through two one-poles: a spike well under a
// millisecond with a flat spectrum, heard on its own as a digital tick.  A
// real strike is a FORCE PULSE lasting the contact time — a felt beater 3-6
// ms, a wrapped bachi 2-3 ms, a wooden stick 0.5-1.5 ms — whose spectrum
// rolls off above ~1 / contact time, so a softer strike is a darker one by
// itself.  The layer sounds that pulse three ways:
//   thud    the pulse itself, its DC removed (40 Hz): the weight of the blow
//   knock   a short two-pole ring the pulse strikes — the stick's wood, the
//           beater's felt, the slap of skin — normalised so a pulse much
//           shorter than its period rings it to `knock` × the pulse; a longer
//           (softer) pulse rings it less, as it should
//   grain   noise only while the two touch, shaped by the force and low-passed
//           at 4 / contact time: the texture of skin and wood, with no hiss
//           after the contact
// The half-sine comes from a two-pole oscillator (no sinf per sample).  Idle
// until trigger(); it stops itself once the knock and the DC blocker have
// rung out.
struct Contact {
    uint32_t   n        = 0;      // samples since the strike
    uint32_t   len      = 0;      // the pulse's length: the contact time
    uint32_t   end      = 0;      // 0 = idle, else the sample the layer stops at
    float      k        = 0.0f;   // the half-sine oscillator: 2 cos(π / len)
    float      s1       = 0.0f;   // its last two values
    float      s2       = 0.0f;
    float      amp      = 0.0f;   // the pulse's peak
    float      thud     = 0.0f;
    float      dc       = 0.0f;   // DC blocker state
    float      dc_a     = 0.0f;
    float      knock_in = 0.0f;   // drive into the knock (0 = none)
    Resonator2 knock    = {0.0f, 0.0f, 0.0f, 0.0f};
    float      grain    = 0.0f;   // grain level, normalised for its low-pass
    float      grain_lp = 0.0f;
    float      grain_a  = 0.0f;

    void reset() {
        n = len = end = 0;
        k = s1 = s2 = amp = thud = dc = dc_a = knock_in = grain = grain_lp = grain_a = 0.0f;
        knock = {0.0f, 0.0f, 0.0f, 0.0f};
    }

    // amp: the pulse's peak; contact_ms: how long beater and head touch;
    // thud / knock / grain: the three parts' levels (× amp); knock_hz and
    // knock_ms: the knock's pitch and T60.  Exact math: once per strike.
    //
    // Exact cosf / sinf / expf where they set a coefficient that rings (the
    // pulse oscillator, the knock's pole: a fast approximation there detunes
    // or destabilises them); the fast versions where only a tone or a level
    // is approximate (the grain's cutoff and its normalisation).  One division
    // per strike: 1 / len, reused.
    void trigger(float amp_, float contact_ms, float thud_, float knock_, float knock_hz,
                 float knock_ms, float grain_) {
        len = (uint32_t)fmaxf(kContactMinSamples, contact_ms * kMsToSec * kSampleRate);
        const float inv_len = 1.0f / (float)len;
        const float w = kPi * inv_len;
        k  = 2.0f * cosf(w);
        s1 = 0.0f;
        s2 = -sinf(w);
        amp  = amp_;
        thud = thud_;
        dc   = 0.0f;
        dc_a = kContactDcCoef;
        knock = {0.0f, 0.0f, 0.0f, 0.0f};
        knock_in = 0.0f;
        uint32_t tail = (uint32_t)(kContactDcTailSec * kSampleRate);
        if (knock_ > 0.0f && knock_hz > 0.0f && knock_ms > 0.0f) {
            const float hz = fminf(knock_hz, kNyquistGuard * kSampleRate);
            knock.tune(hz, expf(kLn0001 / (knock_ms * kMsToSec * kSampleRate)));
            knock_in = knock_ * sinf(phase_inc(hz)) * (0.5f * kPi) * inv_len;
            const uint32_t ring = (uint32_t)(kContactRingTail * knock_ms * kMsToSec * kSampleRate);
            if (ring > tail) tail = ring;
        }
        grain_lp = 0.0f;
        grain_a  = one_pole_coeff_fast(kContactGrainHzMs / fmaxf(contact_ms, kContactMinMs));
        grain    = grain_ * fasterSqrt((2.0f - grain_a) / grain_a) * kSqrt3;   // the low-passed noise back to unit RMS
        n   = 0;
        end = len + tail;
    }

    // How long a strike of velocity 0..1 touches the head, from the contact
    // time of the hardest one: a softer strike is a longer one (×(1 +
    // kContactSoftStretch) at the softest), so it is darker by itself.
    static float contact_ms_at(float hardest_ms, float velocity) {
        return hardest_ms * (1.0f + kContactSoftStretch * (1.0f - clampf(velocity, 0.0f, 1.0f)));
    }

    force_inline bool active() const { return end > 0; }

    force_inline float process(FastNoise& noise) {
        float f = 0.0f;
        if (n < len) {
            f = s1 * amp;
            const float next = (k * s1) - s2;
            s2 = s1;
            s1 = next;
        }
        float out = thud * one_pole_hp(f, dc_a, dc);
        if (knock_in != 0.0f) out += knock.ring(f * knock_in);
        if (n < len && grain > 0.0f) out += one_pole_lp(noise.process(), grain_a, grain_lp) * f * grain;
        if (++n >= end) end = 0;
        return out;
    }
};

// ── Human touch ─────────────────────────────────────────────────────────────
// No two strikes by a person are the same: each lands a little harder or
// softer, louder or quieter, nearer the rim or the centre.  A family draws
// one Strike per NoteOn and applies it (the velocity before the exciter is
// shaped, the level on the voice's output, the hit position with
// nudge_hit_pos on the struck bank); the ranges are the family's.  The
// offsets are triangular (two uniform draws averaged): small deviations are
// common, the extremes rare, as with a player.
// One generator per ENGINE, not per voice: per-voice generators seeded alike
// would repeat the same offsets on consecutive strikes.  It is never reset: a
// fresh unit renders the same every time (the checks compare renders), and a
// performance does not repeat itself from one play to the next.
// The state starts at 0 and seeds itself on the first draw (xorshift32 never
// returns to 0 from a non-zero seed): a zero default keeps a unit's synth
// object in .bss, where a non-zero one would move all of it into .data.
struct HumanTouch {
    uint32_t state = 0;   // 0 = not seeded yet (see above)

    struct Strike {
        float vel;    // × the strike velocity
        float gain;   // × the voice's level
        float hit;    // HitPos offset (0.98 = the knob's whole travel to the rim)
    };

    // A uniform number in [-1, 1).
    float uniform() {
        if (state == 0) state = kHumanTouchSeed;
        return (float)(xorshift32(state) >> 8) * kInvHalfU24 - 1.0f;
    }
    // Triangular in (-1, 1): most draws near 0.
    float triangular() { return 0.5f * (uniform() + uniform()); }

    // One strike: velocity within ±vel_range (a fraction), level within
    // ±gain_db, hit position within ±hit_range.  The level's 2^x is
    // exp2_near0 (dsp_math.h): fast, and unlike the fast library versions not
    // biased, so the level stays zero-mean (gain_db up to 1.5 dB keeps it
    // inside its |x| <= 0.25).
    Strike roll(float vel_range, float gain_db, float hit_range) {
        Strike s;
        s.vel  = 1.0f + vel_range * triangular();
        s.gain = exp2_near0(gain_db * kInvDbPerDoubling * triangular());
        s.hit  = hit_range * triangular();
        return s;
    }
};

// ── The accent ──────────────────────────────────────────────────────────────
// How much of an accent a strike is, 0..1, from its incoming velocity: 0 up
// to kAccentFrom, then growing as the square of the way to full velocity.
// The drumlogue's sequencer accent arrives as velocity.
inline float accent_amount(float velocity) {
    const float a = clampf((velocity - kAccentFrom) * kAccentSpan, 0.0f, 1.0f);
    return a * a;
}

// ── Roll clock ──────────────────────────────────────────────────────────────
// Which strokes are a roll's (a ratchet's): one on the same note within
// kRollGlueSec of the one before.  A unit advances it by every block's
// frames and asks it at every strike; such a stroke's attack is glued
// (MasterStage::accent at kRollGlue), so the limiter does not duck the ring
// under every stroke.
// It also numbers a roll's strokes (stroke: 0 the first, or a lone stroke;
// then 1, 2, ...), so the human touch can play them from two hands
// (strike_feel).  The number runs 1..128 and round again, keeping the hands'
// alternation.
struct RollClock {
    uint32_t since  = 0xFFFFFFFFu;   // samples since the last strike (stops counting past the window)
    uint8_t  note   = 0;
    uint8_t  stroke = 0;             // the last strike's number in its roll

    bool strike(uint8_t n) {
        const bool roll = (n == note) && (since < kRollGlueSamples);
        since  = 0;
        note   = n;
        stroke = roll ? (uint8_t)((stroke & 0x7Fu) + 1u) : 0u;
        return roll;
    }
    void advance(size_t frames) { if (since < kRollGlueSamples) since += (uint32_t)frames; }
    void reset() { since = 0xFFFFFFFFu; stroke = 0; }
};

// ── One strike's feel ───────────────────────────────────────────────────────
// What the human touch and the accent make of one strike, applied by the
// family: vel × the strike velocity (before the exciter is shaped), gain ×
// the voice's output level, hit as nudge_hit_pos on the struck bank, tone
// added to the Tone knob for this voice, drive into MasterStage::accent (the
// attack's soft clip).  The accent makes a really hard hit: louder, brighter,
// and with a dense, driven attack that the limiter does not duck (constants.h,
// kAccent*).  All neutral (1, 1, 0, 0, 0) when neither is on, and then
// exactly so: the voice renders bit for bit as without them.
struct StrikeFeel {
    float velocity = 0.0f;   // the strike velocity, touch included
    float gain     = 1.0f;
    float hit      = 0.0f;
    float tone     = 0.0f;
    float drive    = 0.0f;
};

// velocity: the incoming velocity, 0..1.  draw: false where the strike takes
// no human touch (under BRC_PLAY_AS_BEFORE, where the family had none; and
// under BRC_NO_TOUCH, for every strike).  roll_stroke: the strike's number in
// a ratchet (RollClock::stroke; 0 for its first stroke and a lone strike).
// A ratchet's later strokes take a wider touch (kRollTouch*), and the odd
// ones come from the other hand: a little off the first hand's spot and a
// little softer (kRollHand*).  The draw is the same either way, so a strike
// that is not a ratchet's plays exactly as before ratchets had their own.
inline StrikeFeel strike_feel(HumanTouch& t, float velocity, bool draw, uint8_t roll_stroke = 0) {
    StrikeFeel f;
    f.velocity = velocity;
    if (draw && kHumanTouchOn) {
        HumanTouch::Strike h = (roll_stroke == 0)
            ? t.roll(kTouchVel, kTouchGainDb, kTouchHit)
            : t.roll(kRollTouchVel, kRollTouchGainDb, kRollTouchHit);
        if (roll_stroke & 1u) {
            h.vel *= kRollHandVel;
            h.hit += kRollHandHit;
        }
        f.velocity = velocity * h.vel;
        f.gain     = h.gain;
        f.hit      = h.hit;
    }
    if (!kPlayAsBefore) {
        const float a = accent_amount(velocity);
        if (a > 0.0f) {
            f.gain  *= exp2f(a * kAccentGainDb * kInvDbPerDoubling);
            f.tone   = a * kAccentTone;
            f.drive  = a;
        }
    }
    return f;
}

}  // namespace brc
