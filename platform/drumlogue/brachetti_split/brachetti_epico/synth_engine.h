#pragma once
// Brachetti Epico — synth engine of the brachetti_epico unit.
//
// Cinematic ensemble drums: one strike is a whole section — up to six
// drummers on drums tuned a few cents apart, landing a few milliseconds
// apart, over a diving sub boom and the room's air.  Taikos, Odaikos,
// WarToms, Impact and Thunder.
//
//   presets.h   the presets and their voicing, the ensemble's shape
//   voice.h     one voice: the players and their layers
//   this file   the strike, the ensemble's knobs and the per-sample voice
//
// Knobs, preset loading, note routing and the master stage are the modal
// engine every Brachetti modal unit shares: ../../brachetti_common/modal_synth.h.
// A family of its own, added after the split: it has no counterpart in the
// original brachetti.
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "../../common/runtime.h"

// From brachetti_common (its README.md indexes every helper):
//   dsp_math.h       clampf, kSampleRate, knob_exp2, phase_inc
//   knobs.h          kKnobTextSize, knob::clamp_int, knob::decay,
//                    knob::release, knob_text, name_at, off_unity
//   master_stage.h   MasterStage, tone_tilt
//   modal_bank.h     ModalBank, ModalPresetConfig, nudge_hit_pos
//   modal_synth.h    ModalSynth, kFamilyKnob
//   voice_base.h     kRollFuseSec
//   voice_layers.h   HumanTouch, punch_amount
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

    // The ensemble's own knobs sit in five standard slots (presets.h); the
    // standard knob each displaced plays at the preset's shipped value.
    static constexpr uint8_t role_at(uint8_t slot) {
        return (slot == k_paramPlayers || slot == k_paramSpread || slot == k_paramPunch ||
                slot == k_paramDetune  || slot == k_paramSub) ? brc::kFamilyKnob : slot;
    }
    static int32_t fixed_knob(uint8_t idx, uint8_t role) {
        switch (role) {
        case Param::k_paramPartls: return kShippedPartls[idx];
        case Param::k_paramModel:  return kShippedModel[idx];
        case Param::k_paramRel:    return kShippedRel[idx];
        case Param::k_paramNzRes:  return kShippedNzRes[idx];
        case Param::k_paramNzFltr: return kShippedNzFltr[idx];
        default:                   return 0;
        }
    }
    // Spread in ms, Detune in cents (the strings knobs among them).
    static const char* family_knob_text(uint8_t slot, int32_t value) {
        if (slot == k_paramSpread) {
            snprintf(brc::knob_text(slot), brc::kKnobTextSize, "%dms", (int)spread_ms(value));
            return brc::knob_text(slot);
        }
        if (slot == k_paramDetune) {
            snprintf(brc::knob_text(slot), brc::kKnobTextSize, "%dct", (int)detune_cents(value));
            return brc::knob_text(slot);
        }
        return nullptr;
    }

    // ── Poly: at most kMaxPoly sections ─────────────────────────────────────
    // A voice is a whole ensemble; four of them, struck through a Program
    // change, are the heaviest case this unit has (README, "The CPU budget"),
    // so Poly stops at 3 — on the panel (header.c) and here, for a host that
    // passes more (Brachetti's common Poly slot runs to 4).
    static constexpr int32_t kMaxPoly = 3;
    void setParameter(uint8_t index, int32_t value) {
        if (index == k_paramPoly && value > kMaxPoly) value = kMaxPoly;
        ModalSynth::setParameter(index, value);
    }

    // ── The strike ──────────────────────────────────────────────────────────
    void NoteOn(uint8_t note, uint8_t velocity) {
        // Strokes on the same note inside kRollFuseSec are one pressed roll:
        // the ensemble re-strikes together.
        VoiceState& v = allocate_voice(note, brc::kRollFuseSec);
        // The human touch: this strike a little harder or softer, louder or
        // quieter, nearer the rim or the centre (presets.h, kTouch*).
        const brc::HumanTouch::Strike h = m_touch.roll(kTouchVel, kTouchGainDb, kTouchHit);
        v.start(note, strike_velocity(velocity) * h.vel);
        shape_exciter(v);
        v.reset_for_strike();
        v.exciter.fire();
        v.exciter.set_band_mix(m_model, voicing().noise_band_mix);
        v.onset.trigger(voicing().onset_ms);
        v.out_gain = brc::MasterStage::kBusGain * h.gain;
        // The lead's drum, struck and shaped by every modal knob; the
        // players copy it.  A wider shell (TubRad) also feeds the sub.
        const float body = strike_modal_bank(v, voicing().modal_mix);
        brc::nudge_hit_pos(v.modal, h.hit);
        strike_players(v);
        strike_sub(v, note, body);
        v.punch.trigger(brc::punch_amount(m_params[k_paramPunch]), 10.0f, 40.0f);
    }

    // ── One voice, one block, into the mono bus (out[i * 2]) ────────────────
    void render_voice(VoiceState& v, float* __restrict out, size_t frames, float tone) {
        const bool  tone_active = (tone != 0.0f);
        const float sub_hz = voicing().sub_hz;
        const int   n = v.num_players;
        for (size_t i = 0; i < frames; ++i) {
            if (v.pending && v.t == v.next_at) land_players(v);
            // The exciter's mallet is not heard (its sub-millisecond tick is
            // what the players' sticks replace); it runs for its clock and
            // its noise burst, the air.
            (void)v.exciter.process();
            float x = v.exciter.noise_out_sample * kNoiseGain * v.current_velocity;
            v.pitch.process();
            if (v.boom.active()) {
                v.boom.set_freq((sub_hz + v.pitch.amount * v.pitch.env) * v.boom.tune);
                x += v.boom.process() * v.current_velocity;
            }
            if (v.drums.active) x += v.drums.process() * v.drums_gain;
            for (int p = 0; p < n; ++p)
                if (v.sticks[p].active()) x += v.sticks[p].process(v.exciter.noise_gen) * v.current_velocity;
            x = v.follow_and_gate(x);
            // A player still to land keeps the voice alive through a quiet
            // lead (the squelch only sees the level so far).
            if (v.pending && !v.is_active && !v.is_releasing) v.is_active = true;
            x = v.punch.apply(x);
            if (tone_active) x = brc::tone_tilt(x, v.tone_lp, tone);
            x = v.onset.apply(x);
            x = v.fade_out(x);
            out[i * 2] += x * v.out_gain;
            v.retire_when_done();
            ++v.t;
            if (!v.is_active) break;
        }
    }

    // ── LoadPreset's per-voice coefficients ─────────────────────────────────
    // The noise split corner is set only here.  A ringing ensemble keeps its
    // drums and its sub: they are re-struck only by a strike.
    void load_voicing_into(VoiceState& v) {
        v.exciter.noise_band_mix    = voicing().noise_band_mix;
        v.exciter.noise_hi_lp_coeff = voicing().noise_split;
        if (!v.is_active) load_modal_bank(v);
    }

