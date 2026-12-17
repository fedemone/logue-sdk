#pragma once

/**
 * @file NeonAdvancedLabirinto.h
 * @brief Advanced NEON-optimized reverb with FDN (Feedback Delay Network)
 *
 * OPTIMIZED:
 * - vld4q_f32 gather for 3x faster delay line reads
 * - Interleaved storage format for efficient vector loads
 * - Vectorized linear interpolation
 * - Process 4 samples in parallel throughout
 */

#include <arm_neon.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <float_math.h>
#include <algorithm>

// Every constant this engine uses is in constants.h: look there before
// writing a number into the code, and add it there if it is missing.
#include "constants.h"

// The read pointer trails the write pointer by the delay length plus the
// modulation depth (at most 18 samples, from the esotico shimmer path). If that
// ever exceeded the ring buffer the read would wrap past the write head and
// replay stale audio, so pin the relationship here rather than trusting it.
/**
 * Is this float an infinity or a NaN?
 *
 * Asked through the exponent bits rather than a comparison, because this unit
 * is built with -ffast-math (see the platform Makefile) and that implies
 * -ffinite-math-only: the compiler is then entitled to assume no operand is
 * ever NaN or infinite, and it uses the entitlement. Compiled that way,
 * `!(x < 1e30f)` is false for a NaN, `!(x >= 0.0f && x < k)` is false for a
 * NaN, and `!std::isfinite(x)` is false for both a NaN and an infinity. Every
 * float-comparison spelling of this test silently stops testing.
 *
 * Integer arithmetic carries no such assumption, so this keeps working. The
 * memcpy is the well-defined spelling of the type pun and compiles to a
 * register move.
 */
static inline bool isNotFinite(float x) {
    uint32_t u;
    memcpy(&u, &x, sizeof u);
    return (u & 0x7F800000u) == 0x7F800000u;
}

/**
 * Flush-to-zero and default-NaN for the length of one render, and the caller's
 * mode back afterwards.
 *
 * FZ is wanted because the tail decays geometrically into the subnormal range,
 * where the scalar VFP paths (the colour biquads, the band-split filters) run
 * far slower than on normal numbers; NEON already flushes on ARMv7, VFP does
 * not unless asked.  DN is wanted so a NaN cannot carry an odd payload around
 * the network before the watchdog sees it.
 *
 * Two things this used to get wrong, both invisible on the bench because the
 * host build compiles this out:
 *
 *  - It set bit 22 for DN.  On ARMv7 DN is bit 25; bits 23:22 are RMode, and
 *    bit 22 alone selects round-towards-plus-infinity.  Measured on the ARM
 *    build under QEMU, FPSCR read 0x0140xxxx after a render: FZ plus RP.
 *
 *  - It never put anything back.  The render callback runs on the drumlogue's
 *    audio thread, which every other unit and the firmware's own engine share,
 *    so from the first block after this unit was selected every scalar float
 *    operation on that thread -- the synth's, the master FX's, the firmware's
 *    mixer -- rounded up instead of to nearest, until a power cycle.  No unit
 *    owns that thread's arithmetic; this one now only borrows it.
 *
 * Only the FZ and DN bits are restored, so the condition and cumulative
 * exception flags the render actually produced are left as they are.
 */
struct AudioFpuScope {
#if defined(__arm__) && defined(__ARM_FP)
    static constexpr uint32_t kFZ = 1u << 24;
    static constexpr uint32_t kDN = 1u << 25;
    uint32_t prev;
    AudioFpuScope() {
        __asm__ volatile("vmrs %0, fpscr" : "=r"(prev) : : "memory");
        const uint32_t want = prev | kFZ | kDN;
        if (want != prev) __asm__ volatile("vmsr fpscr, %0" : : "r"(want) : "memory");
    }
    ~AudioFpuScope() {
        uint32_t now;
        __asm__ volatile("vmrs %0, fpscr" : "=r"(now) : : "memory");
        const uint32_t restored = (now & ~(kFZ | kDN)) | (prev & (kFZ | kDN));
        if (restored != now) __asm__ volatile("vmsr fpscr, %0" : : "r"(restored) : "memory");
    }
#endif
};

// ============================================================================
// Hall routing (PILL=5): the cinema preset's early reflections and diffusion
// ============================================================================
// A drum in a big hall is heard as three things the FDN alone does not make:
// a dense cluster of early reflections over the first ~100 ms, DIFFERENT in
// each ear (that difference is what reads as space; the same delays summed in
// one channel read as a flanger); a tail whose density builds after the hit
// rather than starting at full (the bloom); and a darker top as the room
// absorbs it.  PILL=5 is the full 8-channel network plus:
//   - the stage's input cut below 150 Hz (HALL_IN_HP_*: a reverb send's low
//     cut, so a kick's or a taiko's sub does not ring for seconds);
//   - 16 reflections a side off the pre-delayed input, 7-95 ms, louder early
//     (exp(-t / 45 ms)), each side its own pattern;
//   - two Schroeder all-passes a side that smear each reflection into a wash,
//     and a one-pole at 5.5 kHz (the walls' absorption);
//   - the network fed through four all-passes in series, from the input AND
//     the reflections, so the tail's density builds as the room fills.
// The reflections join the wet output after WIDE (they are already
// decorrelated); hallBlend fades the whole stage in and out over a PILL
// change, and at 0 none of it runs.
// (its constants: constants.h, "Hall routing")

// The reflection pattern (drawn once: the prototype's seed), in samples at
// 48 kHz, gains normalised to unit energy a side.
static const uint32_t k_hall_er_delay_l[HALL_ER_TAPS] = {
    340, 413, 499, 715, 960, 1133, 1312, 1521, 1825, 2182, 2519, 2880, 3136, 3489, 3894, 4325};
static const float k_hall_er_gain_l[HALL_ER_TAPS] = {
    0.43345f, 0.36495f, 0.34431f, 0.39167f, 0.28480f, 0.23409f, 0.29560f, 0.24954f,
    0.17153f, 0.13275f, 0.15978f, 0.13633f, 0.09944f, 0.10603f, 0.07069f, 0.06431f};
static const uint32_t k_hall_er_delay_r[HALL_ER_TAPS] = {
    282, 388, 543, 686, 878, 1056, 1403, 1656, 1814, 2204, 2536, 2785, 3194, 3506, 3905, 4286};
static const float k_hall_er_gain_r[HALL_ER_TAPS] = {
    0.39762f, 0.34879f, 0.33280f, 0.29140f, 0.27922f, 0.23030f, 0.32620f, 0.29345f,
    0.27278f, 0.19673f, 0.14143f, 0.14783f, 0.15387f, 0.12197f, 0.06836f, 0.05342f};
// The diffusers: 2.9 / 4.3 ms (left), 3.3 / 4.9 ms (right), then 4.77, 3.59,
// 12.73 and 9.31 ms in series on the tail's input (Dattorro's input
// diffusion lengths, with his 0.75 / 0.625 gains), then 5.5 / 8.3 ms (left)
// and 6.5 / 9.5 ms (right) on the tail's output.
//
// Why the output needs its own: the network's taps sum each bank after the
// Hadamard, and the one injected channel whose column reaches either output on
// the first pass (channel 0) reaches both alike, so the tail's first echo,
// 42 ms after its input, is the same in both speakers — 0.89 L/R correlation
// over 40-100 ms on a stick click, a centred slap the drums sit on.  Fed as
// hot as cinema feeds it, that echo is as loud as the reflections.  Two
// all-passes a side, different on each, take it to 0.2 and below, and the
// tail after it from -0.3..-0.5 (in anti-phase) to about 0.
static const uint32_t k_hall_ap_delay[HALL_AP_COUNT] = {139, 206, 158, 235, 229, 172, 611, 447,
                                                        263, 397, 311, 457};
static const float    k_hall_ap_gain[HALL_AP_COUNT]  = {0.6f, 0.6f, 0.6f, 0.6f, 0.75f, 0.75f, 0.625f, 0.625f,
                                                        0.6f, 0.6f, 0.6f, 0.6f};
static_assert(4325 < HALL_ER_SIZE && 611 < HALL_AP_SIZE, "hall lines too short for their taps");

static_assert(PINGPONG_MAX_MS * 0.001f * PINGPONG_MAX_SPREAD * 48000.0f + 64.0f
                  < (float)BUFFER_SIZE,
              "delay ring buffer is too small for the longest ping-pong bounce");

/**
 * OPTIMIZED: Interleaved frame structure for vld4q_f32
 * Stores all 8 FDN channels at a single time position
 * Format: [ch0, ch1, ch2, ch3, ch4, ch5, ch6, ch7]
 */
typedef struct __attribute__((aligned(16))) {
    float samples[FDN_CHANNELS];  // All 8 channels at this time position
} interleaved_frame_t;

typedef enum {
    k_foresta,
    k_tempio,
    k_labirinto,
    k_esotico,
    k_stellare,
    k_cinema,
    k_preset_number,
} preset_numer_t;


enum parameterState {
  k_paramProgram = 0,
  k_time, k_low, k_high, k_damp,
  k_wide, k_diffusion, k_pill, k_shimmer_freq,
  k_pre_delay, k_vibr, k_bounce, k_bounce_sync,
  k_total
};

// Note divisions the ping-pong bounce can lock to, as a fraction of a quarter
// note. With SYNC off BNCE sets the bounce time directly in milliseconds; with
// it on the host tempo does, and BNCE is ignored. 1/8 dotted is the classic
// ping-pong delay setting — it lands off the beat and pulls against the pattern.
typedef enum {
    k_sync_off = 0,
    k_sync_16th,
    k_sync_8th_triplet,
    k_sync_8th,
    k_sync_8th_dotted,
    k_sync_quarter,
    k_sync_count,
} bounceSync_t;

static const float k_bounce_sync_beats[k_sync_count] =
    {0.0f, 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f};

static const char *k_bounce_sync_names[k_sync_count] __attribute__((unused)) =
    {"OFF", "1/16", "1/8T", "1/8", "1/8.", "1/4"};

static const char *k_preset_names[k_preset_number] __attribute__((unused)) =
    {"foresta", "tempio", "labirinto", "esotico", "stellare", "cinema"};
// ============================================================================
// Factory Presets
// ============================================================================
// SYNC is 0 (off) on every preset: a preset should sound the same whatever the
// project tempo is, so locking the bounce to the transport is opt-in.
//    {PRESET,  TIME, LOW, HIGH, DAMP, WIDE, DFSN, PILL, SHMR, PDLY, VIBR, BNCE, SYNC}
static const int32_t k_presets[k_preset_number][k_total] = {
    // 0: foresta - mellow, sparse, "wood" (warm lows, short, moderate decay)
    {k_foresta,   50,  60,   40,  220,   90,   50,    3,    0,    40,  15,  180,    0},
    // 1: tempio  - sombre, "stone" (heavy lows, long, dark, 6-ch)
    {k_tempio,    70,  80,   25,  150,  150,   80,    2,   10,   10,  10,  180,    0},
    // 2: labirinto - glassy tail bouncing between the speakers every BNCE ms
    {k_labirinto, 65,  50,   55,  510,  150,   50,    1,    0,   10,  30,  190,    0},
    // 3: esotico - microtonal echoes on non-Western scale
    {k_esotico,   58,  30,   80,  800,  80,    50,    4,    45,    0,  30,  180,    0},
    // 4: stellare - long, subtle, "spacey" shimmer (8-ch + shimmer)
    {k_stellare,  90,  70,   80,  520,  190,   8,    4,   35,   20,   5,  180,    0},
    // 5: cinema  - a scoring stage for drums (hall routing, PILL=5): 2.3 s mid,
    //    lows x1.05 and highs x0.94 either side of 250 Hz, the wood colour's
    //    gentle low-pass (~7.8 kHz here, darker as DAMP goes up), 22 ms
    //    pre-delay, early reflections, the send cut below 150 Hz
    {k_cinema,    62,  55,   45,   25,  140,   50,    5,    0,   22,  10,  180,    0},
};

// ============================================================================
// NEON helper: 4x4 float matrix transpose.
// Swaps the [channel][time] <-> [time][channel] layout for a group of 4
// channels. Used to run the per-channel IIR filters (sequential in time,
// independent across channels) 4-wide instead of one channel at a time.
// The operation is its own inverse, so the same routine transposes both ways.
// ============================================================================
static inline void neon_transpose4(const float32x4_t* in, float32x4_t* out) {
    float32x4x2_t a = vtrnq_f32(in[0], in[1]);
    float32x4x2_t b = vtrnq_f32(in[2], in[3]);
    out[0] = vcombine_f32(vget_low_f32(a.val[0]),  vget_low_f32(b.val[0]));
    out[1] = vcombine_f32(vget_low_f32(a.val[1]),  vget_low_f32(b.val[1]));
    out[2] = vcombine_f32(vget_high_f32(a.val[0]), vget_high_f32(b.val[0]));
    out[3] = vcombine_f32(vget_high_f32(a.val[1]), vget_high_f32(b.val[1]));
}

// ============================================================================
// Main Class
// ============================================================================

class NeonAdvancedLabirinto {
    // Material colour modes, and one stage's worth of the coefficients and
    // filter states that realise them. Declared up here rather than down with
    // the rest of the data because applyColour4() takes a set by reference: the
    // engine keeps two, the live one and the one being faded out across a mode
    // change.
    //
    // kFilterCrystal: bright allpass-like character for esotico (medium-Q
    // bandpass centred higher than metal, giving a shimmering/glassy
    // microtonal colour).
    enum FilterMode { kFilterWood, kFilterStone, kFilterMetal, kFilterCrystal, kFilterNoise };

    struct colourSet_t {
        FilterMode mode;
        float a0, a1, a2, b1, b2;   // shared biquad coefficients
        // __restrict: these always point at the engine's own state arrays, which
        // never alias the caller's block of samples. Without it the compiler has
        // to reload the coefficients after every store.
        float *__restrict fs1, *__restrict fs2;   // biquad z^-1 / z^-2, per channel
        float *__restrict metal;                  // metal comb z^-1
        float *__restrict allpass;                // crystal allpass state
    };

public:
    /*===========================================================================*/
    /* Lifecycle Methods */
    /*===========================================================================*/

    NeonAdvancedLabirinto()
        : sampleRate(48000.0f)
        , writePos(0)
        , decay(0.5f)
        , diffusion(0.3f)
        , modDepth(0.1f)
        , targetModDepth(0.1f)
        , modRate(0.5f)
        , width(1.0f)
        , targetWidth(1.0f)
        , dampingCoeff(0.5f)
        , targetDampingCoeff(0.5f)
        , lowDecayMult(1.0f)
        , highDecayMult(0.5f)
        , initialized(false)
        , pillar_(3)
        , pingPong_(false)
        , pingPongBlend(0.0f)
        , bankSeed_(2463534242U), bankCountdown_(0.0f), bankTarget_(0.0f), bankSwing_(0.0f)
        , shimmerDepth_(0.0f)
        , targetShimmerDepth_(0.0f)
        , shimmerPhase_(0.0f)
        , shimmerFreq_ (35.0f)
        , preDelayWritePos(0)
        , currentPreDelaySamples(0.0f)
        , targetPreDelaySamples(0.0f)
        , currentPreset(-1)
        , lfoSpeed(1.0f)
        , randomLfoValue(0.0f)
        , randomLfoCounter(0)
        , randomLfoPeriodBlocks(48000 / NEON_LANES)   // 1 Hz at 48 kHz
        , smoothedLfoValue(0.0f)
        , filterMode(kFilterWood)
        , noiseSeed(132465798U)
        , noiseColour(2.0f)
        , noiseGain(0.0f)
        , noiseEnvelope(0.0f)
        , bounceTimeMs(180.0f)
        , bounceFreeMs(180.0f)
        , bounceSync_(k_sync_off)
        , tempoBpm(120.0f)
        , unifiedDecay(0.5f)
        , meanDelay(0.1415f)
        , filterUpdateCounter(0)
        , baseFc(1000.0f)
        , targetBaseFc(1000.0f)
        , lowBandGain(0.5f),  targetLowBandGain(0.5f)
        , highBandGain(0.5f), targetHighBandGain(0.5f)
        , inputDrive(0.4f),   targetInputDrive(0.4f)
        , outputMakeup(1.0f), targetOutputMakeup(1.0f) {

        updateDelayTimes();
        for (int i = 0; i < FDN_CHANNELS; i++)
            delayTimes[i] = targetDelayTimes[i];
        updateDecayGains();
        snapGains();   // nothing is sounding yet, so start on the targets

        for (int i = 0; i < FDN_CHANNELS; i++) {
            filterState1[i] = 0.0f;
            filterState2[i] = 0.0f;
        }

        // Initialize filter states
        memset(lpfState, 0, sizeof(float) * FDN_CHANNELS);
        memset(metalState, 0, sizeof(float) * FDN_CHANNELS);
        memset(crystalAPState, 0, sizeof(float) * FDN_CHANNELS);
        // The outgoing colour is only read while colourXfade < 1, which cannot
        // happen before setFilterType() has filled it, but leave nothing unset.
        colourModeOld = filterMode;
        crossPillarOld = pillar_;
        monoFold = 0.0f;
        for (int i = 0; i < FDN_CHANNELS; i++) mixWeight[i] = 1.0f;
        oldA0 = oldA1 = oldA2 = oldB1 = oldB2 = 0.0f;
        memset(oldFilterState1,   0, sizeof(oldFilterState1));
        memset(oldFilterState2,   0, sizeof(oldFilterState2));
        memset(oldMetalState,     0, sizeof(oldMetalState));
        memset(oldCrystalAPState, 0, sizeof(oldCrystalAPState));
        updateFilterCoeffs();

    }

