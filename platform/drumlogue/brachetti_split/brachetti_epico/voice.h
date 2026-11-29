#pragma once
// Brachetti Epico — one voice: an ENSEMBLE.  The exciter (mallet + noise
// burst, from VoiceBase) is the lead's stick and the room's air; up to six
// players each ring the voice's struck drum — retuned a few cents, a little
// softer, landing a few milliseconds apart — with a stick transient of their
// own; under them a sine sub dives down the pitch envelope.

// From brachetti_common (its README.md indexes every helper):
//   dsp_math.h       kSilence
//   modal_bank.h     ModalBank
//   noise.h          xorshift32
//   voice_base.h     VoiceBase
//   voice_layers.h   Boom, Onset, PitchEnv, Transient
#include "../../brachetti_common/dsp_math.h"
#include "../../brachetti_common/modal_bank.h"
#include "../../brachetti_common/noise.h"
#include "../../brachetti_common/voice_base.h"
#include "../../brachetti_common/voice_layers.h"
#include <cstdint>
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#endif
#include "../../brachetti_common/dsp_math.h"
#include "../../brachetti_common/modal_bank.h"
#include "../../brachetti_common/voice_base.h"
#include "../../brachetti_common/voice_layers.h"
#include "presets.h"

// The ensemble's drums as ONE bank: four modes per player, in lanes 4p..4p+3,
// stepped four lanes at a time (NEON on the drumlogue).  Six separate
// brc::ModalBanks cost a voice ~1,000 cycles per frame — four voices ~3,700,
// past what stopped the drumlogue's audio — most of it each bank's scalar
// bookkeeping; this one keeps a voice near a single modal voice's cost.
// The oscillators are ModalBank's (y[n] = k·y[n-1] − y[n-2], seeded at full
// amplitude, y2 = cos w, y1 = 1), so a player sounds as a bank struck at its
// landing; ModalBank's per-mode output weights (1, 0.6, 0.45, 0.28) are
// folded into each lane's start level.  A player's lanes stay at rest
// (k = y = env = 0) until it lands.
constexpr int kModesPerPlayer = 4;
constexpr int kEnsembleLanes  = kMaxPlayers * kModesPerPlayer;   // 24
static const float kModeWeight[kModesPerPlayer] = {1.0f, 0.6f, 0.45f, 0.28f};

struct alignas(16) EnsembleBank {
    alignas(16) float k[kEnsembleLanes]     = {};
    alignas(16) float y1[kEnsembleLanes]    = {};
    alignas(16) float y2[kEnsembleLanes]    = {};
    alignas(16) float env[kEnsembleLanes]   = {};
    alignas(16) float decay[kEnsembleLanes] = {};
    // Each lane's tuning and start level, applied when its player lands.
    alignas(16) float k_at[kEnsembleLanes]   = {};
    alignas(16) float env_at[kEnsembleLanes] = {};
    int      lanes      = 0;      // 4 × players
    uint32_t norm_count = 0;      // drift-control clock
    bool     active     = false;

    void reset() {
        for (int i = 0; i < kEnsembleLanes; ++i) {
            k[i] = y1[i] = y2[i] = env[i] = decay[i] = k_at[i] = env_at[i] = 0.0f;
        }
        lanes = 0;
        norm_count = 0;
        active = false;
    }

    // Player p lands: its four oscillators start at full amplitude.
    void land(int p) {
        for (int i = p * kModesPerPlayer; i < (p + 1) * kModesPerPlayer; ++i) {
            k[i]   = k_at[i];
            y2[i]  = 0.5f * k_at[i];
            y1[i]  = (env_at[i] != 0.0f) ? 1.0f : 0.0f;
            env[i] = env_at[i];
        }
    }

    // One sample of every landed player's drum, summed.
    force_inline float process() {
        float sum;
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
        float32x4_t acc = vdupq_n_f32(0.0f);
        for (int i = 0; i < lanes; i += 4) {
            const float32x4_t kk = vld1q_f32(&k[i]);
            const float32x4_t a  = vld1q_f32(&y1[i]);
            const float32x4_t b  = vld1q_f32(&y2[i]);
            const float32x4_t e  = vld1q_f32(&env[i]);
            const float32x4_t yn = vsubq_f32(vmulq_f32(kk, a), b);
            vst1q_f32(&y2[i], a);
            vst1q_f32(&y1[i], yn);
            acc = vaddq_f32(acc, vmulq_f32(yn, e));
            vst1q_f32(&env[i], vmulq_f32(e, vld1q_f32(&decay[i])));
        }
        const float32x2_t h = vadd_f32(vget_low_f32(acc), vget_high_f32(acc));
        sum = vget_lane_f32(vpadd_f32(h, h), 0);
#else
        float acc[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (int i = 0; i < lanes; ++i) {
            const float yn = (k[i] * y1[i]) - y2[i];
            y2[i] = y1[i];
            y1[i] = yn;
            acc[i & 3] += yn * env[i];
            env[i] *= decay[i];
        }
        sum = (acc[0] + acc[2]) + (acc[1] + acc[3]);
#endif
        // Every 128 samples: renormalise any oscillator that crept above 1.2
        // (float rounding over long tails), and switch off once every lane
        // has decayed below kSilence (the caller keeps a bank with players
        // still to land active).
        if ((norm_count++ & 127u) == 0u) {
            float loudest = 0.0f;
            for (int i = 0; i < lanes; ++i) {
                const float m = fmaxf(fabsf(y1[i]), fabsf(y2[i]));
                if (m > 1.2f) { const float s = 1.0f / m; y1[i] *= s; y2[i] *= s; }
                loudest = fmaxf(loudest, env[i]);
            }
            if (loudest < brc::kSilence) active = false;
        }
        return sum;
    }
};

struct VoiceState : brc::VoiceBase {
    brc::ModalBank modal;     // the struck drum every player plays (not rendered)
    EnsembleBank   drums;
    brc::Transient sticks[kMaxPlayers];
    uint32_t       at[kMaxPlayers] = {};   // when each player lands (samples after the strike)
    float          vel[kMaxPlayers] = {};  // each player's loudness against the lead
    uint8_t        num_players = 0;
    uint8_t        pending     = 0;        // players still to land (bit p)
    uint32_t       next_at     = 0;        // the earliest of them
    uint32_t       t           = 0;        // samples since the strike
    float          drums_gain  = 0.0f;     // the bank's mix × the Players level
    brc::Onset     onset;
    brc::PitchEnv  pitch;    // the sub's dive
    brc::Boom      boom;     // the sub
    // The humanising generator: this voice's own, reset with the unit so a
    // render is the same every time (the checks compare renders).
    uint32_t       rng = 0x2545F491u;

    void reset_for_strike() {
        reset_base();
        modal.reset();
        drums.reset();
        for (int p = 0; p < kMaxPlayers; ++p) { sticks[p].reset(); at[p] = 0; vel[p] = 0.0f; }
        num_players = 0;
        pending     = 0;
        next_at     = 0;
        t           = 0;
        drums_gain  = 0.0f;
        onset.reset();
        pitch.reset();
        boom.reset();
    }

    void on_unit_reset() { rng = 0x2545F491u; }

    // A uniform number in [-1, 1).
    float jitter() { return (float)(brc::xorshift32(rng) >> 8) * (2.0f / 16777216.0f) - 1.0f; }

    // The earliest pending player's landing (0 when none is pending).
    void find_next() {
        next_at = 0;
        bool any = false;
        for (int p = 0; p < num_players; ++p)
            if ((pending >> p) & 1u)
                if (!any || at[p] < next_at) { next_at = at[p]; any = true; }
    }
};
