// user_files_check — the player's files on a built Brachetti unit
// (brachetti_common/user_files.h), driven through its SDK callbacks as the
// drumlogue drives them.  user_files_check.sh builds each unit with
// BRC_USER_DIR set to an empty folder and runs this on it:
//
//   user_files_check <unit.so> <folder> [<absolute.so>]
//
// absolute.so (a family unit only): the same unit built with
// -DBRC_ABSOLUTE_KNOBS, whose texts are the real values' own: a moved offset
// knob shows its move too (offset_text.h), so what a save holds is compared
// with the absolute build's text of the real value.
//
// It checks: the File and Action knobs (names, texts, ranges); where the
// files are loaded — a family unit has no presets and its Program runs on
// past the instruments, one position per file named as File names it;
// Brachetti's presets are its families, then one per file; a save, then a
// load from another state, gives every knob's real value back (the texts:
// an offset knob's text at offset 0 is its real value, panel_knobs.h; moved,
// the value then the move) — on a family unit
// as the offset knobs' base, under the panel's offsets, the other knobs the
// panel's; on Brachetti every knob, the offsets back to 0; the burst guard (a
// program load's sets never save and leave Action resting; a program stored
// on a file position loads it; Brachetti: nothing just after a preset load,
// a file preset right after a burst is skipped); the reader's refusals (each
// with its reason, changing nothing) and its leniency (a case-blind name, an
// unknown knob, a value out of range, the instrument by number); Brachetti:
// a file loads its family, and the preset index follows the preset loaded
// last, and the Program knob after it.
#include <dlfcn.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../../common/runtime.h"
#include "../../brachetti_common/panel_knobs.h"
#include "../../brachetti_common/knobs.h"   // format_number

typedef int8_t (*init_fn)(const unit_runtime_desc_t*);
typedef void (*set_fn)(uint8_t, int32_t);
typedef int32_t (*get_fn)(uint8_t);
typedef const char* (*str_fn)(uint8_t, int32_t);
typedef void (*load_fn)(uint8_t);
typedef uint8_t (*idx_fn)();
typedef const char* (*name_fn)(uint8_t);

static int g_fail = 0;
static std::string g_unit;
#define CHECK(cond, ...) do { if (!(cond)) { if (g_fail++ < 30) { fprintf(stderr, "FAIL %s: ", g_unit.c_str()); \
    fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } } while (0)

static uint8_t no_banks() { return 0; }
static uint8_t no_samples(uint8_t) { return 0; }
static const sample_wrapper_t* no_sample(uint8_t, uint8_t) { return nullptr; }

static const int kFiles = 8;
static const int kFileSlot = 2, kActionSlot = 3;
static const int kSaved = 0, kAsk = 1, kRest = 2;
static const int kGainSlot = 7;
static const useconds_t kTurnGap = 20000;     // between two turns of different knobs: > the burst gap
static const useconds_t kQuiet   = 300000;    // > kUserQuietUs

