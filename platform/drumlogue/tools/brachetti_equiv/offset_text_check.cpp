// offset_text_check — what an offset knob shows (brachetti_common/
// offset_text.h): its move in clicks, "0" at the instrument's own value, in
// brackets past the knob's end, after a "---" where the knob does nothing,
// within the panel's kKnobTextFit characters.
//
//   offset_text_check                    the cases in offset_text.h (exact
//                                        texts)
//   offset_text_check <unit.so> ...      every unit as it ships: every offset
//                                        knob (Brachetti: every offset slot of
//                                        every family) at every instrument and
//                                        every offset
//
// On the units: every text is the offset itself ("0", "+3", "-12"), in
// brackets, or after the knob's "---" (or "-"); at most kKnobTextFit characters;
// brackets, once they start on either side of the middle, go on to the
// panel's end (past the knob's end the value stops for good).  Where the
// brackets start, against the absolute panel's ends, is offset_knobs_check.sh's
// and brachetti_check.sh's.
//
// offset_text_check.sh builds and runs both.
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "unit.h"
#include "../../brachetti_common/panel_knobs.h"
#include "../../brachetti_common/offset_text.h"

static int g_fail = 0;
static void fail(const std::string& what) {
    if (g_fail < 60) fprintf(stderr, "FAIL %s\n", what.c_str());
    ++g_fail;
}

// ── The cases ───────────────────────────────────────────────────────────────
static void expect(int32_t off, bool past_end, const char* value, const char* want) {
    char out[brc::kKnobTextSize];
    const std::string got = brc::offset_text(out, sizeof(out), off, past_end, value);
    if (got != want)
        fail(std::string("offset ") + std::to_string(off) + (past_end ? " past the end" : "") + " of '" + value + "': '" + got +
             "', expected '" + want + "'");
}

static void cases() {
    expect(0, false, "36.0", "0");          // at the instrument's own value
    expect(0, false, "", "0");              // a number knob passes no text
    expect(1, false, "36.1", "+1");         // clicks, whatever the value's units
    expect(-12, false, "1280", "-12");
    expect(3, false, "ClsTube", "+3");      // a name too
    expect(7, true, "2000", "(+7)");        // past the knob's end: the value stopped
    expect(-200, true, "0", "(-200)");
    expect(1000, true, "8 md", "(+1000)");  // Brachetti's widest slot, past a narrow knob
    expect(-1000, true, "8 md", "(-1000)");
    expect(0, false, "---", "---");         // the knob does nothing here
    expect(3, false, "---", "--- +3");
    expect(-25, false, "---", "--- -25");
    expect(250, false, "---", "---+250");   // "--- +250": too long
    expect(1000, false, "---", "+1000");    // "---+1000": too long
    expect(2, false, "-", "- +2");
}

// ── Every unit as it ships ──────────────────────────────────────────────────
typedef int8_t (*init_fn)(const unit_runtime_desc_t*);
typedef void (*set_fn)(uint8_t, int32_t);
typedef int32_t (*get_fn)(uint8_t);
typedef const char* (*str_fn)(uint8_t, int32_t);
typedef void (*u8_fn)(uint8_t);
static uint8_t no_banks() { return 0; }
static uint8_t no_samples(uint8_t) { return 0; }
static const sample_wrapper_t* no_sample(uint8_t, uint8_t) { return nullptr; }

