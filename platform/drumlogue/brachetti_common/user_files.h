#pragma once
// Brachetti common library — the player's own files: the instrument and every
// knob saved into a JSON file in the drumlogue's Programs folder, and loaded
// back.  Page 1's slots 2 and 3 on all thirteen Brachetti units
// (user_files_header.h holds their header.c rows):
//
//   File    1-8: the file Action saves into.  Shows its number and name
//           ("3 Kick2"), "Empty 3", or "Bad3 jsn" (a file the reader
//           refuses: the reason, below)
//   Action  "Saved" · "Save?" · "--" (rest).  Turned down to Saved, it saves
//           the instrument and every knob's real value into the file File
//           shows ("Err 28" if the write failed: the error's number, 28 a
//           full disk)
//   loading a family unit: Program, past the instruments (its last eight
//           positions, named as File shows the files).  Turned onto a file,
//           it plays that file's instrument with the file's values as the
//           base of the offset knobs (panel_knobs.h, ring_over.h), the
//           panel's offsets on top, as an instrument would; the knobs a
//           Program change leaves (Pitch, Tone, Cutoff, Resnc, ...) stay the
//           panel's.  So the panel's numbers stay right without being read
//           back, and a program stored on a file comes back as stored.
//           Brachetti: its presets, after the twelve families.  Selecting a
//           file loads its family, its instrument and every knob, the
//           offsets back to 0: the drumlogue reads every knob back after a
//           preset load (finding 3), and a file can change the family.
//
// The files are <unit>_<n>.json, <unit> the unit's name in lower case
// (brckick_1.json … brckick_8.json, brachetti_1.json …), straight in the
// Programs folder the drumlogue shows over USB (a subfolder is not kept in
// step: finding 20).  They can be copied, kept and edited there:
//
//   {
//     "format": "brachetti-knobs", "version": 1,
//     "unit": "BrcKick",          the unit that saved it: another unit refuses it
//     "number": 3,                its number (for reading only: copy or rename freely)
//     "name": "Kick2",            what File and the preset show (8 characters)
//     "family": "Kick",           Brachetti only: the family (its preset)
//     "program": "Kick2",         the instrument, by name
//     "knobs": { "Program": 0, "Pitch": 0, "Tone": 0, … }
//   }
//
// The knobs are each knob's own (real) value — an offset knob's instrument
// value plus its offset, as a panel without offsets would show it — by their
// names on the panel (Brachetti: the family knob's own value, by Brachetti's
// slot name).  A load sets the family and the instrument first (which puts
// every knob at the instrument's own values), then each knob the file names,
// clamped to its range; a knob the file leaves out keeps the instrument's
// value, a name the unit does not have is skipped, case does not matter.
// The instrument is found by its name, else by "Program"'s number.  A file
// the reader refuses changes nothing: its label shows why — jsn (not JSON,
// or not this shape), fmt (not "brachetti-knobs" version 1), unt (another
// unit's), fam (no such family), prg (no such instrument), big (over 4 KB),
// rd (cannot be read).  The files are read when the unit loads and kept
// (a load reads no file: Program may be turned, or locked on a step, at any
// time), and a save keeps what it wrote.
//
// Not the knobs' doing: a program load sets every knob in a row, so an Action
// set that comes within kUserBurstUs of a set of another knob never saves,
// nor one within kUserQuietUs of a preset load; Action then rests ("--"), so
// the panel, reading it back, does not show a save that never happened.  On
// Brachetti a file preset loaded within kUserQuietUs after such a burst is
// skipped (the program's knobs win).
//
// Brachetti's preset index (unit_get_preset_index) is the preset loaded
// last, a file's too, until Program is turned (then the family): the
// drumlogue's preset list reads it back after each step, so an index that
// stayed on the unit's own preset sent the menu straight back to it, and the
// files could not be reached (found on hardware).  An empty or refused file
// takes the index as well (changing nothing), so the menu can step past it.
// A program stored on a file preset loads that file first, then sets every
// knob from the program, so it comes back as stored, on the family the file
// names when it loads (an empty or refused file leaves the family as it was).
//
// No heap, no exceptions, no static locals (they would be shared between the
// units the drumlogue loads: CLAUDE.md), and only on the knob thread: the
// audio thread never waits on a file.
//
// Provides: UserFilesHost (what the unit gives it), UserFiles (the File and
// Action knobs, Program's files, Brachetti's file presets, the reader and the
// writer).
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <initializer_list>
#include <unistd.h>
#include "unit.h"
#include "constants.h"
#include "user_files_header.h"