    ~NeonAdvancedLabirinto() {
    }

    /**
     * Initialize the reverb with proper memory alignment
     * @return true if initialization successful
     */
    bool init() {

        // Clear buffer
        clear();

        // Initialize Cochrane Microtonal Shimmer (18-EDO Scale)
        initMicrotonalShimmer();

        // set state variables
        initialized = true;
        return true;
    }

    /**
     * Clear all delay lines and filter states
     */
    void clear() {
        // All-zero bits is 0.0f in IEEE 754, so one memset beats 65536 vector
        // stores here — and this runs on unit_reset()/unit_suspend(), not only
        // at startup.
        memset(delayLine, 0, sizeof(delayLine));

        writePos = 0;


        memset(metalState, 0, sizeof(float) * FDN_CHANNELS);
        memset(crystalAPState, 0, sizeof(float) * FDN_CHANNELS);
        // Reset filter states
        memset(lpfState, 0, sizeof(float) * FDN_CHANNELS);
        for (int i = 0; i < FDN_CHANNELS; i++) {
            filterState1[i] = 0.0f;
            filterState2[i] = 0.0f;
        }

        // Reset pre delay line
        memset(preDelayBuffer, 0, sizeof(preDelayBuffer));
        preDelayWritePos = 0;
        clearHall();
        hallRunning = false;
        // Restart the modulation LFOs from their staggered phases. This used to
        // zero the per-channel *rates* along with the phases, and only init()
        // ever wrote them back -- so every unit_reset(), every unit_suspend()
        // and every watchdog trip left all eight channels with a rate of zero:
        // no swirl on any preset, and esotico's 18-EDO Doppler shimmer, the
        // thing that preset is, frozen until the unit was reloaded. The rates
        // are constants of the sample rate, not state; rebuilding them here is
        // the same table init() builds.
        initMicrotonalShimmer();
        activeSampleCount = 0;
        // Snap the slewed delay lengths and gains to their targets so a reset
        // does not glide in from wherever the previous patch left them.
        snapDelayTimes();
        snapGains();
        // Reset LFO
        randomLfoCounter = 0;
        randomLfoValue = 0.0f;
        filterUpdateCounter = 0;

        // Reset noise
        for (int i = 0; i < FDN_CHANNELS; i++) {
            noiseStates[i] = 0.0f;
            noiseStates2[i] = 0.0f;
        }
        noiseEnvelope = 0.0f;
    }

    /*===========================================================================*/
    /* Delay network geometry */
    /*===========================================================================*/

    /**
     * Pick the delay-line lengths for the current routing mode.
     *
     * Normal modes use the prime-ish spread that gives a dense, smooth tail.
     *
     * Ping-pong (PILL=1) needs the two banks to hand energy back and forth on a
     * regular beat, so both banks are clustered around the same bounce time with
     * only a small spread for diffusion. Bank A (channels 0-3, panned left) and
     * bank B (channels 4-7, panned right) are interleaved around that centre so
     * each hop takes about one bounce time in either direction.
     */
    void updateDelayTimes() {
        if (pillar_ == 1) {
            const float t = bounceTimeMs * 0.001f;
            // +-11% spread inside each bank: enough diffusion to avoid a flutter
            // echo, tight enough that the bank as a whole arrives together.
            static const float spread[FDN_CHANNELS] = {
                0.890f, 0.963f, 1.037f, 1.110f,             // bank A (left)
                0.926f, 1.000f, 1.074f, PINGPONG_MAX_SPREAD  // bank B (right)
            };
            for (int i = 0; i < FDN_CHANNELS; i++)
                targetDelayTimes[i] = t * spread[i];
        } else {
            static const float baseDelays[FDN_CHANNELS] = {
                0.0421f, 0.0713f, 0.0987f, 0.1249f,
                0.1571f, 0.1835f, 0.2127f, 0.2413f
            };
            for (int i = 0; i < FDN_CHANNELS; i++)
                targetDelayTimes[i] = baseDelays[i];
        }

        float sum = 0.0f;
        for (int i = 0; i < FDN_CHANNELS; i++) sum += targetDelayTimes[i];
        meanDelay = sum / (float)FDN_CHANNELS;
        updateDecayGains();
    }

    /**
     * Derive the per-pass feedback gains from the requested RT60.
     *
     * TIME sets a real mid-band RT60 (RT60_MIN_S..RT60_MAX_S). A signal makes
     * 1/meanDelay trips round the network per second, so the gain that decays it
     * by 60 dB in rt60 seconds is 10^(-3 * meanDelay / rt60).
     *
     * LOW and HIGH then stretch or shorten that RT60 per band (1.0 = neutral at
     * their centre position), and the band split happens on the DAMP crossover
     * inside the feedback loop. Previously both simply scaled the loop gain by
     * sqrt(low*high) <= 1, so mid settings always shortened the tail.
     */
    void updateDecayGains() {
        const float rt60 = RT60_MIN_S * fasterpowf(RT60_RATIO, decay);
        const float gMid = fasterpowf(10.0f, -3.0f * meanDelay / rt60);

        // Everything else in the loop that is not unity: cross-feedback raises
        // the eigenvalue to ~(1+crossGain), and some colour stages peak above 1
        // at their resonance. Divide the requested gain by that so the *total*
        // round trip is gMid and the RT60 actually comes out where TIME asked.
        // (Subtracting the cross-feedback instead, as before, left a per-pass
        // gain of 0.88*1.10 = 0.97 at long TIME settings — a 30 s tail from a
        // control that claims 10 s, and only a hair away from self-oscillation.)
        const float loopExtra = (1.0f + effectiveCrossGain()) * colourPeakGain();
        // 0.985 rather than 1.0: the dark modes get extra loss for free from
        // their lowpass, but crystal and noise have a genuinely unity-gain loop,
        // so without a margin here a long TIME plus a busy pattern piles up
        // until the saturator is the only thing holding it.
        const float ceiling   = 0.985f / loopExtra;

        // g^(1/mult): mult > 1 lengthens that band's RT60, mult < 1 shortens it.
        const float g = gMid / loopExtra;
        targetLowBandGain  = fminf(ceiling, fasterpowf(g, 1.0f / lowDecayMult));
        targetHighBandGain = fminf(ceiling, fasterpowf(g, 1.0f / highDecayMult));
        unifiedDecay = fminf(0.995f, gMid);   // total round-trip gain, for drive

        // How hard to drive the network. A long tail recirculates more, so some
        // compensation is needed or TIME doubles as a volume control; but full
        // (1-g) normalisation is too much — it made a short reverb 5x louder at
        // the onset than a long one. (1-g^2)^0.4 splits the difference: the
        // onset drops a little as the tail lengthens, total energy rises a
        // little, which is how a bigger room actually behaves.
        const float gg = fminf(0.999f, unifiedDecay);
        targetInputDrive = fmaxf(0.14f, 0.55f * fasterpowf(1.0f - gg * gg, 0.4f));
    }

    /**
     * Bank-to-bank bleed for ping-pong, and plain cross-feedback for every other
     * routing mode.
     *
     * The bleed is what stops the quiet side going silent between bounces, but
     * it accumulates once per trip round the network — so at a fast bounce time
     * the tail makes twice as many trips per second and the alternation washes
     * out twice as fast. Scaling the bleed with the bounce time keeps the amount
     * of leakage *per second* roughly constant, so BNCE stays a crisp ping-pong
     * across its whole range instead of only at the slow end.
     */
    float effectiveCrossGain() const {
        if (pillar_ != 1) return crossGain[pillar_];
        return fmaxf(0.04f, fminf(0.16f, crossGain[1] * bounceTimeMs * (1.0f / 190.0f)));
    }

    /**
     * Worst-case gain the per-mode colour stage adds inside the feedback loop.
     * Used to keep the loop bounded whatever TIME asks for.
     */
    /**
     * Peak magnitude the colour stage can reach, which the loop gain is divided
     * by so the *total* round trip is what TIME asked for.
     *
     * These are measured, not reasoned about, because reasoning about them got
     * it wrong: crystal was estimated at 1.09 from the bandpass peak alone, and
     * the stage actually reaches 1.450. A third of excess gain at the resonant
     * frequency does not show up as a slightly long tail — past a certain TIME
     * the round trip exceeds unity there and esotico self-oscillates. It stayed
     * hidden because the output limiter holds the howl at the ceiling, so every
     * check that asked "is it bounded" said yes: at TIME=100 a single hit decayed
     * for four seconds, turned around, and sat at 0.86 flat-topping 54% of its
     * samples for as long as you left it.
     *
     * Verified by test_colour_peak_gain_is_not_understated(), which sweeps the
     * real stage and fails if any mode returns less than it can produce. The
     * values are flat across the DAMP range: each mode is a fixed-Q design, so
     * moving fc moves the peak without changing its height.
     */
    float colourPeakGain() const {
        switch (filterMode) {
            // CRYSTAL_RESONANCE * a Q=1.2 bandpass summed onto a unity dry
            // path. The bandpass itself peaks at very close to 1.0, so the sum
            // peaks at 1 + CRYSTAL_RESONANCE.
            case kFilterCrystal: return 1.0f + CRYSTAL_RESONANCE;
            // The comb is normalised to unity peak, but only to within the
            // approximation of its 1/1.18 constant; it measures 1.030.
            case kFilterMetal:   return 1.03f;
            // Not a filter peak: the noise generator adds energy the loop gain
            // knows nothing about, so this stays a deliberate headroom margin.
            case kFilterNoise:   return 1.05f;
            default:             return 1.0f;   // wood and stone are lowpasses
        }
    }

    /*===========================================================================*/
    /* Parameter Setters/Getters */
    /*===========================================================================*/
    inline int getPreset() {
        return currentPreset;
    }

    inline void loadPreset(int32_t value) {
        if (currentPreset != value) {
            setFilterType(value);
            for (uint8_t i = 0; i < k_total; i++) {
                setParameter(i, k_presets[value][i]);
            }
            // DAMP is applied before DFSN in the loop above, so the noise gain
            // it derives from `diffusion` was computed from the previous
            // preset's value. Re-apply it now that everything else is in place.
            setDamping((float)params_[k_damp] * 10.0f);
        }
    }

    inline int32_t getParameterValue(uint8_t index) {
        if (index >= k_total) return -1;    // invalid value
        return params_[index];
    }

    inline void setParameter(uint8_t index, int32_t value) {
        if (index >= k_total) return;
        params_[index] = value;   // store into local DB

        switch (index) {
        case k_paramProgram:
          if (currentPreset != value) loadPreset(value);
            break;
        case k_time: // TIME  1..100 → decay 0.01..0.99
            setDecay(0.01f + (value - 1) / 99.0f * 0.98f);
            break;
        case k_low: // LOW  1..100 → low-freq decay multiplier
            setLowDecay((float)value);
            break;
        case k_high: // HIGH  1..100 → high-freq decay multiplier
            setHighDecay((float)value);
            break;
        case k_damp: // DAMP  20..1000 (×10 → 200..10000 Hz)
            setDamping((float)value * 10.0f);
            break;
        case k_wide: // WIDE  0..200 → stereo width 0.0..2.0
            setWidth(value * 0.01f);
            break;
        case k_diffusion: // DFSN  0..100 → diffusion 0.0..1.0
            setDiffusion(value * 0.01f);
            break;
        case k_pill: // PILL  0..4  - pillar routing mode
            setPillar(value);
            break;
        case k_shimmer_freq: // SHMR  0..100  - shimmer frequency
            setShimmerFreq(value);
            break;
        case k_pre_delay: // PDLY 0..200 ms
            setPreDelay((float)value);
            break;
        case k_vibr:
            // value 1..30 → 0.1..3.0 Hz
            setLfoSpeed(value * 0.1f);
            updateModRate();
            break;
        case k_bounce: // BNCE 60..500 ms - ping-pong bounce time
            setBounceTime(value);
            break;
        case k_bounce_sync: // SYNC 0..5 - lock the bounce to a note division
            setBounceSync(value);
            break;
        default:
        break;
        }
    }
    void setDecay(float d) {
        decay = fmaxf(0.0f, fminf(0.99f, d));
        updateDecayGains();
    }
    void setDiffusion(float d) {
        diffusion = fmaxf(0.0f, fminf(1.0f, d));
        if (filterMode == kFilterNoise) {
            // Map to 0=Brown, 1=Pink, 2=White, 3=Blue, 4=Violet, 5=Grey
            noiseColour = diffusion * 5.999f;
        }
        updateModDepth();
    }

    /**
     * Recompute everything derived from PILL and DFSN: the delay-modulation
     * depth, the shimmer re-injection gain, and the modulation rate that scales
     * with the depth.
     *
     * Both inputs feed all three, so both setters have to run the whole chain.
     * setPillar() used to read modDepth to derive shimmerDepth_ one line
     * *before* recomputing modDepth, so the shimmer gain came from the mode you
     * had just left; and setDiffusion() touched neither shimmerDepth_ nor
     * modRate, so DFSN did not move the shimmer at all and the modulation rate
     * kept a stale value until VIBR or PILL was next touched.
     */
    void updateModDepth() {
        // Ping-pong keeps the depth low: heavy delay-time wobble smears the
        // bounce it exists to make audible.
        const float pillarDepth = (pillar_ == 0) ? 0.6f :
                                  (pillar_ == 1) ? 0.15f :
                                  (pillar_ == 2) ? 0.2f : 0.1f;
        setModDepth(pillarDepth * diffusion);
        targetShimmerDepth_ = (pillar_ == 4) ? 0.4f * targetModDepth : 0.0f;
        updateModRate();
    }

    /**
     * Set pillar count / routing mode.
     *
     * 0 = sparse  (only 2 channels reach output - large sparse room feel)
     * 1 = ping-pong (4 channels, alternating L/R - bouncing stereo echo)
     * 2 = stone    (6 channels - sombre, dense)
     * 3 = full     (all 8 channels - full FDN, default)
     * 4 = shimmer  (all 8 channels + subtle frequency-modulated re-injection)
     * 5 = hall     (all 8 channels + early reflections and input diffusion:
     *               the cinema preset; see "Hall routing" at the top)
     */
    void setPillar(int value) {
        const int wasPillar = pillar_;
        pillar_       = std::max(0, std::min(value, (int)k_pillar_count - 1));
        if (pillar_ != wasPillar) { crossPillarOld = wasPillar; crossXfade = 0.0f; }
        pingPong_     = (pillar_ == 1);
        shimmerPhase_ = 0.0f;
        updateModDepth();     // depth, shimmer gain and mod rate all follow PILL
        updateDelayTimes();   // ping-pong uses its own bank geometry
    }
    void setModDepth(float d) { targetModDepth = fmaxf(0.0f, fminf(1.0f, d)); }
    void setModRate(float r) { modRate = fmaxf(0.1f, fminf(10.0f, r)); }
    // Recomputes modRate from scratch using current lfoSpeed and modDepth.
    // Uses a fixed base rate of 1.0 Hz so the result is always deterministic
    // regardless of how many times this is called.
    void updateModRate() { modRate = fmaxf(0.1f, fminf(10.0f, lfoSpeed * targetModDepth)); }
    // WIDE. Applied to the mid/side split at the output of both the vector and
    // the scalar path. Note it has no effect at PILL=0, which folds to mono.
    void setWidth(float w) { targetWidth = fmaxf(0.0f, fminf(2.0f, w)); }
    // 3 Hz to 8 Hz: Creates Cochrane's "microtonal beating" — a nervous, spicy, disconcerting chorusing.
    // 20 Hz to 55 Hz: Creates the "low pitching" cascade — thick, dark, metallic undertones that dive deeper as the reverb decays.
    void setShimmerFreq(float value) {
        // Normalize UI value to 0.0 -> 1.0
        float norm = fmaxf(0.0f, fminf(1.0f, (float)value * 0.01f));

        // Exponential mapping: min * (max/min)^norm
        // 3.0f * (55.0 / 3.0)^norm
        shimmerFreq_ = 3.0f * fasterpowf(FREQ_MAX_DIV_MIN, norm);
    }
    float getShimmerFreq() { return shimmerFreq_; }

    /**
     * Ping-pong bounce time in milliseconds (PILL=1). Sets how long the tail
     * spends on one side before crossing to the other; the value is the
     * delay-line length of a bank, so it is a real time, not an abstract index.
     * Ignored by the other routing modes, which have no banks to swap, and
     * overridden while SYNC is locking the bounce to the host tempo.
     */
    void setBounceTime(int32_t ms) {
        bounceFreeMs = (float)ms;
        applyBounceTime();
    }

    /**
     * Lock the bounce to a note division of the host tempo, or 0 to leave it on
     * the BNCE millisecond value. On a drum machine this is what makes the
     * ping-pong part of the pattern rather than drifting against it.
     */
    void setBounceSync(int32_t value) {
        bounceSync_ = (value < 0) ? 0
                    : (value >= (int32_t)k_sync_count) ? (int)k_sync_count - 1
                    : (int)value;
        applyBounceTime();
    }

    /**
     * Host tempo, in the SDK's fixed point format: BPM integer in the upper 16
     * bits, fraction in the lower 16.
     *
     * The SDK warns this can be called very often when externally synced, so it
     * returns immediately unless the tempo actually moved and the bounce is
     * actually following it — recomputing the bank geometry on every call would
     * put the delay-time slew into a permanent glide.
     */
    void setTempo(uint32_t tempo) {
        const float bpm = (float)tempo * (1.0f / 65536.0f);
        if (bpm < 1.0f || bpm == tempoBpm) return;
        tempoBpm = bpm;
        if (bounceSync_ != k_sync_off) applyBounceTime();
    }

