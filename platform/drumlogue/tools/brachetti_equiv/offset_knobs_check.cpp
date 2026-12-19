// offset_knobs_check — the offset knobs (brachetti_common/panel_knobs.h,
// ring_over.h) on a family unit: does the panel as it ships (offsets) play
// exactly what the absolute panel would, and show the moves?
//
//   offset_knobs_check <offset.so> <values.so> <absolute.so> [<base.so>]
//
// offset.so is the unit as it ships (without the player's files); values.so
// the same with -DBRC_SHOW_REAL_VALUES (an offset knob shows its real value's
// own text, not its move: the real values, compared by their texts);
// absolute.so the same source built with -DBRC_ABSOLUTE_KNOBS, every knob
// its own row; base.so, if given, an absolute build from before the offset
// knobs (another checkout), which absolute.so must match bit for bit.  For
// every instrument p:
//   * after Program = p every offset knob reads back its middle and shows
//     its move, "0" (or "---"); values.so shows the absolute panel's text,
//     and every other knob shows it on both;
//   * struck, all render the same samples, bit for bit;
//   * every offset knob at every offset k reads back middle + k and shows
//     offset_text.h's text for k (in brackets where the absolute knob stops
//     at its end before it); values.so shows the absolute knob's text at
//     the instrument's value + k, clamped; at the ends and one random k
//     both are struck again and must render the same;
//   * an offset carried across a Program change (both after a quiet change
//     and a ring-over while the old instrument rings) plays as the absolute
//     knob set to the new instrument's value + k, and shows as it would.
// And the set: an offset knob is exactly a knob a Program change sets (its
// value afterwards does not depend on what it was), on the absolute build.
//
// offset_knobs_check.sh builds and runs it on the twelve family units.
// Host build without -ffast-math: any difference is real.
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "unit.h"
#include "../../brachetti_common/panel_knobs.h"
#include "../../brachetti_common/knobs.h"   // format_number: a number knob as the drumlogue shows it
#include "../../brachetti_common/offset_text.h"   // a moved offset knob's text

typedef int8_t (*init_fn)(const unit_runtime_desc_t*);
typedef void (*render_fn)(const float*, float*, uint32_t);
typedef void (*set_fn)(uint8_t, int32_t);
typedef int32_t (*get_fn)(uint8_t);
typedef const char* (*str_fn)(uint8_t, int32_t);
typedef void (*u8_fn)(uint8_t);
typedef void (*u8u8_fn)(uint8_t, uint8_t);
typedef void (*void_fn)();

static uint8_t no_banks() { return 0; }
static uint8_t no_samples(uint8_t) { return 0; }
static const sample_wrapper_t* no_sample(uint8_t, uint8_t) { return nullptr; }

static int g_fail = 0;
static long g_renders = 0, g_texts = 0;
static std::string g_unit;
static void fail(const std::string& what) {
    if (g_fail < 40) fprintf(stderr, "FAIL %s: %s\n", g_unit.c_str(), what.c_str());
    ++g_fail;
}

struct Unit {
    const unit_header_t* hdr = nullptr;
    const unit_header_t* real = nullptr;
    init_fn init; render_fn render; set_fn set; get_fn get; str_fn str;
    u8_fn gate_on, note_off; u8u8_fn note_on; void_fn gate_off, all_off, reset;
    bool open(const char* path) {
        void* h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!h) { fprintf(stderr, "dlopen %s: %s\n", path, dlerror()); return false; }
        hdr = (const unit_header_t*)dlsym(h, "unit_header");
        real = (const unit_header_t*)dlsym(h, "brc_real_header");
        init = (init_fn)dlsym(h, "unit_init");
        render = (render_fn)dlsym(h, "unit_render");
        set = (set_fn)dlsym(h, "unit_set_param_value");
        get = (get_fn)dlsym(h, "unit_get_param_value");
        str = (str_fn)dlsym(h, "unit_get_param_str_value");
        gate_on = (u8_fn)dlsym(h, "unit_gate_on");
        gate_off = (void_fn)dlsym(h, "unit_gate_off");
        note_on = (u8u8_fn)dlsym(h, "unit_note_on");
        note_off = (u8_fn)dlsym(h, "unit_note_off");
        all_off = (void_fn)dlsym(h, "unit_all_note_off");
        reset = (void_fn)dlsym(h, "unit_reset");
        unit_runtime_desc_t d = {};
        d.target = hdr->target;
        d.api = hdr->api;
        d.samplerate = 48000;
        d.frames_per_buffer = 64;
        d.output_channels = 2;
        d.get_num_sample_banks = no_banks;
        d.get_num_samples_for_bank = no_samples;
        d.get_sample = no_sample;
        if (init(&d) != k_unit_err_none) { fprintf(stderr, "unit_init failed: %s\n", path); return false; }
        return true;
    }
    bool offset(int i) const { return real && (real->params[i].reserved & BRC_KNOB_OFFSET); }
    int32_t span(int i) const { return real->params[i].max - real->params[i].min; }
    bool named(int i) const { return hdr->params[i].name[0] != '\0'; }
    std::string text(int i, int32_t v) const { const char* t = str((uint8_t)i, v); return t ? t : "(null)"; }
    // What the panel shows: a strings knob's text is the unit's, a number
    // knob the drumlogue formats itself (an offset knob is always strings).
    std::string shown(int i, int32_t v) const {
        const unit_param_t& p = hdr->params[i];
        if (p.type == k_unit_param_type_strings) return text(i, v);
        char buf[brc::kKnobTextSize];
        return brc::format_number(buf, sizeof(buf), p, v);
    }
    std::vector<float> run(int frames) {
        std::vector<float> out((size_t)frames * 2);
        for (int done = 0; done < frames; done += 64) {
            const int n = (frames - done < 64) ? frames - done : 64;
            render(nullptr, &out[(size_t)done * 2], (uint32_t)n);
        }
        return out;
    }
    std::vector<float> strike(uint8_t vel) {
        gate_on(vel);
        std::vector<float> a = run(2400);
        gate_off();
        std::vector<float> b = run(4800);
        a.insert(a.end(), b.begin(), b.end());
        return a;
    }
};

