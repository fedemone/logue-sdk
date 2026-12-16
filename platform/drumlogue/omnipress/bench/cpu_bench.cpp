/**
 * @file cpu_bench.cpp
 * @brief Render driver for OmniPress's CPU and null checks (see arm_cpu.sh).
 *
 *   cpu_bench <scenario> render [out.raw]   render the scenario (and dump it)
 *   cpu_bench <scenario> setup              everything but the render calls
 *   cpu_bench --list                        the scenario names
 *
 * Every scenario plays the same 0.5 s synthetic drum bus -- a kick, a snare,
 * hats and a quiet pad on L/R, a four-on-the-floor key on SC L/R -- through
 * the real MasterFX::Process() in 64-frame blocks, the drumlogue's render
 * size.  The input is generated in both modes, so subtracting the setup run's
 * instruction count from the render run's leaves the cost of Process() alone.
 * With an output path the rendered float32 stereo is written there, so two
 * builds can be null-tested against each other (null_test.py).
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>

#include "masterfx.h"

static MasterFX g_fx;   // static storage, zero-initialised like s_fx_instance

namespace {

constexpr int    kSampleRate   = 48000;
constexpr int    kBlockFrames  = 64;           // the drumlogue's render block
constexpr int    kBlocks       = 375;          // 0.5 s
constexpr int    kFrames       = kBlockFrames * kBlocks;
constexpr int    kInChannels   = 4;            // L R SC-L SC-R
constexpr int    kOutChannels  = 2;
constexpr float  kTwoPi        = 6.28318531f;
constexpr int    kBeatFrames   = kSampleRate / 4;   // 240 bpm sixteenths: dense on purpose

float g_in[kFrames * kInChannels];
float g_out[kFrames * kOutChannels];

struct Scenario {
    const char* name;
    int mode;          // panel COMP MODE: 0 Standard, 1 Multiband
    int drive;         // 0..100
    int detect;        // DETECT 0..7
    bool eq;           // BASS/TREBLE/PRESENCE off centre
    bool hard;         // band offsets/ratios away from 1:1, splits moved
};

const Scenario kScenarios[] = {
    { "std_d0",      0,  0, 0, false, false },   // the factory default
    { "std_d23",     0, 23, 0, false, false },
    { "std_d67_eq",  0, 67, 0, true,  false },
    { "std_eq",      0,  0, 0, true,  false },
    { "std_rms",     0,  0, 1, false, false },
    { "std_blend_sc",0,  0, 6, false, false },   // Blend, keyed from SC L/R
    { "mb_d0",       1,  0, 0, false, false },
    { "mb_d23",      1, 23, 0, false, false },
    { "mb_d67_eq",   1, 67, 0, true,  true  },
    { "mb_sc",       1,  0, 4, false, true  },   // keyed from SC L/R
};
constexpr int kScenarioCount = sizeof(kScenarios) / sizeof(kScenarios[0]);

uint32_t g_rng = 0x12345678u;
inline float noise() {
    g_rng = g_rng * 1664525u + 1013904223u;
    return (int32_t)g_rng * (1.0f / 2147483648.0f);
}

/** A drum bus: kick, snare, hats, a pad; the key is a kick on every beat. */
void make_input() {
    float hp = 0.0f, prev = 0.0f;
    for (int n = 0; n < kFrames; ++n) {
        const int step = n / kBeatFrames, t = n % kBeatFrames;
        const float ts = t * (1.0f / kSampleRate);
        float kick = 0.0f, snare = 0.0f, hat = 0.0f;
        if (step % 4 == 0) {
            const float f = 50.0f + 120.0f * expf(-ts * 40.0f);
            kick = 0.7f * expf(-ts * 9.0f) * sinf(kTwoPi * f * ts);
        }
        if (step % 4 == 2) snare = 0.35f * expf(-ts * 25.0f) * (noise() + 0.5f * sinf(kTwoPi * 190.0f * ts));
        const float w = noise();
        hp = 0.6f * (hp + w - prev);
        prev = w;
        hat = 0.12f * expf(-ts * 60.0f) * hp;
        const float pad = 0.05f * sinf(kTwoPi * 220.0f * n / kSampleRate);
        const float key = (t < 2400) ? 0.8f * sinf(kTwoPi * 60.0f * ts) : 0.0f;
        float* f = &g_in[n * kInChannels];
        f[0] = kick + snare + hat + pad;
        f[1] = kick + 0.8f * snare + 1.2f * hat - pad;
        f[2] = key;
        f[3] = key;
    }
}

/** The .init column of header.c, then the scenario on top. */
void apply(const Scenario& s) {
    g_fx.Reset();
    g_fx.setParameter(k_compressor_mode, s.mode);
    const int32_t v[k_num_params] = {
        -200, 40, 150, 200, 0, s.drive, 100, 20, s.mode, -200, 60, s.detect,
        50, 50, 50, 0, 0, 0, 0, 50, 10, 10, 10, 33 };
    for (int i = 0; i < k_num_params; ++i)
        if (i != k_slope) g_fx.setParameter(i, v[i]);
    g_fx.setParameter(k_slope, v[k_slope]);   // SLOPE last: it reads the mode
    if (s.eq) {
        g_fx.setParameter(k_bass, 70);
        g_fx.setParameter(k_treble, 35);
        g_fx.setParameter(k_presence, 60);
    }
    if (s.hard) {
        g_fx.setParameter(k_band_low_threshold, -60);
        g_fx.setParameter(k_band_mid_threshold, 100);
        g_fx.setParameter(k_band_high_threshold, 100);
        g_fx.setParameter(k_band_mid_ratio, 30);
        g_fx.setParameter(k_band_high_ratio, 20);
        g_fx.setParameter(k_crossover_low, 40);
        g_fx.setParameter(k_crossover_high, 45);
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "--list") == 0) {
        for (const Scenario& s : kScenarios) printf("%s\n", s.name);
        return 0;
    }
    if (argc < 3) {
        fprintf(stderr, "usage: %s <scenario> render|setup [out.raw] | --list\n", argv[0]);
        return 2;
    }
    const Scenario* sc = nullptr;
    for (const Scenario& s : kScenarios)
        if (strcmp(argv[1], s.name) == 0) sc = &s;
    if (!sc) { fprintf(stderr, "unknown scenario %s\n", argv[1]); return 2; }
    const bool render = strcmp(argv[2], "render") == 0;

    unit_runtime_desc_t desc{};
    desc.samplerate      = kSampleRate;
    desc.input_channels  = kInChannels;
    desc.output_channels = kOutChannels;
    if (g_fx.Init(&desc) != k_unit_err_none) return 1;
    make_input();
    apply(*sc);

    if (render) {
        for (int b = 0; b < kBlocks; ++b)
            g_fx.Process(&g_in[b * kBlockFrames * kInChannels],
                         &g_out[b * kBlockFrames * kOutChannels], kBlockFrames);
    }
    if (argc > 3) {
        FILE* f = fopen(argv[3], "wb");
        if (!f) return 1;
        fwrite(g_out, sizeof(float), kFrames * kOutChannels, f);
        fclose(f);
    }
    // Keep the render observable so nothing is optimised away.
    float acc = 0.0f;
    for (int i = 0; i < kFrames * kOutChannels; i += 97) acc += g_out[i];
    return (acc != acc) ? 3 : 0;
}