    /**
     * Resolve the bounce time from whichever source owns it, clamp it to what
     * the delay lines can hold, and re-cut the bank geometry.
     *
     * A tempo slow enough to put the division past PINGPONG_MAX_MS just clamps:
     * a quarter note at 60 BPM is 1000 ms and the buffer holds 500, so the
     * bounce stops tracking rather than folding to something arbitrary.
     */
    void applyBounceTime() {
        float ms = bounceFreeMs;
        if (bounceSync_ > (int)k_sync_off && bounceSync_ < (int)k_sync_count)
            ms = (60000.0f / tempoBpm) * k_bounce_sync_beats[bounceSync_];
        bounceTimeMs = fmaxf(PINGPONG_MIN_MS, fminf(PINGPONG_MAX_MS, ms));
        if (pillar_ == 1) updateDelayTimes();
    }
    void setPreDelay(float ms) {
        // Clamp against the buffer rather than a magic 340 ms, keeping a block
        // of margin so the read pointer can never overtake the write head.
        const float maxSamples = (float)(PREDELAY_BUFFER_SIZE - 4 * NEON_LANES);
        targetPreDelaySamples =
            fmaxf(0.0f, fminf(maxSamples, ms * sampleRate * 0.001f));
    }
    void setDamping(float freqHz) {
        freqHz = fmaxf(200.0f, fminf(10000.0f, freqHz));
	    // omega = 2π * fc / fs;  coeff ≈ 1 - omega  (first-order approx)
        float omega = 2.0f * (float)M_PI * freqHz / sampleRate;
        targetDampingCoeff = e_expff(-omega);
        updateFilterCoeffs();   // recalc wood/stone/metal filters
        updateBaseFc();
        if (filterMode == kFilterNoise) {
            // Scale factor: steady-state noise level = noiseGain per channel.
            // Was 0.05 which made stellare's coloured noise ~0.005 = inaudible.
            // 0.35 makes it a usable wash; recirculation + soft-sat keep it bounded.
            noiseGain = diffusion * targetDampingCoeff * 0.35f;
        }
    }

    /**
     * Low-frequency RT60 multiplier, relative to the mid-band RT60 set by TIME.
     * 1..100 → 0.51..1.50, i.e. neutral (1.0) at the centre of the range so a
     * mid setting neither lengthens nor shortens the tail.
     */
    void setLowDecay(float value) {
        lowDecayMult = 0.5f + value * 0.01f;
        updateDecayGains();
    }

    /**
     * High-frequency RT60 multiplier, relative to the mid-band RT60. Same
     * neutral-at-centre mapping, slightly wider so a bright tail can outlast the
     * mids: 1..100 → 0.41..1.60. Higher value = brighter, longer treble tail.
     */
    void setHighDecay(float value) {
        highDecayMult = 0.4f + value * 0.012f;
        updateDecayGains();
    }

    /**
     * @brief Set the Lfo Speed object for modulation 0.1Hz -> 3Hz
     *
     * @param speedHz
     */
    void setLfoSpeed(float speedHz) {
        lfoSpeed = fmaxf(0.1f, fminf(3.0f, speedHz));
        // The counter is ticked once per NEON block, not once per sample, so the
        // period has to be in blocks. It was in samples, which made VIBR run four
        // times slower than the panel says: the advertised 0.1-3.0 Hz was really
        // delivering 0.025-0.75 Hz. (The other per-block smoothers in this file —
        // noiseEnvelope, DELAY_SLEW_COEFF — already account for the block rate.)
        randomLfoPeriodBlocks = (int)(sampleRate / lfoSpeed / (float)NEON_LANES);
        if (randomLfoPeriodBlocks < 1) randomLfoPeriodBlocks = 1;
    }

    void setFilterType(int preset) {
        currentPreset = preset;   // Fix: currentPreset must track the active preset
        // Capture the outgoing colour before anything moves: the coefficients
        // still describe the mode that is on its way out, and its filter states
        // are mid-tail. applyChannelFilters4Group() keeps running it against
        // this frozen copy while colourXfade brings the new one in.
        const FilterMode was = filterMode;
        switch (preset) {
            case k_foresta:    filterMode = kFilterWood;    break;
            case k_tempio:     filterMode = kFilterStone;   break;
            case k_labirinto:  filterMode = kFilterMetal;   break;  // glassy high-Q bandpass
            case k_esotico:    filterMode = kFilterCrystal; break;  // bright allpass-like shimmer
            case k_stellare:   filterMode = kFilterNoise;   break;
            case k_cinema:     filterMode = kFilterWood;    break;  // a gentle low-pass: the hall's air
            default:           filterMode = kFilterWood;    break;
        }
        // Per-mode wet makeup. The dark LPF modes (wood/stone) and the noise mode
        // produce far less output than the resonant metal/crystal modes, so they
        // are leveled up here.
        //
        // Re-derived once the stereo tap stopped summing the injected input:
        // that copy of the dry signal was a large part of what these were
        // levelling against, so with it gone every mode came out quieter, and
        // stone came out quieter still because PILL=2 now splits its six
        // channels three and three instead of four and two. Measured to put the
        // five presets within about a decibel of each other at their defaults.
        //
        // Crystal got a further push on top of that parity pass. esotico's
        // default is voiced short and low-band-light (TIME 58, LOW 0.8x) so the
        // tail stays airy rather than boomy on the cymbals/hats/metallic
        // percussion it's aimed at — but that same shaping makes it read as
        // quieter than the others on real material even though its peak is
        // matched on a single transient. Raising TIME/LOW/DAMP would fix the
        // loudness by fighting the shimmer character; raising the makeup here
        // instead keeps the decay shape and just turns the whole preset up.
        switch (filterMode) {
            case kFilterWood:    targetOutputMakeup = 3.5f; break;  // foresta
            case kFilterStone:   targetOutputMakeup = 3.9f; break;  // tempio (darkest)
            case kFilterMetal:   targetOutputMakeup = 2.2f; break;  // labirinto (tamed)
            case kFilterCrystal: targetOutputMakeup = 5.5f; break;  // esotico (boosted further, see above)
            case kFilterNoise:   targetOutputMakeup = 3.2f; break;  // stellare
            default:             targetOutputMakeup = 2.8f; break;
        }
        // cinema shares wood's colour but not its level: its tail is longer and
        // its reflections are added on top (HALL_ER_LEVEL).
        if (preset == k_cinema) targetOutputMakeup = CINEMA_MAKEUP;
        if (filterMode != was) {
            // Entering noise mode while something is already ringing used to slam
            // the generator on at full level: noiseEnvelope is driven by input
            // activity, so switching to stellare mid-pattern found it already at
            // 1.0 and the wash appeared in one sample. Restart the envelope so
            // the 83 ms attack that exists for exactly this purpose gets used.
            noiseEnvelope = 0.0f;

            // Hand the outgoing colour its own frozen coefficients and a copy of
            // the states it had reached, then start the crossfade.
            colourModeOld = was;
            oldA0 = biquadA0; oldA1 = biquadA1; oldA2 = biquadA2;
            oldB1 = biquadB1; oldB2 = biquadB2;
            memcpy(oldFilterState1,   filterState1,   sizeof(oldFilterState1));
            memcpy(oldFilterState2,   filterState2,   sizeof(oldFilterState2));
            memcpy(oldMetalState,     metalState,     sizeof(oldMetalState));
            memcpy(oldCrystalAPState, crystalAPState, sizeof(oldCrystalAPState));

            // The incoming colour starts clean. Handing a filter the state left
            // by a differently-shaped one is what makes it bang: those numbers
            // are a history the new coefficients never produced, and a low-fc
            // resonator rings on them for far longer than the crossfade lasts.
            // The outgoing chain still owns that history, in the copies above.
            memset(filterState1,   0, sizeof(filterState1));
            memset(filterState2,   0, sizeof(filterState2));
            memset(metalState,     0, sizeof(metalState));
            memset(crystalAPState, 0, sizeof(crystalAPState));

            colourXfade = 0.0f;
        }

        updateBaseFc();
        updateDecayGains();   // in-loop colour headroom is mode dependent
    }

    void updateBaseFc() {
        // compute base cutoff frequency from preset and the requested damping
        float fc;
        switch (filterMode) {
            case kFilterWood:
                fc = 1000.0f + targetDampingCoeff * 7000.0f;   // 1000..8000 Hz
                break;
            case kFilterStone:
                fc = 80.0f + targetDampingCoeff * 4920.0f;    // 80..5000 Hz
                break;
            case kFilterMetal:
                // 300..1300 Hz: covers kick body and snare fundamentals so
                // drums with energy in this range trigger the metallic resonance.
                fc = 300.0f + targetDampingCoeff * 1000.0f;
                break;
            case kFilterCrystal:
                // 1000..3500 Hz: snare crack / hi-hat body. Stays below DAMP LPF
                // even at moderate DAMP settings so the crystal character survives.
                fc = 1000.0f + targetDampingCoeff * 2500.0f;
                break;
            case kFilterNoise:
                fc = 5000.0f + targetDampingCoeff * 10000.0f;
                break;
            default:
                fc = 1000.0f;
                break;
        }
        targetBaseFc = fc;
        updateFilterCoeffs();   // initial coefficients
    }

    /*===========================================================================*/
    /* Advanced features */
    /*===========================================================================*/

    void updateFilterCoeffsAt(float fc) {
        float w0 = 2.0f * M_PI * fc / sampleRate;
        float cos_w0 = fastercosfullf(w0);
        float sin_w0 = fastersinfullf(w0);

        float alpha, b0, b1, b2, a0, a1, a2;

        // peaking filter (band‑pass with gain)
        // For simplicity, we'll use a standard biquad peaking:
        // H(s) = (s^2 + s*(ω0/Q) + ω0^2) / (s^2 + s*(ω0/Q) + ω0^2)
        // Actually we want a peaking EQ, but a simple 2‑pole band‑pass works well.
        // We'll implement a classic band‑pass with gain at centre frequency.
        // Coefficients from RBJ cookbook.
        // standard Direct Form Biquad calculates its output using this mathematical formula:
        // y[n] = (b0 * x[n]) + (b1 * x[n-1]) + (b2 * x[n-2]) - (a1 * y[n-1]) - (a2 * y[n-2])
        /** The Micro-Boost "Compounding" Peaking EQ (Keep Inside Loop)
         * Instead of a bandpass filter that aggressively cuts the background,
         * you can use a standard RBJ Peaking EQ, but configured with a microscopic
         * boost (e.g., $+0.13\text{ dB}$) and then normalized so its peak gain is
         *  exactly $1.0$.
         * Because the FDN loop recirculates the signal dozens of times,
         * you don't need a heavy filter. A tiny difference compounds over time.
         * If the baseline gain is set to 0.985 (retaining 98.5% of tail energy per pass)
         * and the peak is pinned at 1.0, after 50 reflections the resonant frequency
         *  remains at $1.0^{50} = 1.0$, while the background tail drops to $0.985^{50}
         * \approx 0.46$. This creates a massive, clear contrast between the metallic
         * ring and the tail, without choking the reverb or self-oscillating. */
        if (filterMode == kFilterMetal) {
            // Pinned unity peak gain with maximum tail preservation.
            // Baseline frequencies lose only 1.5% energy per pass, allowing a huge tail.
            float baselineGain = 0.985f;
            float A = 1.0f / baselineGain; // Micro-boost amount (~0.13 dB)
            float Q = 4.0f;                // High selectivity for glassy ringing
            alpha = sin_w0 / (2.0f * Q);

            b0 = 1.0f + alpha * A;
            b1 = -2.0f * cos_w0;
            b2 = 1.0f - alpha * A;
            a0 = 1.0f + alpha / A;
            a1 = -2.0f * cos_w0;
            a2 = 1.0f - alpha / A;

            float invA0 = 1.0f / a0;
            // Normalize the feed-forward coefficients by (1 / A)
            // This scales the peak gain down from A to exactly 1.0
            float norm = baselineGain * invA0;

            biquadA0 = b0 * norm;
            biquadA1 = b1 * norm;
            biquadA2 = b2 * norm;
            biquadB1 = a1 * invA0;
            biquadB2 = a2 * invA0;
        }
        else if (filterMode == kFilterCrystal) {
            // CRYSTAL: Medium-Q Bandpass at higher frequencies — used by esotico.
            // Q=3 gives a broader peak than METAL, suitable for microtonal shimmer.
            // The higher fc range (2-7 kHz) keeps the tail bright and airy without
            // the harsh metallic ring, blending with the microtonal modulation path.
            float Q = 1.2f;
            alpha = sin_w0 / (2.0f * Q);

            b0 = alpha;
            b1 = 0.0f;
            b2 = -alpha;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cos_w0;
            a2 = 1.0f - alpha;
        }
        else if (filterMode == kFilterWood) {
            // WOOD: Warm, highly damped Lowpass
            float Q = 0.5f;
            alpha = sin_w0 / (2.0f * Q);

            b0 = (1.0f - cos_w0) / 2.0f;
            b1 = 1.0f - cos_w0;
            b2 = (1.0f - cos_w0) / 2.0f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cos_w0;
            a2 = 1.0f - alpha;
        }
        else {
            // STONE / DEFAULT: Heavier Butterworth Lowpass
            float Q = 0.707f;
            alpha = sin_w0 / (2.0f * Q);

            b0 = (1.0f - cos_w0) / 2.0f;
            b1 = 1.0f - cos_w0;
            b2 = (1.0f - cos_w0) / 2.0f;
            a0 = 1.0f + alpha;
            a1 = -2.0f * cos_w0;
            a2 = 1.0f - alpha;
        }

        // ==========================================================
        // UNIFIED NORMALIZATION (Safely prepares coeffs for the DSP loop)
        // ==========================================================
        float invA0 = 1.0f / a0;

        // Feed-forward coefficients
        biquadA0 = b0 * invA0;
        biquadA1 = b1 * invA0;
        biquadA2 = b2 * invA0;

        // Feedback coefficients - DO NOT NEGATE HERE!
        // The DSP loop explicitly uses subtraction: `- (out * biquadB1)`
        biquadB1 = a1 * invA0;
        biquadB2 = a2 * invA0;
    }

    void updateFilterCoeffs() { updateFilterCoeffsAt(baseFc); }

    void updateRandomLfo() {
        if (--randomLfoCounter <= 0) {
            randomLfoCounter = randomLfoPeriodBlocks;
            randomLfoValue = randomFloat() * 2.0f - 1.0f;
        }
        // One-pole smoothing to prevent filter pops when the random value steps.
        // 0.001 per block at 48 kHz is a ~83 ms glide, comfortably shorter than
        // the 333 ms period at the fastest VIBR setting.
        smoothedLfoValue += 0.001f * (randomLfoValue - smoothedLfoValue);
    }

    /**
     * Draws for the ping-pong input-bank handover, on a generator of their own.
     *
     * Sharing randomFloat() with the noise source looked free and was not: the
     * noise generator consumes a fixed number of draws per block, so a handover
     * every N blocks samples the xorshift sequence at a fixed stride. A fixed
     * stride through a linear generator is itself linear, and the top bit of the
     * result came out neither fair nor aperiodic — every bounce time picked up a
     * standing bias, up to 17 dB, that did not shrink with a longer part. An
     * independent stream costs one word of state and one xorshift per handover,
     * which is a few times a second.
     */
    inline uint32_t bankRandom() {
        bankSeed_ ^= bankSeed_ << 13;
        bankSeed_ ^= bankSeed_ >> 17;
        bankSeed_ ^= bankSeed_ << 5;
        // Avalanche the state before returning it. Each handover takes two
        // draws — how long it lasts, then which bank — and raw xorshift32 output
        // words are a linear function of one another, so the second draw was
        // partly predictable from the first: long intervals kept landing on the
        // same side, which is a standing imbalance rather than a fair coin. One
        // multiply and a shift is enough to break that.
        uint32_t y = bankSeed_ * 2654435761u;
        return y ^ (y >> 15);
    }

    // basic cyclic pseudo-random values
    float randomFloat() {
        noiseSeed ^= noiseSeed << 13;
        noiseSeed ^= noiseSeed >> 17;
        noiseSeed ^= noiseSeed << 5;
        return (float)noiseSeed / (float)0xFFFFFFFFU;
    }

    void addColouredNoise(float32x4_t* signals, int numChannels, float gainScale = 0.5f) {
        if (filterMode != kFilterNoise || noiseGain < 0.001f) return;

        for (int ch = 0; ch < numChannels; ch++) {
            float n_out[4];
            for (int i = 0; i < 4; i++) {
                float n = randomFloat() * 2.0f - 1.0f; // Raw white noise

                if (noiseColour < 0.5f) {
                    // 0: Brown (Heavy LPF)
                    noiseStates[ch] = 0.95f * noiseStates[ch] + 0.05f * n;
                    n_out[i] = noiseStates[ch];
                } else if (noiseColour < 1.5f) {
                    // 1: Pink (Mild LPF Approximation)
                    noiseStates[ch] = 0.5f * noiseStates[ch] + 0.5f * n;
                    n_out[i] = noiseStates[ch] * 1.5f; // Gain makeup
                } else if (noiseColour < 2.5f) {
                    // 2: White (Flat)
                    n_out[i] = n;
                } else if (noiseColour < 3.5f) {
                    // 3: Blue (Mild HPF - difference of mild LPF)
                    float diff = n - noiseStates[ch];
                    noiseStates[ch] = 0.5f * noiseStates[ch] + 0.5f * n;
                    n_out[i] = diff * 0.8f;
                } else if (noiseColour < 4.5f) {
                    // 4: Violet (Heavy HPF - pure derivative)
                    float diff = n - noiseStates[ch];
                    noiseStates[ch] = n;
                    n_out[i] = diff * 0.5f;
                } else {
                    // 5: Grey (Notch filter around 2kHz using z^-2)
                    // y[n] = x[n] + x[n-2] creates a comb notch
                    n_out[i] = (n + noiseStates2[ch]) * 0.778f;
                    noiseStates2[ch] = noiseStates[ch];
                    noiseStates[ch] = n;
                }
            }
            // Inject the colored noise into the FDN channel
            float32x4_t noise = vld1q_f32(n_out);
            signals[ch] = vmlaq_n_f32(signals[ch], noise, noiseGain * gainScale);
        }
    }

