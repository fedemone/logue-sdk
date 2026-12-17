#pragma once
// Brachetti Kernel — synth engine of the brachetti_kernel unit.
//
// Timpani and Taiko on the dense coupled-resonator drum kernel
// (modal_drum_kernel.h: ~280 measured and fill modes, a recorded knock, a
// noise wedge, two kettles) with its own master stage.
//
//   presets.h            the knob layout and the presets
//   modal_drum_kernel.h  the drum (tables in modal_drum_data.h)
//   this file            the knobs → the kernel's modifiers, and the master stage
//
// The knob helpers and the master knobs (Tone, Cutoff / Resnc, Gain) are the
// ones every Brachetti unit shares (../../brachetti_common).
//
// Split from the 40-preset brachetti unit (platform/drumlogue/brachetti,
// which documents its history).  At the knob values the presets ship with,
// each renders bit-identically to the same preset there; tools/brachetti_equiv
// checks it.
#include <cstddef>
#include <cstdint>

#include "../../common/runtime.h"
#include "unit.h"

// From brachetti_common (its README.md indexes every helper):
//   common_knobs.h   CommonKnobs, common_knob_text, is_common_knob
//   constants.h      kAccentToneOff, kAccentToneSec, kInvSampleRate,
//                    kPlayAsBefore, kSampleRate
//   dsp_math.h       clampf, knob_exp2
//   knobs.h          Anchors, format_hz, format_int, format_percent,
//                    format_tenths, is_host_knob, kKnobTextSize,
//                    knob::clamp_int, knob::decay, knob::gain_drive,
//                    knob::hit_pos, knob::inharm, knob::mallet_res,
//                    knob::mallet_stiff, knob::material, knob::noise_freq,
//                    knob::noise_mix, knob::percent, knob::release,
//                    knob::shell_depth, knob::tube_radius, knob_text,
//                    midi_velocity, seed_host_knobs, voiced_at
//   master_stage.h   MasterControls, brickwall, tanh_knee, tone_tilt,
//                    write_stereo
//   voice_layers.h   HumanTouch, Punch, RollClock, StrikeFeel, punch_amount,
//                    strike_feel
#include "../../brachetti_common/common_knobs.h"
#include "../../brachetti_common/constants.h"
#include "../../brachetti_common/dsp_math.h"
#include "../../brachetti_common/knobs.h"
#include "../../brachetti_common/master_stage.h"
#include "../../brachetti_common/voice_layers.h"
#include "modal_drum_kernel.h"
#include "presets.h"

class alignas(16) BrachettiSynth {
public:
    static constexpr int k_NumPrograms = kNumPresets;

    // ==========================================================================
    // Lifecycle
    // ==========================================================================
    inline int8_t Init(const unit_runtime_desc_t* desc) {
        // The drumlogue is 48 kHz stereo; anything else is not this unit's host.
        if (desc->samplerate != (uint32_t)brc::kSampleRate) return k_unit_err_samplerate;
        if (desc->output_channels != 2) return k_unit_err_geometry;
        // The knobs LoadPreset does not write start at their header.c defaults.
        brc::seed_host_knobs(*this, kHostKnobs);
        Reset();
        LoadPreset(0);
        return k_unit_err_none;
    }

    inline void Teardown() {}   // static memory only: nothing to free

    // A hard flush of RUNTIME state — never a parameter's value: both kettles'
    // rings, the tilt EQ's memory and the master filter's memory.
    inline void Reset() {
        m_kernel.Flush();
        m_tone_lp = 0.0f;
        m_accent_tone = 0.0f;
        m_master.clear_filter();
        m_punch.reset();
        m_roll.reset();
    }

    inline void Resume() {}
    inline void Suspend() { AllNoteOff(); Reset(); }

    // ==========================================================================
    // Presets
    // ==========================================================================
    static inline const char* getPresetName(uint8_t idx) { return preset_name(idx); }
    inline uint8_t getPresetIndex() const { return m_preset_idx; }

    // The current preset's root note and the note the sequencer plays (root +
    // Pitch).  Host tools use these; nothing on the device reads them.
    inline uint8_t PresetRootNote() const { return m_common.note.root; }
    inline uint8_t PlayedNote() const     { return m_common.note.note; }