struct Unit {
    const unit_header_t* hdr;
    const unit_header_t* real;                // a family unit's header_real.c (null on Brachetti)
    init_fn init; set_fn set; get_fn get; str_fn str; load_fn load; idx_fn index; name_fn pname;
    bool all;                                 // Brachetti: presets are families, then files
    int bases;                                // Brachetti's families
    int programs;                             // a family unit's instruments (Program's files after them)
    std::string dir, stem;
    void start() {
        unit_runtime_desc_t d = {};
        d.target = hdr->target;
        d.api = hdr->api;
        d.samplerate = 48000;
        d.frames_per_buffer = 64;
        d.input_channels = 2;
        d.output_channels = 2;
        d.get_num_sample_banks = no_banks;
        d.get_num_samples_for_bank = no_samples;
        d.get_sample = no_sample;
        if (init(&d) != k_unit_err_none) { fprintf(stderr, "unit_init failed\n"); exit(2); }
    }
    std::string path(int file) const { return dir + "/" + stem + "_" + std::to_string(file + 1) + ".json"; }
    bool exists(int file) const { return access(path(file).c_str(), F_OK) == 0; }
    bool saved_knob(int id) const { return id != kFileSlot && id != kActionSlot && hdr->params[id].name[0]; }
    bool offset(int id) const { return real && (real->params[id].reserved & BRC_KNOB_OFFSET); }
    int32_t middle(int id) const { return (hdr->params[id].min + hdr->params[id].max) / 2; }
    std::string text(int id) const { const char* t = str((uint8_t)id, get((uint8_t)id)); return t ? t : "(null)"; }
    std::vector<std::string> texts() const {    // every knob a file holds, as the panel shows it
        std::vector<std::string> v(hdr->num_params);
        for (uint32_t i = 0; i < hdr->num_params; ++i) if (saved_knob((int)i)) v[i] = text((int)i);
        return v;
    }
    std::vector<int32_t> knobs() const {          // ... and the panel's numbers
        std::vector<int32_t> v(hdr->num_params);
        for (uint32_t i = 0; i < hdr->num_params; ++i) v[i] = saved_knob((int)i) ? get((uint8_t)i) : 0;
        return v;
    }
    // Every knob from slot 4 on at its header default (an offset knob: offset 0).
    void defaults() { for (uint32_t id = 4; id < hdr->num_params; ++id) if (saved_knob((int)id)) set((uint8_t)id, hdr->params[id].init); }
    // A player's save: a turn of File, then Action down through Save? to Saved.
    void save(int file) {
        usleep(kTurnGap);
        set(kFileSlot, file);
        usleep(kTurnGap);
        set(kActionSlot, kRest);
        set(kActionSlot, kAsk);
        set(kActionSlot, kSaved);
    }
    std::string action() const { return str(kActionSlot, get(kActionSlot)); }
    // Load file `file` the way the unit offers it: Brachetti's file preset, or
    // a family unit's Program on the file's position.
    void load_file(int file) { if (all) load((uint8_t)(bases + file)); else set(0, programs + file); }
    std::string file_entry(int file) const {      // what the place that loads it shows
        const char* t = all ? pname((uint8_t)(bases + file)) : str(0, programs + file);
        return t ? t : "(null)";
    }
};

static void write_text(const std::string& path, const std::string& text) {
    FILE* f = fopen(path.c_str(), "w");
    if (!f) { perror(path.c_str()); exit(2); }
    fputs(text.c_str(), f);
    fclose(f);
}

static std::string label(int file, const char* name) {
    char t[9];
    snprintf(t, sizeof(t), "%d %s", file + 1, name);
    return t;
}

// A moved offset knob's text (offset_text.h) is its value, then the move;
// or, where both do not fit, a shorter form.  Whether `moved` is such a text
// of the value whose own text is `value`: the value (or its number without
// the unit, or a name cut short) before the move, or a move alone.
static bool moved_text_of(const std::string& moved, const std::string& value) {
    if (moved == value) return true;
    if (moved.empty()) return false;
    if (moved.front() == '(') return true;                                    // the move alone
    const size_t m = moved.find_last_of("+-");
    if (m == std::string::npos) return false;
    if (m == 0) return true;                                                   // the move with its unit
    std::string before = moved.substr(0, m);
    if (!before.empty() && before.back() == ' ') before.pop_back();           // "--- +25"
    return !before.empty() && value.compare(0, before.size(), before) == 0;
}