    /**
     * Cross-feedback, crossfaded across a routing change.
     *
     * Both the amount and the wiring move with PILL, and both used to move in a
     * single sample. The amount also follows BNCE, so sweeping the bounce time
     * stepped it too: 60 ms to 500 ms is a fourfold change in the bank-to-bank
     * bleed, and it landed in one sample for an 12% jump. The wiring is worse,
     * because tempio and labirinto couple entirely different pairs of channels.
     */
    void applyCrossFeedback(float32x4_t* signals) {
        if (crossXfade >= 0.9999f) {
            applyCrossFeedbackAs(signals, pillar_);
            return;
        }
        float32x4_t outgoing[FDN_CHANNELS];
        for (int i = 0; i < FDN_CHANNELS; i++) outgoing[i] = signals[i];
        applyCrossFeedbackAs(outgoing, crossPillarOld);
        applyCrossFeedbackAs(signals,  pillar_);
        const float w = crossXfade;
        for (int i = 0; i < FDN_CHANNELS; i++)
            signals[i] = vmlaq_n_f32(vmulq_n_f32(outgoing[i], 1.0f - w), signals[i], w);
    }

    void applyCrossFeedbackAs(float32x4_t* signals, int pillar) {
        const float gain = crossGainLive;
        if (gain < 0.001f) return;

        float32x4_t t0, t1;
        switch (pillar) {
            case 0: { // 2 channels — simultaneous update
                t0 = signals[0]; t1 = signals[1];
                signals[0] = vaddq_f32(t0, vmulq_n_f32(t1, gain));
                signals[1] = vaddq_f32(t1, vmulq_n_f32(t0, gain));
                break;
            }
            case 1: { // ping-pong — bleed each bank into its opposite number
                // Couples across the L/R banks (0<->4, 1<->5, ...) rather than
                // inside one bank. This is the only path that puts a little of
                // the left tail on the right, so it softens a hard bounce into a
                // musical one instead of leaving the far side silent.
                for (int i = 0; i < 4; i++) {
                    t0 = signals[i]; t1 = signals[i+4];
                    signals[i]   = vaddq_f32(t0, vmulq_n_f32(t1, gain));
                    signals[i+4] = vaddq_f32(t1, vmulq_n_f32(t0, gain));
                }
                break;
            }
            case 2: { // 6 channels — 2 independent 3-way rings
                for (int i = 0; i < 6; i += 3) {
                    float32x4_t t2 = signals[i+2];
                    t0 = signals[i]; t1 = signals[i+1];
                    signals[i]   = vaddq_f32(t0, vmulq_n_f32(t1, gain));
                    signals[i+1] = vaddq_f32(t1, vmulq_n_f32(t2, gain));
                    signals[i+2] = vaddq_f32(t2, vmulq_n_f32(t0, gain));
                }
                break;
            }
            default: { // 8 channels — 2 independent 4-way rings
                for (int i = 0; i < 8; i += 4) {
                    float32x4_t t2 = signals[i+2], t3 = signals[i+3];
                    t0 = signals[i]; t1 = signals[i+1];
                    signals[i]   = vaddq_f32(t0, vmulq_n_f32(t2, gain));
                    signals[i+2] = vaddq_f32(t2, vmulq_n_f32(t0, gain));
                    signals[i+1] = vaddq_f32(t1, vmulq_n_f32(t3, gain));
                    signals[i+3] = vaddq_f32(t3, vmulq_n_f32(t1, gain));
                }
                break;
            }
        }
    }

    /*===========================================================================*/
    /* Core Processing - Fully NEON Vectorized */
    /*===========================================================================*/

    /**
     * Process stereo audio through the reverb (NEON vectorized)
     * Processes 4 samples at a time for maximum efficiency
     */
    void process(const float* inL, const float* inR,
                 float* outL, float* outR,
                 int numSamples) {

        // Flush-to-zero and default-NaN for this render only; the caller's
        // FPU mode is back in force on every way out of this function.
        AudioFpuScope fpu;
        (void)fpu;

	    // Safety check
        if (!initialized) {
            memcpy(outL, inL, numSamples * sizeof(float));
            memcpy(outR, inR, numSamples * sizeof(float));
            return;
        }

        // The host normally hands us frames_per_buffer, but the SDK allows
        // smaller counts, so anything from 1 frame up has to work.
        // Re-arm the glides once per render. Within a render they are skipped
        // from the first block that moves nothing (a one-pole sitting on its
        // fixed point stays there until its target changes), which on a
        // settled patch is 15 blocks in 16 of work that changed no value.
        // Re-arming here rather than in every setter is what makes that safe:
        // whatever moves a target -- a knob, a preset, the tempo, PILL's
        // derived values -- is seen within one render, 1.3 ms at most.
        gainsMoving_  = true;
        delaysMoving_ = true;

        int samplesProcessed = 0;
        while (samplesProcessed < numSamples) {
            const int remaining = numSamples - samplesProcessed;
            if (remaining >= NEON_LANES) {
                if (hallBlend > HALL_BLEND_OFF)
                    process4Samples<true>(inL + samplesProcessed, inR + samplesProcessed,
                                          outL + samplesProcessed, outR + samplesProcessed);
                else
                    process4Samples<false>(inL + samplesProcessed, inR + samplesProcessed,
                                           outL + samplesProcessed, outR + samplesProcessed);
                samplesProcessed += NEON_LANES;
            } else {
                processPartial(inL + samplesProcessed, inR + samplesProcessed,
                               outL + samplesProcessed, outR + samplesProcessed,
                               remaining);
                samplesProcessed += remaining;
            }
        }
    }

private:
    /*===========================================================================*/
    /* Delay line reads, with the swirl/shimmer modulation applied to the read   */
    /* pointer.                                                                  */
    /*                                                                           */
    /* This is the most expensive stage in the callback — it was 27% of the       */
    /* instructions before the two changes below — and unlike the filter and      */
    /* matrix stages it does not get four times cheaper on NEON, because every    */
    /* channel reads a different part of the buffer at a different offset. That   */
    /* makes it the place where saved work is actually worth something.           */
    /*===========================================================================*/
    void readDelayLines4(float32x4_t* out) {
        // ------------------------------------------------------------------
        // 1. Modulation: one sine per channel per block, not four.
        //
        // The old code built a four-lane phase ramp per channel and called
        // sin_ps on it — eight vector sines per four output samples, two per
        // sample, to track an LFO running below 10 Hz. Over one block that
        // ramp moves the read pointer by at most 0.04 samples at the most
        // extreme rate and depth the controls allow, which is a third of what
        // the interpolation itself can even represent. So evaluate the sine
        // once per channel at the block's phase and hold it for the block.
        //
        // Eight scalars are two vectors, so the whole network's modulation now
        // costs two sin_ps calls per block instead of eight.
        // ------------------------------------------------------------------
        const bool  microtonal = (currentPreset == k_esotico);
        const float swirlDepth = (filterMode == kFilterCrystal) ? modDepth * 10.0f
                                                                : modDepth * 4.7f;
        const float shimDepth  = shimmerDepth_ * 45.0f;  // deep, slow microtonal stretch

        // Rates are normalised phase per sample. swirlRate_ is 0.2-0.9 Hz
        // over the sample rate; the default used to be a literal 0.5 — half
        // a cycle per sample, an LFO at Nyquist, which is not a swirl but a
        // +-1 sample alternation on the read pointer.
        //
        // Eight channels are two vectors, so the phase step, the wrap, the
        // sine and the read position below are all done two channels-of-four
        // at a time rather than once per channel.
        const float depth = microtonal ? shimDepth : swirlDepth;
        const float rateScale = microtonal ? 1.0f : (1.0f + modRate);
        const float* rates = microtonal ? microtonalRate_ : swirlRate_;
        const float32x4_t one = vdupq_n_f32(1.0f);
        const float32x4_t head = vdupq_n_f32((float)writePos);
        int32_t idx[FDN_CHANNELS]  __attribute__((aligned(16)));
        float   fracs[FDN_CHANNELS] __attribute__((aligned(16)));
        for (int g = 0; g < FDN_CHANNELS; g += NEON_LANES) {
            const float32x4_t base = vld1q_f32(&channelPhase_[g]);
            const float32x4_t rate = vmulq_n_f32(vld1q_f32(&rates[g]), rateScale);
            float32x4_t next = vaddq_f32(base, vmulq_n_f32(rate, (float)NEON_LANES));
            next = vbslq_f32(vcgtq_f32(next, one), vsubq_f32(next, one), next);
            vst1q_f32(&channelPhase_[g], next);
            const float32x4_t mod =
                vmulq_n_f32(sin_ps(vmulq_n_f32(base, (float)M_TWOPI)), depth);

            // Read position, biased by one buffer length -- see below.
            const float32x4_t delaySamples = vmulq_n_f32(vld1q_f32(&delayTimes[g]), sampleRate);
            const float32x4_t safe = vaddq_f32(vsubq_f32(vsubq_f32(head, delaySamples), mod),
                                               vdupq_n_f32((float)BUFFER_SIZE));
            const int32x4_t i0 = vcvtq_s32_f32(safe);
            vst1q_s32(&idx[g], i0);
            vst1q_f32(&fracs[g], vsubq_f32(safe, vcvtq_f32_s32(i0)));
        }

        // ------------------------------------------------------------------
        // 2. The reads themselves.
        //
        // Lane s reads at (writePos + s) - delay - modulation. With the
        // modulation now constant across the block those four positions are
        // exactly one sample apart, so a single index and a single fraction
        // serve all four lanes — and lane s and lane s+1 share a tap, so five
        // loads cover what used to take eight. The bias by BUFFER_SIZE before
        // the cast avoids C++ truncation-toward-zero on negatives; one is
        // enough and no more than enough, since the static assert at the top of
        // this file guarantees delay + modulation < BUFFER_SIZE. A larger bias
        // would cost precision for nothing: a float has 24 mantissa bits, so
        // the fractional part of the read position quantises to 1/128 of a
        // sample at BUFFER_SIZE and to 1/32 at four times it.
        // ------------------------------------------------------------------
        //
        // The interpolation runs on NEON: the five taps are loaded straight
        // into lanes (a frame holds all eight channels, so one channel's taps
        // are FDN_CHANNELS floats apart), lane s+1's tap is the same vector
        // shifted by one, and the four lerps are one multiply-accumulate. Done
        // in scalar it was ~135 instructions per channel per block and the
        // single most expensive thing in the unit -- a third of it, on a drumlogue
        // that a polyphonic synth already loads to the edge. Only a read
        // that straddles the end of the ring needs the masked indices, and
        // that is one block in ~6500 per channel.
        for (int ch = 0; ch < FDN_CHANNELS; ch++) {
            const float    frac = fracs[ch];
            const uint32_t b    = (uint32_t)idx[ch] & BUFFER_MASK;

            float32x4_t t0, t4;
            if (b <= (uint32_t)(BUFFER_SIZE - (NEON_LANES + 1))) {
                const float* p = &delayLine[b].samples[ch];
                t0 = vld1q_dup_f32(p);
                t0 = vld1q_lane_f32(p + 1 * FDN_CHANNELS, t0, 1);
                t0 = vld1q_lane_f32(p + 2 * FDN_CHANNELS, t0, 2);
                t0 = vld1q_lane_f32(p + 3 * FDN_CHANNELS, t0, 3);
                t4 = vld1q_dup_f32(p + 4 * FDN_CHANNELS);
            } else {
                t0 = vld1q_dup_f32(&delayLine[b].samples[ch]);
                t0 = vld1q_lane_f32(&delayLine[(b + 1) & BUFFER_MASK].samples[ch], t0, 1);
                t0 = vld1q_lane_f32(&delayLine[(b + 2) & BUFFER_MASK].samples[ch], t0, 2);
                t0 = vld1q_lane_f32(&delayLine[(b + 3) & BUFFER_MASK].samples[ch], t0, 3);
                t4 = vld1q_dup_f32(&delayLine[(b + 4) & BUFFER_MASK].samples[ch]);
            }
            const float32x4_t t1 = vextq_f32(t0, t4, 1);   // taps 1..4
            out[ch] = vmlaq_n_f32(t0, vsubq_f32(t1, t0), frac);
        }
    }

    /*===========================================================================*/
    /* Vectorized Hadamard Transform */
    /*===========================================================================*/

    inline void applyHadamard4(const float32x4_t* in, float32x4_t* out) {
        // Pass 1: Mix pairs 4 channels apart (Reads directly from 'in')
        float32x4_t t0 = vaddq_f32(in[0], in[4]); float32x4_t t4 = vsubq_f32(in[0], in[4]);
        float32x4_t t1 = vaddq_f32(in[1], in[5]); float32x4_t t5 = vsubq_f32(in[1], in[5]);
        float32x4_t t2 = vaddq_f32(in[2], in[6]); float32x4_t t6 = vsubq_f32(in[2], in[6]);
        float32x4_t t3 = vaddq_f32(in[3], in[7]); float32x4_t t7 = vsubq_f32(in[3], in[7]);

        // Pass 2: Mix pairs 2 channels apart
        float32x4_t u0 = vaddq_f32(t0, t2); float32x4_t u2 = vsubq_f32(t0, t2);
        float32x4_t u1 = vaddq_f32(t1, t3); float32x4_t u3 = vsubq_f32(t1, t3);
        float32x4_t u4 = vaddq_f32(t4, t6); float32x4_t u6 = vsubq_f32(t4, t6);
        float32x4_t u5 = vaddq_f32(t5, t7); float32x4_t u7 = vsubq_f32(t5, t7);

        // Pass 3: Mix adjacent channels & scale (Writes directly to 'out')
        // NOTE: ). In an FDN reverb, the feedback matrix must be unitary (gain of 1.0) to ensure stability.
        // With a gain of 1.414, the reverb loop will become unstable and explode whenever the unifiedDecay
        // (loop gain) exceeds ~0.707.
        float32x4_t scale = vdupq_n_f32(0.35355339f); // 1.0 / sqrt(8)
        out[0] = vmulq_f32(vaddq_f32(u0, u1), scale); out[1] = vmulq_f32(vsubq_f32(u0, u1), scale);
        out[2] = vmulq_f32(vaddq_f32(u2, u3), scale); out[3] = vmulq_f32(vsubq_f32(u2, u3), scale);
        out[4] = vmulq_f32(vaddq_f32(u4, u5), scale); out[5] = vmulq_f32(vsubq_f32(u4, u5), scale);
        out[6] = vmulq_f32(vaddq_f32(u6, u7), scale); out[7] = vmulq_f32(vsubq_f32(u6, u7), scale);
    }

    /*===========================================================================*/
    /* Ping-pong feedback matrix (PILL=1)                                        */
    /*                                                                           */
    /* The 8-point Hadamard mixes every channel into every other one on every    */
    /* pass, which is exactly what a diffuse reverb wants — and exactly why the  */
    /* old ping-pong was inaudible: after one pass both halves of the network    */
    /* carry the same signal, so no amount of clever output panning can make the */
    /* tail alternate sides. Panning was all the old code did, with a random     */
    /* channel->side map reshuffled every 100 ms, which reads as stereo jitter.  */
    /*                                                                           */
    /* Here the alternation is built into the topology instead. Channels 0-3 are */
    /* the left bank and 4-7 the right bank. Each bank is mixed with its own     */
    /* orthonormal 4-point Hadamard and then written into the *opposite* bank's  */
    /* delay lines, so energy physically crosses the stereo field once per       */
    /* bounce time and comes back one bounce later:                              */
    /*                                                                           */
    /*     write[A] = H4 * read[B]        write[B] = H4 * read[A]                */
    /*                                                                           */
    /* The block matrix [[0,H4],[H4,0]] is orthogonal for orthonormal H4, so the */
    /* network stays lossless and the stability analysis is unchanged.           */
    /*===========================================================================*/
    inline void applyPingPongMatrix(const float32x4_t* in, float32x4_t* out) {
        const float32x4_t scale = vdupq_n_f32(0.5f);   // 1/sqrt(4)

        for (int bank = 0; bank < 2; bank++) {
            const float32x4_t* s = &in[bank * 4];

            // 4-point fast Walsh-Hadamard transform of this bank.
            float32x4_t t0 = vaddq_f32(s[0], s[2]), t2 = vsubq_f32(s[0], s[2]);
            float32x4_t t1 = vaddq_f32(s[1], s[3]), t3 = vsubq_f32(s[1], s[3]);

            // ...written into the other bank's delay lines.
            float32x4_t* d = &out[(1 - bank) * 4];
            d[0] = vmulq_f32(vaddq_f32(t0, t1), scale);
            d[1] = vmulq_f32(vsubq_f32(t0, t1), scale);
            d[2] = vmulq_f32(vaddq_f32(t2, t3), scale);
            d[3] = vmulq_f32(vsubq_f32(t2, t3), scale);
        }
    }

