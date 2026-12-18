/**
 * @file unit.cc
 * @brief drumlogue SDK unit interface — Brachetti (all twelve families)
 *
 * The presets are the families, then the player's files; Program picks the
 * instrument inside the selected family.  brachetti_synth.h does the routing.
 */

#include "unit.h"
#include "brachetti_synth.h"
#ifndef BRC_NO_USER_FILES
#include "../brachetti_common/user_files.h"
#endif

// Static: allocated with the unit, no real-time allocation.
static brachetti::Synth s_synth;

#ifndef BRC_NO_USER_FILES
// The player's files: File and Action (slots 2-3) save them, and the presets
// after the families load them (brachetti_common/user_files.h).  A file holds
// its family.
static brc::UserFiles s_files;
static int32_t     files_value(uint8_t id) { return s_synth.KnobValue(id); }
static void        files_load(int p, const int32_t* v, uint32_t named, bool whole) {
    s_synth.LoadFileKnobs(p, v, named, whole);
}
static const char* files_text(uint8_t id, int32_t v) { return s_synth.GetParameterText(id, v); }
static const char* files_base_name(uint8_t f) { return brachetti::Synth::PresetName(f); }
static void        files_load_base(uint8_t f) { s_synth.LoadPreset(f); }
static uint8_t     files_base_index() { return s_synth.PresetIndex(); }
static int         files_programs(uint8_t f) { return brachetti::kFamilies[f].num_programs; }
static const char* files_program_name(uint8_t f, int p) {
    const brachetti::Family& fam = brachetti::kFamilies[f];
    return fam.text(fam.engine, fam.slot[brc::CommonLayout::k_paramProgram], p);
}
#endif

__unit_callback int8_t unit_init(const unit_runtime_desc_t * desc) {
    if (!desc) return k_unit_err_undef;
    if (desc->target != unit_header.target) return k_unit_err_target;
    if (!UNIT_API_IS_COMPAT(desc->api)) return k_unit_err_api_version;
    const int8_t err = s_synth.Init(desc);
#ifndef BRC_NO_USER_FILES
    if (err == k_unit_err_none)
        s_files.init(&unit_header, {files_value, files_load, files_text, brachetti::kNumFamilies,
                                    files_base_name, files_load_base, files_base_index, files_programs,
                                    files_program_name});
#endif
    return err;
}

__unit_callback void unit_teardown() { s_synth.Teardown(); }
__unit_callback void unit_reset()    { s_synth.Reset(); }
__unit_callback void unit_resume()   { s_synth.Resume(); }
__unit_callback void unit_suspend()  { s_synth.Suspend(); }

__unit_callback void unit_render(const float * in, float * out, uint32_t frames) {
    (void)in;
    s_synth.Render(out, frames);
}

__unit_callback void unit_set_param_value(uint8_t id, int32_t value) {
#ifndef BRC_NO_USER_FILES
    if (s_files.set_param(id, value)) return;   // File and Action are the files'
#endif
    s_synth.SetParameter(id, value);
}
__unit_callback int32_t unit_get_param_value(uint8_t id) {
#ifndef BRC_NO_USER_FILES
    int32_t v;
    if (s_files.get_param(id, v)) return v;
#endif
    return s_synth.GetParameter(id);
}
__unit_callback const char * unit_get_param_str_value(uint8_t id, int32_t value) {
#ifndef BRC_NO_USER_FILES
    if (const char* t = s_files.param_text(id, value)) return t;
#endif
    return s_synth.GetParameterText(id, value);
}
__unit_callback const uint8_t * unit_get_param_bmp_value(uint8_t id, int32_t value) {
    (void)id; (void)value;
    return nullptr;
}

__unit_callback void unit_note_on(uint8_t note, uint8_t velocity) { s_synth.NoteOn(note, velocity); }
__unit_callback void unit_note_off(uint8_t note) { s_synth.NoteOff(note); }
__unit_callback void unit_gate_on(uint8_t velocity) { s_synth.GateOn(velocity); }
__unit_callback void unit_gate_off() { s_synth.GateOff(); }
__unit_callback void unit_all_note_off() { s_synth.AllNoteOff(); }
__unit_callback void unit_pitch_bend(uint16_t bend) { s_synth.PitchBend(bend); }
__unit_callback void unit_channel_pressure(uint8_t pressure) { (void)pressure; }
__unit_callback void unit_aftertouch(uint8_t note, uint8_t aftertouch) { (void)note; (void)aftertouch; }

// The presets are the families, then the player's files (a file loads its
// family, then its knobs).  The preset index is the preset loaded last, a
// file's too (user_files.h: the drumlogue's menu reads it back).
#ifndef BRC_NO_USER_FILES
__unit_callback void unit_load_preset(uint8_t idx) { s_files.load_preset(idx); }
__unit_callback uint8_t unit_get_preset_index() { return s_files.preset_index(); }
__unit_callback const char * unit_get_preset_name(uint8_t idx) { return s_files.preset_name(idx); }
#else
__unit_callback void unit_load_preset(uint8_t idx) { s_synth.LoadPreset(idx); }
__unit_callback uint8_t unit_get_preset_index() { return s_synth.PresetIndex(); }
__unit_callback const char * unit_get_preset_name(uint8_t idx) { return brachetti::Synth::PresetName(idx); }
#endif