    inline void LoadPreset(uint8_t idx) {
        if (idx >= kNumPresets) return;   // before anything is written
        m_preset_idx = idx;
        m_params[k_paramProgram] = idx;
        const int16_t* row = kPresetKnobs[idx];
        m_common.note.set_root((uint8_t)row[k_paramPitch]);   // the Pitch column is the root
        for (uint8_t p = 0; p < k_lastParamIndex; ++p)
            if (p != k_paramProgram && !brc::is_host_knob(kHostKnobs, p)) setParameter(p, row[p]);
        capture_anchors(row);

        // Bind the recipe behind the approved standalone render.  ref_drive is
        // the master drive the shipped Gain column produces; the master stage
        // divides it back out, so the shipped preset is transparent.
        const float ref_drive = brc::knob::gain_drive(row[k_paramGain]);
        m_kernel.Configure(kRecipes[idx], ref_drive);
        m_tone_lp = 0.0f;
        refresh_kernel_mods();
    }

    // ==========================================================================
    // Knobs
    // ==========================================================================
    inline int32_t getParameterValue(uint8_t index) const {
        return (index < k_lastParamIndex) ? m_params[index] : 0;
    }

    inline void setParameter(uint8_t index, int32_t value) {
        if (index >= k_lastParamIndex) return;
        m_params[index] = value;
        switch (index) {
        case k_paramProgram:  LoadPreset((uint8_t)value); return;   // configures the kernel itself
        // The common knobs.  Pitch: semitones from the preset's root; it
        // rides each NoteOn, which retunes a kettle there.  (The kernel
        // always has its two kettles: no voice count.)
        case k_paramPitch:
        case k_paramTone:
        case k_paramCutoff:
        case k_paramResnc:
        case k_paramGain:     m_params[index] = m_common.set(index, value, m_params, m_master); break;
        // Stored ÷10 (0-200 = 0-2000), stored clamped.
        case k_paramDkay:     m_params[index] = brc::knob::clamp_int(value, 0, 200); break;
        default: break;
        }
        // Every other knob is a kernel modifier: re-derive them all (cheap
        // scalar math; the mods that move decay poles are amortised inside
        // ModalDrumKernel::Process).
        refresh_kernel_mods();
    }

    inline const char* getParameterStrValue(uint8_t index, int32_t value) const {
        if (index == k_paramProgram) return preset_name((uint8_t)value);   // the preset being browsed
        if (brc::is_common_knob(index)) {
            const char* c = brc::common_knob_text(index, value);
            return c ? c : "---";
        }
        switch (index) {
        case k_paramPartls:   // the fraction of the membrane fill this position keeps
            return brc::format_percent(brc::knob_text(index), brc::kKnobTextSize,
                                       (int)(fill_density(brc::knob::clamp_int(value, 0, 4)) * 100.0f + 0.5f));
        case k_paramMlltStif: return brc::format_int(brc::knob_text(index), brc::kKnobTextSize, (int)(value * 100));
        case k_paramDkay:     return brc::format_int(brc::knob_text(index), brc::kKnobTextSize, (int)(value * 10));
        case k_paramNzFltFrq: return brc::format_hz(brc::knob_text(index), brc::kKnobTextSize, value);
        case k_paramDepth:    // only a drum with a shell's air has a depth
            if (!kRecipes[m_preset_idx]->cavity) return "---";
            return brc::format_tenths(brc::knob_text(index), brc::kKnobTextSize, brc::knob::clamp_int(value, 50, 300), "in");
        default:              return "---";
        }
    }

    // ==========================================================================
    // Notes
    // ==========================================================================
    // Two kettles: a repeat of a kettle's note retriggers that drum in place
    // (energy accumulates — a roll); a new note takes the other kettle,
    // retuned synchronously, so the first ring is untouched.
    inline void NoteOn(uint8_t note, uint8_t velocity) {
        // The velocity drives the strike impulse and the knock, after the
        // human touch (velocity and level) and with the accent (level, Tone):
        // brc::StrikeFeel.  The kettles
        // are linear and a restrike adds to the ring already there.  The
        // kernel's own limiter is a waveshaping knee that already drives a
        // hard hit's attack (tanh_knee), so it takes no attack drive.
        // A ratchet's stroke (brc::RollClock) takes the ratchet's wider touch,
        // from two hands; it is not glued (no attack drive, as above).
        const bool roll = !brc::kPlayAsBefore && m_roll.strike(note);
        const brc::StrikeFeel f = brc::strike_feel(m_touch, brc::midi_velocity(velocity), !brc::kPlayAsBefore,
                                                   roll ? m_roll.stroke : (uint8_t)0);
        const float ratio = exp2f(((float)note - m_kernel.RootNote()) * 0.0833333333f);
        m_kernel.Trigger(note, ratio, f.velocity, f.gain);
        // The kettles share one output: the accent's brightness on the unit's
        // Tone, the hardest recent strike's, fading (kAccentToneSec).
        m_accent_tone = fmaxf(m_accent_tone, f.tone);
        // The kernel's two kettles share one output, so Punch shapes the unit
        // from each strike (a strike on the other kettle restarts it).
        m_punch.trigger(brc::punch_amount(m_params[k_paramPunch]), 8.0f, 30.0f);
    }