    /*===========================================================================*/
    /* NEON channel-parallel IIR filter chain                                    */
    /*                                                                           */
    /* Processes one group of 4 FDN channels (c0..c0+3). The signals arrive in   */
    /* [channel][time] layout (mixed[ch] = 4 consecutive time samples). Each IIR */
    /* filter has a loop-carried dependency along TIME but the channels are       */
    /* independent, so we transpose to [time][channel] and evaluate all 4         */
    /* channels of each time step in a single NEON op.                            */
    /*                                                                           */
    /* Stages, in order: frequency-dependent decay (always), resonant biquad (all */
    /* modes but noise), metal comb (metal), crystal allpass (crystal). The       */
    /* resonant filter creates the spectral emphasis, the comb turns it metallic, */
    /* then the allpass diffuses it.                                              */
    /*===========================================================================*/
    /**
     * One 4-channel group's colour stage, run against a named set of
     * coefficients and filter states.
     *
     * Everything mode-dependent lives here: the resonant biquad, the metal comb
     * and the crystal allpass. Taking the set as a parameter is what lets a mode
     * change run the outgoing colour and the incoming one side by side for a few
     * tens of milliseconds. Swapping the loop's filter in a single sample is not
     * a click but a bang — measured across all twenty preset transitions it
     * reached 167% of the tail's own level going from stellare to esotico, and
     * exceeded 10% on thirteen of them.
     */
    colourSet_t liveColour() {
        colourSet_t cs = { filterMode, biquadA0, biquadA1, biquadA2, biquadB1, biquadB2,
                           filterState1, filterState2, metalState, crystalAPState };
        return cs;
    }

    colourSet_t previousColour() {
        colourSet_t cs = { colourModeOld, oldA0, oldA1, oldA2, oldB1, oldB2,
                           oldFilterState1, oldFilterState2,
                           oldMetalState, oldCrystalAPState };
        return cs;
    }

    inline void applyColour4(float32x4_t* T, int c0, const colourSet_t& cs) {
        // ---- Resonant biquad (Direct Form II Transposed), all modes but noise ----
        if (cs.mode != kFilterNoise) {
            float32x4_t fs1 = vld1q_f32(&cs.fs1[c0]);
            float32x4_t fs2 = vld1q_f32(&cs.fs2[c0]);
            for (int t = 0; t < NEON_LANES; t++) {
                float32x4_t in  = T[t];
                float32x4_t out = vmlaq_n_f32(fs1, in, cs.a0);            // in*A0 + fs1
                fs1 = vmlaq_n_f32(fs2, in,  cs.a1);                       // fs2 + in*A1
                fs1 = vmlsq_n_f32(fs1, out, cs.b1);                       //   - out*B1
                fs2 = vmulq_n_f32(in,  cs.a2);                            // in*A2
                fs2 = vmlsq_n_f32(fs2, out, cs.b2);                       //   - out*B2
                // CRYSTAL: the bandpass on its own has a peak gain of only
                // ~0.1, so the old convex blend (0.7*in + 0.3*bp) passed just
                // 0.73 of the signal per trip round the loop — a 27% loss that
                // no TIME setting could recover. Add the resonance on top of a
                // unity dry path instead: flat off-resonance, a small bump at fc.
                // METAL used to blend 0.82*dry + 0.18*biquad here, but only on
                // the one block in eight where the coefficients had just been
                // re-derived — the same flag did double duty as "recompute" and
                // "blend". That switched the signal path on and off at
                // 48000/32 = 1500 Hz, a buzz on the preset this whole unit is
                // named after. The blend also fought the filter's own design:
                // the peaking EQ is deliberately pinned to a unity peak over a
                // 0.985 baseline so the resonance compounds over many passes,
                // and diluting it to 18% flattens that contrast to nothing.
                // So the biquad output now stands on its own, every block.
                if (cs.mode == kFilterCrystal)
                    out = vmlaq_n_f32(in, out, CRYSTAL_RESONANCE);
                T[t] = out;
            }
            vst1q_f32(&cs.fs1[c0], fs1);
            vst1q_f32(&cs.fs2[c0], fs2);
        }

        // ---- Metal comb (metal mode only): x = (x + z^-1 * 0.18) / 1.18 ----
        // Normalised to unity peak gain. Unnormalised it peaked at 1.18 inside
        // the feedback loop, which is why metal mode used to need a blanket
        // `unifiedDecay *= 0.85` — that trim capped labirinto's RT60 well below
        // every other preset's. The comb colour is identical; only the level is.
        if (cs.mode == kFilterMetal) {
            const float kNorm = 1.0f / 1.18f;
            float32x4_t st = vld1q_f32(&cs.metal[c0]);
            for (int t = 0; t < NEON_LANES; t++) {
                float32x4_t d = st;
                st = T[t];
                T[t] = vmulq_n_f32(vmlaq_n_f32(T[t], d, 0.18f), kNorm);
            }
            vst1q_f32(&cs.metal[c0], st);
        }

        // ---- Crystal allpass (crystal mode only): y=-g*x+s; s=x+g*y ----
        if (cs.mode == kFilterCrystal) {
            const float g = 0.35f;
            float32x4_t st = vld1q_f32(&cs.allpass[c0]);
            for (int t = 0; t < NEON_LANES; t++) {
                float32x4_t in = T[t];
                float32x4_t y  = vmlsq_n_f32(st, in, g);                  // st - g*in
                st = vmlaq_n_f32(in, y, g);                               // in + g*y
                T[t] = y;
            }
            vst1q_f32(&cs.allpass[c0], st);
        }
    }

    inline void applyChannelFilters4Group(float32x4_t* mixed, int c0,
                                          const colourSet_t& live,
                                          const colourSet_t& prev) {
        // [channel][time] -> [time][channel]
        float32x4_t T[NEON_LANES];
        neon_transpose4(&mixed[c0], T);

        // ---- Frequency-dependent decay (always on) ----
        // The 1-pole splits each channel at the DAMP crossover into a low band
        // (the filter state) and a high band (what the filter rejected), then
        // applies the per-band feedback gain that realises the LOW / HIGH RT60.
        // This replaces both the old flat damping stage and the separate global
        // `mixed[i] *= unifiedDecay` multiply: one pass, and DAMP/LOW/HIGH now
        // mean what the parameter guide says they mean.
        //
        // Not part of the crossfade below: this stage is the same filter in
        // every mode, and its coefficients already move continuously.
        {
            const float alpha = 1.0f - dampingCoeff;
            float32x4_t st = vld1q_f32(&lpfState[c0]);
            for (int t = 0; t < NEON_LANES; t++) {
                float32x4_t d = vsubq_f32(T[t], st);
                st = vmlaq_n_f32(st, d, alpha);
                float32x4_t high = vsubq_f32(T[t], st);
                T[t] = vmlaq_n_f32(vmulq_n_f32(st, lowBandGain), high, highBandGain);
            }
            vst1q_f32(&lpfState[c0], st);
        }

        // ---- Colour, crossfaded across a mode change ----
        if (colourXfade >= 0.9999f) {
            applyColour4(T, c0, live);
        } else {
            float32x4_t outgoing[NEON_LANES];
            for (int t = 0; t < NEON_LANES; t++) outgoing[t] = T[t];
            applyColour4(outgoing, c0, prev);
            applyColour4(T,        c0, live);
            const float w = colourXfade;
            for (int t = 0; t < NEON_LANES; t++)
                T[t] = vmlaq_n_f32(vmulq_n_f32(outgoing[t], 1.0f - w), T[t], w);
        }

        // [time][channel] -> [channel][time]
        neon_transpose4(T, &mixed[c0]);
    }

    inline void applyExoticShimmer(float32x4_t* mixed) {
        if (shimmerDepth_ > 0.0f) {
            // 1. Sum channels 0-3 (Left) and 4-7 (Right)
            float32x4_t sumL = vaddq_f32(vaddq_f32(mixed[0], mixed[1]),
                                         vaddq_f32(mixed[2], mixed[3]));
            float32x4_t sumR = vaddq_f32(vaddq_f32(mixed[4], mixed[5]),
                                         vaddq_f32(mixed[6], mixed[7]));

            // 2. Mix them down to a mono preview and scale by 0.125 (1/8)
            float32x4_t monoPreview = vmulq_f32(vaddq_f32(sumL, sumR), vdupq_n_f32(0.125f));

            // 3. Calculate phase increments for 4 parallel samples
            float inc = M_TWOPI * shimmerFreq_ / sampleRate;
            // Those multipliers (1.0f, 2.0f, 3.0f) are not artistic DSP parameters. They are strict structural math representing the linear flow of time.
            // Instead of moving smoothly through the delay buffer, your 4 audio samples will be randomly grabbed from completely different, disconnected points in the pitch-shifter's memory.
            // possible alternative
            // Makes the shimmer warble slightly like light through a prism
            // float lfo_wobble = sinf(some_lfo_phase) * 0.05f;
            // float inc = 2.0f + lfo_wobble;
            float32x4_t phaseVec = {
                shimmerPhase_,
                shimmerPhase_ + inc,
                shimmerPhase_ + 2.0f * inc,
                shimmerPhase_ + 3.0f * inc
            };

            // 4. Generate 4 sine wave samples at once using your fast approximation
            float32x4_t sinVec = sin_ps(phaseVec);

            // 5. Calculate the ring-modulated shimmer signal (preview * sin * depth)
            float32x4_t shim = vmulq_f32(monoPreview,
                                         vmulq_f32(sinVec, vdupq_n_f32(shimmerDepth_)));

            // 6. Inject the shimmer back into channels 6 and 7 with inverted phase
            mixed[FDN_CHANNELS - 2] = vaddq_f32(mixed[FDN_CHANNELS - 2], shim);
            mixed[FDN_CHANNELS - 1] = vsubq_f32(mixed[FDN_CHANNELS - 1], shim);

            // 7. Advance the master scalar phase for the next block of 4 samples
            // Bounded wrap. This was a `while`, which is the one loop in the
            // audio path whose trip count depended on a float: had the phase
            // ever reached a large value or an infinity it would have spun
            // forever inside the callback, and a hung callback is not a glitch
            // but a dead output. inc is small enough that one subtraction always
            // suffices, so make that structural rather than incidental.
            shimmerPhase_ += 4.0f * inc;
            if (shimmerPhase_ >= M_TWOPI)      shimmerPhase_ -= M_TWOPI;
            if (isNotFinite(shimmerPhase_) ||
                !(shimmerPhase_ >= 0.0f && shimmerPhase_ < M_TWOPI)) shimmerPhase_ = 0.0f;
        }
    }

    /**
     * Hard-knee soft limiter. Exactly y = x for |x| <= kLimitThreshold; above
     * the knee the excess is shaped by u - u^3/3, which leaves the slope at 1
     * where it joins and flattens out at kLimitCeiling. Never expands, so it
     * cannot destabilise the feedback loop, and unlike a knee-less curve it
     * does not quietly attenuate the reverb tail at normal levels.
     */
    inline void softClipN(float32x4_t* signals, int n) {
        // Below the knee this function is the identity, and below the knee is
        // where the signal spends almost all of its time — so ask first. Folding
        // n vectors down to one maximum costs about a tenth of running the curve
        // on them, and the answer is nearly always "nothing to do". It is also
        // slightly more faithful when it fires: the sign-restoring divide below
        // leaves a small error on every sample it touches, including ones that
        // were never going to be clipped, and this path does not touch them.
        {
            float32x4_t peak = vabsq_f32(signals[0]);
            for (int i = 1; i < n; i++) peak = vmaxq_f32(peak, vabsq_f32(signals[i]));
            float p[NEON_LANES];
            vst1q_f32(p, peak);
            if (fmaxf(fmaxf(p[0], p[1]), fmaxf(p[2], p[3])) <= kLimitThreshold) return;
        }

        const float32x4_t thr  = vdupq_n_f32(kLimitThreshold);
        const float32x4_t zero = vdupq_n_f32(0.0f);
        const float32x4_t one  = vdupq_n_f32(1.0f);
        const float range = 1.0f - kLimitThreshold;
        const float invRange = 1.0f / range;

        for (int i = 0; i < n; i++) {
            float32x4_t x    = signals[i];
            float32x4_t a    = vabsq_f32(x);
            float32x4_t over = vmaxq_f32(vsubq_f32(a, thr), zero);
            // u - u^3/3 on the normalised excess: slope 1 at the knee, flat at
            // u = 1 where it reaches 2/3. Clamp u at 1, not at the sqrt(3) root
            // of the cubic — past u = 1 the curve turns over and comes back
            // down, which would fold loud peaks back toward the threshold.
            float32x4_t u    = vminq_f32(vmulq_n_f32(over, invRange), one);
            float32x4_t comp = vmulq_n_f32(
                vmlsq_n_f32(u, vmulq_f32(vmulq_f32(u, u), u), 1.0f / 3.0f), range);
            float32x4_t mag  = vaddq_f32(vminq_f32(a, thr), comp);
            // restore sign without a select: mag * (x / |x|) is undefined at 0,
            // so scale the original instead, guarding the divide.
            float32x4_t safeA = vmaxq_f32(a, vdupq_n_f32(1e-20f));
            float32x4_t rcp   = vrecpeq_f32(safeA);
            rcp = vmulq_f32(vrecpsq_f32(safeA, rcp), rcp);
            rcp = vmulq_f32(vrecpsq_f32(safeA, rcp), rcp);
            signals[i] = vmulq_f32(x, vmulq_f32(mag, rcp));
        }
    }
    inline void applySoftSaturation(float32x4_t* signals) { softClipN(signals, FDN_CHANNELS); }
    inline void softClipPair(float32x4_t* signals)        { softClipN(signals, 2); }


    /**
     * Glide the live delay lengths toward their targets, once per block. A step
     * change would jump the read pointer and click; this bends pitch instead,
     * the same trick the pre-delay uses.
     */
    inline bool slewDelayTimes() {
        // The read pointer travels at (1 - dd) samples per output sample, where
        // dd is how fast the delay length itself is moving. dd is therefore a
        // pitch ratio, and the one-pole alone does not bound it: PILL crossing
        // in or out of ping-pong moves a line 127 ms inside one 40 ms time
        // constant (dd > 3), and BNCE swept end to end reaches dd = 9.4 — past
        // 1, where the pointer stops and then runs backwards, scrubbing the
        // delay line in reverse at 8x with nothing but linear interpolation to
        // hide it. Capping dd keeps the glide a tape bend: at most an octave
        // down, a fifth up, never reversing. Small moves never reach the cap, so
        // nudging BNCE behaves exactly as it did.
        // The cap alone would take the read pointer from full speed to half in a
        // single sample the moment a large move is asked for — no jump in the
        // signal, but a kink in its slope, which is still audible. Ease the rate
        // itself over a few milliseconds so the bend starts and lands smoothly.
        const float maxStep = DELAY_MAX_RATE * (float)NEON_LANES / sampleRate;
        bool moved = false;
        for (int i = 0; i < FDN_CHANNELS; i++) {
            float want = DELAY_SLEW_COEFF * (targetDelayTimes[i] - delayTimes[i]);
            want = fmaxf(-maxStep, fminf(maxStep, want));
            const float step = delayStep[i] + DELAY_RATE_EASE * (want - delayStep[i]);
            const float time = delayTimes[i] + step;
            moved |= (step != delayStep[i]) | (time != delayTimes[i]);
            delayStep[i]  = step;
            delayTimes[i] = time;
        }
        return moved;
    }

    /**
     * Glide the gains that multiply the audio path, once per block.
     *
     * Delay lengths were already slewed; the gains were not, and a knob is a
     * staircase — the drumlogue sends one value per encoder detent. Every one of
     * these five is a plain multiply on live signal, so a step in any of them is
     * a step in the output, which is a click:
     *
     *   inputDrive                   injection gain, moved by TIME (0.55 -> 0.14
     *                                across the range, a 12 dB jump)
     *   lowBandGain / highBandGain   per-pass feedback gain inside the loop,
     *                                moved by TIME, LOW, HIGH and the preset
     *   width                        scales the side signal, moved by WIDE
     *   outputMakeup                 wet trim, moved by the preset
     *
     * GAIN_SLEW_COEFF is per block, so at 48 kHz the time constant is about
     * 10 ms and a move settles in ~50 ms: too fast to feel as lag on a knob,
     * slow enough that nothing steps.
     */
    /** x one glide step toward t; true if x changed. */
    static inline bool glideTo(float& x, float t, float c) {
        const float n = x + c * (t - x);
        const bool moved = (n != x);
        x = n;
        return moved;
    }

