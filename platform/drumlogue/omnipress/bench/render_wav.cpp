/**
 * @file render_wav.cpp
 * @brief Run a WAV through OmniPress's real MasterFX::Process() and write a WAV.
 *
 *   render_wav IN.wav OUT.wav [name=value ...] [--sc KEY.wav]
 *
 * IN is mono or stereo, PCM 16/24/32-bit or float32, at 48 kHz.  OUT is
 * float32 stereo.  Parameters start at the header's .init values and take
 * raw panel values, as the drumlogue sends them (THRESH -200 = -20.0 dB,
 * ATTACK 150 = 15.0 ms, ...).  Names, in header order:
 *
 *   thresh slope attack release makeup drive mix schpf mode attlmt gainlmt
 *   detect bass treble presence solomute lothr midthr hithr xlo loratio
 *   midratio hiratio xhi
 *
 * --sc feeds KEY to SC L/R (4-channel input); add 4 to detect to listen to it.
 * Processing runs in 64-frame blocks, the drumlogue's render size.  Build:
 *
 *   g++ -std=c++14 -O2 -I test_portable -I . -I ../common \
 *       bench/render_wav.cpp -o render_wav -lm
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <vector>
#include <string>

#include "masterfx.h"

static MasterFX g_fx;   // static storage, zero-initialised like s_fx_instance

namespace {

constexpr int kSampleRate  = 48000;
constexpr int kBlockFrames = 64;

const char* const kNames[k_num_params] = {
    "thresh", "slope", "attack", "release", "makeup", "drive", "mix", "schpf",
    "mode", "attlmt", "gainlmt", "detect", "bass", "treble", "presence", "solomute",
    "lothr", "midthr", "hithr", "xlo", "loratio", "midratio", "hiratio", "xhi" };

/** header.c's .init column, in ID order. */
int32_t g_param[k_num_params] = {
    -200, SLOPE_DEFAULT, 150, 200, 0, 0, 100, 20, 0, -200, 60, 0,
    50, 50, 50, 0, 0, 0, 0, 50, 10, 10, 10, 33 };

uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

/** Read a WAV as interleaved float stereo. */
bool read_wav(const char* path, std::vector<float>& lr) {
    FILE* f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return false; }
    std::vector<uint8_t> d;
    uint8_t buf[65536];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) d.insert(d.end(), buf, buf + got);
    fclose(f);
    if (d.size() < 12 || memcmp(d.data(), "RIFF", 4) || memcmp(d.data() + 8, "WAVE", 4)) return false;
    int fmt = 0, ch = 0, bits = 0;
    size_t i = 12;
    while (i + 8 <= d.size()) {
        const uint32_t sz = rd32(&d[i + 4]);
        if (!memcmp(&d[i], "fmt ", 4)) {
            fmt = rd16(&d[i + 8]); ch = rd16(&d[i + 10]); bits = rd16(&d[i + 22]);
            if (fmt == 0xFFFE) fmt = rd16(&d[i + 32]);   // WAVE_FORMAT_EXTENSIBLE: subformat
            const uint32_t sr = rd32(&d[i + 12]);
            if (sr != (uint32_t)kSampleRate) fprintf(stderr, "warning: %s is %u Hz, played as 48 kHz\n", path, sr);
        } else if (!memcmp(&d[i], "data", 4)) {
            const int bps = bits / 8;
            const size_t n = sz / (bps * ch);
            lr.resize(2 * n);
            for (size_t k = 0; k < n; ++k)
                for (int c = 0; c < 2; ++c) {
                    const uint8_t* p = &d[i + 8 + (k * ch + (c < ch ? c : 0)) * bps];
                    float v;
                    if (fmt == 3) { uint32_t u = rd32(p); memcpy(&v, &u, 4); }
                    else if (bits == 16) v = (int16_t)rd16(p) / 32768.0f;
                    else if (bits == 24) { int32_t s = (p[0] << 8) | (p[1] << 16) | (p[2] << 24); v = s / 2147483648.0f; }
                    else v = (int32_t)rd32(p) / 2147483648.0f;
                    lr[2 * k + c] = v;
                }
            return true;
        }
        i += 8 + sz + (sz & 1);
    }
    return false;
}

bool write_wav(const char* path, const std::vector<float>& lr) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    const uint32_t data = (uint32_t)(lr.size() * 4);
    const uint32_t riff = 36 + data, fmt_sz = 16, sr = kSampleRate, br = kSampleRate * 8;
    const uint16_t tag = 3, ch = 2, align = 8, bits = 32;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt_sz, 4, 1, f); fwrite(&tag, 2, 1, f); fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
    fwrite(lr.data(), 4, lr.size(), f);
    fclose(f);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s IN.wav OUT.wav [name=value ...] [--sc KEY.wav]\n", argv[0]);
        return 2;
    }
    std::vector<float> in, key;
    if (!read_wav(argv[1], in)) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
    for (int a = 3; a < argc; ++a) {
        if (!strcmp(argv[a], "--sc") && a + 1 < argc) {
            if (!read_wav(argv[++a], key)) { fprintf(stderr, "cannot read %s\n", argv[a]); return 1; }
            continue;
        }
        const char* eq = strchr(argv[a], '=');
        bool ok = false;
        if (eq) {
            const std::string name(argv[a], eq - argv[a]);
            for (int p = 0; p < k_num_params; ++p)
                if (name == kNames[p]) { g_param[p] = atoi(eq + 1); ok = true; }
        }
        if (!ok) { fprintf(stderr, "unknown setting %s\n", argv[a]); return 2; }
    }

    const bool sc = !key.empty();
    unit_runtime_desc_t desc{};
    desc.samplerate      = kSampleRate;
    desc.input_channels  = sc ? 4 : 2;
    desc.output_channels = 2;
    if (g_fx.Init(&desc) != k_unit_err_none) return 1;
    g_fx.Reset();
    // COMP MODE first and SLOPE last, as the bench does: SLOPE reads the mode
    g_fx.setParameter(k_compressor_mode, g_param[k_compressor_mode]);
    for (int p = 0; p < k_num_params; ++p)
        if (p != k_slope) g_fx.setParameter(p, g_param[p]);
    g_fx.setParameter(k_slope, g_param[k_slope]);

    const size_t frames = in.size() / 2;
    const size_t padded = (frames + kBlockFrames - 1) / kBlockFrames * kBlockFrames;
    const int ich = sc ? 4 : 2;
    std::vector<float> ibuf(padded * ich, 0.0f), out(padded * 2, 0.0f);
    for (size_t n = 0; n < frames; ++n) {
        ibuf[n * ich] = in[2 * n];
        ibuf[n * ich + 1] = in[2 * n + 1];
        if (sc && 2 * n + 1 < key.size()) {
            ibuf[n * ich + 2] = key[2 * n];
            ibuf[n * ich + 3] = key[2 * n + 1];
        }
    }
    for (size_t b = 0; b < padded; b += kBlockFrames)
        g_fx.Process(&ibuf[b * ich], &out[b * 2], kBlockFrames);
    out.resize(frames * 2);
    if (!write_wav(argv[2], out)) { fprintf(stderr, "cannot write %s\n", argv[2]); return 1; }
    if (g_fx.getGuardTrips()) fprintf(stderr, "watchdog tripped %u times\n", g_fx.getGuardTrips());
    return 0;
}
