// offset_text_check — what a moved offset knob shows (brachetti_common/
// offset_text.h): the real value, then the move, signed, fitted to the
// panel's kKnobTextFit characters.
//
//   offset_text_check                    the cases in offset_text.h, on
//                                        knobs built here (exact texts)
//   offset_text_check <unit.so> ...      every unit as it ships: every offset
//                                        knob (Brachetti: every offset slot of
//                                        every family) at every instrument and
//                                        every offset
//
// On the units: at offset 0 the text is the value alone; moved, it is at most
// kKnobTextFit characters and changes with every click (the move counts on
// at a range end).  How often each form shows is printed per unit, over every
// offset and within kNear clicks of the instrument's value: how often a moved
// knob keeps its value in view.  That each text is exactly offset_text's is
// offset_knobs_check.sh's and brachetti_check.sh's (against the absolute
// panel's texts).
//
// offset_text_check.sh builds and runs both.
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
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

// ── The cases, on knobs built here ──────────────────────────────────────────
static unit_param_t row(int16_t mn, int16_t mx, uint8_t type, uint8_t frac, uint8_t mode) {
    unit_param_t p = {};
    p.min = mn; p.max = mx; p.type = type; p.frac = frac; p.frac_mode = mode;
    return p;
}

static std::string expect_at(const char* what, const unit_param_t& r, int32_t base, int32_t off,
                             const std::vector<std::string>& texts, const char* want) {
    char out[brc::kKnobTextSize];
    char num[brc::kKnobTextSize];
    const int32_t v = brc::knob::clamp_int(base + off, r.min, r.max);
    auto at = [&](int32_t h) -> const char* {
        if (r.type == k_unit_param_type_strings) return texts[(size_t)(h - r.min)].c_str();
        return brc::format_number(num, sizeof(num), r, h);
    };
    const std::string got = brc::offset_text(out, sizeof(out), r, off, v, at);
    if (got != want) fail(std::string(what) + " offset " + std::to_string(off) + ": '" + got + "', expected '" + want + "'");
    return got;
}

