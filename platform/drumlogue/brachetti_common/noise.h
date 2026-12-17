#pragma once
// Brachetti common library — noise and random sources.
//
//   brc::xorshift32   one step of the xorshift32 generator (the state)
//   FastNoise         white noise in [-1, 1) from xorshift32 (the exciters)
//   brc::lcg_unit     one step of a linear congruential generator, in [0, 1)
//   brc::PinkFilter   white → pink noise (Paul Kellet's refined filter)
//   brc::crackle      sparse crackle from white noise (mymembrane~'s snares)
#include "attributes.h"   // force_inline: per-sample code stays inline in every unit
#include <cstdint>
#include "dsp_math.h"    // as_written

namespace brc {

// One step of xorshift32 (Marsaglia): the new state, never 0 from a non-zero
// seed.  Callers scale it to the range they need.
force_inline uint32_t xorshift32(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

// One step of the Numerical Recipes LCG, as a float in [0, 1) from the top 24
// bits (the low bits of an LCG are poorly random).
// Sparse crackle from uniform noise x in [-1, 1), after mymembrane~ (Miguel
// Moreno, pd-mkmr, BSD-3-Clause), whose snares are noise~ raised to the 50th
// power: near 0 but for rare spikes where |x| is near 1 -- a rattle of wires
// against a head, where white noise is a hiss.  Its mean (1/51) is taken off
// and its RMS put on the white noise's (sqrt(1/3) against
// sqrt(1/101 - 1/51^2)), so blending the two keeps the level.
constexpr float kCrackleMean = 1.0f / 51.0f;
constexpr float kCrackleGain = 5.9183f;
// x^50 as five squarings and two multiplies, in this order (as_written: GCC
// would otherwise call __powisf2 for it, per sample).
force_inline float pow50(float x) {
    const float x2 = as_written(x * x), x4 = as_written(x2 * x2), x8 = as_written(x4 * x4);
    const float x16 = as_written(x8 * x8), x32 = as_written(x16 * x16);
    return as_written(x32 * x16) * x2;
}
force_inline float crackle(float x) {
    return (pow50(x) - kCrackleMean) * kCrackleGain;
}

force_inline float lcg_unit(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return ((state >> 8) * (1.0f / 16777216.0f));
}

// Pink noise from white: Paul Kellet's refined filter (seven one-poles summed,
// accurate to ±0.05 dB above 9.2 Hz), scaled by 0.11 to keep about the level
// of the white input.
struct PinkFilter {
    float s[7] = {};

    void reset() {
        for (int i = 0; i < 7; ++i) s[i] = 0.0f;
    }

    force_inline float process(float w) {
        s[0] = 0.99886f * s[0] + w * 0.0555179f;
        s[1] = 0.99332f * s[1] + w * 0.0750759f;
        s[2] = 0.96900f * s[2] + w * 0.1538520f;
        s[3] = 0.86650f * s[3] + w * 0.3104856f;
        s[4] = 0.55000f * s[4] + w * 0.5329522f;
        s[5] = -0.7616f * s[5] - w * 0.0168980f;
        const float p = s[0] + s[1] + s[2] + s[3] + s[4] + s[5] + s[6] + w * 0.5362f;
        s[6] = w * 0.115926f;
        return p * 0.11f;
    }
};

}  // namespace brc

/**
 * Fast PRNG (Pseudo-Random Number Generator) for Audio.
 * Uses Xorshift algorithm. Extremely lightweight for ARM Cortex.
 */
struct FastNoise {
    uint32_t seed = 2463534242UL; // Non-zero initial seed

    force_inline float process() {
        // Convert uint32_t to a float between -1.0f and +1.0f
        // 2147483648.0f is 2^31
        return ((float)(int32_t)brc::xorshift32(seed) / 2147483648.0f);
    }
};
