#pragma once
// Braquetti — pattern files: braquetti_pattern_X.json, read into a Pattern
// (seq_core.h) and written from one.  A file names everything as the panel
// shows it (families, instruments, levels, occurrences), so it reads as the
// panel does, can be written in a text editor, and stays right if
// Brachetti's instrument numbers ever move.  README.md, "Pattern files", has
// the format; patterns/ has examples.
//
//   {
//     "format": "braquetti-pattern", "version": 1,
//     "number": 3,                          the X of the file's name
//     "name": "Busy",                       what the panel shows (default: the number)
//     "fill": "Off",                        the Fill switch: "Off" or "On"
//     "lanes": [                            exactly two: lane A, lane B, on two families
//       { "family": "Kick",                 required
//         "slots": 16, "volume": 80,        1-16; the lane's level, 0-100 %
//         "decay": 0, "tone": 0,            -20..20; -10..30 (Tone in tenths)
//         "inst":  ["Kick2", "---", …],     16 steps: an instrument, or "---" (off)
//         "level": ["Vel 64", …],           16: "Vel 16" … "Vel 127", "Punch 1" … "Punch 3"
//         "occur": ["Always", …] },         16: "Always", "Flam", … "FillON"
//       { "family": "Snare", … } ]
//   }
//
// Missing keys take the defaults above (all steps off, Vel 64, Always);
// unknown keys are skipped; names match without regard to case.  Anything
// else (a name that is not there, a value out of range, both lanes on one
// family, broken JSON) refuses the whole file, with the reason.
//
// No heap, no exceptions, no locale: a reader of the JSON this format uses.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "seq_core.h"

namespace brq {

constexpr size_t kPatternNameLen = 16;        // a pattern's name as kept (the panel shows 8)
constexpr size_t kPatternFileMax = 8192;      // a file is about 2-3 KB

enum PatternError : uint8_t {
    PE_NONE = 0,
    PE_SYNTAX,        // not JSON, or not the shape above
    PE_FORMAT,        // "format" is not "braquetti-pattern", or "version" not 1
    PE_LANES,         // not exactly two lanes
    PE_FAMILY,        // a family that is not there (or missing)
    PE_INSTRUMENT,    // an instrument the lane's family does not have
    PE_LEVEL,         // a level that is not one
    PE_OCCURRENCE,    // an occurrence that is not one
    PE_VALUE,         // slots, volume, decay, tone, fill out of range; more than 16 steps
    PE_SAME_FAMILY,   // both lanes on one family
    PE_NUMBER,        // "number" is not the X of the file's name
    PE_SIZE,          // the file is over kPatternFileMax
    PE_READ,          // the file is there but cannot be read
    kPatternErrors
};

// Three letters per error, for the panel ("Bad3 ins": braquetti_pattern_3
// names an instrument its family does not have).  README.md lists them.
static const char* const kPatternErrorCodes[kPatternErrors] = {
    "ok", "jsn", "fmt", "lan", "fam", "ins", "lvl", "occ", "val", "dup", "num", "big", "rd"};

template <class Catalog>
class PatternFile {
public:
    // text[0..n): the file braquetti_pattern_<expect>.json (expect -1: any
    // number).  On PE_NONE: the pattern, its name (kPatternNameLen bytes; its
    // number when it has none), its number (expect when it has none).
    static PatternError read(const char* text, size_t n, int expect, Pattern& p, char* name, int& number) {
        Cur c{text, text + n, true};
        Raw raw[kLanes];
        int lanes = 0;
        bool fill = false;
        char format[24] = "braquetti-pattern";
        long version = 1;
        number = -1;
        name[0] = '\0';
        for (Raw& r : raw) r.clear();
        if (!lit(c, '{')) return PE_SYNTAX;
        if (!peek_is(c, '}')) {
            do {
                char key[16];
                if (!str(c, key, sizeof(key)) || !lit(c, ':')) return PE_SYNTAX;
                if (!std::strcmp(key, "format")) { if (!str(c, format, sizeof(format))) return PE_SYNTAX; }
                else if (!std::strcmp(key, "version")) { if (!num(c, version)) return PE_SYNTAX; }
                else if (!std::strcmp(key, "number")) { long v; if (!num(c, v)) return PE_SYNTAX; number = int(v); }
                else if (!std::strcmp(key, "name")) { if (!str(c, name, kPatternNameLen)) return PE_SYNTAX; }
                else if (!std::strcmp(key, "fill")) {
                    char v[8];
                    ws(c);
                    if (c.s < c.e && *c.s == '"') {
                        if (!str(c, v, sizeof(v))) return PE_SYNTAX;
                        if (eq(v, "on")) fill = true;
                        else if (eq(v, "off")) fill = false;
                        else return PE_VALUE;
                    } else if (word(c, "true")) fill = true;
                    else if (word(c, "false")) fill = false;
                    else return PE_SYNTAX;
                } else if (!std::strcmp(key, "lanes")) {
                    if (!lit(c, '[')) return PE_SYNTAX;
                    if (!peek_is(c, ']')) {
                        do {
                            if (lanes >= kLanes) return PE_LANES;
                            if (!lane(c, raw[lanes])) return PE_SYNTAX;
                            ++lanes;
                        } while (lit(c, ','));
                    }
                    if (!lit(c, ']')) return PE_SYNTAX;
                } else if (!skip(c)) return PE_SYNTAX;
            } while (lit(c, ','));
        }
        if (!lit(c, '}')) return PE_SYNTAX;
        ws(c);
        if (c.s != c.e || !c.ok) return PE_SYNTAX;
        if (!eq(format, "braquetti-pattern") || version != 1) return PE_FORMAT;
        if (lanes != kLanes) return PE_LANES;
        for (int l = 0; l < kLanes; ++l)
            if (const PatternError e = resolve(raw[l], p.lane[l])) return e;
        if (p.lane[0].family == p.lane[1].family) return PE_SAME_FAMILY;
        if (number < 0) number = expect;
        else if (expect >= 0 && number != expect) return PE_NUMBER;
        p.fill = fill;
        if (!name[0] && number >= 0) snprintf(name, kPatternNameLen, "%d", number);
        return PE_NONE;
    }