    // The drums ring out under their measured decays: note-offs, gate-offs and
    // AllNoteOff do nothing (Reset / Suspend silence them).
    inline void NoteOff(uint8_t note) { (void)note; }
    inline void GateOff() {}
    // ── The aggregate bound across a ring-over (brachetti_common/ring_over.h):
    // one full bank in the two copies together; a strike of the new
    // instrument damps the old copy's full kettle to its skeleton.
    inline uint8_t LiveVoices() const  { return (uint8_t)m_kernel.FullBanks(); }
    inline uint8_t VoiceBudget() const { return 1; }
    inline void FadeOldestVoice()      { m_kernel.DampOldestFull(); }

    inline void AllNoteOff() {}
    // A new note retunes a kettle instead of bending it.
    inline void PitchBend(uint16_t bend) { (void)bend; }

    inline void GateOn(uint8_t velocity) {
        if (velocity == 0) { GateOff(); return; }
        NoteOn(m_common.note.strike(), velocity);
    }

    // ==========================================================================
    // Audio
    // ==========================================================================
    // The kernel renders the kettles, then this unit's OWN master stage: Tone
    // tilt → master filter → Gain (re-anchored, so the shipped row is
    // transparent) → transparent peak limiter.  A soft clip would compress the
    // strike back into the body, so there is none.
    inline void processBlock(float* __restrict out, size_t frames) {
        const float drive_rel = m_master.drive / m_kernel.RefDrive();
        m_roll.advance(frames);
        for (size_t done = 0; done < frames; ) {
            float mono[kChunk];
            const size_t todo = (frames - done > kChunk) ? kChunk : (frames - done);
            const float tone = m_master.tone + m_accent_tone;   // the knob plus the accent's
            fade_accent_tone(todo);
            if (m_kernel.Process(mono, (int)todo)) {
                for (size_t i = 0; i < todo; ++i) brc::write_stereo(out, done + i, master(mono[i], tone, drive_rel));
            } else {
                // The kernel is silent: keep the master filter flowing so there
                // is no step when the next hit lands.
                for (size_t i = 0; i < todo; ++i) brc::write_stereo(out, done + i, brc::brickwall(m_master.filter.process(0.0f)));
            }
            done += todo;
        }
    }

private:
    static constexpr size_t kChunk = 64;   // the kernel renders at most this many frames per call

    // The accent's Tone offset fades out (kAccentToneSec), then is exactly 0.
    void fade_accent_tone(size_t frames) {
        if (m_accent_tone == 0.0f) return;
        m_accent_tone *= expf(-(float)frames * brc::kInvSampleRate * (1.0f / brc::kAccentToneSec));
        if (m_accent_tone < brc::kAccentToneOff) m_accent_tone = 0.0f;
    }

    // ── Master stage ────────────────────────────────────────────────────────
    float master(float x, float tone, float drive_rel) {
        x = m_punch.apply(x);   // the transient shaper (idle at Punch 0)
        if (tone != 0.0f) x = brc::tone_tilt(x, m_tone_lp, tone);   // every preset ships Tone 0
        x = m_master.filter.process(x);
        x *= drive_rel;   // Gain around the shipped value
        // Unity below 0.85, a tanh knee above it.
        return brc::brickwall(brc::tanh_knee(x, 0.85f, 0.15f, 6.6666667f));
    }

