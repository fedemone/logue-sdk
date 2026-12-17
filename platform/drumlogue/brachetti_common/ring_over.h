#pragma once
// Brachetti common library — the unit-facing wrapper of every Brachetti unit:
// Program changes that let the ringing sound ring, within one instrument's
// CPU budget, and the panel's knob steps.
//
//   static brc::RingOver<BrachettiSynth> s_synth;   // unit.cc
//   s_synth.SetHeader(&unit_header);                // before Init
//
// RINGING ON.  An engine cannot keep a voice through a Program change: its
// voices read the current instrument's tables, anchors and master trim while
// they ring, so its own LoadPreset fades them out in ~10 ms.  RingOver holds
// TWO copies of the engine.  Strikes and knobs go to the current copy.  A
// Program change while it still sounds hands the new instrument, with the
// panel's knobs, to the other copy, which becomes current; the first rings on
// untouched — its instrument, knobs and master stage.  A change while nothing
// rings, or to the instrument already playing, is the engine's own
// LoadPreset.  A third change while both copies still ring fades the older
// one, as a single engine would.  A held gate is released on the copy it
// struck; note-offs, all-notes-off, reset and suspend go to both.  An engine
// with file-scope buffers (delay lines) gives each copy its own (SetBank).
//
// THE CPU BUDGET.  Two copies must never cost two instruments: on the
// drumlogue about twice one heavy instrument stops the audio interface (the
// original unit's Timpani note change and cymbal crash; the first ring-over
// build, on the snares).  So before each strike of the new instrument the old
// copy's oldest voices fade out (the same ~10 ms fade) until the two together
// fit the engine's VoiceBudget() — kVoices (2) for the voice engines,
// one full bank for the kernel, whose old kettle gives its fill up and rings
// on as a skeleton.  The old sound rings untouched until the new instrument is
// played, then gives way voice by voice.  An engine provides LiveVoices(),
// VoiceBudget() and FadeOldestVoice(); ring_budget_check.sh checks it.
//
// "Sounding" is measured on the output: a copy sounds while its last
// rendered block had a non-zero sample, or it was struck since.  An engine's
// output is exactly zero once its voices have retired and its master stage
// has stopped, so no tail is cut and no silent copy is rendered.
//
// KNOB STEPS (knob_steps.h).  Given the unit's header, it shows Cutoff and
// NzFltFrq in 0.1 kHz steps while the engine keeps its 10 Hz values.
//
// A RATCHET'S LAG.  A ratchet's strokes after its first (a strike on the same
// note, or the gate again, within kRollGlueSec of the last: RollClock) are
// held back 0 to kRollLagSec, drawn per stroke, most near the middle: a
// player's fast strokes do not land exactly on the sequencer's grid (the
// engines' human touch varies their level and colour; this, their timing).
// processBlock cuts its block where the stroke lands, so it lands on its
// sample.  Whatever comes before it lands — a note-off, the gate's release,
// another strike, a Program change — plays it first, so the order of events
// is kept; Reset and Suspend drop it.  A held stroke counts as sounding (a
// unit with several engines renders it).  Not with BRC_PLAY_AS_BEFORE or
// BRC_NO_TOUCH: every strike then lands on its tick.
//
// Provides: RingOver.
#include <cstddef>
#include <cstdint>
#include "unit.h"
#include "constants.h"
#include "knob_steps.h"
#include "knobs.h"
#include "voice_layers.h"

namespace brc {

// SetBank(b) where the engine has it (file-scope buffers), else nothing.
template <class S>
inline auto ring_over_set_bank(S& s, uint8_t b, int) -> decltype(s.SetBank(b), void()) { s.SetBank(b); }
template <class S>
inline void ring_over_set_bank(S&, uint8_t, long) {}

template <class S>
class RingOver {
public:
    static constexpr int k_NumPrograms = S::k_NumPrograms;
    static constexpr size_t kChunk = 64;   // frames per render of the copy ringing out

    // The unit's knobs as the panel shows them (before Init).  Without it the
    // values pass through as they are.
    void SetHeader(const unit_header_t* h) {
        for (uint8_t i = 0; i < kMaxKnobs; ++i)
            m_step[i] = (h && i < h->num_params) ? knob_step(h->params[i]) : nullptr;
    }

