#pragma once
// Brachetti common library — what an OFFSET KNOB (panel_knobs.h) shows once
// it is moved: its real value, then how far it was moved, with its sign.
//
// An offset knob's number on the panel is how far it was moved from the
// instrument's own value (or a file's), and its text was the real value
// alone.  After a file load, or a Program turn with knobs moved, the real
// value is the new instrument's own plus the moves still on the panel,
// clamped to the knob's range: it did not say that the knob was moved, nor
// by how much, and at a range end several clicks showed the same value
// (found on hardware).  So:
//
//   at offset 0     the real value alone, as before        "1200"  "36.0"
//   moved           the real value, then the move, signed,  "1400+200"
//                   in the value's own units                "36.1+0.1"
//                                                           "20%-5"
//
// The move is the panel's own offset, not the change it made: at a range
// end it keeps counting ("2000+30", "2000+40"), and turning it back to 0
// gives the instrument's own value again.  Value first: a move written
// before it needs a space ("+0.1 36.1"), and a one-click turn of a 0.1
// knob would no longer fit.  The move keeps the value's decimals ("+1.0",
// not "+1"), so a text never switches form as the knob turns, except where
// it stops fitting.
//
// The panel shows about kKnobTextFit characters of a text (Braquetti's
// PLAN.md, finding 2), so the first of these that fits is shown:
//   1. the value, then the move                    "1400+200"  "4 md+1"
//   2. the value without its unit (a "kHz" keeps   "800-800"   (800Hz)
//      its k where it fits), then the move         "1.9k+0.3"  (1.9kHz)
//                                                  "12.1+0.1"  (12.1kHz)
//   3. a name cut to the room left (at least       "Marimb+2"  (Marimba)
//      kKnobNameKeep characters), then the move
//   4. the move with the value's unit              "+15.0kHz"  "+10.0%"
//   5. the move alone, in brackets                 "(+12.5)"   "(-0.25)"
// The brackets keep a move from reading as a value ("-0.25" could be
// HitPos's own); 4 needs none, its units are never negative.
// A value that is only dashes ("---": the knob does nothing on this
// instrument) is followed by a space: "--- +25".
//
// The move's units.  A number knob's are the ones the drumlogue shows it in
// (format_number: 0.1 for MlltRes, 0.5 for Rel, 0.25 for HitPos, % for
// NzMix).  A strings knob's are its text's, where the texts around the real
// value read as evenly spaced numbers with one unit (Dkay: 10, MlltStif:
// 100, NzFltFrq: 100 Hz or 0.1 kHz, Depth: 0.1 in).  Elsewhere — names
// (Model, NzFltr, Density), uneven texts (Fill, Partls where the
// instrument's mode count stops it) — the move counts the knob's clicks.
//
// RingOver::getParameterStrValue uses it for every offset knob of a family
// unit, Brachetti for its offset slots (with the slot's own offset, which can
// reach past a narrower family knob's span).  offset_text_check.sh checks
// the cases above, and that no moved knob's text on any unit is longer than
// kKnobTextFit.
//
// Provides: TextNumber, read_text_number, format_delta, TextAtFn,
// offset_text, offset_knob_text.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include "unit.h"
#include "constants.h"
#include "knobs.h"
#include "knob_steps.h"