    /**
     * The panel-driven glides, one step. Returns whether any value changed:
     * each one-pole stalls on a fixed point within a few ulps of its target,
     * and from there another step changes nothing -- so once a step has moved
     * nothing, every further step until a target changes would move nothing
     * too, and slewGains() can skip it. See glidesMoving_.
     */
    inline bool glideGains() {
        bool moved = false;
        moved |= glideTo(inputDrive, targetInputDrive  , GAIN_SLEW_COEFF);
        moved |= glideTo(lowBandGain, targetLowBandGain , GAIN_SLEW_COEFF);
        moved |= glideTo(highBandGain, targetHighBandGain, GAIN_SLEW_COEFF);
        moved |= glideTo(width, targetWidth       , GAIN_SLEW_COEFF);
        moved |= glideTo(outputMakeup, targetOutputMakeup, GAIN_SLEW_COEFF);

        // Crossfade weight between the two feedback matrices, so PILL entering
        // or leaving ping-pong bends instead of jumping. Snapped to the rails at
        // the ends so the steady state costs one comparison, not two matrices.
        // Shimmer re-injection. Leaving PILL=4 used to take the whole
        // ring-modulated feedback path out in one sample, which is why entering
        // tempio from esotico or stellare — the only two PILL=4 presets — was
        // the worst preset transition left once the colour crossfade was in.
        moved |= glideTo(shimmerDepth_, targetShimmerDepth_, GAIN_SLEW_COEFF);
        if (fabsf(targetShimmerDepth_ - shimmerDepth_) < 1e-5f) { moved |= (shimmerDepth_ != targetShimmerDepth_); shimmerDepth_ = targetShimmerDepth_; }

        // Mixdown weights and the PILL=0 mono fold.
        {
            const int activeCh = (pillar_ == 0) ? 2
                               : (pillar_ == 2) ? 6 : FDN_CHANNELS;
            // Split the active channels evenly between the sides. The old
            // `min(activeCh,4)` / `activeCh-4` gave PILL=2 four channels on the
            // left and two on the right, and since both sides are scaled by the
            // same fixed 0.5 below, that is a 4-versus-2 sum: tempio measured
            // 4.0 dB down on the right for no reason but the arithmetic. Six
            // channels means three a side. PILL=0's two-channel case keeps its
            // all-left split because it mono-folds immediately after.
            const int halfL = (activeCh <= 2) ? activeCh : activeCh / 2;
            const int halfR = (activeCh <= 2) ? 0        : activeCh / 2;
            for (int i = 0; i < FDN_CHANNELS; i++) {
                const float t = (i < 4) ? ((i < halfL) ? 1.0f : 0.0f)
                                        : ((i - 4 < halfR) ? 1.0f : 0.0f);
                moved |= glideTo(mixWeight[i], t, GAIN_SLEW_COEFF);
                // Land exactly on the rail: a weight left at 0.999999 would make
                // the settled mix differ from the same patch loaded cold.
                if (fabsf(t - mixWeight[i]) < 1e-5f) { moved |= (mixWeight[i] != t); mixWeight[i] = t; }
            }
            const float fold = (halfR == 0) ? 1.0f : 0.0f;
            moved |= glideTo(monoFold, fold, GAIN_SLEW_COEFF);
            if (fabsf(fold - monoFold) < 1e-4f) { moved |= (monoFold != fold); monoFold = fold; }
        }

        // Colour filter cutoff, and the depth of the delay modulation. Both are
        // panel-driven and both land straight on live signal — the cutoff via
        // the biquad it designs, the depth as a jump in the read position, which
        // is a click in the most literal sense.
        moved |= glideTo(baseFc, targetBaseFc  , GAIN_SLEW_COEFF);
        moved |= glideTo(modDepth, targetModDepth, GAIN_SLEW_COEFF);

        // The band-split crossover. Its state is continuous but the coefficient
        // is not: stepping it re-splits the current sample between the two
        // bands, and when LOW and HIGH are far apart — tempio to labirinto moves
        // both, in opposite directions, while DAMP jumps 1500 Hz to 5100 Hz —
        // that re-split is a step in the output.
        moved |= glideTo(dampingCoeff, targetDampingCoeff, GAIN_SLEW_COEFF);

        // Cross-feedback amount (PILL picks the base, BNCE scales it) and the
        // fade between two wirings of it.
        moved |= glideTo(crossGainLive, effectiveCrossGain(), GAIN_SLEW_COEFF);
        if (crossXfade < 1.0f) {
            moved |= glideTo(crossXfade, 1.0f, GAIN_SLEW_COEFF);
            if (crossXfade > 0.9999f) crossXfade = 1.0f;
        }

        const float wTarget = pingPong_ ? 1.0f : 0.0f;
        moved |= glideTo(pingPongBlend, wTarget, GAIN_SLEW_COEFF);
        if (fabsf(wTarget - pingPongBlend) < 1e-4f) { moved |= (pingPongBlend != wTarget); pingPongBlend = wTarget; }

        // The hall stage (PILL=5) fades in and out the same way: its
        // reflections are added to the output and its diffusers feed the
        // network, so switching it outright would step both.
        const float hTarget = (pillar_ == k_pillar_hall) ? 1.0f : 0.0f;
        moved |= glideTo(hallBlend, hTarget, GAIN_SLEW_COEFF);
        if (fabsf(hTarget - hallBlend) < 1e-4f) { moved |= (hallBlend != hTarget); hallBlend = hTarget; }

        // Same idea for the colour stage across a mode change. Once the fade
        // completes the outgoing states are dropped, so entering a mode again
        // starts from a clean filter rather than replaying what was in it.
        if (colourXfade < 1.0f) {
            moved = true;
            colourXfade += GAIN_SLEW_COEFF * (1.0f - colourXfade);
            if (colourXfade > 0.9999f) {
                colourXfade = 1.0f;
                memset(oldFilterState1,   0, sizeof(oldFilterState1));
                memset(oldFilterState2,   0, sizeof(oldFilterState2));
                memset(oldMetalState,     0, sizeof(oldMetalState));
                memset(oldCrystalAPState, 0, sizeof(oldCrystalAPState));
            }
        }
        return moved;
    }

    inline void slewGains() {
        if (gainsMoving_) gainsMoving_ = glideGains();

        // Which bank the input is fed into, alternating at the bounce rate.
        //
        // The feedback matrix writes each bank into the other one, so energy put
        // into the left bank first reaches the *right* output, one delay later.
        // Feeding the left bank always — which is what the old code did — makes
        // the right output the loud side of every single bounce: it carries the
        // odd-numbered ones and the left gets the even, so over any tail the
        // right side is ahead by exactly one bounce's worth of decay. Measured
        // on labirinto that is 10.2 dB, and 17.5 dB at BNCE=500. No amount of
        // stereo width fixes it, because it is not a width problem — one speaker
        // really is getting less of the reverb than the other.
        //
        // A static split cannot fix it either: solving for equal long-run totals
        // gives injectL == injectR, which is a symmetric network with no bounce
        // left in it at all. So alternate instead. Each bounce period the input
        // enters the other bank, which mirrors the series and balances the two
        // sides exactly, while any one transient still bounces as hard as before
        // — it just starts from whichever side the network happened to be on
        // when it was played.
        //
        // The handover is deliberately NOT one per bounce. The bounce is often
        // locked to the tempo (see SYNC) and the machine driving this is a drum
        // machine, so hits arrive on a grid that is an exact multiple of the
        // bounce — and against a one-per-bounce handover an even multiple lands
        // every hit in the same bank, which is the original defect back again
        // with extra steps. Swept, that reached +16.9 dB at BNCE=500 with hits
        // every 2 s, and +11.8 dB at BNCE=250 with hits every 0.5 s.
        //
        // Nothing requires the handover to track the bounce: the alternation
        // itself lives in the feedback matrix, and the injection bank only picks
        // which side a given hit starts on. What it must not do is stay in step
        // with the grid the hits arrive on. Two things had to go for that:
        //
        //   - the period. A fixed one bounce per handover puts every hit on an
        //     even multiple in the same bank: +16.9 dB at BNCE=500 with hits
        //     every 2 s. Scaling by the golden ratio removes the exact locks but
        //     not the near ones, which still measured +12.9 dB.
        //   - the strict left/right/left toggle. Even with a jittered period the
        //     bank is a function of how many handovers have elapsed, so a grid
        //     near an even number of them stays put for as long as the jitter
        //     takes to random-walk clear — about fifteen handovers, five seconds
        //     at BNCE=300, which is longer than the phrase. +6 dB survived.
        //
        // So neither: draw both the interval and the bank fresh each time. The
        // bank is then independent of everything, and the residual is an honest
        // coin-flip imbalance that shrinks with the length of the part.
        //
        // The audible consequence is that which speaker a hit starts from
        // varies, rather than always being the same one. The depth of the bounce
        // is untouched — that is the matrix's doing, not this.
        if (pingPongBlend > 0.0001f) {
            bankCountdown_ -= (float)NEON_LANES;
            if (bankCountdown_ <= 0.0f || isNotFinite(bankCountdown_)) {
                const uint32_t r = bankRandom();
                const float u = (float)(r >> 8) * (1.0f / 16777216.0f);   // [0,1)
                const float bounces = BANK_SWING_MIN
                                    + u * (BANK_SWING_MAX - BANK_SWING_MIN);
                bankCountdown_ = fmaxf(1.0f, bounceTimeMs * 0.001f * sampleRate * bounces);
                bankTarget_    = (bankRandom() & 0x80000000u) ? 1.0f : 0.0f;
            }
        }
        // One-poled so the handover takes a few ms rather than a sample.
        // BANK_SWING_COEFF is deliberately faster than GAIN_SLEW_COEFF: this has
        // to settle well inside one bounce, or both banks are fed at once and
        // the alternation washes out.
        bankSwing_ += BANK_SWING_COEFF * (bankTarget_ - bankSwing_);

    }

    /**
     * Jump the slewed gains straight to their targets. Used where there is no
     * signal to click — construction, and clear() on reset/suspend — so the
     * engine never starts a hit with a gain still gliding up from a stale value.
     */
    inline void snapDelayTimes() {
        for (int i = 0; i < FDN_CHANNELS; i++) {
            delayTimes[i] = targetDelayTimes[i];
            delayStep[i]  = 0.0f;
        }
        currentPreDelaySamples = targetPreDelaySamples;
    }

    inline void snapGains() {
        inputDrive    = targetInputDrive;
        lowBandGain   = targetLowBandGain;
        highBandGain  = targetHighBandGain;
        width         = targetWidth;
        outputMakeup  = targetOutputMakeup;
        shimmerDepth_ = targetShimmerDepth_;
        dampingCoeff  = targetDampingCoeff;
        baseFc        = targetBaseFc;
        modDepth      = targetModDepth;
        crossGainLive = effectiveCrossGain();
        crossXfade    = 1.0f;
        pingPongBlend = pingPong_ ? 1.0f : 0.0f;
        hallBlend     = (pillar_ == k_pillar_hall) ? 1.0f : 0.0f;
        {
            const int activeCh = (pillar_ == 0) ? 2
                               : (pillar_ == 2) ? 6 : FDN_CHANNELS;
            // Split the active channels evenly between the sides. The old
            // `min(activeCh,4)` / `activeCh-4` gave PILL=2 four channels on the
            // left and two on the right, and since both sides are scaled by the
            // same fixed 0.5 below, that is a 4-versus-2 sum: tempio measured
            // 4.0 dB down on the right for no reason but the arithmetic. Six
            // channels means three a side. PILL=0's two-channel case keeps its
            // all-left split because it mono-folds immediately after.
            const int halfL = (activeCh <= 2) ? activeCh : activeCh / 2;
            const int halfR = (activeCh <= 2) ? 0        : activeCh / 2;
            for (int i = 0; i < 4; i++)             mixWeight[i] = (i < halfL) ? 1.0f : 0.0f;
            for (int i = 4; i < FDN_CHANNELS; i++)  mixWeight[i] = (i - 4 < halfR) ? 1.0f : 0.0f;
            monoFold = (halfR == 0) ? 1.0f : 0.0f;
        }
        colourXfade   = 1.0f;
    }

    /*===========================================================================*/
    /* Vectorized Delay Line Write */
    /*===========================================================================*/
    inline void writeDelayLines4(const float32x4_t* signals) {
        // signals are [channel][time]; the delay line stores [time].samples[channel].
        // Transpose to [time][channel] so each time slice (8 channels) is written
        // with two aligned vector stores instead of 32 scalar scatter-stores.
        float32x4_t tLo[NEON_LANES], tHi[NEON_LANES];
        neon_transpose4(&signals[0], tLo);   // tLo[s] = channels 0..3 at time s
        neon_transpose4(&signals[4], tHi);   // tHi[s] = channels 4..7 at time s

        for (int s = 0; s < NEON_LANES; s++) {
            uint32_t pos = (writePos + s) & BUFFER_MASK;
            vst1q_f32(&delayLine[pos].samples[0], tLo[s]);
            vst1q_f32(&delayLine[pos].samples[4], tHi[s]);
        }
        writePos = (writePos + NEON_LANES) & BUFFER_MASK;
    }

    /*===========================================================================*/
    /* Main Processing Loop */
    /*===========================================================================*/