    int8_t Init(const unit_runtime_desc_t* desc) {
        for (uint8_t i = 0; i < 2; ++i) {
            ring_over_set_bank(m_eng[i], i, 0);
            const int8_t err = m_eng[i].Init(desc);
            if (err != k_unit_err_none) return err;
            m_sounding[i] = false;
        }
        m_cur = 0;
        m_gate = 0;
        m_held = Held();
        m_lag_clock.reset();
        return k_unit_err_none;
    }

    void Teardown() { m_eng[0].Teardown(); m_eng[1].Teardown(); }
    void Reset()    { both_silent(); m_eng[0].Reset(); m_eng[1].Reset(); }
    void Resume()   { m_eng[0].Resume(); m_eng[1].Resume(); }
    void Suspend()  { both_silent(); m_eng[0].Suspend(); m_eng[1].Suspend(); }

    // ── Presets ─────────────────────────────────────────────────────────────
    static const char* getPresetName(uint8_t idx) { return S::getPresetName(idx); }
    uint8_t getPresetIndex() const { return cur().getPresetIndex(); }

    void LoadPreset(uint8_t idx) {
        if (idx >= S::k_NumPrograms) return;
        land();   // a held stroke belongs to the instrument it was played on
        S& a = m_eng[m_cur];
        if (idx == a.getPresetIndex() || !m_sounding[m_cur]) { a.LoadPreset(idx); return; }
        // The current copy still sounds: the other one takes the instrument.
        const uint8_t n = m_cur ^ 1;
        S& b = m_eng[n];
        for (uint8_t p = 1; p < kMaxKnobs; ++p) b.setParameter(p, a.getParameterValue(p));
        b.LoadPreset(idx);   // the instrument's own knobs over the copied ones
        m_cur = n;
    }

    // True while either copy still sounds, or a stroke is held back.
    bool Sounding() const { return m_sounding[0] || m_sounding[1] || m_held.on; }

    // The voice budget seen from outside, for a unit with several engines
    // (Brachetti, across a family switch): the live voices of both copies,
    // and the oldest of them faded (the copy ringing out first).
    uint8_t LiveVoices() const { return (uint8_t)(m_eng[0].LiveVoices() + m_eng[1].LiveVoices()); }
    uint8_t VoiceBudget() const { return cur().VoiceBudget(); }
    void FadeOldestVoice() {
        S& old = m_eng[m_cur ^ 1];
        if (old.LiveVoices() > 0) old.FadeOldestVoice();
        else m_eng[m_cur].FadeOldestVoice();
    }

    // ── Knobs ───────────────────────────────────────────────────────────────
    void setParameter(uint8_t index, int32_t value) {
        if (index == 0 && value >= 0 && value < S::k_NumPrograms) { LoadPreset((uint8_t)value); return; }
        m_eng[m_cur].setParameter(index, to_engine(index, value));
    }
    int32_t getParameterValue(uint8_t index) const {
        const int32_t e = cur().getParameterValue(index);
        return (index < kMaxKnobs && m_step[index]) ? step_to_header(*m_step[index], e) : e;
    }
    const char* getParameterStrValue(uint8_t index, int32_t value) const {
        return cur().getParameterStrValue(index, to_engine(index, value));
    }

    // ── Notes ───────────────────────────────────────────────────────────────
    void NoteOn(uint8_t note, uint8_t velocity) {
        land();
        if (!hold(note, false, velocity)) strike_note(note, velocity);
    }
    void NoteOff(uint8_t note) { land(); m_eng[0].NoteOff(note); m_eng[1].NoteOff(note); }
    void GateOn(uint8_t velocity) {
        if (velocity == 0) { GateOff(); return; }
        land();
        if (!hold(kGateKey, true, velocity)) strike_gate(velocity);
    }
    void GateOff()    { land(); m_eng[m_gate].GateOff(); }
    void AllNoteOff() { land(); m_eng[0].AllNoteOff(); m_eng[1].AllNoteOff(); }
    void PitchBend(uint16_t bend) { m_eng[0].PitchBend(bend); m_eng[1].PitchBend(bend); }

    // ── Audio ───────────────────────────────────────────────────────────────
    // A held stroke lands on its sample: the block is cut there.
    void processBlock(float* __restrict out, size_t frames) {
        m_lag_clock.advance(frames);
        if (m_held.on) {
            if (m_held.wait < frames) {
                const size_t at = m_held.wait;
                if (at > 0) render(out, at);
                land();
                render(out + 2 * at, frames - at);
                return;
            }
            m_held.wait -= (uint32_t)frames;
        }
        render(out, frames);
    }

private:
    // The gate's key on the lag's RollClock (a MIDI note is 0..127).
    static constexpr uint8_t kGateKey = 0xFF;

