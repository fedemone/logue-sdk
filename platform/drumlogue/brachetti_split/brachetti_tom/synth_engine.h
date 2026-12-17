#pragma once
// Brachetti Tom — synth engine of the brachetti_tom unit.
//
// Toms and hand drums: Djambe, Ac Tom, DeepBs, Conga, Handpan, Bongo and
// RackTom.  A voice is a mallet + noise exciter, a membrane modal bank, a
// boom oscillator (Ac Tom, DeepBs, Bongo, RackTom — RackTom's glides) and a
// stick / hand-slap transient.
//
//   presets.h   the presets and their voicing
//   voice.h     one voice and its layers
//   this file   the strike, the tom's knob mappings and the per-sample voice
//
// Knobs, preset loading, note routing and the master stage are the modal
// engine every Brachetti modal unit shares: ../../brachetti_common/modal_synth.h.
//
// Split from the 40-preset brachetti unit (platform/drumlogue/brachetti,
// which documents its history).  At the knob values the presets ship
// with, each renders bit-identically to the same preset there;
// tools/brachetti_equiv checks it.
#include <cstddef>
#include <cstdint>

#include "../../common/runtime.h"

// From brachetti_common (its README.md indexes every helper):
//   dsp_math.h       clampf, knob_exp2
//   knobs.h          knob::percent, name_at, off_anchor, voiced_at
//   master_stage.h   tone_tilt
//   modal_bank.h     ModalBank, ModalPresetConfig, kMaxModes
//   modal_synth.h    ModalSynth, kFamilyKnob
//   voice_base.h     kRollFuseSec
//   voice_layers.h   StrikeFeel, punch_amount
#include "../../brachetti_common/dsp_math.h"
#include "../../brachetti_common/knobs.h"
#include "../../brachetti_common/master_stage.h"
#include "../../brachetti_common/modal_bank.h"
#include "../../brachetti_common/modal_synth.h"
#include "../../brachetti_common/voice_base.h"
#include "../../brachetti_common/voice_layers.h"
#include "presets.h"
#include "voice.h"

class alignas(16) BrachettiSynth : public brc::ModalSynth<BrachettiSynth, VoiceState> {
public:
    // ── The presets (presets.h), as the modal engine reads them ─────────────
    static constexpr int k_NumPrograms = kNumPresets;
    static const char* getPresetName(uint8_t idx) { return preset_name(idx); }
    static const char* preset_name(uint8_t idx) { return brc::name_at(kPresetNames, idx, "Unknown"); }   // = presets.h preset_name (spelled out: no ::, so the class also compiles inside Brachetti's namespace)
    static const int16_t* preset_knobs(uint8_t idx) { return kPresetKnobs[idx]; }
    static const brc::ModalPresetConfig& modal_config(uint8_t idx) { return kModalConfigs[idx]; }
    static float out_trim(uint8_t idx) { return kOutTrim[idx]; }
    // Knobs retuned by ear since the preset was voiced (presets.h kRetuned).
    static int32_t voiced_at(uint8_t idx, uint8_t role, int32_t shipped) {
        return brc::voiced_at(kRetuned, idx, role, shipped);
    }

    // Punch sits in Rel's slot (presets.h); Rel plays at each preset's
    // shipped value.
    static constexpr uint8_t role_at(uint8_t slot) {
        return (slot == k_paramPunch) ? brc::kFamilyKnob : slot;
    }
    static int32_t fixed_knob(uint8_t idx, uint8_t role) { (void)role; return kShippedRel[idx]; }

    // ── The strike ──────────────────────────────────────────────────────────
    void NoteOn(uint8_t note, uint8_t velocity) {
        // A stroke on a note still ringing joins its ring: one drum
        // (strike_voice; fused inside the roll window before the join came).
        VoiceState& v = strike_voice(note, true, roll_window());
        const brc::StrikeFeel f = feel(velocity);
        v.start(note, f.velocity);
        shape_exciter(v);
        v.reset_for_strike();
        v.exciter.fire();
        v.exciter.set_band_mix(m_model, voicing().noise_band_mix);
        v.boom.load(voicing().boom_inc, voicing().boom_env, voicing().boom_decay,
                    voicing().boom_mix, voicing().boom_attack_env, voicing().boom_attack_inc);
        // RackTom's boom and the tracked booms glide with the pitch envelope;
        // a strike resets it, so it is restored here (adding a preset here
        // changes its sound).
        if (m_preset_idx == k_RackTom || voicing().boom_hz > 0.0f)
            v.pitch.set(voicing().pitch_env, voicing().pitch_decay, voicing().pitch_amount);
        if (voicing().glide_ms > 0.0f) v.curve.trigger(voicing().glide_hold_ms, voicing().glide_ms);
        v.onset.trigger(voicing().onset_ms);
        if (voicing().chirp_hz > 0.0f) v.chirp.trigger(voicing().chirp_hz);
        // A wider shell (TubRad) also feeds more energy into the boom.
        v.boom.mix *= strike_modal_bank(v, voicing().modal_mix);
        touch_bank(v, f);
        if (voicing().bank_glide > 0.0f) capture_bank(v);
        trigger_slap(v, note);
        dial_slap(v);
        finish_strike(v, f, brc::punch_amount(m_params[k_paramPunch]));
    }