static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : (v > hi ? hi : v); }

// What offset knob i shows at offset k on an instrument whose own value is
// `base` (its real row r): offset_text.h's text for k, past the knob's end
// where base + k is, with the absolute build's text of the real value (its
// "---").
static std::string composed(const Unit& abs, int i, const unit_param_t& r, int32_t k, int32_t base) {
    char out[brc::kKnobTextSize];
    const std::string value = abs.shown(i, clampi(base + k, r.min, r.max));
    return brc::offset_text(out, sizeof(out), k, base + k < r.min || base + k > r.max, value.c_str());
}

// The units in step: the same call on each.
struct Units {
    std::vector<Unit*> u;   // [0] offset, [1] absolute, [2] base (optional)
    Unit* val = nullptr;    // the values build: set as offset, never struck
    void reset() { for (Unit* x : u) x->reset(); val->reset(); }
    void program(int p) { for (Unit* x : u) x->set(0, p); val->set(0, p); }
    // Strike all, compare each with the absolute one, bit for bit.
    void compare(const std::string& ctx, uint8_t vel) {
        std::vector<std::vector<float>> out;
        for (Unit* x : u) out.push_back(x->strike(vel));
        ++g_renders;
        if (memcmp(out[0].data(), out[1].data(), out[0].size() * sizeof(float)) != 0) fail(ctx + ": the offset panel renders differently");
        if (out.size() > 2 && memcmp(out[2].data(), out[1].data(), out[1].size() * sizeof(float)) != 0)
            fail(ctx + ": the absolute build renders differently from the base");
    }
};

// A second, independent instance of a unit: the same library under another
// file name (dlopen returns the loaded one for the same path).
static bool open_copy(Unit& u, const char* path, const char* tag) {
    const std::string copy = std::string(path) + tag;
    FILE* in = fopen(path, "rb");
    FILE* out = fopen(copy.c_str(), "wb");
    if (!in || !out) { fprintf(stderr, "cannot copy %s\n", path); return false; }
    char buf[65536];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), in)) > 0) fwrite(buf, 1, got, out);
    fclose(in); fclose(out);
    return u.open(copy.c_str());
}

