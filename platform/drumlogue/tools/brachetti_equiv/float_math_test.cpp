// float_math_test.cpp — the error of float_math.h's NEON estimates
// (fast_recipf, fast_rsqrtf, fast_sqrtf and their four-lane versions) and of
// cos_0_pi, measured against double-precision references.
//
//   g++ -std=c++14 -O2 -I../../brachetti_common float_math_test.cpp -o fmt && ./fmt
//   arm-linux-gnueabihf-g++ -static -std=c++14 -O2 -march=armv7-a -mtune=cortex-a7 \
//       -mfloat-abi=hard -mfpu=neon-vfpv4 -ffast-math -ffp-contract=off \
//       -I../../brachetti_common float_math_test.cpp -o fmt_arm && qemu-arm ./fmt_arm
//
// The host build has no NEON, so its fast_* are 1.0f / x, 1.0f / sqrtf(x)
// and sqrtf(x); the ARM build measures the estimates.  For each function: the worst error
// and the mean signed error (the bias) in ulp of the correctly rounded
// result, and how often it is that result exactly.  cos_0_pi is judged as a
// two-pole oscillator's coefficient: the frequency error d(cos)/sin(x)/x.
// Exits non-zero when a bound documented in float_math.h is broken.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "float_math.h"

namespace {

double ulp_of(float r) { return (double)nextafterf(fabsf(r), INFINITY) - (double)fabsf(r); }

struct Stat {
    double worst = 0.0, sum = 0.0; long n = 0, exact = 0;
    void add(float got, double ref) {
        const float rounded = (float)ref;
        const double e = ((double)got - ref) / ulp_of(rounded);
        if (fabs(e) > worst) worst = fabs(e);
        sum += e; ++n; if (got == rounded) ++exact;
    }
    void print(const char* name) const {
        printf("%-14s worst %5.2f ulp  mean %+7.4f ulp  exact %5.1f %%  (%ld values)\n",
               name, worst, sum / n, 100.0 * exact / n, n);
    }
};

// Every float in [1, 4) (2^24 values: every mantissa, two exponents) and a
// log sweep over 1e-30..1e30.
template <class F> void sweep(F f) {
    for (uint32_t b = 0x3f800000u; b < 0x40800000u; ++b) { float x; memcpy(&x, &b, 4); f(x); }
    for (int i = 0; i <= 600000; ++i) f((float)pow(10.0, -30.0 + 60.0 * i / 600000.0));
}

}  // namespace