    // ── One voice, one block, into the mono bus (out[i * 2]) ────────────────
    void render_voice(VoiceState& v, float* __restrict out, size_t frames, float tone) {
        const float vtone = tone + v.accent_tone;   // the Tone knob plus this strike's accent
        const bool tone_active = (vtone != 0.0f);
        const float boom_hz = voicing().boom_hz;   // > 0: a tracked (gliding) boom
        const float glide   = voicing().glide;
        const bool  bank_glide = (voicing().bank_glide > 0.0f) && (boom_hz > 0.0f);
        for (size_t i = 0; i < frames; ++i) {
            float exciter_sig = v.exciter.process();
            if (v.chirp.active()) exciter_sig += v.chirp.process();
            float x = exciter_sig * v.current_velocity;
            v.pitch.process();
            x += v.exciter.noise_out_sample * kNoiseGain * v.current_velocity;
            if (v.slap.active()) x += v.slap.process(v.exciter.noise_gen) * v.current_velocity;
            if (v.boom.active()) {
                // RackTom's THUMP is a pitch bend, not a mode: one partial
                // sliding 160 → 110 Hz (τ ≈ 55 ms) in rock-rack-tom-1.wav, at
                // rest on 175 Hz at the shipped note; boom.tune carries the
                // note ratio, so the whole drum still transposes.
                if (m_preset_idx == k_RackTom)
                    v.boom.set_freq((174.61f + v.pitch.amount * v.pitch.env) * v.boom.tune);
                else if (boom_hz > 0.0f) {
                    const float bend = v.curve.active() ? v.curve.process() : v.pitch.env;
                    const float hz = boom_hz + glide * v.pitch.amount * bend;
                    v.glide_hz = hz;
                    v.boom.set_freq(hz * v.boom.tune);
                }
                x += v.boom.process() * v.current_velocity;
            } else if (bank_glide) {
                // A silent boom still carries the bend the bank follows.
                const float bend = v.curve.active() ? v.curve.process() : v.pitch.env;
                v.glide_hz = boom_hz + glide * v.pitch.amount * bend;
            }
            if (bank_glide && (i & 15u) == 0u && v.modal.active) glide_bank(v);
            if (v.modal.active) {
                const float modes = v.modal.process();
                x += modes * v.chirp.open_modal(v.modal.mix) * kModalGain;
            }
            x = v.follow_and_gate(x);
            x = v.punch.apply(x);
            if (tone_active) x = brc::tone_tilt(x, v.tone_lp, vtone);
            x = v.onset.apply(x);
            x = v.fade_out(x);
            out[i * 2] += x * v.out_gain;
            v.retire_when_done();
        }
    }

    // ── LoadPreset's per-voice coefficients ─────────────────────────────────
    // The noise split corner is set only here.
    void load_voicing_into(VoiceState& v) {
        v.exciter.noise_lp_state    = 0.0f;
        v.exciter.noise_band_mix    = voicing().noise_band_mix;
        v.exciter.noise_hi_lp_state = 0.0f;
        v.exciter.noise_hi_lp_coeff = voicing().noise_split;
        v.pitch.set(voicing().pitch_env, voicing().pitch_decay, voicing().pitch_amount);
        v.boom.load(voicing().boom_inc, voicing().boom_env, voicing().boom_decay,
                    voicing().boom_mix, voicing().boom_attack_env, voicing().boom_attack_inc);
        load_modal_bank(v);
    }

private:
    // The noise burst runs in PARALLEL with the body, keeping the broadband
    // character a resonator would pitch-filter away; ×5 brings it into the
    // ballpark of the ×15 mallet.  The modal bank was voiced at ×5.
    static constexpr float kNoiseGain = 5.0f;
    static constexpr float kModalGain = 5.0f;

    const Voicing& voicing() const { return kVoicing[m_preset_idx]; }

    // Roll fusion: strokes on the same note inside this window are one
    // pressed roll.  DeepBs keeps ONE body out to 300 ms: overlapping bodies
    // of the longest membrane here turn the low end to porridge — and a real
    // bass drum cannot do that, the beater damps the head it just struck.
    float roll_window() const {
        return (m_preset_idx == k_Taiko2) ? 0.300f : brc::kRollFuseSec;
    }

    // Bank glide: the modes' frequencies at the strike, read back from the
    // struck bank (k = 2 cos w), so every knob that shaped them is in.
    static void capture_bank(VoiceState& v) {
        for (int i = 0; i < brc::kMaxModes; ++i)
            v.bank_w[i] = acosf(brc::clampf(0.5f * v.modal.k[i], -1.0f, 1.0f));
        v.glide_hz0 = 0.0f;   // taken from the first rendered sample
    }