int main(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: offset_knobs_check <offset.so> <values.so> <absolute.so> [<base.so>]\n"); return 2; }
    Unit off, val, abs, base, probe;
    if (!off.open(argv[1]) || !val.open(argv[2]) || !abs.open(argv[3]) || !open_copy(probe, argv[3], ".probe.so")) return 2;
    const bool with_base = argc > 4;
    if (with_base && !base.open(argv[4])) return 2;
    g_unit = off.hdr->name;
    Units all;
    all.u = {&off, &abs};
    all.val = &val;
    if (with_base) all.u.push_back(&base);
    if (!off.real) { fail("no brc_real_header"); return 1; }
    const int n = abs.hdr->params[0].max + 1;
    const int knobs = (int)abs.hdr->num_params;
    if (off.hdr->params[0].max + 1 != n) fail("Program's range differs");

    // The panel rows: an offset knob 0 .. 2·span around its middle; the
    // others as on the absolute panel.
    for (int i = 0; i < knobs; ++i) {
        const unit_param_t& p = off.hdr->params[i];
        const unit_param_t& a = abs.hdr->params[i];
        if (strcmp(p.name, a.name) != 0) fail(std::string("knob ") + std::to_string(i) + " is named differently");
        if (off.offset(i)) {
            const unit_param_t& r = off.real->params[i];
            if (r.min != a.min || r.max != a.max || r.type != a.type || r.frac != a.frac || r.frac_mode != a.frac_mode)
                fail(std::string(p.name) + ": the real row is not the absolute one");
            if (p.min != 0 || p.max != 2 * off.span(i) || p.center != off.span(i) || p.init != off.span(i) || p.type != k_unit_param_type_strings)
                fail(std::string(p.name) + ": not an offset row 0 .. 2*span");
        } else if (memcmp(&p, &a, sizeof(p)) != 0) {
            fail(std::string(p.name) + ": a plain knob's row differs from the absolute one");
        }
    }
    if (with_base)
        for (int i = 0; i < knobs; ++i)
            if (memcmp(&abs.hdr->params[i], &base.hdr->params[i], sizeof(unit_param_t)) != 0)
                fail(std::string(abs.hdr->params[i].name) + ": the absolute row differs from the base");

    // The set: a knob a Program change sets <=> an offset knob (on an
    // instance of its own, so the others keep the same history).
    for (int i = 1; i < knobs; ++i) {
        if (!abs.named(i)) { if (off.offset(i)) fail("a blank offset knob"); continue; }
        const unit_param_t& a = abs.hdr->params[i];
        const int32_t v1 = a.min, v2 = a.max;
        int set_by = 0, left_by = 0;
        for (int q = 0; q < n; ++q) {
            probe.set(0, (q + 1) % n);
            probe.set((uint8_t)i, v1); probe.set(0, q); const int32_t r1 = probe.get((uint8_t)i);
            probe.set(0, (q + 1) % n);
            probe.set((uint8_t)i, v2); probe.set(0, q); const int32_t r2 = probe.get((uint8_t)i);
            if (n > 1 && r1 == r2) ++set_by;
            else if (r1 == v1 && r2 == v2) ++left_by;
            else fail(std::string(a.name) + ": Program " + std::to_string(q) + " half sets it");
        }
        const bool program_sets = set_by > 0 && left_by == 0;
        if (set_by > 0 && left_by > 0) fail(std::string(a.name) + ": some instruments set it, others leave it");
        if (program_sets != off.offset(i))
            fail(std::string(a.name) + (program_sets ? ": a Program change sets it, but it is not an offset knob"
                                                     : ": an offset knob that a Program change leaves"));
    }

    unsigned seed = 1;
    auto rnd = [&](int32_t lo, int32_t hi) { seed = seed * 1103515245u + 12345u; return lo + (int32_t)((seed >> 8) % (uint32_t)(hi - lo + 1)); };
    for (int p = 0; p < n; ++p) {
        all.reset();
        all.program(p);
        const std::string inst = off.text(0, p);
        // Read back and shown as the absolute panel.
        for (int i = 1; i < knobs; ++i) {
            if (!off.named(i)) continue;
            const int32_t ov = off.get((uint8_t)i), av = abs.get((uint8_t)i);
            if (off.offset(i) ? ov != off.span(i) : ov != av)
                fail(inst + " " + off.hdr->params[i].name + " reads " + std::to_string(ov));
            const std::string want = off.offset(i) ? composed(abs, i, off.real->params[i], 0, av) : abs.shown(i, av);
            if (off.shown(i, ov) != want)
                fail(inst + " " + off.hdr->params[i].name + " shows '" + off.shown(i, ov) + "', not '" + want + "'");
            if (val.shown(i, ov) != abs.shown(i, av))
                fail(inst + " " + off.hdr->params[i].name + ": the values build shows '" + val.shown(i, ov) + "', absolute '" + abs.shown(i, av) + "'");
            if (with_base && (base.get((uint8_t)i) != av || base.shown(i, av) != abs.shown(i, av)))
                fail(inst + " " + abs.hdr->params[i].name + ": the absolute build reads or shows differently from the base");
        }
        all.compare(inst, 127);
        all.compare(inst, 60);
        // Every offset knob at every offset.
        for (int i = 1; i < knobs; ++i) {
            if (!off.offset(i)) continue;
            const unit_param_t& r = off.real->params[i];
            const int32_t s = off.span(i), at = abs.get((uint8_t)i);
            for (int32_t k = -s; k <= s; ++k) {
                off.set((uint8_t)i, s + k);
                val.set((uint8_t)i, s + k);
                abs.set((uint8_t)i, clampi(at + k, r.min, r.max));
                ++g_texts;
                if (off.get((uint8_t)i) != s + k) fail(inst + " " + r.name + " at offset " + std::to_string(k) + " reads " + std::to_string(off.get((uint8_t)i)));
                const std::string ot = off.shown(i, s + k), want = composed(abs, i, r, k, at);
                if (ot != want) fail(inst + " " + r.name + " offset " + std::to_string(k) + " shows '" + ot + "', expected '" + want + "'");
                if (val.shown(i, s + k) != abs.shown(i, abs.get((uint8_t)i)))
                    fail(inst + " " + r.name + " offset " + std::to_string(k) + ": the values build shows '" + val.shown(i, s + k) +
                         "', absolute '" + abs.shown(i, abs.get((uint8_t)i)) + "'");
                if (ot.size() > brc::kKnobTextFit) fail(inst + " " + r.name + " offset " + std::to_string(k) + ": '" + ot + "' is too long");
            }
            const int32_t ks[3] = {-s, s, rnd(-s, s)};
            for (int32_t k : ks) {
                for (Unit* x : all.u) x->set((uint8_t)i, x == &off ? s + k : clampi(at + k, r.min, r.max));
                all.compare(inst + " " + r.name + " offset " + std::to_string(k), 110);
            }
            // Back: offset 0, and the instrument again (the absolute panel
            // cannot set a stepped knob back onto a base off its steps).
            off.set((uint8_t)i, s);
            val.set((uint8_t)i, s);
            all.program(p);
        }
        // An offset carried across a Program change, quiet and ringing.
        if (n > 1) {
            for (int ring = 0; ring < 2; ++ring) {
                const int q = (p + 1 + rnd(0, n - 2)) % n;
                int i = -1;
                for (int tries = 0; tries < 64 && i < 0; ++tries) { const int c = rnd(1, knobs - 1); if (off.offset(c)) i = c; }
                if (i < 0) break;
                const unit_param_t& r = off.real->params[i];
                const int32_t s = off.span(i), k = rnd(-s, s);
                all.reset();
                all.program(p);
                off.set((uint8_t)i, s + k);
                val.set((uint8_t)i, s + k);
                for (Unit* x : all.u) if (x != &off) x->set((uint8_t)i, clampi(x->get((uint8_t)i) + k, r.min, r.max));
                std::vector<std::vector<float>> out(all.u.size());
                if (ring) for (size_t x = 0; x < all.u.size(); ++x) { all.u[x]->gate_on(127); out[x] = all.u[x]->run(1200); }
                all.program(q);
                const int32_t base_q = abs.get((uint8_t)i);   // the new instrument's own value
                for (Unit* x : all.u) if (x != &off) x->set((uint8_t)i, clampi(x->get((uint8_t)i) + k, r.min, r.max));
                if (ring) for (size_t x = 0; x < all.u.size(); ++x) { all.u[x]->gate_off(); std::vector<float> t = all.u[x]->run(1200); out[x].insert(out[x].end(), t.begin(), t.end()); }
                for (size_t x = 0; x < all.u.size(); ++x) {
                    std::vector<float> t = all.u[x]->strike(100);
                    out[x].insert(out[x].end(), t.begin(), t.end());
                }
                ++g_renders;
                const std::string ctx = inst + " -> " + off.text(0, q) + " with " + r.name + " offset " + std::to_string(k) + (ring ? " (ringing)" : "");
                if (off.shown(i, off.get((uint8_t)i)) != composed(abs, i, r, k, base_q)) fail(ctx + ": shows differently");
                if (val.shown(i, val.get((uint8_t)i)) != abs.shown(i, abs.get((uint8_t)i))) fail(ctx + ": the values build shows differently");
                if (memcmp(out[0].data(), out[1].data(), out[0].size() * sizeof(float)) != 0) fail(ctx + ": renders differently");
                if (with_base && memcmp(out[2].data(), out[1].data(), out[1].size() * sizeof(float)) != 0) fail(ctx + ": the base renders differently");
                off.set((uint8_t)i, s);   // (the absolute ones: the next Program sets it)
                val.set((uint8_t)i, s);
            }
        }
    }
    printf("%-12s %s: %d instruments, %ld renders, %ld offset positions%s\n", off.hdr->name, g_fail ? "FAILED" : "IDENTICAL",
           n, g_renders, g_texts, with_base ? ", the base too" : "");
    return g_fail ? 1 : 0;
}
