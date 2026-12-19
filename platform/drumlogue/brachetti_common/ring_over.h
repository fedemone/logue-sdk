#pragma once
// Brachetti common library — the unit-facing wrapper of every Brachetti unit:
// Program changes that let the ringing sound ring, within one instrument's
// CPU budget, the panel's offset knobs and its knob steps.
//
//   static brc::RingOver<BrachettiSynth> s_synth;               // unit.cc
//   s_synth.SetHeader(&unit_header, &brc_real_header);          // before Init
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
// OFFSET KNOBS (panel_knobs.h).  A knob a Program change sets is an offset on
// the panel: header.c declares it 0 .. 2·span, its middle the instrument's
// own value, and the real table (header_real.c) gives its own range and
// format.  The engine keeps real values, as always: RingOver keeps each such
// knob's BASE (the instrument's own value, which the engine holds right after
// it loads the instrument, or a file's) and the panel's OFFSET, and gives the
// engine base + offset, clamped to the knob's range.  At offset 0 the engine
// keeps the base exactly (a stepped knob's preset value off the 0.1 kHz
// grid too).  A Program change loads the new instrument, takes its values as
// the base and puts the offsets back on; the panel's numbers, which the
// drumlogue does not read back then, stay right.  The text of an offset knob
// is its move in clicks: "0" at the instrument's own value, "+3", "(+7)"
// past the knob's end, "---" where the knob does nothing (offset_text.h;
// -DBRC_SHOW_REAL_VALUES shows the real value's own text instead, for the
// tools: the engine's for a strings knob, else format_number's, on the
// knob's own steps).  Without the real table, or a knob not marked in it
// (the check tools' -DBRC_ABSOLUTE_KNOBS), every knob is absolute, as before.
//
// KNOB STEPS (knob_steps.h).  Given the unit's header, it shows Cutoff and
// NzFltFrq in 0.1 kHz steps while the engine keeps its 10 Hz values (an
// offset NzFltFrq: steps of the real value).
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
// Provides: RingOver (LoadKnobs and KnobValue for the player's files;
// OffsetText for Brachetti's offset slots).
#include <cstddef>
#include <cstdint>
#include "unit.h"
#include "constants.h"
#include "knob_steps.h"
#include "knobs.h"
#include "offset_text.h"
#include "panel_knobs.h"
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

    // The unit's knobs (before Init): as the panel shows them (h), and as the
    // unit means them (real: header_real.c; its BRC_KNOB_OFFSET knobs are
    // offsets on the panel).  Without h the values pass through as they are;
    // without real every knob is absolute.
    void SetHeader(const unit_header_t* h, const unit_header_t* real = nullptr) {
        for (uint8_t i = 0; i < kMaxKnobs; ++i) {
            const bool in = h && i < h->num_params;
            m_panel[i] = in ? &h->params[i] : nullptr;
            m_step[i]  = in ? knob_step(h->params[i]) : nullptr;
            m_real[i]  = (in && real && i < real->num_params &&
                          (real->params[i].reserved & BRC_KNOB_OFFSET)) ? &real->params[i] : nullptr;
            m_off[i]   = 0;
        }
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
        for (int32_t& o : m_off) o = 0;   // the panel's defaults: the middle
        rebase();                         // the engine's first instrument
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
        if (idx == a.getPresetIndex() || !m_sounding[m_cur]) {
            a.LoadPreset(idx);
        } else {
            // The current copy still sounds: the other one takes the instrument.
            const uint8_t n = m_cur ^ 1;
            S& b = m_eng[n];
            for (uint8_t p = 1; p < kMaxKnobs; ++p) b.setParameter(p, a.getParameterValue(p));
            b.LoadPreset(idx);   // the instrument's own knobs over the copied ones
            m_cur = n;
        }
        rebase();
    }

    // A file (user_files.h): instrument `program`, then the knobs `named`
    // holds (a bit per knob) at `value`, in the units of a panel without
    // offsets.  An offset knob's value becomes its base, under the panel's
    // offset.  whole (a preset load, after which the drumlogue reads every
    // knob back): the offsets go back to 0 first, and the knobs a Program
    // change leaves take the file's values too; else those stay the panel's.
    void LoadKnobs(uint8_t program, const int32_t* value, uint32_t named, bool whole) {
        if (program >= S::k_NumPrograms) return;
        if (whole) for (int32_t& o : m_off) o = 0;
        LoadPreset(program);
        S& e = m_eng[m_cur];
        for (uint8_t i = 1; i < kMaxKnobs; ++i) {
            if (!(named & (1u << i)) || !m_panel[i]) continue;
            if (m_real[i]) {
                const unit_param_t& r = *m_real[i];
                m_base[i] = header_to_engine(r, knob::clamp_int(value[i], r.min, r.max));
                e.setParameter(i, real_engine(i, m_off[i]));
            } else if (whole) {
                e.setParameter(i, to_engine(i, knob::clamp_int(value[i], m_panel[i]->min, m_panel[i]->max)));
            }
        }
    }

    // A knob's own value, in the units of a panel without offsets (what a
    // file saves): an offset knob's real value; Program, the instrument.
    int32_t KnobValue(uint8_t index) const {
        if (index < kMaxKnobs && m_real[index]) return real_header(index, m_off[index]);
        return getParameterValue(index);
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
        if (index < kMaxKnobs && m_real[index]) {
            m_off[index] = value - span(index);
            m_eng[m_cur].setParameter(index, real_engine(index, m_off[index]));
            return;
        }
        m_eng[m_cur].setParameter(index, to_engine(index, value));
    }
    int32_t getParameterValue(uint8_t index) const {
        if (index < kMaxKnobs && m_real[index]) return span(index) + m_off[index];
        const int32_t e = cur().getParameterValue(index);
        return (index < kMaxKnobs && m_step[index]) ? step_to_header(*m_step[index], e) : e;
    }
    const char* getParameterStrValue(uint8_t index, int32_t value) const {
        if (index < kMaxKnobs && m_real[index]) return OffsetText(index, value - span(index));
        return cur().getParameterStrValue(index, to_engine(index, value));
    }
    // An offset knob's text at the panel's offset `off` (offset_text.h): the
    // move in clicks (a "---" of the engine's kept).  Brachetti passes its
    // slot's offset, which can reach past this knob's span (the real value
    // then stays at its range end, and the move shows in brackets).
    const char* OffsetText(uint8_t index, int32_t off) const {
        if (index >= kMaxKnobs || !m_real[index]) return "";
        const unit_param_t& r = *m_real[index];
        const int32_t h = real_header(index, off);
        const bool strings = (r.type == k_unit_param_type_strings);
#ifdef BRC_SHOW_REAL_VALUES
        return strings ? cur().getParameterStrValue(index, header_to_engine(r, h))
                       : format_number(knob_text(index), kKnobTextSize, r, h);
#else
        const char* value = strings ? cur().getParameterStrValue(index, header_to_engine(r, h)) : "";
        return offset_text(offset_knob_text(index), kKnobTextSize, off, h != base_header(index) + off, value);
#endif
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

    // ── Offset knobs ────────────────────────────────────────────────────────
    // The middle of an offset knob's panel range (0 .. 2·span): offset 0.
    int32_t span(uint8_t i) const { return m_real[i]->max - m_real[i]->min; }
    // An offset knob's base on its real row (header units).
    int32_t base_header(uint8_t i) const { return engine_to_header(*m_real[i], m_base[i]); }
    // Its real value at offset `off`, in header units (clamped to its range).
    int32_t real_header(uint8_t i, int32_t off) const {
        const unit_param_t& r = *m_real[i];
        return knob::clamp_int(base_header(i) + off, r.min, r.max);
    }
    // ... and in the engine's: at offset 0 the base exactly.
    int32_t real_engine(uint8_t i, int32_t off) const {
        return (off == 0) ? m_base[i] : header_to_engine(*m_real[i], real_header(i, off));
    }
    // The current copy has just loaded an instrument: its values are the
    // base, and the panel's offsets go back on.
    void rebase() {
        S& e = m_eng[m_cur];
        for (uint8_t i = 0; i < kMaxKnobs; ++i) {
            if (!m_real[i]) continue;
            m_base[i] = e.getParameterValue(i);
            if (m_off[i] != 0) e.setParameter(i, real_engine(i, m_off[i]));
        }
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
    const unit_param_t* m_panel[kMaxKnobs] = {};   // SetHeader: the panel's rows
    const unit_param_t* m_real[kMaxKnobs] = {};    // SetHeader: an offset knob's own row (else null)
    int32_t m_base[kMaxKnobs] = {};   // an offset knob's base: the instrument's (or a file's) value, engine units
    int32_t m_off[kMaxKnobs]  = {};   // the panel's offset (its number − span)
    Held       m_held;        // a ratchet's stroke held back (hold / land)
    RollClock  m_lag_clock;   // which strikes are a ratchet's later strokes
    HumanTouch m_lag_touch;   // the lag's draws (its own: the engines' touch draws as before)
};

}  // namespace brc