int main() {
    bool ok = true;
    Stat rc, rs, sq;
    sweep([&](float x) {
        rc.add(fast_recipf(x), 1.0 / (double)x);
        rs.add(fast_rsqrtf(x), 1.0 / sqrt((double)x));
        sq.add(fast_sqrtf(x), sqrt((double)x));
    });
    rc.print("fast_recipf"); rs.print("fast_rsqrtf"); sq.print("fast_sqrtf");
    ok = ok && rc.worst < 2.5 && rs.worst < 2.5 && sq.worst < 2.5;
    if (fast_sqrtf(0.0f) != 0.0f) { printf("fast_sqrtf(0) != 0\n"); ok = false; }

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    // The four-lane versions against the scalar ones, bit for bit.
    long lane_diff = 0;
    sweep([&](float x) {
        const float32x4_t v = vdupq_n_f32(x);
        if (vgetq_lane_f32(fast_recip4(v), 2) != fast_recipf(x)) ++lane_diff;
        if (vgetq_lane_f32(fast_rsqrt4(v), 1) != fast_rsqrtf(x)) ++lane_diff;
        if (vgetq_lane_f32(fast_sqrt4(v), 3) != fast_sqrtf(x)) ++lane_diff;
    });
    if (vgetq_lane_f32(fast_sqrt4(vdupq_n_f32(0.0f)), 0) != 0.0f) ++lane_diff;
    printf("four lanes vs scalar: %ld differ\n", lane_diff);
    ok = ok && lane_diff == 0;
#endif

    // cos_0_pi over [1e-5, pi], by band.
    const double kMax = 3.14159265358979;
    struct Band { double lo, hi; long n = 0, same = 0; double fe = 0.0, fe_cosf = 0.0; };
    // Near pi the step of a float cosine is as coarse in frequency as near 0
    // (sin x -> 0): the last band is judged against the rounded cosine, as
    // the first two are.
    Band bands[] = {{0.0, 0.05}, {0.05, 0.3}, {0.3, 1.0}, {1.0, 2.0}, {2.0, 2.83}, {2.83, kMax + 1e-6}};
    long lane_cos = 0;
    double sin_rel = 0.0;   // cos_sin_0_pi's sine: worst relative error
    auto cos_point = [&](float x) {
        if (x > (float)kMax) return;
        float cs, sn;
        cos_sin_0_pi(x, &cs, &sn);
        const double sr = fabs((double)sn / sin((double)x) - 1.0);
        if (sr > sin_rel) sin_rel = sr;
        const double ref = cos((double)x);
        const float got = cos_0_pi(x), rounded = (float)ref;
        if (cs != got) ++lane_cos;
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
        float32x4_t c4, s4;
        cos_sin_0_pi4(vdupq_n_f32(x), &c4, &s4);
        if (vgetq_lane_f32(cos_0_pi4(vdupq_n_f32(x)), 0) != got || vgetq_lane_f32(c4, 1) != got ||
            vgetq_lane_f32(s4, 2) != sn) ++lane_cos;
#endif
        for (Band& b : bands) {
            if (x < b.lo || x >= b.hi) continue;
            ++b.n; if (got == rounded) ++b.same;
            if (x >= 1e-3f) {   // below, float cannot hold the cosine's step (both alike)
                const double s = sin((double)x) * x;
                const double fe = fabs((double)got - ref) / s, fc = fabs((double)rounded - ref) / s;
                if (fe > b.fe) b.fe = fe;
                if (fc > b.fe_cosf) b.fe_cosf = fc;
            }
        }
    };
    for (int i = 0; i <= 2000000; ++i) cos_point((float)(1e-4 + (kMax - 2e-4) * i / 2000000.0));
    for (int i = 0; i <= 200000; ++i) cos_point((float)(1e-5 * pow(0.05 / 1e-5, i / 200000.0)));
    printf("cos_0_pi (frequency error of 2r cos x as an oscillator's coefficient):\n");
    for (const Band& b : bands)
        printf("  x %.2f..%.2f  same float as rounded cos %5.1f %%   freq. error %.2e (%.4f cent), rounded cos %.2e\n",
               b.lo, b.hi, 100.0 * b.same / b.n, b.fe, 1200.0 * log2(1.0 + b.fe), b.fe_cosf);
    // The documented bounds: below 0.3, at most 0.05 % (below 0.05) and 2 %
    // of the values off the rounded cosine (by one ulp: near-halfway
    // roundings), and no worse a frequency than it; above, under 4e-7.
    printf("  x < 0.05: %ld of %ld differ from rounded cos\n", bands[0].n - bands[0].same, bands[0].n);
    if (bands[0].n - bands[0].same > bands[0].n / 2000 || bands[1].n - bands[1].same > bands[1].n / 50) ok = false;
    for (int i : {0, 1, 5})
        if (bands[i].fe > bands[i].fe_cosf * 1.0001) { printf("  band %d: worse than rounded cos\n", i); ok = false; }
    for (int i = 2; i < 5; ++i)
        if (!(bands[i].fe < 4e-7)) { printf("  band %d over 4e-7\n", i); ok = false; }
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#endif
    printf("cos_sin_0_pi / the NEON versions vs cos_0_pi: %ld differ\n", lane_cos);
    ok = ok && lane_cos == 0;
    printf("cos_sin_0_pi's sine: worst relative error %.2e\n", sin_rel);
    ok = ok && sin_rel < 1e-6;
    printf("%s\n", ok ? "OK" : "FAILED");
    return ok ? 0 : 1;
}