    // The pattern as a file; returns its length, or 0 if out is too small.
    static size_t write(const Pattern& p, const char* name, int number, char* out, size_t cap) {
        Out o{out, cap, 0, true};
        put(o, "{\n  \"format\": \"braquetti-pattern\", \"version\": 1,\n");
        putf(o, "  \"number\": %d,\n  \"name\": \"", number);
        for (const char* q = name; *q; ++q) {
            if (*q == '"' || *q == '\\') put(o, "\\");
            const char ch[2] = {*q, '\0'};
            put(o, ch);
        }
        putf(o, "\",\n  \"fill\": \"%s\",\n  \"lanes\": [\n", p.fill ? "On" : "Off");
        for (int l = 0; l < kLanes; ++l) {
            const LanePattern& lp = p.lane[l];
            putf(o, "    { \"family\": \"%s\", \"slots\": %d, \"volume\": %d, \"decay\": %d, \"tone\": %d,\n",
                 Catalog::family_name(lp.family), lp.slots, lp.level, lp.decay, lp.tone);
            put(o, "      \"inst\":  [");
            for (int s = 0; s < kSteps; ++s)
                putf(o, "%s\"%s\"", sep(s), lp.code[s] ? Catalog::program_name(lp.family, lp.code[s] - 1) : "---");
            put(o, "],\n      \"level\": [");
            for (int s = 0; s < kSteps; ++s) putf(o, "%s\"%s\"", sep(s), kLevelNames[lp.vel[s] < kLevels ? lp.vel[s] : kLevelDefault]);
            put(o, "],\n      \"occur\": [");
            for (int s = 0; s < kSteps; ++s) putf(o, "%s\"%s\"", sep(s), kOccNames[lp.occ[s] < kOccs ? int(lp.occ[s]) : int(O_ALWAYS)]);
            putf(o, "] }%s\n", l + 1 < kLanes ? "," : "");
        }
        put(o, "  ]\n}\n");
        return o.ok ? o.n : 0;
    }

private:
    static constexpr size_t kNameMax = 16;
    struct Raw {                                  // a lane as written, before the names are looked up
        char family[kNameMax];
        long slots, volume, decay, tone;
        char inst[kSteps][kNameMax], level[kSteps][kNameMax], occur[kSteps][kNameMax];
        int ninst, nlevel, noccur;
        void clear() {
            family[0] = '\0';
            slots = kSteps; volume = kLevelInit; decay = 0; tone = 0;
            ninst = nlevel = noccur = 0;
        }
    };
    struct Cur { const char* s; const char* e; bool ok; };
    struct Out { char* s; size_t cap, n; bool ok; };