// The value a moved offset knob shows before its move ("100+96" -> "100").
static std::string value_part(const std::string& moved) {
    const size_t m = moved.find_last_of("+-");
    return (m == std::string::npos || m == 0) ? moved : moved.substr(0, m);
}

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: user_files_check <unit.so> <folder> [<absolute.so>]\n"); return 2; }
    void* h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!h) { fprintf(stderr, "%s\n", dlerror()); return 2; }
    Unit u;
    u.hdr = (const unit_header_t*)dlsym(h, "unit_header");
    u.real = (const unit_header_t*)dlsym(h, "brc_real_header");
    u.init = (init_fn)dlsym(h, "unit_init");
    u.set = (set_fn)dlsym(h, "unit_set_param_value");
    u.get = (get_fn)dlsym(h, "unit_get_param_value");
    u.str = (str_fn)dlsym(h, "unit_get_param_str_value");
    u.load = (load_fn)dlsym(h, "unit_load_preset");
    u.index = (idx_fn)dlsym(h, "unit_get_preset_index");
    u.pname = (name_fn)dlsym(h, "unit_get_preset_name");
    u.dir = argv[2];
    g_unit = u.hdr->name;
    for (const char* p = u.hdr->name; *p; ++p) u.stem += (char)((*p >= 'A' && *p <= 'Z') ? *p + 32 : *p);
    u.all = !strcmp(u.hdr->name, "Brachetti");
    u.bases = u.all ? (int)u.hdr->num_presets - kFiles : 0;
    u.programs = u.all ? u.hdr->params[0].max + 1 : u.hdr->params[0].max + 1 - kFiles;
    const bool all = u.all;
    u.start();
    // The absolute build (a family unit): the real values' own texts.
    Unit ref = u;
    bool have_ref = false;
    if (!all && argc > 3) {
        void* hr = dlopen(argv[3], RTLD_NOW | RTLD_LOCAL);
        if (!hr) { fprintf(stderr, "%s\n", dlerror()); return 2; }
        ref.hdr = (const unit_header_t*)dlsym(hr, "unit_header");
        ref.real = nullptr;
        ref.init = (init_fn)dlsym(hr, "unit_init");
        ref.set = (set_fn)dlsym(hr, "unit_set_param_value");
        ref.get = (get_fn)dlsym(hr, "unit_get_param_value");
        ref.str = (str_fn)dlsym(hr, "unit_get_param_str_value");
        ref.start();
        have_ref = true;
    }
    CHECK(all || have_ref, "no absolute build given");
    // Offset knob id's own text at the real value instrument `prog` gives it
    // moved by k (clamped), from the absolute build.
    auto real_text = [&](int id, int prog, int32_t k) -> std::string {
        if (!have_ref) return "";
        ref.set(0, prog);
        const unit_param_t& r = ref.hdr->params[id];
        const int32_t h = brc::knob::clamp_int(ref.get((uint8_t)id) + k, r.min, r.max);
        char buf[brc::kKnobTextSize];
        if (r.type != k_unit_param_type_strings) return brc::format_number(buf, sizeof(buf), r, h);
        const char* t = ref.str((uint8_t)id, h);
        return t ? t : "(null)";
    };

    // ── The knobs, and where the files load ─────────────────────────────────
    CHECK(!strcmp(u.hdr->params[kFileSlot].name, "File") && !strcmp(u.hdr->params[kActionSlot].name, "Action"),
          "slots 2-3 are not File, Action");
    CHECK(u.hdr->params[kActionSlot].min == kSaved && u.hdr->params[kActionSlot].max == kRest &&
          u.hdr->params[kActionSlot].init == kRest, "Action's range");
    if (all) {
        CHECK(u.bases == 12, "num_presets %u", (unsigned)u.hdr->num_presets);
        CHECK(u.real == nullptr, "Brachetti exports a real table");
    } else {
        // No presets: the drumlogue reads the knobs back only after a preset
        // or program load, so the offset knobs keep the panel right instead.
        CHECK(u.hdr->num_presets == 0, "num_presets %u, not 0", (unsigned)u.hdr->num_presets);
        CHECK(u.real != nullptr, "no brc_real_header (header_real.c)");
        CHECK(u.pname(0) == nullptr, "a preset name");
        CHECK(u.programs > 0 && u.str(0, u.programs - 1) && strncmp(u.str(0, u.programs - 1), "Empty", 5) != 0,
              "Program %d is not the last instrument", u.programs - 1);
    }
    for (int f = 0; f < kFiles; ++f) {
        const std::string e = "Empty " + std::to_string(f + 1);
        CHECK(e == u.file_entry(f), "file %d's entry is '%s'", f + 1, u.file_entry(f).c_str());
        CHECK(e == u.str(kFileSlot, f), "File %d reads '%s'", f, u.str(kFileSlot, f));
    }
    CHECK(u.get(kFileSlot) == 0 && u.get(kActionSlot) == kRest, "File/Action start at %d/%d", u.get(kFileSlot), u.get(kActionSlot));
    CHECK(!strcmp(u.str(kActionSlot, kRest), "--") && !strcmp(u.str(kActionSlot, kAsk), "Save?"), "Action's texts");
    if (!all) {
        // Every offset knob starts at its middle, the panel's default.
        for (uint32_t id = 0; id < u.hdr->num_params; ++id)
            if (u.offset((int)id)) {
                const unit_param_t& p = u.hdr->params[id];
                CHECK(p.type == k_unit_param_type_strings && p.min == 0 && p.init == u.middle((int)id) &&
                      p.max == 2 * (u.real->params[id].max - u.real->params[id].min) && u.get((uint8_t)id) == p.init,
                      "offset knob %s: panel row %d..%d init %d, reads %d", p.name, p.min, p.max, p.init, u.get((uint8_t)id));
            }
        CHECK(!u.offset(0) && !u.offset(1) && !u.offset(kFileSlot) && !u.offset(kActionSlot), "an offset Program/Pitch/File/Action");
    }

    // ── Save, then load from another state ──────────────────────────────────
    const int fam = all ? 1 : 0;                   // Brachetti: Tom
    if (all) u.load((uint8_t)fam);
    const std::string fam_p1 = u.str(0, 1);        // its instrument 1: tells the family
    usleep(kQuiet);
    const int prog = all ? 5 : u.programs - 1;
    u.set(0, prog);
    for (uint32_t id = 4; id < u.hdr->num_params; ++id)    // every knob off its instrument's value
        if (u.saved_knob((int)id)) {
            const unit_param_t& q = u.hdr->params[id];
            u.set((uint8_t)id, q.min + (q.max - q.min) / 3);
        }
    u.set(1, 2);                                   // Pitch
    const std::vector<std::string> want = u.texts();
    // What a load gives each offset knob: its real value here (the text at
    // offset 0 on a base of that value), which `want` shows before its move.
    std::vector<std::string> want_real = want;
    for (uint32_t id = 1; id < u.hdr->num_params; ++id)
        if (u.offset((int)id)) {
            want_real[id] = real_text((int)id, prog, u.get((uint8_t)id) - u.middle((int)id));
            CHECK(moved_text_of(want[id], want_real[id]), "moved %s shows '%s', not its value '%s' and the move",
                  u.hdr->params[id].name, want[id].c_str(), want_real[id].c_str());
        }
    const std::string pname = u.str(0, prog);
    u.save(2);
    CHECK(u.exists(2), "Save wrote no %s", u.path(2).c_str());
    CHECK(u.action() == "Saved", "Action reads '%s' after a save", u.action().c_str());
    CHECK(label(2, pname.c_str()) == u.str(kFileSlot, 2), "File 3 reads '%s'", u.str(kFileSlot, 2));
    CHECK(label(2, pname.c_str()) == u.file_entry(2), "file 3's entry reads '%s'", u.file_entry(2).c_str());
    for (int f = 0; f < kFiles; ++f) if (f != 2) CHECK(!u.exists(f), "file %d written", f + 1);

    auto same = [&](const std::vector<std::string>& got, const std::vector<std::string>& ref, const char* how) {
        for (uint32_t id = 1; id < u.hdr->num_params; ++id)
            if (u.saved_knob((int)id))
                CHECK(got[id] == ref[id], "%s: %s shows '%s', not '%s'", how, u.hdr->params[id].name, got[id].c_str(), ref[id].c_str());
    };
    if (all) {
        // The file's preset at once: every offset back to 0, so each slot
        // shows its real value, the one its moved text showed before the
        // move (Brachetti has no real table to build it from).
        usleep(kQuiet);
        u.load_file(2);
        want_real = u.texts();
        for (uint32_t id = 1; id < u.hdr->num_params; ++id)
            if (u.saved_knob((int)id))
                CHECK(moved_text_of(want[id], want_real[id]), "moved %s showed '%s', its file preset '%s'",
                      u.hdr->params[id].name, want[id].c_str(), want_real[id].c_str());
        // Elsewhere (another family, every knob moved), then the file's preset:
        // every knob as saved, each offset at 0 (the drumlogue reads it back).
        usleep(kQuiet);
        u.load(0);
        usleep(kQuiet);
        for (uint32_t id = 4; id < u.hdr->num_params; ++id)
            if (u.saved_knob((int)id)) u.set((uint8_t)id, u.hdr->params[id].max);
        u.set(1, -5);
        usleep(kQuiet);                            // those sets came as fast as a burst
        u.set(kFileSlot, 0);
        u.load_file(2);
        same(u.texts(), want_real, "file preset");
        CHECK(fam_p1 == u.str(0, 1), "the file did not load its family");
        CHECK(u.get(1) == 2, "the file preset left Pitch at %d", u.get(1));
        for (int id : {kGainSlot, kGainSlot + 1})    // Gain, MlltRes: offsets in every family
            CHECK(u.get((uint8_t)id) == u.middle(id), "after the file preset %s reads %d, not its middle",
                  u.hdr->params[id].name, u.get((uint8_t)id));
        CHECK(u.get(kFileSlot) == 2 && u.get(kActionSlot) == kRest, "after a load File/Action read %d/%d",
              u.get(kFileSlot), u.get(kActionSlot));
        // The index is the file's: the drumlogue's preset menu reads it back.
        CHECK(u.index() == u.bases + 2, "preset index %d after a file preset", u.index());
        // A turn of Program: the index follows the family.
        usleep(kQuiet);
        u.set(0, 0);
        CHECK(u.index() == fam, "after a Program turn the preset index is %d", u.index());
    } else {
        // Elsewhere: another instrument, every knob at its default (the
        // offsets at 0), Pitch moved.  Program onto the file: each offset
        // knob shows the file's value; the other knobs stay the panel's.
        u.set(0, 0);
        usleep(kQuiet);
        u.defaults();
        u.set(1, -5);
        usleep(kQuiet);
        const std::vector<std::string> panel = u.texts();
        const std::vector<int32_t> numbers = u.knobs();
        u.load_file(2);
        std::vector<std::string> ref = panel;
        for (uint32_t id = 1; id < u.hdr->num_params; ++id) if (u.offset((int)id)) ref[id] = want_real[id];
        same(u.texts(), ref, "Program on file 3");
        const std::vector<int32_t> after = u.knobs();
        for (uint32_t id = 1; id < u.hdr->num_params; ++id)
            if (u.saved_knob((int)id)) CHECK(after[id] == numbers[id], "Program on file 3 changed %s's number %d -> %d",
                                              u.hdr->params[id].name, numbers[id], after[id]);
        CHECK(u.get(0) == u.programs + 2, "Program on file 3 reads %d", u.get(0));
        CHECK(u.text(0) == label(2, pname.c_str()), "Program on file 3 shows '%s'", u.text(0).c_str());
        // The file is the base, the panel's offsets stay on top: an offset
        // set now is still there after Program goes away and comes back.
        int k = -1;
        for (uint32_t id = 4; id < u.hdr->num_params && k < 0; ++id) if (u.offset((int)id)) k = (int)id;
        CHECK(k >= 0, "no offset knob");
        if (k >= 0) {
            usleep(kTurnGap);
            u.set((uint8_t)k, u.middle(k) + 1);
            const std::string moved = u.text(k);
            usleep(kTurnGap);
            u.set(0, 0);
            usleep(kTurnGap);
            u.load_file(2);
            CHECK(u.text(k) == moved, "an offset across Program: %s shows '%s', not '%s'",
                  u.hdr->params[k].name, u.text(k).c_str(), moved.c_str());
            usleep(kTurnGap);
            u.set((uint8_t)k, u.hdr->params[k].init);
        }
        // An instrument again: the instrument's own values, the panel's offsets on top.
        usleep(kTurnGap);
        u.set(0, 0);
        CHECK(u.get(0) == 0 && u.text(0) != label(2, pname.c_str()), "Program back on instrument 0 reads %d '%s'",
              u.get(0), u.text(0).c_str());
        same(u.texts(), panel, "Program back on instrument 0");
    }

    // ── The burst guard ─────────────────────────────────────────────────────
    usleep(kQuiet);
    u.set(kActionSlot, kAsk);
    usleep(kTurnGap);
    u.set(0, 0); u.set(1, 0); u.set(kFileSlot, 0); u.set(kActionSlot, kSaved);   // a program load
    for (uint32_t id = 4; id < u.hdr->num_params; ++id) u.set((uint8_t)id, u.hdr->params[id].init);
    CHECK(!u.exists(0), "a program load's burst saved");
    CHECK(u.get(kActionSlot) == kRest, "a program load's Saved left Action at %d", u.get(kActionSlot));
    if (all) {
        usleep(kTurnGap);
        u.set(kActionSlot, kAsk);
        u.load(0);                                 // a preset load, then Action at once
        u.set(kActionSlot, kSaved);
        CHECK(!u.exists(0), "Action saved right after a preset load");
        CHECK(u.get(kActionSlot) == kRest, "a Saved right after a preset load left Action at %d", u.get(kActionSlot));
        // A file preset right after a burst: skipped, the program's knobs stay.
        usleep(kQuiet);
        u.set(0, 1);
        for (uint32_t id = 4; id < u.hdr->num_params; ++id) u.set((uint8_t)id, u.hdr->params[id].init);
        const std::vector<int32_t> burst = u.knobs();
        u.load_file(2);
        CHECK(u.knobs() == burst, "a file preset right after a burst loaded");
        CHECK(u.index() == u.bases + 2, "a skipped file load left the preset at %d", u.index());
    } else {
        // A program stored on a file's position: the burst loads the file
        // (from what was read: no file is read in a knob call).
        usleep(kQuiet);
        u.set(1, -5);
        usleep(kQuiet);
        const std::vector<std::string> panel = u.texts();
        u.set(0, u.programs + 2); u.set(1, -5); u.set(kFileSlot, 0); u.set(kActionSlot, kRest);
        for (uint32_t id = 4; id < u.hdr->num_params; ++id) u.set((uint8_t)id, u.hdr->params[id].init);
        std::vector<std::string> ref = panel;
        for (uint32_t id = 1; id < u.hdr->num_params; ++id) if (u.offset((int)id)) ref[id] = want_real[id];
        same(u.texts(), ref, "a program stored on file 3");
        CHECK(u.get(0) == u.programs + 2, "a program stored on file 3: Program reads %d", u.get(0));
        usleep(kQuiet);
        u.set(0, 0);
    }
    // One player's save after all that: it works.
    usleep(kQuiet);
    u.save(0);
    CHECK(u.exists(0), "a plain save after the guards did not save");

    // ── The reader ──────────────────────────────────────────────────────────
    const std::string head = std::string("{\"format\": \"brachetti-knobs\", \"version\": 1, \"unit\": \"") + u.hdr->name + "\"";
    const std::string family = all ? ", \"family\": \"tom\"" : "";
    write_text(u.path(3), "not json {");
    write_text(u.path(4), "{\"format\": \"brachetti-knobs\", \"version\": 1, \"unit\": \"Other\", \"program\": \"x\"}");
    write_text(u.path(5), "{\"format\": \"brachetti-knobs\", \"version\": 2, \"unit\": \"Other\"}");
    write_text(u.path(6), all ? head + ", \"family\": \"Nope\", \"program\": \"x\"}" : head + ", \"program\": \"Nope\"}");
    // Lenient: an unknown key and knob, a name in another case, a value out of
    // range, the instrument by number only, a fraction.
    write_text(u.path(7), head + family + ", \"extra\": [1, {\"a\": null}], \"program\": \"Nope\", \"knobs\": {\"Program\": 1, "
               "\"PITCH\": 3.7, \"Bogus\": 5, \"Gain\": 99999}}");
    u.start();                                     // the unit's load reads them again
    const char* why[] = {"jsn", "unt", "fmt", all ? "fam" : "prg"};
    for (int f = 3; f <= 6; ++f) {
        const std::string e = "Bad" + std::to_string(f + 1) + " " + why[f - 3];
        CHECK(e == u.str(kFileSlot, f), "File %d reads '%s', not '%s'", f + 1, u.str(kFileSlot, f), e.c_str());
        CHECK(e == u.file_entry(f), "file %d's entry reads '%s', not '%s'", f + 1, u.file_entry(f).c_str(), e.c_str());
    }
    usleep(kQuiet);
    const std::vector<std::string> before = u.texts();
    for (int f = 3; f <= 6; ++f) {
        u.load_file(f);
        same(u.texts(), before, "a refused file");
        if (all) CHECK(u.index() == u.bases + f, "the refused file %d left the preset at %d", f + 1, u.index());
        else     CHECK(u.get(0) == u.programs + f, "Program on the refused file %d reads %d", f + 1, u.get(0));
        usleep(kQuiet);
    }
    u.load_file(1);                                // an empty file: nothing changes
    same(u.texts(), before, "the empty file 2");
    if (all) CHECK(u.index() == u.bases + 1, "the empty file 2 left the preset at %d", u.index());
    usleep(kQuiet);
    if (!all) { u.set(0, 0); usleep(kTurnGap); u.set(1, -5); usleep(kTurnGap); u.set(kGainSlot, u.hdr->params[kGainSlot].init); }
    usleep(kQuiet);
    u.load_file(7);
    const std::string n8 = label(7, u.str(0, 1));
    CHECK(n8 == u.str(kFileSlot, 7), "file 8 reads '%s', not '%s'", u.str(kFileSlot, 7), n8.c_str());
    // Gain 99999: its top, whatever the instrument (an offset's value at the
    // panel's top is the knob's top too; its text there shows the move too).
    const std::string gain_top = value_part(u.str(kGainSlot, u.hdr->params[kGainSlot].max));
    CHECK(u.text(kGainSlot) == gain_top, "file 8: Gain shows '%s', not its top '%s'", u.text(kGainSlot).c_str(), gain_top.c_str());
    if (all) {
        CHECK(u.index() == u.bases + 7, "file 8: preset index %d", u.index());
        CHECK(fam_p1 == u.str(0, 1), "file 8 did not load its family (Program 1 reads '%s')", u.str(0, 1));
        CHECK(u.get(0) == 1, "file 8: Program %d, not 1", u.get(0));
        if (u.hdr->params[1].name[0]) CHECK(u.get(1) == 3, "file 8: Pitch %d, not 3", u.get(1));
    } else {
        CHECK(u.get(0) == u.programs + 7, "file 8: Program reads %d", u.get(0));
        CHECK(u.text(0) == n8, "file 8: Program shows '%s', not '%s'", u.text(0).c_str(), n8.c_str());
        if (u.hdr->params[1].name[0]) CHECK(u.get(1) == -5, "file 8 moved Pitch to %d: the panel's", u.get(1));
    }
    // A file named in the panel's way survives a copy under another number.
    write_text(u.path(5), std::string(head + family + ", \"number\": 2, \"name\": \"Mine\", \"program\": \"") +
               u.str(0, 0) + "\"}");
    u.start();
    CHECK(std::string("6 Mine") == u.str(kFileSlot, 5), "file 6 reads '%s'", u.str(kFileSlot, 5));
    CHECK(std::string("6 Mine") == u.file_entry(5), "file 6's entry reads '%s'", u.file_entry(5).c_str());
    usleep(kQuiet);
    u.load_file(5);
    if (all) {
        u.load(0);                                 // a family again
        CHECK(u.index() == 0, "a family after a file left the index at %d", u.index());
    } else {
        CHECK(u.get(0) == u.programs + 5, "Program on file 6 reads %d", u.get(0));
    }

    printf("%-10s %s\n", u.hdr->name, g_fail ? "FAILED" : "ok");
    return g_fail ? 1 : 0;
}
