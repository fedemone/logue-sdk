// user_files_check — the player's files on a built Brachetti unit
// (brachetti_common/user_files.h), driven through its SDK callbacks as the
// drumlogue drives them.  user_files_check.sh builds each unit with
// BRC_USER_DIR set to an empty folder and runs this on it:
//
//   user_files_check <unit.so> <folder>
//
// It checks: the File and Action knobs (names, texts, ranges); no presets on
// a family unit, Brachetti's families then one preset per file; a save, then
// a load from another state (Action, and Brachetti's file preset), gives
// every knob back; the burst guard (a program load's sets never save nor
// load; nothing just after a preset load; a file preset right after a burst
// is skipped); the reader's refusals (each with its reason, changing
// nothing) and its leniency (a case-blind name, an unknown knob, a value out
// of range, the instrument by number); Brachetti: a file loads its family,
// and the preset index follows the preset or file loaded last.
#include <dlfcn.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../../common/runtime.h"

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
static const int kSaved = 0, kAsk = 1, kRest = 2, kLoadAsk = 3, kLoaded = 4;
static const useconds_t kTurnGap = 20000;     // between two turns of different knobs: > the burst gap
static const useconds_t kQuiet   = 300000;    // > kUserQuietUs

struct Unit {
    const unit_header_t* hdr;
    init_fn init; set_fn set; get_fn get; str_fn str; load_fn load; idx_fn index; name_fn pname;
    int bases;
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
    std::vector<int32_t> knobs() const {           // the knobs a file holds
        std::vector<int32_t> v(hdr->num_params);
        for (uint32_t i = 0; i < hdr->num_params; ++i) v[i] = saved_knob((int)i) ? get((uint8_t)i) : 0;
        return v;
    }
    // A player's save: a turn of File, then Action down through Save? to Saved.
    void save(int file) {
        usleep(kTurnGap);
        set(kFileSlot, file);
        usleep(kTurnGap);
        set(kActionSlot, kRest);
        set(kActionSlot, kAsk);
        set(kActionSlot, kSaved);
    }
    // A player's load: a turn of File, then Action up through Load? to Loaded.
    void fileload(int file) {
        usleep(kTurnGap);
        set(kFileSlot, file);
        usleep(kTurnGap);
        set(kActionSlot, kRest);
        set(kActionSlot, kLoadAsk);
        set(kActionSlot, kLoaded);
    }
    std::string action() const { return str(kActionSlot, get(kActionSlot)); }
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

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: user_files_check <unit.so> <folder>\n"); return 2; }
    void* h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!h) { fprintf(stderr, "%s\n", dlerror()); return 2; }
    Unit u;
    u.hdr = (const unit_header_t*)dlsym(h, "unit_header");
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
    const bool all = u.hdr->num_presets > 0;      // Brachetti: its families, then the files
    u.bases = all ? (int)u.hdr->num_presets - kFiles : 0;
    u.start();

    // ── The knobs and the presets ───────────────────────────────────────────
    CHECK(!strcmp(u.hdr->params[kFileSlot].name, "File") && !strcmp(u.hdr->params[kActionSlot].name, "Action"),
          "slots 2-3 are not File, Action");
    CHECK(u.hdr->params[kActionSlot].min == kSaved && u.hdr->params[kActionSlot].max == kLoaded &&
          u.hdr->params[kActionSlot].init == kRest, "Action's range");
    if (all) CHECK(u.bases == 12, "num_presets %u", (unsigned)u.hdr->num_presets);
    else     CHECK(u.hdr->num_presets == 0, "a family unit with %u presets", (unsigned)u.hdr->num_presets);
    for (int f = 0; f < kFiles; ++f) {
        const std::string e = "Empty " + std::to_string(f + 1);
        if (all) CHECK(e == u.pname((uint8_t)(u.bases + f)), "preset %d is '%s'", u.bases + f, u.pname((uint8_t)(u.bases + f)));
        CHECK(e == u.str(kFileSlot, f), "File %d reads '%s'", f, u.str(kFileSlot, f));
    }
    CHECK(u.get(kFileSlot) == 0 && u.get(kActionSlot) == kRest, "File/Action start at %d/%d", u.get(kFileSlot), u.get(kActionSlot));
    CHECK(!strcmp(u.str(kActionSlot, kRest), "--") && !strcmp(u.str(kActionSlot, kAsk), "Save?") &&
          !strcmp(u.str(kActionSlot, kLoadAsk), "Load?"), "Action's texts");

    // ── Save, then load from another state ──────────────────────────────────
    const int fam = all ? 1 : 0;                   // Brachetti: Tom
    if (all) u.load((uint8_t)fam);
    const std::string fam_p1 = u.str(0, 1);        // its instrument 1: tells the family
    usleep(kQuiet);
    const int programs = u.hdr->params[0].max + 1;
    const int prog = all ? 5 : programs - 1;
    u.set(0, prog);
    for (uint32_t id = 4; id < u.hdr->num_params; ++id)    // every knob off its preset value
        if (u.saved_knob(id)) {
            const unit_param_t& q = u.hdr->params[id];
            u.set((uint8_t)id, q.min + (q.max - q.min) / 3);
        }
    u.set(1, 2);                                   // Pitch
    const std::vector<int32_t> want = u.knobs();
    const std::string pname = u.str(0, prog);
    u.save(2);
    CHECK(u.exists(2), "Save wrote no %s", u.path(2).c_str());
    CHECK(u.action() == "Saved", "Action reads '%s' after a save", u.action().c_str());
    CHECK(label(2, pname.c_str()) == u.str(kFileSlot, 2), "File 3 reads '%s'", u.str(kFileSlot, 2));
    if (all) CHECK(label(2, pname.c_str()) == u.pname((uint8_t)(u.bases + 2)), "preset reads '%s'", u.pname((uint8_t)(u.bases + 2)));
    for (int f = 0; f < kFiles; ++f) if (f != 2) CHECK(!u.exists(f), "file %d written", f + 1);

    auto elsewhere = [&]() {                       // another family / instrument, every knob moved
        if (all) u.load(0); else u.set(0, 0);
        for (uint32_t id = 4; id < u.hdr->num_params; ++id)
            if (u.saved_knob(id)) u.set((uint8_t)id, u.hdr->params[id].max);
        u.set(1, -5);
        usleep(kQuiet);
    };
    auto same = [&](const char* how) {
        const std::vector<int32_t> got = u.knobs();
        for (uint32_t id = 0; id < u.hdr->num_params; ++id)
            if (u.saved_knob(id))
                CHECK(got[id] == want[id], "%s: %s is %d, saved %d", how, u.hdr->params[id].name, got[id], want[id]);
    };
    elsewhere();
    u.set(kFileSlot, 0);
    u.fileload(2);                                 // Action
    same("Action load");
    CHECK(u.get(kFileSlot) == 2 && u.get(kActionSlot) == kLoaded, "after a load File/Action read %d/%d",
          u.get(kFileSlot), u.get(kActionSlot));
    CHECK(u.action() == "Loaded", "Action reads '%s' after a load", u.action().c_str());
    if (all) {
        CHECK(fam_p1 == u.str(0, 1), "the Action load did not load its family");
        CHECK(u.index() == u.bases + 2, "preset index %d after an Action load", u.index());
        elsewhere();
        u.load((uint8_t)(u.bases + 2));            // the file's preset
        same("preset load");
        CHECK(u.get(kFileSlot) == 2 && u.get(kActionSlot) == kRest, "after a preset load File/Action read %d/%d",
              u.get(kFileSlot), u.get(kActionSlot));
        // The index is the file's: the drumlogue's preset menu reads it back.
        CHECK(u.index() == u.bases + 2, "preset index %d after a file preset", u.index());
    }

    // ── The burst guard ─────────────────────────────────────────────────────
    usleep(kQuiet);
    u.set(kActionSlot, kAsk);
    usleep(kTurnGap);
    u.set(0, 0); u.set(1, 0); u.set(kFileSlot, 0); u.set(kActionSlot, kSaved);   // a program load
    for (uint32_t id = 4; id < u.hdr->num_params; ++id) u.set((uint8_t)id, u.hdr->params[id].init);
    CHECK(!u.exists(0), "a program load's burst saved");
    CHECK(u.get(kActionSlot) == kRest, "a program load's Saved left Action at %d", u.get(kActionSlot));
    usleep(kTurnGap);
    u.set(kActionSlot, kLoadAsk);
    usleep(kTurnGap);
    u.set(0, 1); u.set(1, 0); u.set(kFileSlot, 2); u.set(kActionSlot, kLoaded);  // a program load
    for (uint32_t id = 4; id < u.hdr->num_params; ++id) u.set((uint8_t)id, u.hdr->params[id].init);
    {
        std::vector<int32_t> prog_knobs(u.hdr->num_params, 0);
        prog_knobs[0] = 1;
        for (uint32_t id = 4; id < u.hdr->num_params; ++id) if (u.saved_knob(id)) prog_knobs[id] = u.hdr->params[id].init;
        const std::vector<int32_t> got = u.knobs();
        bool kept = true;
        for (uint32_t id = 4; id < u.hdr->num_params; ++id) if (got[id] != prog_knobs[id]) kept = false;
        CHECK(kept && got[0] == 1, "a program load's burst loaded file 3");
        CHECK(u.get(kActionSlot) == kRest, "a program load's Loaded left Action at %d", u.get(kActionSlot));
    }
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
        u.load((uint8_t)(u.bases + 2));
        CHECK(u.knobs() == burst, "a file preset right after a burst loaded");
        CHECK(u.index() == u.bases + 2, "a skipped file load left the preset at %d", u.index());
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
    const unit_param_t& gain = u.hdr->params[7];
    write_text(u.path(7), head + family + ", \"extra\": [1, {\"a\": null}], \"program\": \"Nope\", \"knobs\": {\"Program\": 1, "
               "\"PITCH\": 3.7, \"Bogus\": 5, \"Gain\": 99999}}");
    u.start();                                     // the unit's load reads them again
    const char* why[] = {"jsn", "unt", "fmt", all ? "fam" : "prg"};
    for (int f = 3; f <= 6; ++f) {
        const std::string e = "Bad" + std::to_string(f + 1) + " " + why[f - 3];
        CHECK(e == u.str(kFileSlot, f), "File %d reads '%s', not '%s'", f + 1, u.str(kFileSlot, f), e.c_str());
        if (all) CHECK(e == u.pname((uint8_t)(u.bases + f)), "preset %d reads '%s', not '%s'", f + 1,
                       u.pname((uint8_t)(u.bases + f)), e.c_str());
    }
    usleep(kQuiet);
    const std::vector<int32_t> before = u.knobs();
    for (int f = 3; f <= 6; ++f) {
        u.fileload(f);
        CHECK(u.knobs() == before, "the refused file %d changed knobs", f + 1);
        const std::string e = std::string("Bad ") + why[f - 3];
        CHECK(u.action() == e, "Action reads '%s' on file %d, not '%s'", u.action().c_str(), f + 1, e.c_str());
        if (all) {
            u.load((uint8_t)(u.bases + f));
            CHECK(u.knobs() == before, "the refused file preset %d changed knobs", f + 1);
            CHECK(u.index() == u.bases + f, "the refused file %d left the preset at %d", f + 1, u.index());
            usleep(kQuiet);
        }
    }
    u.fileload(1);                                 // an empty file: nothing changes
    CHECK(u.knobs() == before, "the empty file 2 changed knobs");
    CHECK(u.action() == "Empty", "Action reads '%s' on the empty file 2", u.action().c_str());
    if (all) {
        u.load((uint8_t)(u.bases + 1));            // and as a preset, the menu steps on
        CHECK(u.knobs() == before, "the empty file preset 2 changed knobs");
        CHECK(u.index() == u.bases + 1, "the empty file 2 left the preset at %d", u.index());
        usleep(kQuiet);
    }
    u.fileload(7);
    if (all) {
        CHECK(u.index() == u.bases + 7, "file 8: preset index %d", u.index());
        CHECK(fam_p1 == u.str(0, 1), "file 8 did not load its family (Program 1 reads '%s')", u.str(0, 1));
    }
    CHECK(u.get(0) == 1, "file 8: Program %d, not 1", u.get(0));
    if (u.hdr->params[1].name[0]) CHECK(u.get(1) == 3, "file 8: Pitch %d, not 3", u.get(1));
    CHECK(u.get(7) == gain.max, "file 8: Gain %d, not its max %d", u.get(7), gain.max);
    const std::string n8 = label(7, u.str(0, 1));
    CHECK(n8 == u.str(kFileSlot, 7), "file 8 reads '%s', not '%s'", u.str(kFileSlot, 7), n8.c_str());
    // A file named in the panel's way survives a copy under another number.
    write_text(u.path(5), std::string(head + family + ", \"number\": 2, \"name\": \"Mine\", \"program\": \"") +
               u.str(0, 0) + "\"}");
    u.start();
    CHECK(std::string("6 Mine") == u.str(kFileSlot, 5), "file 6 reads '%s'", u.str(kFileSlot, 5));
    if (all) {
        CHECK(std::string("6 Mine") == u.pname((uint8_t)(u.bases + 5)), "preset 6 reads '%s'", u.pname((uint8_t)(u.bases + 5)));
        u.load((uint8_t)(u.bases + 5));
        u.load(0);                                 // the unit's own preset again
        CHECK(u.index() == 0, "a family preset after a file left the index at %d", u.index());
    }

    printf("%-10s %s\n", u.hdr->name, g_fail ? "FAILED" : "ok");
    return g_fail ? 1 : 0;
}