namespace brc {

// The buffer an offset knob's text is put together in: one per knob slot, as
// knob_text (whose buffer the engine's own text may be in, so it cannot be
// this one).  `static`: private to the unit (see name_at, knobs.h).
static inline char* offset_knob_text(uint8_t slot) {
    static char text[kMaxKnobs][kKnobTextSize];
    return text[(slot < kMaxKnobs) ? slot : 0];
}

// A knob text read as a number: [-]digits[.digits], then its unit.
struct TextNumber {
    bool        ok       = false;
    int32_t     scaled   = 0;    // the number × 10^decimals
    uint8_t     decimals = 0;
    const char* unit     = "";   // what follows the number ("kHz", " md", "%", "")
    size_t      length   = 0;    // the number's characters
};

inline TextNumber read_text_number(const char* t) {
    TextNumber n;
    if (!t) return n;
    const char* p = t;
    const bool negative = (*p == '-');
    if (negative) ++p;
    if (*p < '0' || *p > '9') return n;   // a name, "---", "-"
    constexpr int32_t kLimit = INT32_MAX / 10;
    int32_t v = 0;
    uint8_t decimals = 0;
    for (; *p >= '0' && *p <= '9'; ++p) {
        if (v >= kLimit) return n;
        v = v * 10 + (*p - '0');
    }
    if (p[0] == '.' && p[1] >= '0' && p[1] <= '9') {
        for (++p; *p >= '0' && *p <= '9'; ++p) {
            if (v >= kLimit) return n;
            v = v * 10 + (*p - '0');
            ++decimals;
        }
    }
    n.ok = true;
    n.scaled = negative ? -v : v;
    n.decimals = decimals;
    n.unit = p;
    n.length = (size_t)(p - t);
    return n;
}

// "+12.5", "-0.25", "+1.0", "+200": an amount (scaled × 10^decimals), always
// signed, with its decimals.
inline const char* format_delta(char* buf, size_t size, int32_t scaled, uint8_t decimals) {
    const char sign = (scaled < 0) ? '-' : '+';
    const uint32_t mag = (scaled < 0) ? (uint32_t)(-(int64_t)scaled) : (uint32_t)scaled;
    uint32_t pow10 = 1;
    for (uint8_t i = 0; i < decimals; ++i) pow10 *= 10;
    if (decimals == 0) snprintf(buf, size, "%c%u", sign, (unsigned)mag);
    else snprintf(buf, size, "%c%u.%0*u", sign, (unsigned)(mag / pow10), (int)decimals, (unsigned)(mag % pow10));
    return buf;
}

// The real value h's own text, for the composer below: a plain function and
// its context, so that every engine of a unit (Brachetti has twelve) shares
// one copy of the composer.
using TextAtFn = const char* (*)(void* ctx, int32_t h);

// Out of line: cold (once per knob text drawn), and one copy per unit.
#define BRC_TEXT_CODE __attribute__((noinline))

namespace offset_text_detail {

inline void copy(char* dst, const char* src) {
    snprintf(dst, kKnobTextSize, "%s", src ? src : "");
}

// A number knob's step in the units the drumlogue shows it in
// (format_number): `frac` decimals, a fixed-mode step 1/2^frac = 5^frac/10^frac.
inline void number_step(const unit_param_t& r, int32_t& step, uint8_t& decimals) {
    step = 1;
    decimals = r.frac;
    if (r.frac_mode == k_unit_param_frac_mode_fixed)
        for (uint8_t i = 0; i < r.frac; ++i) step *= 5;
}

// A strings knob's step in its text's units: the texts at three neighbouring
// values, one of them `v`, read as evenly spaced numbers with the unit of
// v's own text (tried centred on v, then above, then below it, so a value
// next to a change of unit, 900Hz | 1.0kHz, finds its own side).
inline bool text_step(const unit_param_t& r, int32_t v, const TextNumber& at_v, TextAtFn text_at,
                      void* ctx, int32_t& step, uint8_t& decimals) {
    constexpr int32_t kTexts = 3;   // two steps: evenly spaced
    if (!at_v.ok || r.max - r.min < kTexts - 1) return false;
    const int32_t firsts[] = {v - 1, v, v - (kTexts - 1)};   // where the three values start
    for (int32_t first : firsts) {
        if (first < r.min || first + kTexts - 1 > r.max) continue;
        char t[kTexts][kKnobTextSize];
        TextNumber n[kTexts];
        bool ok = true;
        for (int32_t k = 0; k < kTexts && ok; ++k) {
            copy(t[k], text_at(ctx, first + k));
            n[k] = read_text_number(t[k]);
            ok = n[k].ok && n[k].decimals == at_v.decimals && strcmp(n[k].unit, at_v.unit) == 0;
        }
        if (!ok) continue;
        const int32_t a = n[1].scaled - n[0].scaled, b = n[2].scaled - n[1].scaled;
        if (a == 0 || a != b) continue;
        step = a;
        decimals = at_v.decimals;
        return true;
    }
    return false;
}

// "---", "-": the text a knob shows where it does nothing.
inline bool only_dashes(const char* t) {
    if (!*t) return false;
    for (; *t; ++t) if (*t != '-') return false;
    return true;
}

// out = a + b + c when it fits kKnobTextFit (and the buffer).
inline bool fit(char* out, size_t size, const char* a, const char* b, const char* c) {
    const size_t n = strlen(a) + strlen(b) + strlen(c);
    if (n > kKnobTextFit || n + 1 > size) return false;
    snprintf(out, size, "%s%s%s", a, b, c);
    return true;
}

}  // namespace offset_text_detail

// An offset knob's text, in `out`: its real row `r`, the panel's offset `off`
// (its own units, unclamped), the real value `v` (r's units, clamped), and
// text_at(ctx, h), the real value h's own text (the engine's for a strings
// knob, format_number's for a number knob).
BRC_TEXT_CODE inline const char* offset_text(char* out, size_t size, const unit_param_t& r, int32_t off,
                                             int32_t v, TextAtFn text_at, void* ctx) {
    namespace d = offset_text_detail;
    char value[kKnobTextSize];
    d::copy(value, text_at(ctx, v));
    if (off == 0) { snprintf(out, size, "%s", value); return out; }
    const TextNumber num = read_text_number(value);

    int32_t step = 1;
    uint8_t decimals = 0;
    if (r.type != k_unit_param_type_strings) d::number_step(r, step, decimals);
    else if (!d::text_step(r, v, num, text_at, ctx, step, decimals)) { step = 1; decimals = 0; }   // clicks
    char delta[kKnobTextSize];
    format_delta(delta, sizeof(delta), off * step, decimals);

    if (num.ok) {
        if (d::fit(out, size, value, delta, "")) return out;
        if (num.unit[0]) {
            char bare[kKnobTextSize];
            snprintf(bare, sizeof(bare), "%.*s%s", (int)num.length, value, (num.unit[0] == 'k') ? "k" : "");
            if (d::fit(out, size, bare, delta, "")) return out;
            if (num.unit[0] == 'k') {   // the k goes too: "12.1+0.1"
                snprintf(bare, sizeof(bare), "%.*s", (int)num.length, value);
                if (d::fit(out, size, bare, delta, "")) return out;
            }
            if (d::fit(out, size, delta, num.unit, "")) return out;
        }
    } else if (value[0]) {
        if (d::only_dashes(value)) { if (d::fit(out, size, value, " ", delta)) return out; }
        else {
            if (d::fit(out, size, value, delta, "")) return out;
            const size_t room = (kKnobTextFit > strlen(delta)) ? kKnobTextFit - strlen(delta) : 0;
            if (room >= kKnobNameKeep) {
                char cut[kKnobTextSize];
                snprintf(cut, sizeof(cut), "%.*s", (int)room, value);
                if (d::fit(out, size, cut, delta, "")) return out;
            }
        }
    }
    if (d::fit(out, size, "(", delta, ")")) return out;
    snprintf(out, size, "%s", delta);   // (never: a move takes at most 6 characters)
    return out;
}


// The same, with text_at any callable taking h (the check tools' lambdas).
template <class TextAt>
inline const char* offset_text(char* out, size_t size, const unit_param_t& r, int32_t off, int32_t v,
                               TextAt&& text_at) {
    using F = typename std::remove_reference<TextAt>::type;
    return offset_text(out, size, r, off, v,
                       [](void* c, int32_t h) -> const char* { return (*static_cast<F*>(c))(h); },
                       const_cast<void*>(static_cast<const void*>(&text_at)));
}

}  // namespace brc