// Optional: a weak undefined symbol resolves to null instead of failing the
// unit's load.  Without a clock Action does not save (it cannot tell a turn
// from a program load) and shows "Err clk".
#pragma weak clock_gettime

#ifndef BRC_USER_DIR
#define BRC_USER_DIR "/var/lib/drumlogued/userfs/Programs"
#endif

// Out of line: the file code is cold (once per save, load or unit load).
#define BRC_FILE_CODE __attribute__((noinline))

namespace brc {

constexpr uint8_t kUserFileSlot   = 2;        // page 1, third knob
constexpr uint8_t kUserActionSlot = 3;        // page 1, fourth knob
constexpr size_t  kUserNameLen    = 16;       // a name as kept (the panel shows 8)
constexpr size_t  kUserLabelLen   = 9;        // 8 characters shown, and the end
constexpr size_t  kUserFileMax    = 4096;     // a file is under 1 KB
constexpr size_t  kUserPathMax    = 256;
constexpr int     kUserJsonDepth  = 8;        // how deep a skipped value may nest
constexpr uint64_t kUsPerSec      = 1000000u;
constexpr uint64_t kNsPerUs       = 1000u;

// What a unit gives UserFiles: its knobs, and Brachetti its families.  A
// "base" is one of Brachetti's families (its presets: a file names its
// family, and its instrument is one of that family's); a family unit has
// none (bases 0: base 0 is the unit itself, and the files are on Program).
struct UserFilesHost {
    int32_t     (*value)(uint8_t id);                    // a knob's own value (RingOver::KnobValue)
    void        (*load)(int program, const int32_t* value, uint32_t named, bool whole);   // RingOver::LoadKnobs
    const char* (*text)(uint8_t id, int32_t value);      // the panel's text for a value
    int         bases;                                   // Brachetti's families (0: a family unit)
    const char* (*base_name)(uint8_t base);              // (Brachetti only)
    void        (*load_base)(uint8_t base);              // (Brachetti only)
    uint8_t     (*base_index)();                         // the one loaded now (Brachetti only)
    int         (*programs)(uint8_t base);               // its instruments
    const char* (*program_name)(uint8_t base, int program);
};

class UserFiles {
public:
    enum Error : uint8_t { kOk = 0, kSyntax, kFormat, kUnit, kFamily, kProgram, kSize, kRead, kErrors };
    enum State : uint8_t { kEmpty = 0, kGood, kBad };

