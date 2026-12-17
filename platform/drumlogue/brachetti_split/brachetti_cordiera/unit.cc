/**
 * @file unit.cc
 * @brief drumlogue SDK unit interface — Brachetti Cordiera
 */

#include "unit.h"
#include "synth_engine.h"
#include "../../brachetti_common/ring_over.h"
#ifndef BRC_NO_USER_FILES
#include "../../brachetti_common/user_files.h"
#endif

// ==============================================================================
// 1. Global Synth Instance
// ==============================================================================
// By declaring this static, it is allocated safely in the Drumlogue's BSS memory
// segment at boot, avoiding any real-time allocation (malloc/new) hazards.
// Two copies of the engine: a Program change lets the ringing sound ring
// out under its own instrument (brachetti_common/ring_over.h).
static brc::RingOver<BrachettiSynth> s_synth;
static unit_runtime_desc_t s_runtime_desc;

#ifndef BRC_NO_USER_FILES
// The player's files: File and Action (slots 2-3) save them, and the presets
// after the instruments load them (brachetti_common/user_files.h).  To
// UserFiles the instruments are the unit's own presets, not families.
static brc::UserFiles s_files;
static int32_t     files_get(uint8_t id) { return s_synth.getParameterValue(id); }
static void        files_set(uint8_t id, int32_t v) { s_synth.setParameter(id, v); }
static const char* files_text(uint8_t id, int32_t v) { return s_synth.getParameterStrValue(id, v); }
static const char* files_base_name(uint8_t i) { return BrachettiSynth::getPresetName(i); }
static void        files_load_base(uint8_t i) { s_synth.LoadPreset(i); }
static uint8_t     files_base_index() { return s_synth.getPresetIndex(); }
static int         files_programs(uint8_t) { return BrachettiSynth::k_NumPrograms; }
static const char* files_program_name(uint8_t, int p) { return BrachettiSynth::getPresetName(uint8_t(p)); }
#endif

// ==============================================================================
// 2. Lifecycle Callbacks
// ==============================================================================
__unit_callback int8_t unit_init(const unit_runtime_desc_t * desc) {
    if (!desc) return k_unit_err_undef;
    if (desc->target != unit_header.target) return k_unit_err_target;
    if (!UNIT_API_IS_COMPAT(desc->api)) return k_unit_err_api_version;

    s_runtime_desc = *desc;

    // Hand over initialization to our synth engine
    s_synth.SetHeader(&unit_header);   // the panel's knob steps (knob_steps.h)
    const int8_t err = s_synth.Init(desc);
#ifndef BRC_NO_USER_FILES
    if (err == k_unit_err_none)
        s_files.init(&unit_header, {files_get, files_set, files_text, BrachettiSynth::k_NumPrograms, false,
                                    files_base_name, files_load_base, files_base_index, files_programs,
                                    files_program_name});
#endif
    return err;
}

__unit_callback void unit_teardown() { s_synth.Teardown(); }
__unit_callback void unit_reset()    { s_synth.Reset(); }
__unit_callback void unit_resume()   { s_synth.Resume(); }
__unit_callback void unit_suspend()  { s_synth.Suspend(); }

// ==============================================================================
// 3. The Real-Time Audio Thread
// ==============================================================================
__unit_callback void unit_render(const float * in, float * out, uint32_t frames) {
    // The OS gives us the output buffer ('out') and the number of frames to calculate.
    // We pass it directly to our lightning-fast inline DSP loop.
    s_synth.processBlock(out, frames);
}

// ==============================================================================
// 4. UI / Parameter Callbacks
// ==============================================================================
__unit_callback void unit_set_param_value(uint8_t id, int32_t value) {
    // Routes UI knob turns to your pre-calculation logic
#ifndef BRC_NO_USER_FILES
    if (s_files.set_param(id, value)) return;   // File and Action are the files'
#endif
    s_synth.setParameter(id, value);
}

__unit_callback int32_t unit_get_param_value(uint8_t id) {
#ifndef BRC_NO_USER_FILES
    int32_t v;
    if (s_files.get_param(id, v)) return v;
#endif
    return s_synth.getParameterValue(id);
}

__unit_callback const char * unit_get_param_str_value(uint8_t id, int32_t value) {
#ifndef BRC_NO_USER_FILES
    if (const char* t = s_files.param_text(id, value)) return t;
#endif
    return s_synth.getParameterStrValue(id, value);
}

__unit_callback const uint8_t * unit_get_param_bmp_value(uint8_t id, int32_t value) {
    return nullptr;
}

// ==============================================================================
// 5. MIDI & Sequencer Callbacks
// ==============================================================================
__unit_callback void unit_note_on(uint8_t note, uint8_t velocity) {
    s_synth.NoteOn(note, velocity);
}

__unit_callback void unit_note_off(uint8_t note) {
    s_synth.NoteOff(note);
}

__unit_callback void unit_gate_on(uint8_t velocity) {
    s_synth.GateOn(velocity);
}

__unit_callback void unit_gate_off() {
    s_synth.GateOff();
}

__unit_callback void unit_all_note_off() {
    s_synth.AllNoteOff();
}

__unit_callback void unit_pitch_bend(uint16_t bend) {
    s_synth.PitchBend(bend);
}

__unit_callback void unit_channel_pressure(uint8_t pressure) { }
__unit_callback void unit_aftertouch(uint8_t note, uint8_t aftertouch) { }

// The presets: the instruments, then the player's files.  Selecting one is
// how the panel gets the new knob values: the drumlogue reads a unit's knobs
// back only after a preset or program load (a Program turn leaves the old
// numbers showing).
__unit_callback void unit_load_preset(uint8_t idx) {
#ifndef BRC_NO_USER_FILES
  s_files.load_preset(idx);
#else
  s_synth.LoadPreset(idx);
#endif
}

__unit_callback uint8_t unit_get_preset_index() {
#ifndef BRC_NO_USER_FILES
  return s_files.preset_index();
#else
  return s_synth.getPresetIndex();
#endif
}

__unit_callback const char * unit_get_preset_name(uint8_t idx) {
#ifndef BRC_NO_USER_FILES
  return s_files.preset_name(idx);
#else
  return BrachettiSynth::getPresetName(idx);
#endif
}