    // Compiled twice: with the hall stage (kHall, PILL = 5 or fading to or
    // from it) and without.  One function with the stage's two calls in it
    // cost the five presets that never take them 1 % — the calls alone change
    // how the rest of the function keeps its registers — and the copy without
    // them is what those presets ran before the stage existed.  The caller
    // picks on hallBlend; see hallOn below for the one block where that
    // differs from what this function would have picked.
    template <bool kHall>
    void process4Samples(const float* inL, const float* inR,
                         float* outL, float* outR) {

        // Load 4 input samples for L and R channels
        float32x4_t inL4 = vld1q_f32(inL);
        float32x4_t inR4 = vld1q_f32(inR);

        // APC WAKE-UP: check raw input BEFORE the bypass guard.
        // activeSampleCount starts at 0 after clear(); the code that resets it
        // from the delayed signal is after the pre-delay write, which is itself
        // gated by this guard — so without a raw-input check here the reverb
        // would never activate from bypass.
        bool signal_active_4 = false;
        {
            float32x4_t absL = vabsq_f32(inL4);
            float32x4_t absR = vabsq_f32(inR4);
            float32x4_t absIn = vmaxq_f32(absL, absR);
            float32x4_t mx1 = vmaxq_f32(absIn, vextq_f32(absIn, absIn, 2));
            float mx = vgetq_lane_f32(vmaxq_f32(mx1, vextq_f32(mx1, mx1, 1)), 0);
            signal_active_4 = (mx > 1e-4f);
            if (mx > 1e-5f) {
                // Waking from silence. Everything that glides does so to avoid
                // bending audio that is already sounding — and there is none, so
                // any pending glide would only make the first hit start on the
                // wrong settings. This is also what makes a preset chosen while
                // the pattern is stopped take effect exactly as asked: init()
                // snaps the geometry before loadPreset() has picked it, so
                // without this the very first hit of a session would slide into
                // place over a few hundred milliseconds.
                if (activeSampleCount <= 0) { snapDelayTimes(); snapGains(); }
                activeSampleCount = (int)(sampleRate * (1.0f + decay * 5.0f));
            }
        }
        // Noise envelope: fast attack (~83ms), slow release for smooth stellare onset/offset.
        if (signal_active_4)
            noiseEnvelope += 0.001f * (1.0f - noiseEnvelope);
        else
            noiseEnvelope -= 0.0005f * noiseEnvelope;

        if (activeSampleCount <= 0) {
            float32x4_t zero = vdupq_n_f32(0.0f);
            vst1q_f32(outL, zero);
            vst1q_f32(outR, zero);
            return;
        }

        // Convert to mono for FDN input
        float32x4_t inMono = vmulq_f32(vaddq_f32(inL4, inR4), vdupq_n_f32(0.5f));

        // =================================================================
        // 1 & 2. PRE-DELAY (Smoothed, Interpolated, Write-Before-Read)
        // =================================================================
        float monoLanes[NEON_LANES];
        vst1q_f32(monoLanes, inMono); // Unpack the NEON vector
        float delayedLanes[NEON_LANES];

        for (int s = 0; s < NEON_LANES; s++) {
            // 1. WRITE FIRST: Guarantees 0.0ms delay instantly reads this exact sample
            preDelayBuffer[preDelayWritePos] = monoLanes[s];

            // 2. Slew Limiter (1-Pole Low-Pass per sample), rate-limited for the
            //    same reason the FDN delay lengths are: PDLY swept end to end is
            //    9600 samples inside a 1000-sample time constant, which drives
            //    the read pointer backwards at 8.6x rather than bending pitch.
            {
                float step = 0.001f * (targetPreDelaySamples - currentPreDelaySamples);
                currentPreDelaySamples +=
                    fmaxf(-DELAY_MAX_RATE, fminf(DELAY_MAX_RATE, step));
            }

            // 3. Fractional Read Position
            float pd_read_pos = (float)preDelayWritePos - currentPreDelaySamples;

            // Branchless wrap
            // One buffer of bias is enough (setPreDelay clamps the target below
            // PREDELAY_BUFFER_SIZE) and keeps the fractional part precise.
            float safe_pd_pos = pd_read_pos + (float)PREDELAY_BUFFER_SIZE;
            int32_t pd_idx1 = (int32_t)safe_pd_pos;
            int32_t pd_idx2 = pd_idx1 + 1;

            // Mask to buffer size
            uint32_t idx1 = pd_idx1 & PREDELAY_MASK;
            uint32_t idx2 = pd_idx2 & PREDELAY_MASK;
            float pd_frac = safe_pd_pos - (float)pd_idx1;

            // 4. Linear Interpolation Read
            float val1 = preDelayBuffer[idx1];
            float val2 = preDelayBuffer[idx2];
            delayedLanes[s] = val1 + pd_frac * (val2 - val1);

            // 5. Advance write head for the NEXT sample inside the block
            preDelayWritePos = (preDelayWritePos + 1) & PREDELAY_MASK;
        }

        // Repack into the NEON vector for the rest of the FDN engine
        float32x4_t delayedMono = vld1q_f32(delayedLanes);

        // Hall routing (PILL=5): the reflections, and what feeds the network.
        // Off (hallBlend 0) the network is fed delayedMono exactly as before.
        // The caller chose the instantiation on hallBlend before this block's
        // wake-up check, which can snap hallBlend (snapGains): a PILL change
        // made while the unit sat silent then takes effect one block (four
        // samples) later than the snap, which nothing can hear.
        float32x4_t netIn = delayedMono;
        float32x4_t hallL = vdupq_n_f32(0.0f), hallR = vdupq_n_f32(0.0f);
        const bool hallOn = kHall;
        if (hallOn) processHall4(delayedMono, netIn, hallL, hallR);
        else        hallRunning = false;

        // =================================================================
        // 3. Read from all 8 delay lines for 4 samples using current phases
        // =================================================================
        float32x4_t delayOut[FDN_CHANNELS];
        readDelayLines4(delayOut);


        // =================================================================
        // 4. Active Partial Counting (CPU Optimization)
        // =================================================================
        float32x4_t energy = vdupq_n_f32(0.0f);

        for (int ch = 0; ch < FDN_CHANNELS; ch++) {
            energy = vmlaq_f32(
                energy,
                delayOut[ch],
                delayOut[ch]
            );
        }
        // accross vector sum is not availabe in NEON v7
        float e[4];
        vst1q_f32(e, energy);
        float totalEnergy =
            e[0] + e[1] + e[2] + e[3];

        // Watchdog. totalEnergy is the sum of squares of everything currently in
        // the delay lines, so it is already the one number that sees the whole
        // feedback state — a NaN anywhere makes it NaN, and a runaway makes it
        // enormous. Testing it costs one comparison on a value we computed
        // anyway, and it is the difference between a unit that drops out for a
        // few milliseconds and one that has to be power-cycled: a NaN in an FDN
        // never washes out, it circulates forever and takes the host's mix bus
        // with it.
        //
        // The NaN half of that has to be asked for on the bits. This was
        // `!(totalEnergy < 1e30f)`, written inverted on the understanding that
        // NaN fails every comparison and so takes the branch — true of the
        // language, false of this build, which is compiled -ffast-math and
        // therefore -ffinite-math-only. Under those flags the inverted
        // comparison is folded to `totalEnergy >= 1e30f` and a NaN takes the
        // branch no longer. The runaway half still needs the threshold, so keep
        // both tests.
        if (isNotFinite(totalEnergy) || totalEnergy >= 1e30f) {
            clear();
            float32x4_t zero = vdupq_n_f32(0.0f);
            vst1q_f32(outL, zero);
            vst1q_f32(outR, zero);
            return;
        }

        if (totalEnergy > 1e-8f) { // Lower threshold for smoother tail
            // Signal present: reset counter to maximum reverb tail length
            // RT60 roughly corresponds to decay time + predelay
            activeSampleCount = (int)(sampleRate * (2.0f + decay * 8.0f)); // Longer tail count
        } else if (activeSampleCount > 0) {
            // Signal absent: decrement counter
            activeSampleCount -= NEON_LANES;
        }

        // If counter has expired, bypass FDN processing to save cycles
        if (activeSampleCount <= 0) {
            float32x4_t zero = vdupq_n_f32(0.0f);
            vst1q_f32(outL, zero);
            vst1q_f32(outR, zero);
            // Zero the positions being skipped so old reverb data doesn't
            // replay when the FDN reactivates after silence.
            for (int s = 0; s < NEON_LANES; s++) {
                uint32_t pos = (writePos + s) & BUFFER_MASK;
                vst1q_f32(&delayLine[pos].samples[0], zero);
                vst1q_f32(&delayLine[pos].samples[4], zero);
            }
            writePos = (writePos + NEON_LANES) & BUFFER_MASK;
            return;
        }

        // =================================================================
        // 5. Advance the per-block state for the next block (after the reads, so
        //    nothing here clobbers a phase this block still needs)
        // =================================================================
        updateRandomLfo();
        if (delaysMoving_) delaysMoving_ = slewDelayTimes();
        slewGains();

        float modAmount = diffusion * modDepth;   // diffusion is DFSN (0..1)
        float fcMod = smoothedLfoValue * modAmount * 500.0f;  // ± up to 500 Hz

        // =================================================================
        // 6. Input drive
        // =================================================================
        // The per-pass feedback gains (lowBandGain / highBandGain) come from the
        // requested RT60 and are applied inside the filter chain, not here.
        // inputDrive is recomputed with them, see updateDecayGains().
        float32x4_t feedback = vdupq_n_f32(inputDrive);

        // =================================================================
        // Apply the feedback mixing matrix (vectorized)
        // =================================================================
        // PILL=1 swaps the two 4-channel banks on every pass so the tail
        // physically alternates between left and right; every other mode uses
        // the fully-diffusing 8-point Hadamard.
        //
        // PILL is a discrete switch, but swapping the matrix outright rewrites
        // what every delay line receives in one sample — the loudest single
        // click left in the engine, and one the preset knob triggers too. Blend
        // between the two over pingPongBlend instead. A convex combination of
        // two orthonormal matrices has norm at most 1 (triangle inequality), so
        // the transition can only lose a little energy, never add any: the tail
        // dips imperceptibly for 50 ms rather than jumping.
        float32x4_t mixed[FDN_CHANNELS];
        if (pingPongBlend >= 0.9999f) {
            applyPingPongMatrix(delayOut, mixed);
        } else if (pingPongBlend <= 0.0001f) {
            applyHadamard4(delayOut, mixed);
        } else {
            float32x4_t diffuse[FDN_CHANNELS], bounce[FDN_CHANNELS];
            applyHadamard4(delayOut, diffuse);
            applyPingPongMatrix(delayOut, bounce);
            const float w = pingPongBlend;
            for (int i = 0; i < FDN_CHANNELS; i++)
                mixed[i] = vmlaq_n_f32(vmulq_n_f32(diffuse[i], 1.0f - w), bounce[i], w);
        }

        // Per-channel IIR filter chain — frequency-dependent decay (always),
        // resonant biquad (all modes but noise), metal comb (metal), crystal
        // allpass (crystal) — all run channel-parallel on NEON via a transpose.
        //
        // Screech Fix: filter coefficients are only re-derived every 8 blocks.
        bool recalcCoeffs;
        if (--filterUpdateCounter <= 0) { filterUpdateCounter = 8; recalcCoeffs = true; }
        else                            { recalcCoeffs = false; }
        if (recalcCoeffs && filterMode != kFilterNoise) {
            float fc = fmaxf(20.0f, fminf(sampleRate * 0.45f, baseFc + fcMod));
            updateFilterCoeffsAt(fc);
        }
        // Built once and shared by both groups: the sets are per-engine, not
        // per-group, and rebuilding them per call showed up in the profile.
        const colourSet_t live = liveColour();
        const colourSet_t prev = previousColour();
        applyChannelFilters4Group(mixed, 0, live, prev);
        applyChannelFilters4Group(mixed, 4, live, prev);

        // 3. Inject Environmental Noise (Brown, Pink, White, Blue, Violet, Grey)
        // noiseEnvelope smoothly fades noise in/out with signal activity (prevents
        // abrupt onset/offset of stellare noise). gainScale bounds steady-state level.
        addColouredNoise(mixed, FDN_CHANNELS, (1.0f - unifiedDecay) * noiseEnvelope);

        // 4. Apply cross‑channel feedback
        applyCrossFeedback(mixed);

        // 4b. Tap the stereo output HERE, before the input is injected below.
        //
        // The network state is what this unit is for. The input is not part of
        // it: injecting it into mixed[] and then summing mixed[] for the output
        // put an undelayed copy of the dry signal straight into the left
        // channel, because both injection points (channels 0 and 2) live in the
        // left bank. It measured a 0.99 correlation with the dry input on
        // labirinto, 0.97 on tempio, 0.92 on esotico — that is not a reverb tail
        // with some input in it, that is the input with some tail on top. It
        // also pinned the left output at the limiter ceiling on every impulse
        // (0.9333 from a single unit sample, on all five presets), so the loud
        // side was clipping on every hit.
        //
        // On a wet-only send like this one the result is a unit whose left
        // channel is mostly dry and whose right channel carries the reverb, and
        // on the drumlogue — where the hardware adds its own dry — that reads as
        // the effect only reaching one speaker. It also flattened the ping-pong:
        // the left half of every bounce was buried under a dry copy that does
        // not bounce.
        //
        // Everything the tail is made of — matrix, colour, noise, cross-feedback
        // — is already in mixed[] at this point. What moving the tap up skips is
        // the in-loop saturator (step 6), which the output limiter at the end of
        // this function duplicates, and the shimmer (step 7), which injects
        // +shim into channel 6 and -shim into channel 7 and therefore sums to
        // exactly zero in the right output anyway; it is heard on the next pass
        // through the matrix either way.
        float32x4_t leftSum  = vdupq_n_f32(0.0f);
        float32x4_t rightSum = vdupq_n_f32(0.0f);
        {
            // How many channels reach the output is a PILL decision (2, 6 or 8),
            // and changing the count outright steps the sum: esotico or stellare
            // to tempio drops channels 6 and 7 from the right output in a single
            // sample, which measured a 39% jump on that side. mixWeight holds
            // one slewed 0..1 per channel instead, so channels fade out of the
            // mix rather than vanishing from it. See slewGains().
            for (int i = 0; i < 4; i++)
                leftSum  = vmlaq_n_f32(leftSum,  mixed[i], mixWeight[i]);
            for (int i = 4; i < FDN_CHANNELS; i++)
                rightSum = vmlaq_n_f32(rightSum, mixed[i], mixWeight[i]);
        }

        // 5. Add input.
        //
        // Ping-pong excites the left bank only, so the very first echo is hard
        // left and the tail starts bouncing from a known side; feeding both
        // banks would start it centred and wash the effect out. Every other mode
        // is diffuse enough to need excitation into more channels. The two
        // patterns share channels 0 and 2 and differ only in 5 and 7, so fading
        // those two on pingPongBlend is the whole crossfade — and it has to be
        // faded, because switching the injection outright stops writing input
        // into two of the eight delay lines in a single sample.
        // In ping-pong the entry bank alternates at the bounce rate — see the
        // note in slewGains() for why it has to. injL and injR sum to 1, so the
        // drive into the network is the same whichever side is being fed, and
        // the pair collapses to the old left-only injection whenever the mode is
        // not ping-pong (bankSwing_ is gated by pingPongBlend).
        float32x4_t inputVec = vmulq_f32(netIn, feedback);
        const float injR = pingPongBlend * bankSwing_;
        const float injL = 1.0f - injR;
        mixed[0] = vaddq_f32(mixed[0], vmulq_n_f32(inputVec, injL));
        mixed[2] = vaddq_f32(mixed[2], vmulq_n_f32(inputVec, 0.7f * injL));  // was 0.5f
        if (injR > 0.0001f) {
            mixed[4] = vaddq_f32(mixed[4], vmulq_n_f32(inputVec, injR));
            mixed[6] = vaddq_f32(mixed[6], vmulq_n_f32(inputVec, 0.7f * injR));
        }
        const float diffuseInject = 1.0f - pingPongBlend;
        if (diffuseInject > 0.0001f) {
            mixed[5] = vaddq_f32(mixed[5], vmulq_n_f32(inputVec, -0.5f  * diffuseInject));
            mixed[7] = vaddq_f32(mixed[7], vmulq_n_f32(inputVec,  0.35f * diffuseInject));
        }

        // 6. Soft saturation, only where the network is actually running hot.
        //
        // The previous limiter was x/(1+|x|), whose gain is 1/(1+|x|) at *every*
        // level: a tail sitting at 0.3 lost 2.3 dB on every trip round the loop,
        // roughly -16 dB/s of extra decay on top of the feedback gain, and loud
        // hits decayed faster than quiet ones. That is most of why the reverb
        // sounded weak and short.
        //
        // softClipN is exactly y = x below kLimitThreshold, so the tail decays
        // at the rate TIME asked for and nothing else; above the knee it
        // compresses smoothly and never expands (|dy/dx| <= 1), so the FDN
        // stays bounded without the hard-clip DC lockup that hung stellare.
        applySoftSaturation(mixed);

        // =================================================================
        // Exotic Low-Pitching Shimmer (PILL=4) - NEON Vectorized
        // =================================================================
        applyExoticShimmer(mixed);

        // =================================================================
        // Write back to delay lines
        // =================================================================
        writeDelayLines4(mixed);

        // =================================================================
        // Mix down to stereo — routing depends on PILL value
        // =================================================================
        // Channels 0-3 feed the left output and 4-7 the right, for every mode.
        // In ping-pong that split is what makes the bank swap audible; the
        // alternation lives in the feedback matrix, not in the panning.
        //
        // leftSum and rightSum were accumulated at step 4b, before the input was
        // injected — see the note there for why.
        float32x4_t leftMix, rightMix;
        {
            // Fixed 0.5 normalization (vs 1/halfL=0.25 for 8ch) gives 6dB more output,
            // making the reverb tail immediately audible. Soft saturation above keeps
            // individual channels < 1 so summing 4 channels × 0.5 stays below 2.0.
            leftMix  = vmulq_f32(leftSum,  vdupq_n_f32(0.5f));
            rightMix = vmulq_f32(rightSum, vdupq_n_f32(0.5f));
            // PILL=0 folds to mono. Slewed for the same reason as the weights.
            if (monoFold > 0.0001f)
                rightMix = vmlaq_n_f32(vmulq_n_f32(rightMix, 1.0f - monoFold),
                                       leftMix, monoFold);
        }

        // Apply stereo width:  mid = (L+R)*0.5, side = (L-R)*0.5
        // outL_wet = mid + side*width,  outR_wet = mid - side*width
        float32x4_t mid = vmulq_f32(vaddq_f32(leftMix, rightMix), vdupq_n_f32(0.5f));
        float32x4_t side = vmulq_f32(vsubq_f32(leftMix, rightMix), vdupq_n_f32(0.5f));
        float32x4_t width4 = vdupq_n_f32(width);

        float32x4_t wetL = vaddq_f32(mid, vmulq_f32(side, width4));
        float32x4_t wetR = vsubq_f32(mid, vmulq_f32(side, width4));

        // Per-mode output makeup (levels dark modes up to the resonant ones).
        float32x4_t mk = vdupq_n_f32(outputMakeup);
        wetL = vmulq_f32(wetL, mk);
        wetR = vmulq_f32(wetR, mk);

        // Hall routing: the tail decorrelated a side, and the reflections,
        // after WIDE (they are decorrelated already).
        if (hallOn) {
            const float32x4x2_t o = hallOutput4(wetL, wetR, hallL, hallR);
            wetL = o.val[0];
            wetR = o.val[1];
        }

        // Output ceiling. This is a send effect: whatever the user does to TIME
        // and DAMP, the unit must not be able to throw several times full scale
        // at the mix bus. Same curve as the in-loop saturator, so it is
        // transparent at working levels and only bites on the way to the wall.
        {
            float32x4_t s[2] = { wetL, wetR };
            softClipPair(s);
            wetL = s[0]; wetR = s[1];
        }

        // Store wet signal directly (hardware handles dry+wet blend)
        vst1q_f32(outL, wetL);
        vst1q_f32(outR, wetR);
    }

    /*===========================================================================*/
    /* Hall routing (PILL=5)                                                     */
    /*===========================================================================*/

    // Four samples into a hall line at w, and into the mirror past its end
    // (2 * NEON_LANES slots, of which reads use the first three): a read of
    // four consecutive samples starting near the end then never wraps.  With
    // the host's 64-frame renders w stays a multiple of 4 and the store is one
    // vector (two near the start); after a remainder render it may straddle
    // the end, which is done a sample at a time.
    static inline void hallStore4(float* line, uint32_t mask, uint32_t size, uint32_t w, float32x4_t v) {
        const uint32_t i = w & mask;
        if (i + NEON_LANES <= size) {
            vst1q_f32(&line[i], v);
            if (i < NEON_LANES) vst1q_f32(&line[size + i], v);
            return;
        }
        float t[NEON_LANES];
        vst1q_f32(t, v);
        for (int s = 0; s < NEON_LANES; s++) {
            const uint32_t j = (w + (uint32_t)s) & mask;
            line[j] = t[s];
            if (j < NEON_LANES) line[size + j] = t[s];
        }
    }

    // One Schroeder all-pass of the hall stage, four samples at once: every
    // delay here (139 samples and up) is far longer than a block, so the four
    // reads come from earlier blocks and none waits on this block's writes.
    inline float32x4_t hallAllpass4(int i, float32x4_t x, uint32_t w) {
        float* line = hallAp[i];
        const float g = k_hall_ap_gain[i];
        const float32x4_t z = vld1q_f32(&line[(w - k_hall_ap_delay[i]) & HALL_AP_MASK]);
        const float32x4_t v = vmlaq_n_f32(x, z, g);
        hallStore4(line, HALL_AP_MASK, HALL_AP_SIZE, w, v);
        return vmlsq_n_f32(z, v, g);
    }

    void clearHall() {
        memset(hallEr, 0, sizeof(hallEr));
        memset(hallAp, 0, sizeof(hallAp));
        hallLpL = hallLpR = 0.0f;
        hallHpZ1 = hallHpZ2 = 0.0f;
        hallPos = 0;
    }