    static bool eq(const char* a, const char* b) {       // without regard to case (ASCII)
        for (; *a && *b; ++a, ++b) {
            const char x = (*a >= 'A' && *a <= 'Z') ? char(*a + 32) : *a;
            const char y = (*b >= 'A' && *b <= 'Z') ? char(*b + 32) : *b;
            if (x != y) return false;
        }
        return *a == *b;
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
        ws(c);
        bool neg = false;
        if (c.s < c.e && *c.s == '-') { neg = true; ++c.s; }
        if (c.s >= c.e || *c.s < '0' || *c.s > '9') return false;
        v = 0;
        while (c.s < c.e && *c.s >= '0' && *c.s <= '9') {
            if (v < 100000000) v = v * 10 + (*c.s - '0');
            ++c.s;
        }
        if (c.s < c.e && *c.s == '.') { ++c.s; while (c.s < c.e && *c.s >= '0' && *c.s <= '9') ++c.s; }
        if (neg) v = -v;
        return true;
    }
    static bool skip(Cur& c, int depth = 0) {
        if (depth > 8) return false;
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
    static bool strings(Cur& c, char (*out)[kNameMax], int& n) {
        if (!lit(c, '[')) return false;
        n = 0;
        if (!peek_is(c, ']')) {
            do {
                char tmp[kNameMax];
                if (!str(c, n < kSteps ? out[n] : tmp, kNameMax)) return false;
                ++n;
            } while (lit(c, ','));
        }
        return lit(c, ']');
    }
    static bool lane(Cur& c, Raw& r) {
        if (!lit(c, '{')) return false;
        if (peek_is(c, '}')) { ++c.s; return true; }
        do {
            char key[16];
            if (!str(c, key, sizeof(key)) || !lit(c, ':')) return false;
            bool ok = true;
            if (!std::strcmp(key, "family")) ok = str(c, r.family, kNameMax);
            else if (!std::strcmp(key, "slots")) ok = num(c, r.slots);
            else if (!std::strcmp(key, "volume")) ok = num(c, r.volume);
            else if (!std::strcmp(key, "decay")) ok = num(c, r.decay);
            else if (!std::strcmp(key, "tone")) ok = num(c, r.tone);
            else if (!std::strcmp(key, "inst")) ok = strings(c, r.inst, r.ninst);
            else if (!std::strcmp(key, "level")) ok = strings(c, r.level, r.nlevel);
            else if (!std::strcmp(key, "occur")) ok = strings(c, r.occur, r.noccur);
            else ok = skip(c);
            if (!ok) return false;
        } while (lit(c, ','));
        return lit(c, '}');
    }
    static PatternError resolve(const Raw& r, LanePattern& lp) {
        int f = -1;
        for (int i = 0; i < Catalog::kFamilies && f < 0; ++i)
            if (eq(r.family, Catalog::family_name(i))) f = i;
        if (f < 0) return PE_FAMILY;
        if (r.ninst > kSteps || r.nlevel > kSteps || r.noccur > kSteps) return PE_VALUE;
        if (r.slots < 1 || r.slots > kSteps || r.volume < 0 || r.volume > kLevelMax || r.decay < -kDecayMax ||
            r.decay > kDecayMax || r.tone < kToneMin || r.tone > kToneMax)
            return PE_VALUE;
        lp.family = int8_t(f);
        lp.slots = uint8_t(r.slots);
        lp.level = uint8_t(r.volume);
        lp.decay = int8_t(r.decay);
        lp.tone = int8_t(r.tone);
        for (int s = 0; s < kSteps; ++s) {
            lp.code[s] = 0;
            lp.vel[s] = kLevelDefault;
            lp.occ[s] = O_ALWAYS;
            if (s < r.ninst && r.inst[s][0] && !eq(r.inst[s], "---")) {
                int code = 0;
                for (int p = 0; p < Catalog::programs(f) && !code; ++p)
                    if (eq(r.inst[s], Catalog::program_name(f, p))) code = p + 1;
                if (!code) return PE_INSTRUMENT;
                lp.code[s] = uint8_t(code);
            }
            if (s < r.nlevel) {
                int v = -1;
                for (int i = 0; i < kLevels && v < 0; ++i) if (eq(r.level[s], kLevelNames[i])) v = i;
                if (v < 0) return PE_LEVEL;
                lp.vel[s] = uint8_t(v);
            }
            if (s < r.noccur) {
                int o = -1;
                for (int i = 0; i < kOccs && o < 0; ++i) if (eq(r.occur[s], kOccNames[i])) o = i;
                if (o < 0) return PE_OCCURRENCE;
                lp.occ[s] = uint8_t(o);
            }
        }
        return PE_NONE;
    }

    // Eight steps a line, the second eight under the first.
    static const char* sep(int s) { return s == 0 ? "" : (s % 8 == 0) ? ",\n                " : ", "; }
    static void put(Out& o, const char* t) {
        const size_t n = std::strlen(t);
        if (o.n + n + 1 > o.cap) { o.ok = false; return; }
        std::memcpy(o.s + o.n, t, n + 1);
        o.n += n;
    }
    template <class... A>
    static void putf(Out& o, const char* fmt, A... a) {
        if (!o.ok) return;
        const int n = snprintf(o.s + o.n, o.cap - o.n, fmt, a...);
        if (n < 0 || o.n + size_t(n) + 1 > o.cap) { o.ok = false; return; }
        o.n += size_t(n);
    }
};

}  // namespace brq