    // ── Knobs → kernel modifiers (REFERENCE-ANCHORED) ───────────────────────
    // Every mapping is a DELTA from the preset's shipped value, so the shipped
    // rows play exactly as voiced and every knob sculpts around that point.
    // (Pitch is not a mod: the note travels with each NoteOn and retunes one
    // kettle synchronously.)
    void refresh_kernel_mods() {
        if (!m_kernel.IsActive()) return;
        ModalDrumKernel::Mods md;
        ring_mods(md);
        strike_mods(md);
        noise_mods(md);
        m_kernel.SetMods(md);
    }

    // The ring: how long, how bright, how stretched and how dense.
    void ring_mods(ModalDrumKernel::Mods& md) const {
        namespace knob = brc::knob;
        // Dkay + Rel: the T60 multiplier.
        const float dk = knob::decay(m_params[k_paramDkay]);
        const float rl = knob::release(m_params[k_paramRel]);
        md.decay_mult = brc::knob_exp2(4.5f * (dk - m_anchor.decay) + 3.2f * (rl - m_anchor.release));
        // Mterl: a brighter material lets the HF modes ring longer (3.0 is a
        // full material sweep).
        md.hf_decay_tilt = 3.0f * (knob::material(m_params[k_paramMterl]) - m_anchor.material);
        // TubRad: the kettle / shell SIZE.  A bigger body rings a little
        // longer AND darker (more low-mode weight).
        const float d_tr = knob::tube_radius(m_params[k_paramTubRad]) - m_anchor.tube_radius;
        md.decay_mult    *= brc::knob_exp2(1.9f * d_tr);
        md.hf_decay_tilt -= 1.0f * d_tr;
        // Inharm: stretches the upper modes away from the fundamental.
        md.stretch = 2.4f * (knob::inharm(m_params[k_paramInharm]) - m_anchor.inharm);
        // Partls: the density of the membrane fill.
        md.density = fill_density(m_params[k_paramPartls]);
        // Depth: the shell's depth over the preset's (the recipe's own L0 at
        // the shipped 16.7 in), exactly 1 there.  Only a recipe with a
        // shell's air reads it, at the next strike.
        const float dp = knob::shell_depth(m_params[k_paramDepth]);
        md.depth = (dp == m_depth_anchor) ? 1.0f : dp / m_depth_anchor;
    }

    // Partls (0-4) → the fraction of the membrane fill kept: the shipped
    // position keeps all of it (the approved wedge); lower thins it toward
    // the bare mode lines.  Out of range reads as the shipped position.
    float fill_density(int32_t partls) const {
        const int pt = (partls >= 0 && partls <= 4) ? (int)partls : m_anchor.partls;
        return fminf(1.0f, brc::knob_exp2(0.7f * (float)(pt - m_anchor.partls)));
    }

    // The strike: impulse sharpness and the knock.
    void strike_mods(ModalDrumKernel::Mods& md) const {
        namespace knob = brc::knob;
        // MlltStif: impulse sharpness (a shorter strike is brighter).
        md.exc_sharp = brc::knob_exp2(3.0f * (knob::mallet_stiff(m_params[k_paramMlltStif]) - m_anchor.mallet_stiff));
        // MlltRes + HitPos (toward the edge is clickier) + VlMllRes: the knock
        // ("wham") gain.  VlMllRes is the HIT-PROMINENCE knob: raising it
        // boosts the knock AND flattens its velocity curve (a lower exponent),
        // so the hit stays tall on soft strikes; lowering it buries the knock
        // and steepens the accent response.
        const float mr = knob::mallet_res(m_params[k_paramMlltRes]);
        const float hp = knob::hit_pos(m_params[k_paramHitPos]);
        const float vr = knob::percent(m_params[k_paramVlMllRes]);
        md.knock_mult = brc::knob_exp2(3.4f * (mr - m_anchor.mallet_res) +
                                       1.9f * (hp - m_anchor.hit_pos) +
                                       3.0f * (vr - m_anchor.vel_res));
        md.vel_knock_exp = brc::clampf(1.5f - 1.0f * (vr - m_anchor.vel_res), 0.4f, 3.0f);
        // VlMllStf: the velocity → sharpness depth, 0..1.  The delta is divided
        // by the knob travel left on its side, so the knob reaches 0 and 1
        // exactly at its own ends and the shipped value gives 0.6 exactly.
        const float d = knob::percent(m_params[k_paramVlMllStf]) - m_anchor.vel_stiff;
        md.vel_sharp = (d >= 0.0f)
            ? 0.6f + (d / fmaxf(1e-6f, 1.0f - m_anchor.vel_stiff)) * 0.4f
            : 0.6f + (d / fmaxf(1e-6f, 1.0f + m_anchor.vel_stiff)) * 0.6f;
    }