static int sweep(const char* path) {
    void* h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!h) { fprintf(stderr, "%s\n", dlerror()); return 2; }
    auto hdr = (const unit_header_t*)dlsym(h, "unit_header");
    auto real = (const unit_header_t*)dlsym(h, "brc_real_header");
    auto init = (init_fn)dlsym(h, "unit_init");
    auto set = (set_fn)dlsym(h, "unit_set_param_value");
    auto get = (get_fn)dlsym(h, "unit_get_param_value");
    auto str = (str_fn)dlsym(h, "unit_get_param_str_value");
    auto load = (u8_fn)dlsym(h, "unit_load_preset");
    unit_runtime_desc_t d = {};
    d.target = hdr->target; d.api = hdr->api; d.samplerate = 48000; d.frames_per_buffer = 64; d.output_channels = 2;
    d.get_num_sample_banks = no_banks; d.get_num_samples_for_bank = no_samples; d.get_sample = no_sample;
    if (init(&d) != k_unit_err_none) { fprintf(stderr, "%s: init failed\n", path); return 2; }
    const std::string who = hdr->name;
    const bool brachetti = !real;   // its offset slots: strings, 0 .. 2·S, the middle at S
    const int families = brachetti ? (int)hdr->num_presets : 1;
    long moved = 0, longest = 0, past = 0;
    const int failed_before = g_fail;
    for (int fam = 0; fam < families; ++fam) {
        if (brachetti) load((uint8_t)fam);
        for (int i = 1; i < 24; ++i) {
            const unit_param_t& p = hdr->params[i];
            if (!p.name[0] || p.type != k_unit_param_type_strings || p.min != 0 || p.max % 2) continue;
            if (!brachetti && !(real->params[i].reserved & BRC_KNOB_OFFSET)) continue;
            const int32_t s = p.max / 2;
            if (brachetti && (i == 10 || p.init != s)) continue;   // not an offset slot (slot 10: brachetti_check)
            for (int prog = 0; prog <= hdr->params[0].max; ++prog) {
                set(0, prog);
                if (get(0) != prog) break;
                set((uint8_t)i, s);
                const std::string at0 = str((uint8_t)i, s) ? str((uint8_t)i, s) : "";
                const bool dashes = !at0.empty() && at0.find_first_not_of('-') == std::string::npos;   // does nothing here
                if (brachetti && dashes) continue;   // no knob of this family's there (or it does nothing)
                if (at0 != "0" && !dashes) fail(who + " program " + std::to_string(prog) + " " + p.name + " at its middle: '" + at0 + "'");
                bool bracketed[2] = {false, false};   // below, above the middle: brackets started
                for (int32_t a = 1; a <= s; ++a)
                    for (int side = 0; side < 2; ++side) {
                        const int32_t k = side ? a : -a;
                        const char* t = str((uint8_t)i, s + k);
                        const std::string txt = t ? t : "(null)";
                        const std::string ctx = who + (brachetti ? std::string("/") + std::to_string(fam) : "") + " program " +
                                                std::to_string(prog) + " " + p.name + " offset " + std::to_string(k) + " '" + txt + "'";
                        char amount[16];
                        snprintf(amount, sizeof(amount), "%c%ld", k > 0 ? '+' : '-', (long)(k > 0 ? k : -k));
                        const std::string am = amount;
                        ++moved;
                        if ((long)txt.size() > longest) longest = (long)txt.size();
                        if (txt.size() > brc::kKnobTextFit) fail(ctx + ": longer than " + std::to_string(brc::kKnobTextFit));
                        if (dashes) {
                            if (txt != at0 + " " + am && txt != at0 + am && txt != am) fail(ctx + ": not the knob's dashes and its move");
                            continue;
                        }
                        const bool br = (txt == "(" + am + ")");
                        if (!br && txt != am) fail(ctx + ": not its move");
                        if (bracketed[side] && !br) fail(ctx + ": out of brackets past a bracketed offset");
                        if (br) { bracketed[side] = true; ++past; }
                    }
                set((uint8_t)i, s);
            }
        }
        set(0, 0);
    }
    printf("%-12s %s: %ld moved texts, longest %ld, %ld past the knob's end (in brackets)\n", who.c_str(), (g_fail != failed_before) ? "FAILED" : "ok",
           moved, longest, past);
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 1) {
        cases();
        printf("offset_text cases: %s\n", g_fail ? "FAILED" : "ok");
        return g_fail ? 1 : 0;
    }
    int rc = 0;
    for (int a = 1; a < argc; ++a) {
        const int before = g_fail;
        if (sweep(argv[a]) == 2) rc = 2;
        if (g_fail != before && rc == 0) rc = 1;
    }
    return rc;
}
