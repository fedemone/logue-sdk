#pragma once
// Brachetti common library — what every exciter-driven voice has, and its
// life cycle: allocation, the per-sample gate and squelch, the preset-change
// fade and retirement.
//
// Provides: VoiceBase; next_voice (round robin), fuses_with (roll fusion),
// any_fading, fade_out_all, set_all_exciters (one knob into every exciter);
// kNumVoices, kRollFuseSec, kPresetFadeTauSec, kSquelchGuardSamples,
// kSquelchThreshold.
//
// A unit's voice is a VoiceBase plus the layers the unit uses (a modal bank,
// a boom, ...).  Per sample, a unit's voice renders in this order:
//
//   x  = exciter + noise burst + the unit's layers
//   x  = follow_and_gate(x)       level follower, master envelope, squelch
//   x  = punch.apply(x)           the Punch knob's transient shaper (idle at 0)
//   x  = tone_tilt(x)             if the Tone knob is off 0 (master_stage.h)
//   x  = (the unit's onset ramp, if it has one)
//   x  = fade_out(x)              only while a preset change fades it, or a
//                                 hand-over (hand_over) plays it out
//   bus += x * out_gain           MasterStage::kBusGain × the strike's touch
//                                 and accent (StrikeFeel)
//   retire_when_done()
#include "attributes.h"   // force_inline: per-sample code stays inline in every unit
#include <cstddef>
#include <cstdint>
#include "dsp_math.h"
#include "exciter.h"
#include "voice_layers.h"

namespace brc {

constexpr int kNumVoices = 4;   // the CPU budget: at most four voices ring at once
// The voices a unit plays at once: two, where the Poly knob it replaced
// (common slot 2, now blank) shipped and every preset was voiced.  A third
// strike takes the oldest voice; a restrike of the same note joins its own
// (kStrikeKeep).  Up to kNumVoices fits the CPU budget.  A check tool may
// build with -DBRC_VOICES=1 (restrike_check.py: every strike on one slot).
#ifndef BRC_VOICES
#define BRC_VOICES 2
#endif
constexpr uint8_t kVoices = BRC_VOICES;
static_assert(kVoices >= 1 && kVoices <= kNumVoices, "kVoices: 1 to kNumVoices");

// A ringing voice is retired once its level stays under -80 dB, but never in
// the first ~20 ms of a strike, while the exciter is still building it up.
constexpr size_t kSquelchGuardSamples = 1000;
constexpr float  kSquelchThreshold    = 0.0001f;

// A preset change fades the outgoing voices over ~10 ms (6.9 tau reaches
// -60 dB): click-free, short enough not to overlap the new preset audibly.
constexpr float kPresetFadeTauSec = 0.0015f;

// Strokes on the same note closer together than this are ONE physical roll
// (a pressed roll): the units with roll fusion strike them on one voice.
constexpr float kRollFuseSec = 0.080f;

struct VoiceBase {
    bool    is_active        = false;
    bool    is_releasing     = false;
    uint8_t current_note     = 60;
    float   current_velocity = 0.0f;   // MIDI velocity, 0..1, with the human touch

    // Preset-change fade.  A voice cannot survive a preset change — the new
    // preset rewrites the per-voice coefficients — so it fades out and is
    // reclaimed.  fade_mul is exactly 1.0f in normal play, where the fade is
    // skipped entirely.
    float fade     = 1.0f;
    float fade_mul = 1.0f;   // < 1 only while fading out
    // The hand-over (ModalSynth::strike_voice): a voice struck again while it
    // rings plays on, as it rang, in a spare slot, fading out linearly by
    // hand_dec per sample under the new stroke's onset ramp (its exact
    // complement: the ring goes on at its level while the new stroke fades
    // in).  0 in normal play and in a preset change's fade.
    float hand_dec = 0.0f;

    Exciter exciter;

    float tone_lp = 0.0f;    // Tone tilt EQ memory
    float mag_env = 0.0f;    // level follower for the squelch (α = 0.01, τ ≈ 2 ms)
    Punch punch;             // the transient shaper: the unit triggers it at the strike
    // Set at the strike (StrikeFeel, voice_layers.h): the voice → bus gain
    // (MasterStage::kBusGain × the strike's touch and accent level) and the
    // accent's Tone offset (added to the Tone knob for this voice).
    float out_gain    = 0.0f;
    float accent_tone = 0.0f;

    void start(uint8_t note, float velocity) {
        is_active        = true;
        is_releasing     = false;
        current_note     = note;
        current_velocity = velocity;
    }

    // The base part of a voice's reset on every strike.
    void reset_base() {
        mag_env  = 0.0f;
        fade     = 1.0f;     // a re-struck slot is no longer fading
        fade_mul = 1.0f;
        hand_dec = 0.0f;
        exciter.restart();
        tone_lp  = 0.0f;
        punch.reset();
    }