    // Every 16 samples: each mode retuned to its strike frequency × the boom's
    // glide ratio.  Changing k alone would scale a mode's amplitude by
    // sin(w_old) / sin(w_new); the oscillator is rescaled to keep it.
    static void glide_bank(VoiceState& v) {
        if (v.glide_hz0 <= 0.0f) v.glide_hz0 = v.glide_hz;
        if (v.glide_hz0 <= 0.0f) return;
        const float ratio = v.glide_hz / v.glide_hz0;
        brc::ModalBank& b = v.modal;
        for (int i = 0; i < brc::kMaxModes; ++i) {
            if (!b.mode_on(i) || v.bank_w[i] <= 0.0f) continue;
            const float k_old = b.k[i];
            const float s_old = 1.0f - 0.25f * k_old * k_old;          // sin² w_old
            const float w_new = fminf(v.bank_w[i] * ratio, 0.45f * 6.2831853f);
            const float k_new = 2.0f * cosf(w_new);
            const float y1 = b.y1[i], y2 = b.y2[i];
            const float i_old = y1 * y1 + y2 * y2 - k_old * y1 * y2;   // A² sin² w_old
            const float i_new = y1 * y1 + y2 * y2 - k_new * y1 * y2;
            b.k[i] = k_new;
            if (s_old > 1e-9f && i_new > 1e-12f) {
                const float s_new = 1.0f - 0.25f * k_new * k_new;
                const float g = sqrtf((i_old / s_old) * s_new / i_new);
                b.y1[i] = y1 * g;
                b.y2[i] = y2 * g;
            }
        }
    }

    // The broadband attack the modal bank cannot make.
    void trigger_slap(VoiceState& v, uint8_t note) const {
        if (m_preset_idx == k_AcousticTom) {
            // The close-room reference's bright stick contact (~1.5 kHz
            // centroid): ~1.1-4.3 kHz, T60 ≈ 30 ms.
            v.slap.trigger(1.0f, 0.99539f, 3.00f, 0.130f, 0.420f);
        } else if (m_preset_idx == k_RackTom) {
            // Measured from rock-rack-tom-1.wav: a stick on a tuned tom head
            // is mostly a MID thwack (12 % of the 0-30 ms energy in 300 Hz-
            // 1 kHz, under 3 % in 1-6 kHz), so the band is ~250 Hz-1.15 kHz.
            // The gain must stay small: a burst big enough to chase that 12 %
            // pins the master limiter, which ducks the hit and recovers into a
            // swell; 2.5 is the last value that still decays monotonically.
            v.slap.trigger(1.0f, 0.99539f, 2.5f, 0.030f, 0.135f);
            // The glide is absolute Hz: fold the note ratio into boom.tune so
            // RackTom tracks its note.  (After the strike's reset, which sets
            // tune back to 1.0.)
            v.boom.tune = exp2f(((float)note - 53.0f) * (1.0f / 12.0f));
        } else if (voicing().slap_gain > 0.0f) {
            v.slap.trigger(1.0f, voicing().slap_decay, voicing().slap_gain,
                           voicing().slap_a_lo, voicing().slap_a_hi);
        }
        // A tracked boom follows the played note from the preset's root.
        if (voicing().boom_hz > 0.0f)
            v.boom.tune = exp2f(((float)note - (float)kPresetKnobs[m_preset_idx][k_paramPitch])
                                * (1.0f / 12.0f));
    }

    // VlMllRes and VlMllStf on the SLAP (REFERENCE-ANCHORED; every tom ships
    // both at 0).  VlMllRes = velocity-weighted slap PROMINENCE: it scales a
    // shipped slap, or raises a hand-slap burst (~1-4.6 kHz, T60 ≈ 21 ms) on a
    // preset without one.  VlMllStf = slap SHARPNESS: brighter and shorter
    // up, rounder and longer down.
    void dial_slap(VoiceState& v) const {
        const float vel   = brc::clampf(v.current_velocity, 0.0f, 1.0f);
        const float d_vr  = brc::knob::percent(m_params[k_paramVlMllRes]) - m_anchor.vel_res;
        const float d_vs  = brc::knob::percent(m_params[k_paramVlMllStf]) - m_anchor.vel_stiff;
        if (brc::off_anchor(d_vr)) {
            if (v.slap.env > 0.0005f) {
                v.slap.gain = fminf(8.0f, v.slap.gain * brc::knob_exp2(3.0f * d_vr * (0.4f + 0.6f * vel)));
            } else if (d_vr > 0.0f) {
                v.slap.trigger(fminf(2.0f, d_vr * (0.8f + 1.9f * vel)), 0.99340f, 3.20f, 0.120f, 0.450f);
            }
        }
        if (brc::off_anchor(d_vs) && v.slap.env > 0.0005f) {
            const float snap = d_vs * (0.5f + 0.5f * vel);
            v.slap.a_lo = brc::clampf(v.slap.a_lo * brc::knob_exp2(1.2f * snap), 0.05f, 0.45f);
            v.slap.a_hi = brc::clampf(v.slap.a_hi * brc::knob_exp2(0.8f * snap), 0.15f, 0.80f);
            const float one_minus = (1.0f - v.slap.decay) * brc::knob_exp2(1.2f * snap);
            v.slap.decay = brc::clampf(1.0f - one_minus, 0.98500f, 0.99950f);
        }
    }
};