    BRC_FILE_CODE void init(const unit_header_t* hdr, const UserFilesHost& host) {
        m_hdr = hdr;
        m_host = host;
        m_dir = BRC_USER_DIR;
        size_t n = 0;
        for (const char* p = hdr->name; *p && n + 1 < sizeof(m_stem); ++p)
            if ((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9')) m_stem[n++] = *p;
            else if (*p >= 'A' && *p <= 'Z') m_stem[n++] = char(*p + ('a' - 'A'));
        m_stem[n] = '\0';
        m_file = 0;
        m_file_preset = 0;
        m_program = 0;
        m_action = BRC_ACTION_REST;
        m_save_err = 0;
        m_last_id = kNoKnob;
        m_last_us = m_burst_us = m_preset_us = 0;
        m_burst_seen = m_preset_seen = false;
        scan();
    }

    // Another folder (the host tests), read again now.
    void set_dir(const char* dir) { m_dir = dir; scan(); }

    // Every knob set goes through here first (the burst guard sees them all).
    // Returns true for File and Action, which are this class's.
    bool set_param(uint8_t id, int32_t value) {
        const uint64_t t = now_us();
        const bool burst = in_burst(id, t);
        const bool quiet = t != 0 && m_preset_seen && t - m_preset_us < kUserQuietUs;
        if (id == kUserFileSlot) {
            m_file = uint8_t(clamp(value, 0, BRC_USER_FILES - 1));
            return true;
        }
        if (id == 0) return program(value, !burst && !quiet);
        if (id != kUserActionSlot) return false;
        const uint8_t was = m_action;
        m_action = uint8_t(clamp(value, BRC_ACTION_SAVED, BRC_ACTION_REST));
        if (m_action != BRC_ACTION_SAVED || m_action == was) return true;   // saves on arriving
        if (burst || quiet) {                            // a program's or preset's: nothing saved,
            m_action = BRC_ACTION_REST;                  // and the panel reads back "--"
            return true;
        }
        if (t == 0) m_save_err = kNoClock;
        else save(m_file);
        return true;
    }

    bool get_param(uint8_t id, int32_t& value) const {
        if (id == kUserFileSlot)   { value = m_file;   return true; }
        if (id == kUserActionSlot) { value = m_action; return true; }
        if (id == 0 && !families()) { value = m_program; return true; }   // a file's position too
        return false;
    }

    // The text of File, Action, or Program on a file, at `value`; nullptr
    // for the other knobs (and Program on an instrument).
    const char* param_text(uint8_t id, int32_t value) {
        if (id == kUserFileSlot) return m_entry[clamp(value, 0, BRC_USER_FILES - 1)].label;
        if (id == 0) {
            if (families()) return nullptr;
            const int n = m_host.programs(0);
            const int file = clamp(value, 0, n + BRC_USER_FILES - 1) - n;
            return (file >= 0) ? m_entry[file].label : nullptr;
        }
        if (id != kUserActionSlot) return nullptr;
        switch (clamp(value, BRC_ACTION_SAVED, BRC_ACTION_REST)) {
        case BRC_ACTION_SAVED:
            if (m_save_err == kNoClock) return "Err clk";
            if (m_save_err) { snprintf(m_action_text, sizeof(m_action_text), "Err %d", m_save_err); return m_action_text; }
            return "Saved";
        case BRC_ACTION_SAVE_ASK: return "Save?";
        default: return "--";
        }
    }

    // ── Brachetti's presets: the families, then the files ───────────────────
    // (A family unit has no presets: its files are on Program.)
    void load_preset(uint8_t idx) {
        if (!families()) return;
        const uint64_t t = now_us();
        const bool after_burst = t != 0 && m_burst_seen && t - m_burst_us < kUserQuietUs;
        m_preset_us = t;
        m_preset_seen = true;
        if (idx < m_host.bases) { m_file_preset = 0; m_host.load_base(idx); return; }
        const int file = idx - m_host.bases;
        if (file >= BRC_USER_FILES) return;
        m_file_preset = uint8_t(file + 1);               // the index, loaded or not
        if (after_burst) return;
        if (load(file) == kOk) m_action = BRC_ACTION_REST;   // the panel reads it back: Action rests
    }
    // The preset loaded last: a file's, else the family.
    uint8_t preset_index() const {
        if (!families()) return 0;
        return m_file_preset ? uint8_t(m_host.bases + m_file_preset - 1) : m_host.base_index();
    }
    const char* preset_name(uint8_t idx) const {
        if (!families()) return nullptr;
        if (idx < m_host.bases) return m_host.base_name(idx);
        const int file = idx - m_host.bases;
        return file < BRC_USER_FILES ? m_entry[file].label : nullptr;
    }

    // ── Files (also for the host tests) ─────────────────────────────────────
    // (The file code is out of line: it runs once per save, load or unit
    // load, and the SDK's inlining flags would otherwise copy it into every
    // caller.)
    // Loads file `file` (0-based), as read when the unit loaded or last
    // saved; returns why not, or kOk.  Brachetti (a preset): its family, its
    // instrument and every knob, the offsets back to 0, and File shows it (the
    // drumlogue reads every knob back).  A family unit (Program on a file):
    // its instrument and its knobs as the offset knobs' base, under the
    // panel's offsets; the rest stays the panel's.
    BRC_FILE_CODE Error load(int file) {
        const Entry& e = m_entry[file];
        if (e.state != kGood) return Error(e.err);
        if (families()) m_host.load_base(e.base);
        m_host.load(e.program, e.value, e.named, families());
        if (families()) m_file = uint8_t(file);
        return kOk;
    }

    // Saves the instrument and every knob into file `file` (0-based); returns
    // 0 or the errno.
    BRC_FILE_CODE int save(int file) {
        const uint8_t base = families() ? m_host.base_index() : 0;
        const int32_t program = m_host.value(0);
        const char* pname = m_host.text(0, program);
        char name[kUserNameLen];
        copy(name, sizeof(name), pname ? pname : "");
        Out o{m_buf, sizeof(m_buf), 0, true};
        put(o, "{\n  \"format\": \"brachetti-knobs\", \"version\": 1,\n  \"unit\": ");
        put_str(o, m_hdr->name);
        putf(o, ",\n  \"number\": %d,\n  \"name\": ", file + 1);
        put_str(o, name);
        if (families()) { put(o, ",\n  \"family\": "); put_str(o, m_host.base_name(base)); }
        put(o, ",\n  \"program\": ");
        put_str(o, name);
        put(o, ",\n  \"knobs\": {");
        Entry kept{};
        kept.base = base;
        kept.program = uint8_t(program);
        bool first = true;
        for (uint8_t id = 0; id < m_hdr->num_params && id < UNIT_MAX_PARAM_COUNT; ++id) {
            if (!saved_knob(id)) continue;
            const int32_t v = m_host.value(id);
            put(o, first ? "\n    " : ",\n    ");
            first = false;
            put_str(o, m_hdr->params[id].name);
            putf(o, ": %d", int(v));
            if (id == 0) continue;
            kept.value[id] = v;
            kept.named |= 1u << id;
        }
        put(o, "\n  }\n}\n");
        int err = o.ok ? write_file(file, m_buf, o.n) : ENOSPC;
        m_save_err = err;
        if (!err) {                                      // what it wrote is what a load plays
            m_entry[file] = kept;
            set_good(m_entry[file], file, name);
        }
        return err;
    }

    BRC_FILE_CODE const char* path(int file, const char* suffix = "") {
        snprintf(m_path, sizeof(m_path), "%.180s/%.20s_%d.json%s", m_dir, m_stem, file + 1, suffix);
        return m_path;
    }

    // Every file read again (the unit's load; the host tests).
    BRC_FILE_CODE void scan() {
        for (int f = 0; f < BRC_USER_FILES; ++f) {
            Parsed p;
            int base, program;
            examine(f, p, base, program);
        }
    }

    State state(int file) const { return State(m_entry[file].state); }

private:
    static constexpr uint8_t kNoKnob  = 0xFF;
    static constexpr int     kNoClock = -1;      // m_save_err: no clock to tell a turn from a burst

    // A file as read (or saved): its state and label, and when good the
    // family, the instrument and the knobs it holds.
    struct Entry {
        uint8_t  state;
        uint8_t  err;                           // kBad, kEmpty: why it does not load
        uint8_t  base;                          // the family (Brachetti)
        uint8_t  program;                       // the instrument
        uint32_t named;                         // the knobs it holds, a bit per knob (not Program)
        int32_t  value[UNIT_MAX_PARAM_COUNT];   // ... and their values
        char     label[kUserLabelLen + 3];      // "3 Kick2", "Empty 3", "Bad3 jsn"
    };
    struct Parsed {
        char format[24], unit[UNIT_NAME_LEN + 1], family[kUserNameLen], program[kUserNameLen], name[kUserNameLen];
        long version;
        int  nknobs;
        char knob[UNIT_MAX_PARAM_COUNT][UNIT_PARAM_NAME_LEN + 1];
        int32_t value[UNIT_MAX_PARAM_COUNT];
    };
    struct Cur { const char* s; const char* e; };
    struct Out { char* s; size_t cap, n; bool ok; };

    // Three letters per error, for the panel ("Bad3 prg").
    static const char* code(Error e) {
        switch (e) {
        case kSyntax:  return "jsn";
        case kFormat:  return "fmt";
        case kUnit:    return "unt";
        case kFamily:  return "fam";
        case kProgram: return "prg";
        case kSize:    return "big";
        case kRead:    return "rd";
        default:       return "ok";
        }
    }

    static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }
    bool families() const { return m_host.bases > 0; }

    // Program.  A family unit: the instrument (the engine's), then past it
    // the files: a good one loads (as read: no file is read here), an empty
    // or refused one changes nothing.  Brachetti: the instrument in the
    // family; a turn of it (not a program's or preset's knob) puts the
    // preset index back on the family, not the file loaded before.
    bool program(int32_t value, bool turned) {
        if (families()) {
            if (turned) m_file_preset = 0;
            return false;
        }
        const int n = m_host.programs(0);
        m_program = uint8_t(clamp(value, 0, n + BRC_USER_FILES - 1));
        if (m_program < n) return false;
        load(m_program - n);
        return true;
    }
    static void copy(char* out, size_t cap, const char* in) {
        size_t n = 0;
        for (; in[n] && n + 1 < cap; ++n) out[n] = in[n];
        out[n] = '\0';
    }
    static bool eq(const char* a, const char* b) {        // without regard to case (ASCII)
        for (; *a && *b; ++a, ++b) {
            const char x = (*a >= 'A' && *a <= 'Z') ? char(*a + ('a' - 'A')) : *a;
            const char y = (*b >= 'A' && *b <= 'Z') ? char(*b + ('a' - 'A')) : *b;
            if (x != y) return false;
        }
        return *a == *b;
    }

    // The knobs a file holds: every named knob but File and Action.
    bool saved_knob(uint8_t id) const {
        return id != kUserFileSlot && id != kUserActionSlot && m_hdr->params[id].name[0] != '\0';
    }

    // The pieces one after the other, cut to the panel's 8 characters.
    static void label_of(char* out, const char* a, const char* b, const char* c, const char* d = "") {
        size_t n = 0;
        for (const char* part : {a, b, c, d})
            for (const char* p = part; *p && n + 1 < kUserLabelLen; ++p) out[n++] = *p;
        out[n] = '\0';
    }
    static_assert(BRC_USER_FILES <= 9, "a file's number is one digit on the panel");
    void set_empty(Entry& e, int file) {
        const char digit[2] = {char('1' + file), '\0'};
        e.state = kEmpty;
        e.err = kRead;
        label_of(e.label, "Empty ", digit, "");
    }
    void set_bad(Entry& e, int file, Error err) {
        const char digit[2] = {char('1' + file), '\0'};
        e.state = kBad;
        e.err = err;
        label_of(e.label, "Bad", digit, " ", code(err));
    }
    void set_good(Entry& e, int file, const char* name) {
        const char digit[2] = {char('1' + file), '\0'};
        e.state = kGood;
        label_of(e.label, digit, " ", name);
    }

    // ── The clock and the burst guard ───────────────────────────────────────
    static uint64_t now_us() {
        if (&clock_gettime == nullptr) return 0;
        timespec ts;
        if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
        return uint64_t(ts.tv_sec) * kUsPerSec + uint64_t(ts.tv_nsec) / kNsPerUs;
    }
    // A person turns one knob at a time; a program load sets them all.
    bool in_burst(uint8_t id, uint64_t t) {
        const bool burst = m_last_id != kNoKnob && id != m_last_id && t - m_last_us < kUserBurstUs;
        m_last_id = id;
        m_last_us = t;
        if (burst) { m_burst_us = t; m_burst_seen = true; }
        return burst;
    }

    // ── Reading ─────────────────────────────────────────────────────────────
    // Reads file `file`, checks it against the unit and sets its entry
    // (empty, bad and why, or its name); on kOk, p, base and program hold it.
    BRC_FILE_CODE Error examine(int file, Parsed& p, int& base, int& program) {
        Entry& e = m_entry[file];
        const long n = read_file(file);
        if (n == -ENOENT || n == -ENOTDIR) { set_empty(e, file); return kRead; }
        Error err = (n < 0) ? kRead : (size_t(n) >= kUserFileMax) ? kSize : parse(m_buf, size_t(n), p);
        base = 0;
        program = -1;
        if (err == kOk) err = resolve(p, base, program);
        if (err != kOk) { set_bad(e, file, err); return err; }
        e.base = uint8_t(base);
        e.program = uint8_t(program);
        e.named = 0;
        for (uint8_t id = 1; id < m_hdr->num_params && id < UNIT_MAX_PARAM_COUNT; ++id) {
            if (!saved_knob(id)) continue;
            for (int k = 0; k < p.nknobs; ++k)
                if (eq(p.knob[k], m_hdr->params[id].name)) {
                    e.value[id] = p.value[k];            // the unit clamps it to its knob's range
                    e.named |= 1u << id;
                    break;
                }
        }
        set_good(e, file, p.name[0] ? p.name : m_host.program_name(uint8_t(base), program));
        return kOk;
    }
    // The file's text into m_buf: its length (kUserFileMax: too long), or -errno.
    BRC_FILE_CODE long read_file(int file) {
        const int fd = open(path(file), O_RDONLY | O_CLOEXEC);
        if (fd < 0) return -errno;
        size_t n = 0;
        while (n < sizeof(m_buf)) {
            const ssize_t got = read(fd, m_buf + n, sizeof(m_buf) - n);
            if (got < 0 && errno == EINTR) continue;
            if (got < 0) { const int e = errno; close(fd); return -e; }
            if (got == 0) break;
            n += size_t(got);
        }
        close(fd);
        return long(n);
    }

    // The file's names against the unit: the family (Brachetti) and the
    // instrument, without changing anything.
    Error resolve(const Parsed& p, int& base, int& program) const {
        if (!eq(p.format, "brachetti-knobs") || p.version != 1) return kFormat;
        if (!eq(p.unit, m_hdr->name)) return kUnit;
        base = 0;
        if (families()) {
            base = -1;
            for (int b = 0; b < m_host.bases && base < 0; ++b)
                if (eq(p.family, m_host.base_name(uint8_t(b)))) base = b;
            if (base < 0) return kFamily;
        }
        const int n = m_host.programs(uint8_t(base));
        program = -1;
        for (int i = 0; i < n && program < 0 && p.program[0]; ++i)
            if (eq(p.program, m_host.program_name(uint8_t(base), i))) program = i;
        if (program < 0)
            for (int k = 0; k < p.nknobs; ++k)
                if (eq(p.knob[k], m_hdr->params[0].name) && p.value[k] >= 0 && p.value[k] < n) program = int(p.value[k]);
        return program < 0 ? kProgram : kOk;
    }

    BRC_FILE_CODE static Error parse(const char* text, size_t n, Parsed& p) {
        Cur c{text, text + n};
        p.format[0] = p.unit[0] = p.family[0] = p.program[0] = p.name[0] = '\0';
        p.version = 0;
        p.nknobs = 0;
        if (!lit(c, '{')) return kSyntax;
        if (!peek_is(c, '}')) {
            do {
                char key[16];
                if (!str(c, key, sizeof(key)) || !lit(c, ':')) return kSyntax;
                bool ok;
                long v;
                if      (eq(key, "format"))  ok = str(c, p.format, sizeof(p.format));
                else if (eq(key, "version")) ok = num(c, p.version);
                else if (eq(key, "unit"))    ok = str(c, p.unit, sizeof(p.unit));
                else if (eq(key, "family"))  ok = str(c, p.family, sizeof(p.family));
                else if (eq(key, "program")) ok = str(c, p.program, sizeof(p.program));
                else if (eq(key, "name"))    ok = str(c, p.name, sizeof(p.name));
                else if (eq(key, "number"))  ok = num(c, v);
                else if (eq(key, "knobs"))   ok = knobs(c, p);
                else                         ok = skip(c, 0);
                if (!ok) return kSyntax;
            } while (lit(c, ','));
        }
        if (!lit(c, '}')) return kSyntax;
        ws(c);
        return c.s == c.e ? kOk : kSyntax;
    }
    static bool knobs(Cur& c, Parsed& p) {
        if (!lit(c, '{')) return false;
        if (peek_is(c, '}')) { ++c.s; return true; }
        do {
            char name[UNIT_PARAM_NAME_LEN + 1];
            long v;
            if (!str(c, name, sizeof(name)) || !lit(c, ':') || !num(c, v)) return false;
            if (p.nknobs < int(UNIT_MAX_PARAM_COUNT)) {
                copy(p.knob[p.nknobs], sizeof(p.knob[0]), name);
                p.value[p.nknobs++] = int32_t(v);
            }
        } while (lit(c, ','));
        return lit(c, '}');
    }

    static void ws(Cur& c) { while (c.s < c.e && (*c.s == ' ' || *c.s == '\t' || *c.s == '\n' || *c.s == '\r')) ++c.s; }
    static bool peek_is(Cur& c, char ch) { ws(c); return c.s < c.e && *c.s == ch; }
    static bool lit(Cur& c, char ch) {
        ws(c);
        if (c.s < c.e && *c.s == ch) { ++c.s; return true; }
        return false;
    }
    static bool word(Cur& c, const char* w) {
        ws(c);
        const size_t n = std::strlen(w);
        if (size_t(c.e - c.s) >= n && std::strncmp(c.s, w, n) == 0) { c.s += n; return true; }
        return false;
    }
    // A string into out (cut at cap - 1); the escapes \" \\ \/ \n \t.
    static bool str(Cur& c, char* out, size_t cap) {
        ws(c);
        if (c.s >= c.e || *c.s != '"') return false;
        ++c.s;
        size_t n = 0;
        while (c.s < c.e && *c.s != '"') {
            char ch = *c.s++;
            if (ch == '\\') {
                if (c.s >= c.e) return false;
                ch = *c.s++;
                if (ch == 'n') ch = '\n';
                else if (ch == 't') ch = '\t';
                else if (ch != '"' && ch != '\\' && ch != '/') return false;
            }
            if (n + 1 < cap) out[n++] = ch;
        }
        if (c.s >= c.e) return false;
        ++c.s;
        out[n] = '\0';
        return true;
    }
    // An integer (a fraction is read and dropped).
    static bool num(Cur& c, long& v) {
        constexpr long kNumMax = 100000000;    // past this the digits are dropped
        ws(c);
        bool neg = false;
        if (c.s < c.e && *c.s == '-') { neg = true; ++c.s; }
        if (c.s >= c.e || *c.s < '0' || *c.s > '9') return false;
        v = 0;
        while (c.s < c.e && *c.s >= '0' && *c.s <= '9') {
            if (v < kNumMax) v = v * 10 + (*c.s - '0');
            ++c.s;
        }
        if (c.s < c.e && *c.s == '.') { ++c.s; while (c.s < c.e && *c.s >= '0' && *c.s <= '9') ++c.s; }
        if (neg) v = -v;
        return true;
    }
    static bool skip(Cur& c, int depth) {
        if (depth > kUserJsonDepth) return false;
        ws(c);
        if (c.s >= c.e) return false;
        char tmp[2];
        long v;
        switch (*c.s) {
        case '"': return str(c, tmp, sizeof(tmp));
        case '{':
            ++c.s;
            if (peek_is(c, '}')) { ++c.s; return true; }
            do { if (!str(c, tmp, sizeof(tmp)) || !lit(c, ':') || !skip(c, depth + 1)) return false; } while (lit(c, ','));
            return lit(c, '}');
        case '[':
            ++c.s;
            if (peek_is(c, ']')) { ++c.s; return true; }
            do { if (!skip(c, depth + 1)) return false; } while (lit(c, ','));
            return lit(c, ']');
        case 't': return word(c, "true");
        case 'f': return word(c, "false");
        case 'n': return word(c, "null");
        default:  return num(c, v);
        }
    }

    // ── Writing ─────────────────────────────────────────────────────────────
    static void put(Out& o, const char* t) {
        const size_t n = std::strlen(t);
        if (!o.ok || o.n + n + 1 > o.cap) { o.ok = false; return; }
        std::memcpy(o.s + o.n, t, n + 1);
        o.n += n;
    }
    static void put_str(Out& o, const char* t) {
        put(o, "\"");
        for (const char* q = t; *q; ++q) {
            if (*q == '"' || *q == '\\') put(o, "\\");
            const char ch[2] = {*q, '\0'};
            put(o, ch);
        }
        put(o, "\"");
    }
    static void putf(Out& o, const char* fmt, int a) {
        if (!o.ok) return;
        const int n = snprintf(o.s + o.n, o.cap - o.n, fmt, a);
        if (n < 0 || o.n + size_t(n) + 1 > o.cap) { o.ok = false; return; }
        o.n += size_t(n);
    }
    // A temporary file flushed to storage, renamed over the file, the folder
    // flushed (FileProbe's way: Braquetti's PLAN.md, findings 18-20).
    BRC_FILE_CODE int write_file(int file, const char* data, size_t n) {
        char tmp[kUserPathMax];
        copy(tmp, sizeof(tmp), path(file, ".tmp"));
        const int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (fd < 0) return errno ? errno : EIO;
        int err = 0;
        size_t done = 0;
        while (done < n && !err) {
            const ssize_t w = write(fd, data + done, n - done);
            if (w < 0 && errno == EINTR) continue;
            if (w <= 0) err = errno ? errno : EIO;
            else done += size_t(w);
        }
        if (!err && fsync(fd) != 0) err = errno ? errno : EIO;
        if (close(fd) != 0 && !err) err = errno ? errno : EIO;
        if (!err && rename(tmp, path(file)) != 0) err = errno ? errno : EIO;
        if (err) { unlink(tmp); return err; }
        const int dfd = open(m_dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);   // the rename, to storage
        if (dfd >= 0) { fsync(dfd); close(dfd); }
        return 0;
    }

    const unit_header_t* m_hdr = nullptr;
    UserFilesHost m_host = {};
    const char* m_dir = nullptr;                   // (init sets it: zero here keeps the
    char     m_stem[UNIT_NAME_LEN + 1] = {};
    Entry    m_entry[BRC_USER_FILES] = {};
    uint8_t  m_file = 0;
    uint8_t  m_file_preset = 0;                    // Brachetti: the file preset loaded last, 1-based; 0: none
    uint8_t  m_program = 0;                        // a family unit: Program as the panel has it (a file's position too)
    uint8_t  m_action = 0;                         //  object in .bss, with its 4 KB buffer)
    int      m_save_err = 0;
    char     m_action_text[kUserLabelLen + 3] = {};
    uint8_t  m_last_id = 0;
    uint64_t m_last_us = 0, m_burst_us = 0, m_preset_us = 0;
    bool     m_burst_seen = false, m_preset_seen = false;
    char     m_path[kUserPathMax] = {};
    char     m_buf[kUserFileMax] = {};
};

}  // namespace brc