    force_inline bool fading() const { return is_active && fade_mul < 1.0f; }

    // Hand this voice over: it fades out linearly by `dec` per sample (the
    // new stroke's onset increment).  Fading, so it is no longer live.
    void hand_over(float dec) {
        fade     = 1.0f;
        fade_mul = 0.0f;
        hand_dec = dec;
    }

    // Samples since the strike (which voice is the oldest).
    uint32_t age() const { return (uint32_t)exciter.current_frame; }

    // State only Reset() clears (a unit's voice may define its own).
    void on_unit_reset() {}

    // ── Per sample ──────────────────────────────────────────────────────────
    // Level follower, the master envelope (1.0 until AllNoteOff), and the
    // squelch: a released voice retires when it is silent or its envelope has
    // closed; a held one when ring and exciter have both gone silent (the
    // gate may stay held long after the sound has died).
    force_inline float follow_and_gate(float x) {
        mag_env = (fabsf(x) * 0.01f) + (mag_env * 0.99f);
        x *= exciter.master_env.process();
        if (exciter.current_frame > kSquelchGuardSamples) {
            if (is_releasing &&
                (mag_env < kSquelchThreshold || exciter.master_env.state == ENV_IDLE)) {
                is_active = false;
            }
            if (!is_releasing && mag_env < kSquelchThreshold) {
                is_active = false;
            }
        }
        return x;
    }

    force_inline float fade_out(float x) {
        if (fade_mul < 1.0f) {
            if (hand_dec > 0.0f) {
                fade -= hand_dec;
                if (!(fade > 0.0f)) { fade = 0.0f; is_active = false; }
                return x * fade;
            }
            x *= fade;
            fade *= fade_mul;
            if (fade < 0.001f) is_active = false;
        }
        return x;
    }

    // A released voice whose mallet, noise and level have all died.
    force_inline void retire_when_done() {
        if (is_releasing && exciter.finished() && mag_env < kSquelchThreshold) {
            is_active = false;
        }
    }
};

// ── Voice set helpers ───────────────────────────────────────────────────────
// Round-robin within the first `cap` slots (kVoices).
inline uint8_t next_voice(uint8_t last, uint8_t cap) {
    return (uint8_t)((last + 1) % cap);
}

// Roll fusion: a stroke on the same note within fuse_sec of the last one
// re-strikes that voice — one continuous pressed roll, not a pile of whole
// bodies each with its own attack.
template <class Voice>
inline bool fuses_with(const Voice& last, uint8_t note, float fuse_sec) {
    return last.is_active && last.current_note == note &&
           (last.exciter.current_frame < (uint32_t)(fuse_sec * kSampleRate));
}

template <class Voice, int N>
inline bool any_fading(const Voice (&voices)[N]) {
    bool fading = false;
    for (int i = 0; i < N; ++i)
        if (voices[i].is_active && voices[i].fade_mul < 1.0f) fading = true;
    return fading;
}

// One knob into every voice's exciter: set_all_exciters(m_voices,
// &Exciter::set_mallet_res, value).
template <class Voice, int N>
inline void set_all_exciters(Voice (&voices)[N], void (Exciter::*set)(int32_t), int32_t value) {
    for (Voice& v : voices) (v.exciter.*set)(value);
}

// ── The voice budget across a ring-over (ring_over.h) ──────────────────────
// Live voices: ringing and not fading out.
template <class Voice, int N>
inline uint8_t live_voices(const Voice (&voices)[N]) {
    uint8_t n = 0;
    for (int i = 0; i < N; ++i)
        if (voices[i].is_active && voices[i].fade_mul >= 1.0f) ++n;
    return n;
}

// Fade the oldest live voice out with the preset-change fade (~10 ms, click-
// free): a Program change lets the old instrument ring on, and each strike of
// the new one takes its voice from the old one's oldest, so the two together
// never exceed one instrument's kVoices (the CPU budget).  The voice needs age().
template <class Voice, int N>
inline void fade_out_oldest(Voice (&voices)[N]) {
    int oldest = -1;
    for (int i = 0; i < N; ++i) {
        const Voice& v = voices[i];
        if (!v.is_active || v.fade_mul < 1.0f) continue;
        if (oldest < 0 || v.age() > voices[oldest].age()) oldest = i;
    }
    if (oldest >= 0) voices[oldest].fade_mul = env_mul(kPresetFadeTauSec, kSampleRate);
}

// Arm the preset-change fade on every ringing voice (an existing fade is not
// restarted).
template <class Voice, int N>
inline void fade_out_all(Voice (&voices)[N]) {
    const float fmul = env_mul(kPresetFadeTauSec, kSampleRate);
    for (int i = 0; i < N; ++i) {
        Voice& v = voices[i];
        if (!v.is_active) continue;
        if (v.fade_mul >= 1.0f) v.fade_mul = fmul;
    }
}

}  // namespace brc
