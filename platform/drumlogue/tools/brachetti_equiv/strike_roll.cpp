// strike_roll.cpp — a unit's output for repeated strikes (restrike_check.py
// builds it against one unit directory, as preset_probe.cpp is built).
//
//   strike_roll <preset> <gap_ms> <hits> <velocity> <poly> <secs> <out.f32> [note] [first_ms]
//
// Strikes <preset> <hits> times on <note> (default 60), <gap_ms> apart, the
// first at <first_ms> (default 0), with the Poly knob at <poly>, and writes
// the unit's left output (after the master stage: what the drumlogue plays)
// as raw float32, <secs> long.  A strike lands on its exact sample: the
// blocks are cut there.
//
// ROLL_HITS (optional) gives each strike its own velocity and knobs, as
// Braquetti's step levels do: "vel[/knob=delta[@min:max]...];...", one
// entry per strike (a strike past the list takes the last), each knob an
// offset from the preset's own value, clamped to min..max as Braquetti
// clamps it to the knob's range, set just before that strike (a knob an
// entry leaves out goes back to the preset's value).  Unset: every
// strike at <velocity>, the knobs as loaded.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
#include "../common/runtime.h"
static uint8_t no_banks() { return 0; }
static uint8_t no_samples(uint8_t) { return 0; }
static const sample_wrapper_t* no_sample(uint8_t, uint8_t) { return nullptr; }
#include "synth_engine.h"
static BrachettiSynth s_synth;

struct HitSpec { int vel; std::vector<int> knob, delta, lo, hi; };
static std::vector<HitSpec> parse_hits(const char* s) {
    std::vector<HitSpec> out;
    while (s && *s) {
        HitSpec h;
        h.vel = (int)strtol(s, (char**)&s, 10);
        while (*s == '/') {
            const int k = (int)strtol(s + 1, (char**)&s, 10);
            if (*s != '=') break;
            h.knob.push_back(k);
            h.delta.push_back((int)strtol(s + 1, (char**)&s, 10));
            int lo = -100000, hi = 100000;
            if (*s == '@') {
                lo = (int)strtol(s + 1, (char**)&s, 10);
                if (*s == ':') hi = (int)strtol(s + 1, (char**)&s, 10);
            }
            h.lo.push_back(lo);
            h.hi.push_back(hi);
        }
        out.push_back(h);
        if (*s != ';') break;
        ++s;
    }
    return out;
}

int main(int argc, char** argv) {
    if (argc < 8) { fprintf(stderr, "usage: strike_roll preset gap_ms hits vel poly secs out.f32 [note] [first_ms]\n"); return 2; }
    unit_runtime_desc_t d = {};
    d.samplerate = 48000; d.output_channels = 2;
    d.get_num_sample_banks = no_banks; d.get_num_samples_for_bank = no_samples; d.get_sample = no_sample;
    s_synth.Init(&d);
    s_synth.setParameter(0, atoi(argv[1]));   // Program
    s_synth.setParameter(2, atoi(argv[5]));   // Poly
    const int gap = (int)(atof(argv[2]) * 48.0), hits = atoi(argv[3]), vel = atoi(argv[4]);
    const int n = (int)(atof(argv[6]) * 48000);
    const int note = argc > 8 ? atoi(argv[8]) : 60;
    const int first = argc > 9 ? (int)(atof(argv[9]) * 48.0) : 0;
    const std::vector<HitSpec> spec = parse_hits(getenv("ROLL_HITS"));
    std::vector<int> knobs;                      // every knob an entry sets
    for (const HitSpec& h : spec)
        for (int k : h.knob) if (std::find(knobs.begin(), knobs.end(), k) == knobs.end()) knobs.push_back(k);
    std::vector<int32_t> base;
    for (int k : knobs) base.push_back(s_synth.getParameterValue((uint8_t)k));
    std::vector<float> o(n);
    float buf[128];
    int h = 0, i = 0;
    while (i < n) {
        if (h < hits && i == first + h * gap) {
            int v = vel;
            if (!spec.empty()) {
                const HitSpec& e = spec[(size_t)h < spec.size() ? (size_t)h : spec.size() - 1];
                v = e.vel;
                for (size_t j = 0; j < knobs.size(); ++j) {
                    int32_t value = base[j];
                    for (size_t m = 0; m < e.knob.size(); ++m)
                        if (e.knob[m] == knobs[j]) {
                            value += e.delta[m];
                            value = value < e.lo[m] ? e.lo[m] : (value > e.hi[m] ? e.hi[m] : value);
                        }
                    s_synth.setParameter((uint8_t)knobs[j], value);
                }
            }
            s_synth.NoteOn(note, v);
            ++h;
        }
        int blk = 64;
        if (h < hits && first + h * gap - i < blk) blk = first + h * gap - i;
        if (i + blk > n) blk = n - i;
        s_synth.processBlock(buf, blk);
        for (int j = 0; j < blk; ++j) o[i + j] = buf[2 * j];
        i += blk;
    }
    FILE* f = fopen(argv[7], "wb");
    if (!f) return 1;
    fwrite(o.data(), sizeof(float), n, f);
    fclose(f);
    return 0;
}