    // A stroke held back (the ratchet's lag): what lands, and when.
    struct Held {
        bool     on   = false;
        bool     gate = false;   // a gate's stroke (else a note's)
        uint8_t  note = 0;
        uint8_t  vel  = 0;
        uint32_t wait = 0;       // frames until it lands
    };

    // Hold a ratchet's later stroke back (A RATCHET'S LAG, above); false when
    // it lands now.  Every strike is clocked, so a roll is told the same way
    // whichever of its strokes was held.
    bool hold(uint8_t key, bool gate, uint8_t velocity) {
        const bool roll = m_lag_clock.strike(key);
        if (!roll || kPlayAsBefore || !kHumanTouchOn) return false;
        const uint32_t wait = (uint32_t)((1.0f + m_lag_touch.triangular()) * (0.5f * kRollLagSamples));
        if (wait == 0) return false;
        m_held.on   = true;
        m_held.gate = gate;
        m_held.note = key;
        m_held.vel  = velocity;
        m_held.wait = wait;
        return true;
    }
    // The held stroke, now (nothing when none is held).
    void land() {
        if (!m_held.on) return;
        m_held.on = false;
        if (m_held.gate) strike_gate(m_held.vel);
        else             strike_note(m_held.note, m_held.vel);
    }
    void strike_note(uint8_t note, uint8_t velocity) {
        make_room();
        m_eng[m_cur].NoteOn(note, velocity);
        m_sounding[m_cur] = true;
    }
    void strike_gate(uint8_t velocity) {
        m_gate = m_cur;
        make_room();
        m_eng[m_cur].GateOn(velocity);
        m_sounding[m_cur] = true;
    }

    // Both copies into out: the current one, then the one ringing out (if
    // it still sounds) added in chunks.
    void render(float* __restrict out, size_t frames) {
        const uint8_t c = m_cur, o = c ^ 1;
        m_eng[c].processBlock(out, frames);
        m_sounding[c] = any_nonzero(out, frames);
        if (!m_sounding[o]) return;
        bool heard = false;
        float tmp[kChunk * 2];
        for (size_t done = 0; done < frames; done += kChunk) {
            const size_t n = (frames - done < kChunk) ? frames - done : kChunk;
            m_eng[o].processBlock(tmp, n);
            if (any_nonzero(tmp, n)) heard = true;
            for (size_t i = 0; i < 2 * n; ++i) out[2 * done + i] += tmp[i];
        }
        m_sounding[o] = heard;
    }

    const S& cur() const { return m_eng[m_cur]; }

    // Before a strike of the current copy: the copy ringing out gives voices
    // up until the strike fits one instrument's budget.  (The strike adds a
    // voice, or takes the current copy's own oldest when it is full.)
    void make_room() {
        S& old = m_eng[m_cur ^ 1];
        if (!m_sounding[m_cur ^ 1]) return;
        const int budget = m_eng[m_cur].VoiceBudget();
        int after = m_eng[m_cur].LiveVoices() + 1;
        if (after > budget) after = budget;
        for (int guard = 0; guard < 8; ++guard) {
            const int live = old.LiveVoices();
            if (live == 0 || after + live <= budget) break;
            old.FadeOldestVoice();
        }
    }
    int32_t to_engine(uint8_t index, int32_t v) const {
        return (index < kMaxKnobs && m_step[index]) ? step_to_engine(*m_step[index], v) : v;
    }
    void both_silent() { m_sounding[0] = m_sounding[1] = false; m_held.on = false; }
    static bool any_nonzero(const float* buf, size_t frames) {
        for (size_t i = 0; i < 2 * frames; ++i)
            if (buf[i] != 0.0f) return true;
        return false;
    }

    S       m_eng[2];
    bool    m_sounding[2] = {false, false};
    uint8_t m_cur  = 0;   // the copy new strikes and the knobs go to
    uint8_t m_gate = 0;   // the copy the last gate struck (its GateOff goes there)
    const KnobStep* m_step[kMaxKnobs] = {};   // SetHeader: the stepped knobs
    Held       m_held;        // a ratchet's stroke held back (hold / land)
    RollClock  m_lag_clock;   // which strikes are a ratchet's later strokes
    HumanTouch m_lag_touch;   // the lag's draws (its own: the engines' touch draws as before)
};

}  // namespace brc