    // The noise wedge: level and start cutoff.
    void noise_mods(ModalDrumKernel::Mods& md) const {
        // NzMix: the wedge level around the recipe's.  The additive term keeps
        // the knob alive when the recipe ships no noise (Timpani): opening it
        // adds the taiko-style grain / air layer.
        const float dnz = brc::knob::noise_mix(m_params[k_paramNzMix]) - m_noise_mix_anchor;
        md.noise_mult = brc::knob_exp2(3.0f * dnz);
        md.noise_add  = 0.30f * fmaxf(0.0f, dnz);
        md.noise_bright = noise_brightness(brc::knob::noise_freq(m_params[k_paramNzFltFrq]));
    }

    // NzFltFrq → the wedge's start-cutoff multiplier: log-proportional either
    // side of the shipped value, so the knob's ends land exactly on the
    // coefficient's bounds (kNoiseCoefMin / Max) and the shipped value on the
    // recipe's own coefficient (factor 1.0).
    float noise_brightness(float fq) const {
        const float ref = m_noise_freq_anchor;
        const float c0  = m_kernel.NoiseCoefHi();
        if (fq == ref || c0 <= 0.0f) return 1.0f;
        if (fq > ref)
            return powf(ModalDrumKernel::kNoiseCoefMax / c0, logf(fq / ref) / logf(2000.0f / ref));
        return powf(ModalDrumKernel::kNoiseCoefMin / c0, logf(ref / fq) / logf(ref / 2.0f));
    }

    // The knob values every mapping pivots on: where the preset was voiced
    // (its shipped values, except a knob retuned by ear since: kRetuned).
    void capture_anchors(const int16_t* row) {
        namespace knob = brc::knob;
        const uint8_t i = m_preset_idx;
        auto at = [row, i](uint8_t p) { return brc::voiced_at(kRetuned, i, p, row[p]); };
        m_anchor.decay        = knob::decay(at(k_paramDkay));
        m_anchor.mallet_stiff = knob::mallet_stiff(at(k_paramMlltStif));
        const int32_t partls  = at(k_paramPartls);
        m_anchor.partls       = (partls <= 4) ? partls : 0;
        m_anchor.inharm       = knob::inharm(at(k_paramInharm));
        m_anchor.material     = knob::material(at(k_paramMterl));
        m_anchor.hit_pos      = knob::hit_pos(at(k_paramHitPos));
        m_anchor.tube_radius  = knob::tube_radius(at(k_paramTubRad));
        m_anchor.mallet_res   = knob::mallet_res(at(k_paramMlltRes));
        m_anchor.release      = knob::release(at(k_paramRel));
        m_anchor.vel_stiff    = knob::percent(at(k_paramVlMllStf));
        m_anchor.vel_res      = knob::percent(at(k_paramVlMllRes));
        m_noise_mix_anchor    = knob::noise_mix(at(k_paramNzMix));
        m_noise_freq_anchor   = knob::noise_freq(at(k_paramNzFltFrq));
        m_depth_anchor        = knob::shell_depth(at(k_paramDepth));
    }



    // One mono instance: one physical drum (two kettles), shared across hits.
    ModalDrumKernel     m_kernel;
    float               m_tone_lp = 0.0f;   // Tone tilt EQ memory
    brc::MasterControls m_master;
    int32_t             m_params[k_lastParamIndex] = {0};   // raw knob values, as the host set them
    uint8_t             m_preset_idx = 0;
    brc::Anchors        m_anchor;
    float               m_noise_mix_anchor  = 0.0f;     // NzMix
    float               m_noise_freq_anchor = 380.0f;   // NzFltFrq, stored units
    float               m_depth_anchor = 16.7f;         // Depth, inches
    brc::Punch          m_punch;    // the Punch knob's transient shaper
    brc::HumanTouch     m_touch;    // one per engine, never reset (brc::HumanTouch)
    brc::RollClock      m_roll;     // which strokes are a ratchet's, numbered (brc::RollClock)
    float               m_accent_tone = 0.0f;   // the accent's Tone offset, fading
    brc::CommonKnobs    m_common;   // Pitch (the sequencer's note)
};