static void cases() {
    const std::vector<std::string> none;
    // read_text_number, format_delta
    {
        const brc::TextNumber a = brc::read_text_number("-24.50");
        if (!a.ok || a.scaled != -2450 || a.decimals != 2 || a.unit[0]) fail("read -24.50");
        const brc::TextNumber b = brc::read_text_number("1.6kHz");
        if (!b.ok || b.scaled != 16 || b.decimals != 1 || std::string(b.unit) != "kHz" || b.length != 3) fail("read 1.6kHz");
        const brc::TextNumber c = brc::read_text_number("3 md");
        if (!c.ok || c.scaled != 3 || std::string(c.unit) != " md") fail("read 3 md");
        if (brc::read_text_number("Rs40%").ok || brc::read_text_number("---").ok || brc::read_text_number("-").ok ||
            brc::read_text_number("").ok || brc::read_text_number("LP").ok) fail("read: a name read as a number");
        char d[16];
        if (std::string(brc::format_delta(d, sizeof d, 5, 0)) != "+5") fail("delta +5");
        if (std::string(brc::format_delta(d, sizeof d, -25, 2)) != "-0.25") fail("delta -0.25");
        if (std::string(brc::format_delta(d, sizeof d, 10, 1)) != "+1.0") fail("delta +1.0");
        if (std::string(brc::format_delta(d, sizeof d, -19900, 0)) != "-19900") fail("delta -19900");
    }
    // A 0.1 knob (MlltRes, Thump: 0..1000, one decimal).
    const unit_param_t res = row(0, 1000, k_unit_param_type_none, 1, k_unit_param_frac_mode_decimal);
    expect_at("MlltRes", res, 360, 0, none, "36.0");
    expect_at("MlltRes", res, 360, 1, none, "36.1+0.1");
    expect_at("MlltRes", res, 360, -3, none, "35.7-0.3");
    expect_at("MlltRes", res, 360, 99, none, "45.9+9.9");
    expect_at("MlltRes", res, 360, 125, none, "(+12.5)");
    expect_at("MlltRes", res, 990, 20, none, "(+2.0)");            // 100.0+2.0: too long
    expect_at("MlltRes", res, 360, -1000, none, "(-100.0)");
    // Rel: 0..20 in steps of 0.5 (fixed, one bit).
    const unit_param_t rel = row(0, 20, k_unit_param_type_none, 1, k_unit_param_frac_mode_fixed);
    expect_at("Rel", rel, 18, 1, none, "9.5+0.5");
    expect_at("Rel", rel, 18, 6, none, "10.0+3.0");               // at its end, the move counts on
    expect_at("Rel", rel, 18, 7, none, "10.0+3.5");
    // HitPos: -98..98 in steps of 0.25 (fixed, two bits): never both.
    const unit_param_t hit = row(-98, 98, k_unit_param_type_none, 2, k_unit_param_frac_mode_fixed);
    expect_at("HitPos", hit, 36, 0, none, "9.00");
    expect_at("HitPos", hit, 36, 1, none, "(+0.25)");
    expect_at("HitPos", hit, 36, -10, none, "(-2.50)");
    expect_at("HitPos", hit, 0, -196, none, "(-49.00)");
    // Mterl: -10..30, one decimal; negative values.
    const unit_param_t mterl = row(-10, 30, k_unit_param_type_none, 1, k_unit_param_frac_mode_decimal);
    expect_at("Mterl", mterl, -7, -1, none, "-0.8-0.1");
    expect_at("Mterl", mterl, -7, 40, none, "3.0+4.0");
    // A percent knob (NzMix), and one with a decimal (NzRes).
    const unit_param_t mix = row(0, 100, k_unit_param_type_percent, 0, 0);
    expect_at("NzMix", mix, 15, 5, none, "20%+5");
    expect_at("NzMix", mix, 15, -100, none, "0%-100");
    const unit_param_t nzres = row(0, 1000, k_unit_param_type_percent, 1, k_unit_param_frac_mode_decimal);
    expect_at("NzRes", nzres, 420, 1, none, "42.1+0.1");          // 42.1%+0.1: too long, its % goes
    expect_at("NzRes", nzres, 420, 500, none, "+50.0%");           // 92.0+50.0 too: the move with its unit
    // Dkay: 0..200, text ×10.
    std::vector<std::string> dkay;
    for (int v = 0; v <= 200; ++v) dkay.push_back(std::to_string(v * 10));
    const unit_param_t sdk = row(0, 200, k_unit_param_type_strings, 0, 0);
    expect_at("Dkay", sdk, 120, 20, dkay, "1400+200");
    expect_at("Dkay", sdk, 200, 3, dkay, "2000+30");
    expect_at("Dkay", sdk, 120, -1, dkay, "1190-10");
    expect_at("Dkay", sdk, 100, 100, dkay, "(+1000)");             // 2000+1000: too long
    // NzFltFrq: 1..200, 100 Hz a step, Hz below 1 kHz.
    std::vector<std::string> nz;
    for (int v = 1; v <= 200; ++v) {
        char b[16];
        const int hz = v * 100;
        if (hz >= 1000) snprintf(b, sizeof b, "%d.%dkHz", hz / 1000, (hz % 1000) / 100);
        else            snprintf(b, sizeof b, "%dHz", hz);
        nz.push_back(b);
    }
    const unit_param_t snz = row(1, 200, k_unit_param_type_strings, 0, 0);
    expect_at("NzFltFrq", snz, 16, -8, nz, "800-800");              // 800Hz-800: too long, Hz goes
    expect_at("NzFltFrq", snz, 8, 8, nz, "1.6k+0.8");               // kHz keeps its k
    expect_at("NzFltFrq", snz, 16, -7, nz, "900-700");              // 900Hz: its step from below
    expect_at("NzFltFrq", snz, 8, 2, nz, "1.0k+0.2");               // 1.0kHz: from above
    expect_at("NzFltFrq", snz, 120, 1, nz, "12.1+0.1");             // 12.1k+0.1: too long, k goes
    expect_at("NzFltFrq", snz, 120, 50, nz, "17.0+5.0");
    expect_at("NzFltFrq", snz, 120, 150, nz, "+15.0kHz");           // 20.0+15.0: too long
    expect_at("NzFltFrq", snz, 1, -1, nz, "100-100");               // at its end
    // Names (Model), an uneven text (Fill), a knob that does nothing ("---").
    const std::vector<std::string> model = {"String", "Beam", "Square", "Membrn", "Plate", "Drumhd", "Marimba", "OpnTube", "ClsTube"};
    const unit_param_t smodel = row(0, 8, k_unit_param_type_strings, 0, 0);
    expect_at("Model", smodel, 6, 2, model, "ClsTub+2");
    expect_at("Model", smodel, 6, -2, model, "Plate-2");
    expect_at("Model", smodel, 2, 4, model, "Marimb+4");
    expect_at("Model", smodel, 8, -5, model, "Membrn-5");
    const std::vector<std::string> fill = {"38%", "62%", "100%", "100%", "100%"};
    const unit_param_t sfill = row(0, 4, k_unit_param_type_strings, 0, 0);
    expect_at("Fill", sfill, 4, 2, fill, "100%+2");                 // uneven: clicks
    expect_at("Fill", sfill, 1, -1, fill, "38%-1");
    const std::vector<std::string> partls = {"2 md", "2 md", "3 md", "4 md", "5 md"};
    expect_at("Partls", sfill, 2, 1, partls, "4 md+1");             // evenly spaced: modes
    expect_at("Partls", sfill, 2, -2, partls, "2 md-2");            // stopped by the mode count: clicks
    std::vector<std::string> dashes(251, "---");
    const unit_param_t sdepth = row(50, 300, k_unit_param_type_strings, 0, 0);
    expect_at("Depth", sdepth, 167, 25, dashes, "--- +25");
    std::vector<std::string> depth;
    for (int v = 50; v <= 300; ++v) { char b[16]; snprintf(b, sizeof b, "%d.%din", v / 10, v % 10); depth.push_back(b); }
    expect_at("Depth", sdepth, 167, 25, depth, "19.2+2.5");
    expect_at("Depth", sdepth, 50, 250, depth, "+25.0in");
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

// Which of offset_text.h's forms a moved text is: the move alone (in
// brackets), the move with a unit (its only sign is its first character), or
// a value and the move (a sign after the first character).
static const char* form(const std::string& t) {
    if (!t.empty() && t.front() == '(') return "move alone";
    if (t.find_first_of("+-", 1) == std::string::npos) return "move+unit";
    return "value+move";
}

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
    constexpr int32_t kNear = 10;   // a few clicks either way: the usual turn
    std::map<std::string, long> forms, near;
    long moved = 0, longest = 0, near_moved = 0;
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
                if (brachetti && at0 == "---") continue;   // no knob of this family's there
                std::string prev = at0;
                for (int32_t k = -s; k <= s; ++k) {
                    const char* t = str((uint8_t)i, s + k);
                    const std::string txt = t ? t : "(null)";
                    const std::string ctx = who + (brachetti ? std::string("/") + std::to_string(fam) : "") + " program " +
                                            std::to_string(prog) + " " + p.name + " offset " + std::to_string(k) + " '" + txt + "'";
                    if (k == 0) { if (txt != at0) fail(ctx + ": not the value alone"); prev = txt; continue; }
                    ++moved;
                    if ((long)txt.size() > longest) longest = (long)txt.size();
                    if (txt.size() > brc::kKnobTextFit) fail(ctx + ": longer than " + std::to_string(brc::kKnobTextFit));
                    if (k != -s && txt == prev) fail(ctx + ": the same text as one click before");
                    prev = txt;
                }
                for (int32_t k = -s; k <= s; ++k) {
                    if (k == 0) continue;
                    const char* f = form(str((uint8_t)i, s + k));
                    forms[f]++;
                    if (k >= -kNear && k <= kNear) { near[f]++; ++near_moved; }
                }
                set((uint8_t)i, s);
            }
        }
        set(0, 0);
    }
    printf("%-12s %s: %ld moved texts, longest %ld;", who.c_str(), g_fail ? "FAILED" : "ok", moved, longest);
    for (auto& kv : forms) printf("  %s %.0f%%", kv.first.c_str(), 100.0 * kv.second / (moved ? moved : 1));
    printf(";  within %d clicks:", kNear);
    for (auto& kv : near) printf("  %s %.0f%%", kv.first.c_str(), 100.0 * kv.second / (near_moved ? near_moved : 1));
    printf("\n");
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
