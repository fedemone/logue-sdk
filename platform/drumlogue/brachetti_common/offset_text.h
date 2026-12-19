#pragma once
// Brachetti common library — what an OFFSET KNOB (panel_knobs.h) shows: how
// far it was moved from the instrument's own value (or a file's), in clicks.
//
// An offset knob's number on the panel is how far it was moved from the
// instrument's own value, and that move is what the player turns and reads:
// the instrument's value itself is an abstract number to them (the user,
// after the hardware test of the value-and-move texts, "1400+200": those read
// as a sum still to be made, and their wide digits did not fit the panel).
// So the text is the move alone:
//
//   at the instrument's own value       "0"
//   moved                               "+3"  "-12"     (clicks, signed)
//   moved past the knob's end           "(+7)"          the value stopped at
//                                                       the end before it
//   the knob does nothing here ("---")  "---"  "--- +3"
//
// Clicks, not the value's units: one click is one step of the knob on every
// instrument and on Brachetti's slots alike, and the text stays short (the
// panel cuts a text by its width: "ClsTub+1" showed whole, "ClsTub+3" and
// "4300+100" did not).  The move is the panel's offset, not the change it
// made: past the knob's end it keeps counting, in brackets, so turning back
// to "0" always gives the instrument's own value.  Every knob at "0" is the
// instrument as it ships, or the file as it was saved.
//
// RingOver::getParameterStrValue uses it for every offset knob of a family
// unit, Brachetti for its offset slots (with the slot's own offset, which can
// reach past a narrower family knob's span: in brackets from there).
// offset_text_check.sh checks the cases above, and every moved knob's text
// on every unit.  -DBRC_SHOW_REAL_VALUES (the tools that compare values by
// their texts: user_files_check, offset_knobs_check's values build) shows
// the real value's own text instead.
//
// Provides: offset_text, offset_knob_text.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "constants.h"
#include "knobs.h"

namespace brc {

// The buffer an offset knob's text is put together in: one per knob slot, as
// knob_text (whose buffer the engine's own text may be in, so it cannot be
// this one).  `static`: private to the unit (see name_at, knobs.h).
static inline char* offset_knob_text(uint8_t slot) {
    static char text[kMaxKnobs][kKnobTextSize];
    return text[(slot < kMaxKnobs) ? slot : 0];
}

// Out of line: cold (once per knob text drawn), and one copy per unit.
#define BRC_TEXT_CODE __attribute__((noinline))

namespace offset_text_detail {

// "---", "-": the text a knob shows where it does nothing.
inline bool only_dashes(const char* t) {
    if (!t || !*t) return false;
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

// An offset knob's text, in `out`: the panel's offset `off` (clicks,
// unclamped), whether the real value stopped at the knob's end before it
// (`past_end`), and `value`, the real value's own text, of which only a "---"
// shows (a number knob, never "---", may pass "").
BRC_TEXT_CODE inline const char* offset_text(char* out, size_t size, int32_t off, bool past_end, const char* value) {
    namespace d = offset_text_detail;
    char amount[kKnobTextSize];
    if (off == 0) snprintf(amount, sizeof(amount), "0");
    else snprintf(amount, sizeof(amount), "%c%ld", (off > 0) ? '+' : '-', (long)((off > 0) ? off : -off));
    if (d::only_dashes(value)) {
        if (off == 0) { snprintf(out, size, "%s", value); return out; }
        if (d::fit(out, size, value, " ", amount)) return out;   // "--- +3"
        if (d::fit(out, size, value, amount, "")) return out;   // "---+250"
        snprintf(out, size, "%s", amount);
        return out;
    }
    if (past_end && d::fit(out, size, "(", amount, ")")) return out;
    snprintf(out, size, "%s", amount);
    return out;
}

}  // namespace brc