    /**
     * Four samples of the hall stage.  p is the pre-delayed mono input; netIn
     * gets what the network is fed (crossfaded from p by hallBlend), and erL /
     * erR the reflections, already at their output level × hallBlend.
     *
     * Only the hall copy of process4Samples calls it.  It was put out of line
     * when there was one copy (inlined, the five presets that never run it
     * paid 1-3 % for the space); inlined into the hall copy it would save
     * cinema 0.4 %, so it stays as it is.
     *
     * A stage that sat idle holds whatever it heard when it stopped — maybe
     * seconds ago — so it starts from silence whenever it starts again.
     */
    __attribute__((noinline))
    void processHall4(float32x4_t p, float32x4_t& netIn, float32x4_t& erL, float32x4_t& erR) {
        if (!hallRunning) { clearHall(); hallRunning = true; }
        const uint32_t w = hallPos;
        const int lanes = hallLanes;   // real frames in this block

        // The send's low cut (HALL_IN_HP_*), one sample after another
        // (transposed direct form II).  The network's own input, crossfaded
        // below, stays the unfiltered p.
        const float32x4_t raw = p;
        {
            float q4[NEON_LANES];
            vst1q_f32(q4, p);
            for (int s = 0; s < lanes; s++) {
                const float x = q4[s];
                const float y = HALL_IN_HP_B0 * x + hallHpZ1;
                hallHpZ1 = HALL_IN_HP_B1 * x - HALL_IN_HP_A1 * y + hallHpZ2;
                hallHpZ2 = HALL_IN_HP_B0 * x - HALL_IN_HP_A2 * y;
                q4[s] = y;
            }
            p = vld1q_f32(q4);
        }

        // The input into the reflections' line; then the reflections, each
        // tap's four samples in one load.
        hallStore4(hallEr, HALL_ER_MASK, HALL_ER_SIZE, w, p);
        float32x4_t aL = vdupq_n_f32(0.0f), aR = vdupq_n_f32(0.0f);
        for (int k = 0; k < HALL_ER_TAPS; k++) {
            aL = vmlaq_n_f32(aL, vld1q_f32(&hallEr[(w - k_hall_er_delay_l[k]) & HALL_ER_MASK]), k_hall_er_gain_l[k]);
            aR = vmlaq_n_f32(aR, vld1q_f32(&hallEr[(w - k_hall_er_delay_r[k]) & HALL_ER_MASK]), k_hall_er_gain_r[k]);
        }

        // Diffused a side; then the walls' absorption, a one-pole, which is
        // the only part that has to go one sample after another.
        aL = hallAllpass4(1, hallAllpass4(0, aL, w), w);
        aR = hallAllpass4(3, hallAllpass4(2, aR, w), w);
        float l4[NEON_LANES], r4[NEON_LANES];
        vst1q_f32(l4, aL);
        vst1q_f32(r4, aR);
        for (int s = 0; s < lanes; s++) {
            hallLpL += HALL_ER_LP * (l4[s] - hallLpL);
            hallLpR += HALL_ER_LP * (r4[s] - hallLpR);
            l4[s] = hallLpL;
            r4[s] = hallLpR;
        }
        const float32x4_t eL = vld1q_f32(l4), eR = vld1q_f32(r4);

        // The network's input, from the source and the reflections, through
        // four all-passes in series.
        float32x4_t x = vmlaq_n_f32(vmulq_n_f32(p, HALL_SRC_SEND), vaddq_f32(eL, eR), HALL_ER_SEND);
        x = hallAllpass4(4, x, w);
        x = hallAllpass4(5, x, w);
        x = hallAllpass4(6, x, w);
        x = hallAllpass4(7, x, w);
        hallPos = w + NEON_LANES;

        const float h = hallBlend;
        netIn = vmlaq_n_f32(raw, vsubq_f32(x, raw), h);
        erL = vmulq_n_f32(eL, h * HALL_ER_LEVEL);
        erR = vmulq_n_f32(eR, h * HALL_ER_LEVEL);
    }

    /**
     * The hall's output, after WIDE and the makeup: the tail through two
     * all-passes a side (see k_hall_ap_delay for why), then the reflections
     * added.  Runs after processHall4 in the same block, so it writes its
     * lines at the position that one did; out of line like that one.
     *
     * The crossfade over a PILL change is on the all-passes' input, not their
     * output: the stage starts with empty lines under a tail that is already
     * ringing, and each line's first sample comes back out a whole delay
     * later.  Faded at the output, that return is a step of the tail's full
     * level times hallBlend by then (22 % of level entering PILL 5 on the click
     * test); faded at the input, it returns at the level hallBlend had when it
     * went in, which is about nothing.
     */
    __attribute__((noinline))
    float32x4x2_t hallOutput4(float32x4_t wetL, float32x4_t wetR, float32x4_t erL, float32x4_t erR) {
        const uint32_t w = hallPos - NEON_LANES;
        const float h = hallBlend;
        const float32x4_t xL = vmulq_n_f32(wetL, h), xR = vmulq_n_f32(wetR, h);
        const float32x4_t dL = hallAllpass4(9, hallAllpass4(8, xL, w), w);
        const float32x4_t dR = hallAllpass4(11, hallAllpass4(10, xR, w), w);
        float32x4x2_t o;
        o.val[0] = vaddq_f32(vaddq_f32(vsubq_f32(wetL, xL), dL), erL);
        o.val[1] = vaddq_f32(vaddq_f32(vsubq_f32(wetR, xR), dR), erR);
        return o;
    }

    /*===========================================================================*/
    /* Remainder frames                                                          */
    /*===========================================================================*/

    /**
     * Render 1-3 leftover frames.
     *
     * The DSP only exists in the 4-wide form, so the remainder is zero-padded up
     * to a full block and the surplus outputs are discarded. The write heads are
     * then wound back to advance by exactly the frames the host asked for, so
     * the padding cannot make the reverb run fast: the delay-line frames written
     * past the end are simply overwritten by the next call. The hall stage's
     * serial filters skip the padding (hallLanes); the network's filter and
     * LFO states see the extra samples of silence, which is a sub-microsecond
     * error once per render call and does not accumulate.
     *
     * This replaces a hand-written scalar twin of the whole engine. It had
     * drifted a long way from the vector path -- no colour biquad, no metal
     * comb, no crystal allpass, no cross-feedback, no noise injection, no delay
     * slew, input into one channel instead of four, and 21x the modulation
     * depth -- while writing into the same delay lines as the vector path.
     */
    void processPartial(const float* inL, const float* inR,
                        float* outL, float* outR, int n) {
        float padL[NEON_LANES] = {0.0f, 0.0f, 0.0f, 0.0f};
        float padR[NEON_LANES] = {0.0f, 0.0f, 0.0f, 0.0f};
        float tmpL[NEON_LANES], tmpR[NEON_LANES];
        for (int i = 0; i < n; i++) { padL[i] = inL[i]; padR[i] = inR[i]; }

        const int wp0  = writePos;
        const int pdp0 = preDelayWritePos;
        const uint32_t hp0 = hallPos;

        hallLanes = n;
        if (hallBlend > HALL_BLEND_OFF) process4Samples<true>(padL, padR, tmpL, tmpR);
        else                            process4Samples<false>(padL, padR, tmpL, tmpR);
        hallLanes = NEON_LANES;

        writePos = (wp0 + n) & BUFFER_MASK;
        // The hall's lines share one write counter; wind it back the same way
        // (it only moved if the stage ran).
        if (hallPos != hp0) hallPos = hp0 + (uint32_t)n;
        // The APC bypass path returns before touching the pre-delay line, so
        // only wind that head back if it actually moved.
        if (preDelayWritePos != pdp0)
            preDelayWritePos = (pdp0 + n) & PREDELAY_MASK;

        for (int i = 0; i < n; i++) { outL[i] = tmpL[i]; outR[i] = tmpR[i]; }
    }

    /*===========================================================================*/
    /* Initialization */
    /*===========================================================================*/
    /** use the 18-EDO Equal Division of the Octave) math formula ($2^{n/18}$)
     * to perfectly space the LFO frequencies into a microtonal scale.
     * By applying 8 independent, slow Doppler pitch-shifts to the delay lines—tuned
     * exactly to microtonal intervals—the 8 echoes will physically rub against each
     * other inside the Hadamard matrix. This creates the dense,
     * acoustic "beating" and complex harmonic interference that Cochrane
     * defines as true microtonal shimmer.*/
    void initMicrotonalShimmer()
    {
        // Set up standard swirl (e.g., random slow rates between 0.2Hz and 0.8Hz)
        // Set up Cochrane 18-EDO rates (as discussed previously)
        for(int i=0; i<FDN_CHANNELS; i++) {
            channelPhase_[i] = (float)i / (float)FDN_CHANNELS; // Stagger phases 0.0 to 1.0

            // Example Swirl Rates (prime-ish relationships)
            float s_hz = 0.2f + (0.1f * i);
            swirlRate_[i] = s_hz / sampleRate;

            // 18-EDO Cochrane Rates (Base 0.5Hz)
            float steps_18[8] = {0.0f, 1.0f, 3.0f, 4.0f, 6.0f, 7.0f, 9.0f, 10.0f};
            microtonalRate_[i] = (0.5f * fasterpowf(2.0f, steps_18[i] / 18.0f)) / sampleRate; // at Init use accurate function
        }
    }

    /*===========================================================================*/
    /* Private Member Variables */
    /*===========================================================================*/

    // ============================================================================
    // Parameter State (mirrors header.c defaults)
    // ============================================================================
    // ID 0:  PRESET 0..4               default 0 (foresta)
    // ID 1:  TIME   1..100             default 50   mid-band RT60
    // ID 2:  LOW    1..100             default 50   low-band RT60 multiplier
    // ID 3:  HIGH   1..100             default 70   high-band RT60 multiplier
    // ID 4:  DAMP   20..1000           default 250  (×10 in code → 2500 Hz)
    // ID 5:  WIDE   0..200 %           default 100
    // ID 6:  DFSN   0..100 %           default 100
    // ID 7:  PILL   0..4               default 3
    // ID 8:  SHMR   0..100             default 35   shimmer frequency (PILL=4)
    // ID 9:  PDLY   0..200             default 0 (ms)
    // ID 10: VIBR   1..30              default 10   (×0.1 → 0.1..3.0 Hz)
    // ID 11: BNCE   60..500            default 180  ping-pong bounce time (ms)
    // ID 12: SYNC   0..5               default 0    bounce note division (off)
    int32_t params_[k_total]  __attribute__((aligned(16)));
    float sampleRate;
    int writePos;
    float decay;
    float diffusion;
    float modDepth;        // delay-modulation depth, slewed
    float targetModDepth;  // what PILL and DFSN ask for
    float modRate;
    float width, targetWidth;   // stereo width 0..2, slewed (see slewGains())
    float dampingCoeff;        // one-pole LPF coeff for damping, slewed
    float targetDampingCoeff;  // what DAMP asks for
    float lowDecayMult;  // low-freq decay multiplier
    float highDecayMult; // high-freq decay multiplier

    bool  initialized;
    int   pillar_;        /* 0..4 - pillar count / routing mode */
    bool  pingPong_;      /* true when pillar_==1 */
    float pingPongBlend;  /* 0 = Hadamard, 1 = ping-pong; slewed (see slewGains()) */
    uint32_t bankSeed_;     /* handover RNG, independent of the noise source */
    float bankCountdown_;   /* samples until the next input-bank handover */
    float bankTarget_;      /* 0 = feed the left bank, 1 = the right */
    float bankSwing_;       /* one-poled bankTarget_; what the injection uses */
    float mixWeight[FDN_CHANNELS] __attribute__((aligned(16)));  /* per-channel output weight, slewed */
    float monoFold;             /* 1 = PILL=0 mono fold, slewed */
    float crossGainLive;        /* cross-feedback amount, slewed */
    int   crossPillarOld;       /* wiring being faded out after a PILL change */
    float crossXfade;           /* 1 = new wiring only; below that, blend the old in */
    float shimmerDepth_;        /* re-injection gain for pillar_==4, slewed */
    float targetShimmerDepth_;  /* what PILL and DFSN ask for */
    float shimmerPhase_;  /* LFO phase for shimmer (radians) */
    float shimmerFreq_; // Low audio rate for cascading undertones

    interleaved_frame_t delayLine[BUFFER_SIZE] __attribute__((aligned(64)));

    float delayTimes[FDN_CHANNELS] __attribute__((aligned(16)));        // slewed, live
    float targetDelayTimes[FDN_CHANNELS] __attribute__((aligned(16)));  // requested
    float delayStep[FDN_CHANNELS] __attribute__((aligned(16)));         // eased glide rate
    bool  gainsMoving_  = true;   // glideGains() still changing something this render
    bool  delaysMoving_ = true;   // slewDelayTimes() still changing something this render
    // new filter states
    float metalState[FDN_CHANNELS] __attribute__((aligned(16)));
    float crystalAPState[FDN_CHANNELS] __attribute__((aligned(16)));
    // FIX: IIR filter states must be strictly scalar! 1 history sample per channel.
    float lpfState[FDN_CHANNELS] __attribute__((aligned(16)));
    // Unified Phase Tracking for Delay Modulation
    float channelPhase_[FDN_CHANNELS] __attribute__((aligned(16)));
    float swirlRate_[FDN_CHANNELS] __attribute__((aligned(16)));
    float microtonalRate_[FDN_CHANNELS] __attribute__((aligned(16)));
    float preDelayBuffer[PREDELAY_BUFFER_SIZE] __attribute__((aligned(16)));
    int preDelayWritePos;
    // Pre-delay Slew Limiter States
    float currentPreDelaySamples;
    float targetPreDelaySamples;
    int activeSampleCount; // Tracks tail for Active Partial Counting

    // ---------- New character features ----------
    int currentPreset;                 // 0..3
    float lfoSpeed;                    // Hz (0.1..3.0)
    float randomLfoValue;              // current random output (-1..1)
    int randomLfoCounter;              // samples until next random update
    int randomLfoPeriodBlocks;         // = sampleRate / lfoSpeed / NEON_LANES
    float smoothedLfoValue;

    // Filter types (per channel, but we can use shared coeffs).
    // FilterMode itself is declared at the top of the class, next to colourSet_t.
    FilterMode filterMode;
    float biquadA0, biquadA1, biquadA2, biquadB1, biquadB2; // shared coeffs
    float filterState1[FDN_CHANNELS] __attribute__((aligned(16)));  // z^-1
    float filterState2[FDN_CHANNELS] __attribute__((aligned(16)));  // z^-2

    // The colour stage being faded out after a mode change: the mode, a frozen
    // copy of its coefficients, and its own filter states so it keeps running
    // independently of the incoming one. colourXfade is 1 in steady state, which
    // costs one comparison; it only drops below on a mode change.
    FilterMode colourModeOld;
    float oldA0, oldA1, oldA2, oldB1, oldB2;
    float oldFilterState1[FDN_CHANNELS] __attribute__((aligned(16)));
    float oldFilterState2[FDN_CHANNELS] __attribute__((aligned(16)));
    float oldMetalState[FDN_CHANNELS] __attribute__((aligned(16)));
    float oldCrystalAPState[FDN_CHANNELS] __attribute__((aligned(16)));
    float colourXfade;

    // Noise generation
    uint32_t noiseSeed;
    float noiseColour;                 // 0=brown .. 4=violet
    float noiseGain;                   // from DAMP
    float noiseEnvelope;               // 0..1 smooth fade-in/out of stellare noise
    float noiseStates[FDN_CHANNELS];   // z^-1 for noise filtering
    float noiseStates2[FDN_CHANNELS];  // z^-2 for Grey noise notch

    // Cross-feedback gains per pillar
    static const float crossGain[k_pillar_count];   // indexed by pillar_

    float bounceTimeMs;   // ping-pong bounce period actually in force (PILL=1)
    float bounceFreeMs;   // the BNCE parameter value, used when SYNC is off
    int   bounceSync_;    // bounceSync_t: note division the bounce locks to
    float tempoBpm;       // host tempo, for the synced divisions
    float unifiedDecay;   // mid-band per-pass feedback gain, from TIME
    float meanDelay;      // mean delay-line length (s), sets passes/second
    int filterUpdateCounter;

    float baseFc;        // colour filter cutoff (Hz), slewed
    float targetBaseFc;  // what the preset and DAMP ask for

    // Gains that multiply live signal. Each is a live/target pair: the setters
    // write the target, slewGains() glides the live value once per block. See
    // slewGains() for why a step in any of these is a click.
    float lowBandGain,   targetLowBandGain;    // per-pass gain below DAMP  (LOW)
    float highBandGain,  targetHighBandGain;   // per-pass gain above DAMP  (HIGH)
    float inputDrive,    targetInputDrive;     // injection gain, tracks the decay
    float outputMakeup,  targetOutputMakeup;   // per-mode wet level trim

    // Hall routing (PILL=5).  Every hall line carries a mirror of its first
    // samples past its end (see hallStore4); all the hall lines
    // share one write counter, so processPartial winds them back together.
    float    hallEr[HALL_ER_SIZE + 2 * NEON_LANES] __attribute__((aligned(16)));
    float    hallAp[HALL_AP_COUNT][HALL_AP_SIZE + 2 * NEON_LANES] __attribute__((aligned(16)));
    float    hallLpL = 0.0f, hallLpR = 0.0f;   // the reflections' air absorption
    float    hallHpZ1 = 0.0f, hallHpZ2 = 0.0f; // the send's low cut (HALL_IN_HP_*)
    // How many of a block's lanes are real frames: NEON_LANES, except during
    // processPartial's padded block, whose padding the hall's serial filters
    // then skip (a step to silence, which the send's high-pass passes at full
    // level: one frame per call left cinema at a third of its level).
    int      hallLanes = NEON_LANES;
    uint32_t hallPos = 0;
    float    hallBlend = 0.0f;                 // 0 = stage off .. 1 = hall routing, slewed
    bool     hallRunning = false;              // the stage ran on the last block
};

// Cross-feedback gain per routing mode. Index 1 (ping-pong) is the bleed between
// the left and right banks — it keeps the quiet side from going fully silent
// between bounces — quoted at the 190 ms reference bounce time and scaled from
// there by effectiveCrossGain(). Raising it softens the bounce, lowering it
// hardens it.
const float NeonAdvancedLabirinto::crossGain[k_pillar_count] = {0.15f, 0.10f, 0.07f, 0.04f, 0.04f, 0.04f};