private:
    // The noise burst runs in PARALLEL with the body (×5, as on every modal
    // unit); the drums are summed at the modal units' ×5.
    static constexpr float kNoiseGain = 5.0f;
    static constexpr float kModalGain = 5.0f;

    const Voicing& voicing() const { return kVoicing[m_preset_idx]; }

    // The ensemble knobs' units.
    static float spread_ms(int32_t knob)    { return 1.2f * (float)brc::knob::clamp_int(knob, 0, 100); }
    static float detune_cents(int32_t knob) { return 0.4f * (float)brc::knob::clamp_int(knob, 0, 100); }
    int players() const {
        return brc::knob::clamp_int(m_params[k_paramPlayers], 1, kMaxPlayers);
    }

    // The players: each rings the struck drum, retuned by its share of the
    // Detune knob's cents (each mode's frequency read back from the struck
    // bank, k = 2 cos w, so every knob that shaped it is kept), at its
    // loudness, landing at its place in the spread and striking its head a
    // little off where the lead did — each varied a little, strike by strike,
    // from the engine's human touch.  The lead (player 0) is the drum as
    // struck, at once.
    void strike_players(VoiceState& v) {
        const int   n      = players();
        const float spread = spread_ms(m_params[k_paramSpread]) * 0.001f * brc::kSampleRate;
        const float cents  = detune_cents(m_params[k_paramDetune]);
        const float tj     = voicing().time_jitter;
        const float vj     = voicing().vel_jitter;
        const brc::ModalBank& b = v.modal;
        v.num_players = (uint8_t)n;
        v.pending     = 0;
        // The ensemble's level: the same sum as at the preset's own player
        // count, in power (more players = denser, not louder).
        const int shipped = brc::knob::clamp_int(kPresetKnobs[m_preset_idx][k_paramPlayers], 1, kMaxPlayers);
        const float level = (n == shipped) ? 1.0f : sqrtf((float)shipped / (float)n);
        v.drums_gain = b.mix * kModalGain * level;
        EnsembleBank& e = v.drums;
        e.lanes  = n * kModesPerPlayer;
        e.active = b.active;
        for (int p = 0; p < n; ++p) {
            v.vel[p] = (p == 0) ? 1.0f : kPlayerVel[p] * (1.0f + vj * m_touch.triangular());
            const float t = (p == 0) ? 0.0f : spread * kPlayerTime[p] * (1.0f + tj * m_touch.triangular());
            v.at[p] = (uint32_t)fmaxf(0.0f, t);
            const float d = (p > 0 && cents > 0.0f) ? exp2f(cents * kPlayerDetune[p] * (1.0f / 1200.0f)) : 1.0f;
            brc::ModalBank pb = b;   // this player's strike on its head
            if (p > 0) brc::nudge_hit_pos(pb, kPlayerHit * m_touch.triangular());
            for (int m = 0; m < kModesPerPlayer; ++m) {
                const int lane = p * kModesPerPlayer + m;
                const bool on  = b.mode_on(m);
                float kk = on ? b.k[m] : 0.0f;
                if (on && d != 1.0f) {
                    const float w = acosf(brc::clampf(0.5f * kk, -1.0f, 1.0f));
                    kk = 2.0f * cosf(fminf(w * d, 0.45f * 6.2831853f));
                }
                e.k_at[lane]   = kk;
                e.env_at[lane] = on ? pb.env[m] * kModeWeight[m] * v.vel[p] : 0.0f;
                e.decay[lane]  = on ? b.decay[m] : 0.0f;
            }
            v.pending |= (uint8_t)(1u << p);
        }
        v.find_next();
        land_players(v);   // the lead, and any player whose place is 0
    }

    // Every player whose time has come lands: its drum starts and its stick
    // strikes.
    void land_players(VoiceState& v) {
        const Voicing& vo = voicing();
        for (int p = 0; p < v.num_players; ++p) {
            if (!((v.pending >> p) & 1u) || v.at[p] != v.t) continue;
            v.drums.land(p);
            v.drums.active = true;
            v.sticks[p].trigger(vo.contact_gain * v.vel[p], vo.contact_ms, vo.thud, vo.knock,
                                vo.knock_hz, vo.knock_ms, vo.grain);
            v.pending &= (uint8_t)~(1u << p);
        }
        v.find_next();
    }

    // The sub: a sine boom diving from (sub_hz + dive_hz) to sub_hz,
    // following the played note from the preset's root.  Sub sets its level
    // around the shipped value — down to silence at 0 (quadratic, continuous
    // with ×1 at the anchor), up 2^(2Δ) — Dkay and Rel its length with the
    // drums', TubRad its weight with the shell's size.
    void strike_sub(VoiceState& v, uint8_t note, float body) {
        const Voicing& vo = voicing();
        const float s = 0.01f * (float)brc::knob::clamp_int(m_params[k_paramSub], 0, 100);
        const float a = 0.01f * (float)kPresetKnobs[m_preset_idx][k_paramSub];
        const float level = (s < a) ? (s / a) * (s / a) : brc::knob_exp2(2.0f * (s - a));
        float decay = vo.sub_decay;
        const float len = brc::knob_exp2(4.5f * (brc::knob::decay(knob(Param::k_paramDkay)) - m_anchor.decay)
                                         + 3.2f * (brc::knob::release(knob(Param::k_paramRel)) - m_anchor.release));
        if (brc::off_unity(len))
            decay = brc::clampf(1.0f - (1.0f - decay) / brc::clampf(len, 0.15f, 6.0f), 0.99000f, 0.99995f);
        v.boom.load(brc::phase_inc(vo.sub_hz), 1.0f, decay, vo.sub_mix * level * body, 0.0f, vo.sub_attack_inc);
        v.boom.tune = exp2f(((float)note - (float)kPresetKnobs[m_preset_idx][k_paramPitch]) * (1.0f / 12.0f));
        v.pitch.set(1.0f, vo.dive_decay, vo.dive_hz);
    }

    // The human touch's generator: one per engine (voice_layers.h says why).
    brc::HumanTouch m_touch;
};
