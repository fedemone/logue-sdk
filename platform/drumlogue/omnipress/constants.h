#pragma once
/**
 * @file constants.h
 * @brief Central constants for OmniPress Master Compressor
 *
 * Single source of truth for all magic numbers
 * Version 1.0
 */

#include <cstdint>
#include "arm_neon.h"
#ifndef fast_inline
#define fast_inline inline __attribute__((always_inline, optimize("Ofast")))
#endif
// ============================================================================
// DSP Constants
// ============================================================================

// Sample rate (fixed for drumlogue)
constexpr float SAMPLE_RATE = 48000.0f;
constexpr float INV_SAMPLE_RATE = 1.0f / SAMPLE_RATE;

// Smoothing constants
constexpr int   SMOOTH_FRAMES = 48;        // 1ms at 48kHz
constexpr float SMOOTH_COEFF_MIN = 0.001f;
constexpr float SMOOTH_COEFF_MAX = 0.5f;

// Filter constants
constexpr float FILTER_Q_BESSEL = 0.5f;      // Bessel response
constexpr float FILTER_Q_BUTTERWORTH = 0.707f; // Butterworth response
constexpr float FILTER_Q_LINKWITZ_RILEY = 0.5f; // Linkwitz-Riley (cascaded)

// ============================================================================
// Parameter Ranges (as per header.c)
// ============================================================================

// Page 1: Core Dynamics
constexpr int THRESH_MIN = -600;      // -60.0 dB
constexpr int THRESH_MAX = 0;          // 0 dB
constexpr int THRESH_DEFAULT = -100;   // -10.0 dB

constexpr int RATIO_MIN = 10;          // 1.0:1
constexpr int RATIO_MAX = 200;         // 20.0:1
constexpr int SLOPE_DEFAULT = 40;      // 1.25:1 (k = 0.2)

constexpr int ATTACK_MIN = 1;           // 0.1 ms
constexpr int ATTACK_MAX = 1000;        // 100.0 ms
constexpr int ATTACK_DEFAULT = 50;      // 5.0 ms

constexpr int RELEASE_MIN = 10;         // 10 ms
constexpr int RELEASE_MAX = 2000;       // 2000 ms
constexpr int RELEASE_DEFAULT = 200;    // 200 ms

// Page 2: Character & Output
constexpr int MAKEUP_MIN = 0;           // 0 dB
constexpr int MAKEUP_MAX = 240;         // 24.0 dB
constexpr int MAKEUP_DEFAULT = 0;       // 0 dB

constexpr int DRIVE_MIN = 0;            // 0%
constexpr int DRIVE_MAX = 100;          // 100%
constexpr int DRIVE_DEFAULT = 0;        // 0%

constexpr int MIX_MIN = -100;           // 100% dry
constexpr int MIX_MAX = 100;            // 100% wet
constexpr int MIX_DEFAULT = 100;        // 100% wet

constexpr int SC_HPF_MIN = 20;          // 20 Hz
constexpr int SC_HPF_MAX = 500;         // 500 Hz
constexpr int SC_HPF_DEFAULT = 20;      // 20 Hz

// Page 3: Mode Selection
constexpr int COMP_MODE_MIN = 0;
constexpr int COMP_MODE_MAX = 2;
constexpr int COMP_MODE_DEFAULT = 0;    // Standard mode

constexpr int ATTENUATION_MIN = -300;
constexpr int ATTENUATION_MAX = 0;
constexpr int ATTENUATION_DEFAULT = ATTENUATION_MIN;    // Standard mode

constexpr int GAIN_MIN = 0;
constexpr int GAIN_MAX = 300;
constexpr int GAIN_DEFAULT = GAIN_MAX;    // Standard mode

// Lo/Mid/Hi Thresh are offsets from THRESH, so page 1 sets all three pivots
// at once and 0 means "where Standard would pivot".
constexpr int BAND_OFFSET_MIN = -300;    // -30.0 dB
constexpr int BAND_OFFSET_MAX = 300;     // +30.0 dB
constexpr int BAND_OFFSET_DEFAULT = 0;

// Lo/Mid/Hi Ratio are in series with SLOPE's curve; 1:1 follows SLOPE exactly.
constexpr int BAND_RATIO_MIN = 10;      // 1.0:1
constexpr int BAND_RATIO_MAX = 200;     // 20.0:1
constexpr int BAND_RATIO_DEFAULT = 10;  // 1.0:1

// Page 4: Distressor Mode
constexpr int DSTR_MODE_MIN = 0;
constexpr int DSTR_MODE_MAX = 3;
constexpr int DSTR_MODE_DEFAULT = 0;    // No harmonics

// ============================================================================
// Compression Mode IDs
// ============================================================================
typedef enum {
    COMP_MODE_STANDARD = 0,
    COMP_MODE_DISTRESSOR  ,
    COMP_MODE_MULTIBAND   ,
    COMP_MODE_TOTAL
} CompMode;

// ============================================================================
// Distressor Mode IDs
// ============================================================================
typedef enum {
    DIST_MODE_CLEAN,
    DIST_MODE_DIST2,
    DIST_MODE_DIST3,
    DIST_MODE_BOTH ,
    DRIVE_MODE_SOFT_CLIP,
    DRIVE_MODE_HARD_CLIP,
    DRIVE_MODE_TRIANGLE,
    DRIVE_MODE_SINE,
    DRIVE_MODE_SUBOCTAVE,
    DIST_MODE_TOTAL,
}   DistressorMode;

// ============================================================================
// Detection Mode IDs
// ============================================================================
typedef enum {
    DETECT_MODE_PEAK,
    DETECT_MODE_RMS,
    DETECT_MODE_BLEND,
    DETECT_MODE_TOTAL,
} DetectionMode;

// ============================================================================
// Knee Type IDs
// ============================================================================

typedef enum {
    KNEE_HARD,
    KNEE_SOFT,
    KNEE_MEDIUM,
    KNEE_TOTAL,
} KneeType;

// ============================================================================
// Distressor Ratio IDs
// ============================================================================
typedef enum {
    DIST_RATIO_1_1,    // Warm mode
    DIST_RATIO_2_1,
    DIST_RATIO_3_1,
    DIST_RATIO_4_1,
    DIST_RATIO_6_1,
    DIST_RATIO_10_1,   // Opto mode
    DIST_RATIO_20_1,
    DIST_RATIO_NUKE ,  // Brick-wall
    DIST_RATIO_TOTAL, // marker
} DistressorRatio;

// ============================================================================
// Multiband Crossover Frequencies
// ============================================================================

// Xover Lo (ID 19) and Xover Hi (ID 23) are 0..100 knobs, logarithmic, each
// spanning four octaves: 62.5 Hz..1 kHz and 1 kHz..16 kHz.  The ranges meet
// only at 1 kHz, so the low split can never land above the high one.
constexpr float XOVER_LOW_HZ_MIN    = 62.5f;
constexpr float XOVER_HIGH_HZ_MIN   = 1000.0f;
constexpr float XOVER_KNOB_LOG_SPAN = 0.027725887f;   // ln(16) / 100
constexpr int   XOVER_LOW_KNOB_DEFAULT  = 50;         // 250 Hz
constexpr int   XOVER_HIGH_KNOB_DEFAULT = 33;         // 2.50 kHz

// SoloMute (ID 15): one band soloed or muted at a time
typedef enum {
    SOLO_MUTE_OFF,
    SOLO_LOW, SOLO_MID, SOLO_HIGH,
    MUTE_LOW, MUTE_MID, MUTE_HIGH,
    SOLO_MUTE_TOTAL,
} SoloMute;

constexpr float XOVER_LOW_FREQ_DEFAULT = 250.0f;   // Low/Mid crossover
constexpr float XOVER_HIGH_FREQ_DEFAULT = 2500.0f; // Mid/High crossover
constexpr float XOVER_MIN_FREQ = 20.0f;
constexpr float XOVER_MAX_FREQ = 20000.0f;

// ============================================================================
// Envelope Detector Constants
// ============================================================================

constexpr float ENV_ATTACK_DEFAULT_MS = 10.0f;
constexpr float ENV_RELEASE_DEFAULT_MS = 100.0f;
constexpr float ENV_HOLD_MS = 10.0f;                // Peak hold time
constexpr float ENV_RMS_WINDOW_MS = 50.0f;          // RMS window size
constexpr float ENV_BLEND_PEAK = 0.7f;              // Blend detection: peak and RMS
constexpr float ENV_BLEND_RMS  = 0.3f;              // ...in the SSL proportion

// Level-detector ballistics for the Distressor (Standard and Multiband feed
// the 2830's detector from an instantaneous level instead: envelope_level()
// and omni_detect()).  The detector only finds the level -- near-instant
// attack, then the 10 ms hold and a 10 ms release -- and ATTACK/RELEASE are
// applied once, by the gain smoother behind it.  Both stages used to claim the
// user's times: the detector honoured them and the smoother, built from
// fasterexpf (which cannot return more than 0.9713) and in Standard written
// as y += c*(x - y) instead of y = x + c*(y - x), quietly did nothing.
constexpr float DETECTOR_ATTACK_MS  = 0.05f;
constexpr float DETECTOR_RELEASE_MS = ENV_HOLD_MS;

// ============================================================================
// The Omnipressor's detector (Eventide 2830 manual, "Theory of Operation")
// ============================================================================
// Standard and every Multiband band.  The 2830 takes the log of the
// instantaneous signal first (a chain of limiting amplifiers into a log IC,
// full-wave rectified: 1 V per decade) and only then applies its ballistics,
// to that dB signal: a peak detector charges a capacitor through the ATTACK
// resistor while the level is above it, and a release circuit discharges it
// at a set *rate*.  The manual defines both times on a 10 dB step: "the time
// required for the Omnipressor to change gain by 10 dB in response to an
// input step change of 10 dB in infinite compression mode".  So:
//   attack  - an RC on the dB level that covers 90% of such a step (10 dB to
//             within 1 dB) in ATTACK ms.  An RC alone would need
//             tau = ATTACK / ln 10, but the detector charges only while the
//             waveform is above it, near its crests, which halves the rate:
//             with tau = ATTACK / (2 ln 10) a 1 kHz sine stepping 10 dB at
//             infinite compression settles to 90% in ATTACK from 0.1 to
//             50 ms (1, 6, 17, 47 ms for 1, 5, 15, 50; 81 for 100);
//   release - a constant slope of 10 dB per RELEASE ms: a 3 dB dip recovers
//             three times sooner than a 9 dB one.
// The ATTEN and GAIN LIMIT clamp the control voltage after the detector, as
// the 2830's limit controls clamp the function amplifier's swing.
constexpr float OMNI_STEP_DB         = 10.0f;    // the manual's step, dB
constexpr float OMNI_ATTACK_SETTLE   = 4.605170186f;   // 2 ln 10 (see above)
constexpr float OMNI_DET_FLOOR_DB    = -72.0f;   // the log detector's range below full scale
constexpr float OMNI_DET_FLOOR_LIN   = 2.511886e-4f;   // 10^(OMNI_DET_FLOOR_DB / 20)
constexpr float DB_PER_LOG2          = 6.0206f;  // 20 log10(2)

// The FUNCTION knob.  On the 2830 it runs from a 10:1 expander (a gate, "an
// expansion range of 10 to 1") through 1:1 and infinite compression into
// dynamic reversal, and full right "results in full output attenuation above
// a certain threshold".  SLOPE keeps its three regions -- expansion up to a
// third of the way, compression to two thirds, reversal beyond -- and the
// compression third is unchanged (k rises linearly from 0 to 1, so 2:1 sits at
// 50, 4:1 near 58, infinity at 67).  The two outer thirds now reach the
// 2830's ends, on a square law so the settings next to 1:1 and next to
// infinity stay fine-grained: full left k = -9 (10:1 expansion), full right
// k = 4, where 10 dB over the threshold comes out 30 dB under it -- the end
// of the manual's own table of function-amplifier gains.  They used to stop at
// 1:4 expansion and k = 2.  k is the function amplifier's gain; the gain
// curve's slope is -k.
constexpr float OMNI_FUNCTION_UNITY    = 0.333f;   // SLOPE / 100 at 1:1
constexpr float OMNI_FUNCTION_INFINITY = 0.666f;   // SLOPE / 100 at infinite compression
constexpr float OMNI_FUNCTION_THIRD    = 3.0f;     // 1 / the width of a region, as the old law had it
constexpr float OMNI_EXPAND_K_MAX      = 9.0f;     // full left: 10:1 expansion
constexpr float OMNI_REVERSE_K_MAX     = 4.0f;     // full right: 10 dB over -> 30 dB under

// Changes to the curve -- SLOPE, THRESH, the limits -- glide instead of
// stepping: the 2830's ballistics sit before the function control, so a knob
// turn reaches the gain at once, and a SLOPE step near the reversal end moves
// a loud passage by several dB.
constexpr float CURVE_GLIDE_MS       = 20.0f;

// ============================================================================
// Gain Computer Constants
// ============================================================================

constexpr float KNEE_WIDTH_DEFAULT = 6.0f;          // 6dB soft knee
constexpr float KNEE_WIDTH_MIN = 0.0f;
constexpr float KNEE_WIDTH_MAX = 20.0f;

// ============================================================================
// Sidechain HPF Constants
// ============================================================================

constexpr float SC_HPF_Q = 0.5f;                    // Bessel response

// ============================================================================
// Makeup Gain Limits
// ============================================================================

constexpr float MAKEUP_GAIN_MAX_LINEAR = 15.85f;    // 24 dB in linear
constexpr float MAKEUP_GAIN_MIN_LINEAR = 1.0f;      // 0 dB

// ============================================================================
// Input guard
// ============================================================================
// Largest magnitude MasterFX::Process() accepts on any input channel: +24 dBFS,
// far above anything a drum machine's bus carries, and low enough that the
// detector climbs out of whatever it saw within about a second at typical
// RELEASE settings.  Without a ceiling the detector takes any finite value at
// face value: measured on the ARM build, one 1e20 sample on the bus silenced
// Distressor (Dist2, DRIVE 67, WET) for 9 s, which on stage is a crash.
constexpr float INPUT_CEILING = 16.0f;

// ============================================================================
// DRIVE Slam Region (Distressor mode only)
// ============================================================================
// Past DRIVE_SLAM_KNEE the Distressor's drive stops being a character control
// and starts being a destruction control.  See drive_slam.h for why a bounded
// shaper needs more than extra gain to keep changing above this point.

constexpr float DRIVE_SLAM_KNEE = 0.60f;   // knob position where the slam starts

// Bias ahead of the shaper at full slam, as a fraction of the drive stage's
// input envelope, before the per-family share below.  0.45 of a mean-rectified
// envelope is about 0.29 of a sine's peak, which moves the duty cycle to
// roughly 60/40 -- an audible second harmonic, and never far enough to bias
// the waveform clear of the clipping point altogether.
constexpr float DRIVE_SLAM_BIAS = 0.45f;
constexpr float DRIVE_SLAM_BIAS_ATK_MS = 15.0f;   // let transients through first
constexpr float DRIVE_SLAM_BIAS_REL_MS = 250.0f;  // then bloom, and hold

// DC blocker that follows the biased clipping. 0.9985 puts the corner near
// 11 Hz, low enough to leave kick fundamentals alone.
constexpr float DRIVE_SLAM_DC_POLE = 0.9985f;

// ----------------------------------------------------------------------------
// Per-family voicing
// ----------------------------------------------------------------------------
// The nine DstrDist settings reach three structurally different stages, and
// the same slam settings do not suit all three.
//
//   SAT   the harmonic saturators and the soft/hard clippers.  Bounded and
//         monotone, so they need a great deal of gain to travel from their
//         knee to the square-wave regime, take the full bias, and then need
//         trimming because a square is a lot louder than the sine that made
//         it.
//   FOLD  the triangle and sine folders.  Their transfer curve is periodic:
//         gain adds folds linearly and they are already past 100% THD at the
//         top of the knob, so they need no extra gain at all, only a little
//         bias to break the fold pattern's symmetry -- and no trim, because
//         folding does not raise the level the way clipping does.
//   TUBE  the Overlord fall-through at DstrDist = None.  Two cascaded stages
//         that compound, plus its own grid-current bias tracker, so it needs
//         less of everything than a bare saturator.
typedef enum {
    SLAM_FAMILY_TUBE,
    SLAM_FAMILY_SAT,
    SLAM_FAMILY_FOLD,
    SLAM_FAMILY_TOTAL,
} SlamFamily;

typedef struct {
    float gain_max;    // extra pre-gain at DRIVE = 100 (1.0 = none)
    float bias_scale;  // share of DRIVE_SLAM_BIAS this family takes
    float trim;        // output trim at full slam
} slam_voicing_t;

// No family takes a trim any more: every drive stage is level-matched
// continuously behind its shaper (DRIVE_LEVEL_* below), and a fixed trim in
// front of that could not change the level anyway.  The field stays so a
// voicing can still ask for one.
static const slam_voicing_t drive_slam_voicing[SLAM_FAMILY_TOTAL] = {
    /* TUBE */ {  6.0f, 0.50f, 1.00f },
    /* SAT  */ { 24.0f, 1.00f, 1.00f },
    /* FOLD */ {  1.0f, 0.15f, 1.00f },
};

// ----------------------------------------------------------------------------
// Drive stage level matching (the Overlord tube, and every DstrDist shaper)
// ----------------------------------------------------------------------------
// Every shaper here is bounded, so once it saturates its output level is the
// shaper's own ceiling, whatever went in: DRIVE was a volume knob.  Measured
// on a -20 dBFS bus, the Overlord tube that Standard's DRIVE reaches added
// +18.7 dB by DRIVE 100; Dist2 added 16 dB by DRIVE 60 and at SLAM 67 turned
// the whole bus into a full-scale square pinned on the output limiter.  No
// fixed makeup law can fix that, because how far a shaper saturates depends
// on the programme: the history here is 1/g (driving harder made it quieter),
// then 1/sqrt(g) (still quieter), then none (louder).
//
// So each drive stage measures its own input and output and applies their
// ratio (level_match_process in filters.h).  The ratio of the two sides'
// average power over ~half a second sets the level, since that is what
// loudness follows; a fast peak-power ratio (1 ms attack, 200 ms release)
// rides above it as a ceiling, so turning DRIVE up cannot swell the bus for
// longer than a couple of ms.  Both sides of each estimate share their ballistics,
// so what is matched is the stage's gain, not the programme's rhythm.  DRIVE
// then changes the character and not the level.
constexpr float DRIVE_LEVEL_ATTACK_MS  = 0.02f;   // the fast ceiling: effectively instant

constexpr float DRIVE_LEVEL_RELEASE_MS = 200.0f;
constexpr float DRIVE_LEVEL_SLOW_MS    = 500.0f;  // symmetric: the average-power match
constexpr float DRIVE_LEVEL_FLOOR      = 1e-10f;  // mean square, -100 dBFS: hold below
// The floor has to reach below the stages' own small-signal gain, or quiet
// material -- a reverb tail, still linear in the shaper -- is handed back
// louder than it went in: at -40 dB, DRIVE 100 left a -60 dBFS tone 13.6 dB
// hot.  The SAT pre-gain tops out at x960 (+59.6 dB) and the tube's two
// stages at about the same, so -70 dB clears both.
constexpr float DRIVE_LEVEL_GAIN_MIN   = 3.16e-4f; // -70 dB
constexpr float DRIVE_LEVEL_GAIN_MAX   = 4.0f;    // +12 dB

// The DstrDist shapers also need a DC blocker behind them at every DRIVE
// setting, not only in the slam region: Dist2 and Both are asymmetric by
// design, and on the reported chain Dist2 parked up to +0.22 of DC on the
// master bus between DRIVE 1 and 60.  Same corner as the slam's blocker.  (The
// tube has its own, inside overlord_process.)
constexpr float DIST_DC_POLE = DRIVE_SLAM_DC_POLE;

// ----------------------------------------------------------------------------
// The Overlord tube's drive law, shared by Standard's broadband tube
// (operation_overlord.h) and Multiband's mid-band tube (multiband.h), so a
// DRIVE value means the same push in both.
// ----------------------------------------------------------------------------
constexpr float TUBE_STAGE1_GAIN = 35.0f;    // preamp:  1 + 35 d^2
constexpr float TUBE_STAGE1_BIAS = 0.12f;    // its fixed asymmetry
constexpr float TUBE_STAGE2_GAIN = 4.5f;     // triode:  1 + 4.5 d
constexpr float TUBE_STAGE2_BIAS = -0.18f;   // the triode's operating point
constexpr float TUBE_BIAS_ALPHA  = 0.0025f;  // grid-current bias tracker, per block
constexpr float TUBE_GRID_BIAS   = 1.7f;     // ...and how far grid current shifts it
constexpr float TUBE_DC_POLE     = 0.996f;   // DC blocker behind the tube

// ----------------------------------------------------------------------------
// Standard's input transformer, ahead of the tube (operation_overlord.h)
// ----------------------------------------------------------------------------
// A transformer's core carries the integral of the voltage across it, so the
// flux a tone needs grows as its frequency falls: a kick's 45 Hz needs 20
// times the flux of a 900 Hz snare tone at the same level.  When the flux
// nears saturation the magnetising current climbs steeply, the source
// resistance drops that current, and the voltage sags at the flux peaks:
// odd harmonics, rising 18 dB per octave down and 12 dB per 6 dB of level.
// Hats and snare tops never get near it.  DRIVE moves the saturation point
// up, geometrically: XFMR_FSAT is the frequency at which a full-scale sine
// just reaches the knee (flux 1 / (2 pi f)).  On a kick whose 48 Hz sub
// reaches the drive at -11 dBFS (the bench loop under the default
// compression), the 3rd harmonic comes out 31 dB under the fundamental at
// DRIVE 25, 21 dB at 50 and 9 dB at 100, where the sub itself is 6 dB down:
// the core's own compression.  A 200 Hz snare body at -10 dBFS gets -66, -54
// and -30 dB; 1 kHz is untouched at any setting (-64 dB at DRIVE 100, -6 dBFS).
//   v = x - c flux - (K3 u^3 + K5 u^5),  u = flux / flux_sat
//   flux += v / fs
// c sets the core's linear low cut (XFMR_LOW_CUT_HZ, far under the audio).
// The step is explicit, which is stable while dt times the steepest slope of
// the curve, at the clamp and the top of DRIVE, stays under 2, and rings
// (alternates sign) above 1: XFMR_U_MAX keeps it at 0.68 (asserted below).
constexpr float XFMR_FSAT_MIN_HZ = 50.0f;    // DRIVE 0+: the knee a full-scale 50 Hz sine reaches
constexpr float XFMR_FSAT_MAX_HZ = 320.0f;   // DRIVE 100
constexpr float XFMR_LOW_CUT_HZ  = 5.0f;     // the core's linear corner
constexpr float XFMR_K3          = 0.3f;     // the knee: magnetising current, cubic...
constexpr float XFMR_K5          = 0.02f;    // ...and the core's hard top
constexpr float XFMR_U_MAX       = 3.0f;     // flux clamp, in knees: keeps the explicit update stable
static_assert(2.0f * 3.14159265f *
              (XFMR_LOW_CUT_HZ + XFMR_FSAT_MAX_HZ *
               (3.0f * XFMR_K3 * XFMR_U_MAX * XFMR_U_MAX +
                5.0f * XFMR_K5 * XFMR_U_MAX * XFMR_U_MAX * XFMR_U_MAX * XFMR_U_MAX))
              * INV_SAMPLE_RATE < 1.0f,
              "the transformer's explicit step would ring at the top of DRIVE");

// ----------------------------------------------------------------------------
// Multiband's DRIVE: a different shaper in each band (multiband.h)
// ----------------------------------------------------------------------------
// Standard's DRIVE is one broadband tube, and Multiband used to run that same
// tube three times, once per band.  It has the bands split already, so DRIVE
// now gives each band the stage that suits what lives in it, all three
// level-matched band by band (DRIVE_LEVEL_* above):
//
//   Low   sine_folder()'s fold, from the Distressor's wavefolder.  Folds a
//         kick or a bass line into odd harmonics two to four octaves up --
//         growl that small speakers can play -- and this is the band where a
//         folder cannot alias: what it makes of 250 Hz is nowhere near
//         Nyquist.
//   Mid   the Overlord tube, with Standard's drive law (TUBE_* above).
//   High  the even half of the Distressor's Dist2 saturator, as an exciter:
//         second harmonic and a little 4th, an octave of air over hats and
//         cymbals, with the band itself passed through untouched.
//
// The fold and the exciter see their band divided by its own envelope (a
// peak follower, so the ratio never exceeds 1), which sets their depth from
// DRIVE alone, whatever the level.  Driven by absolute level instead, a folder
// on a kick changes depth through every decay and its fundamental passes
// through a null on the way -- the sub drops out mid-tail -- and an exciter
// adds more to a loud hat than to a quiet one by the square of the level.  Below
// MB_SHAPER_FLOOR the envelope stops counting and the depth falls with the
// level, so tails and noise come out cleaner, as they would from a real stage.
constexpr float MB_SHAPER_FLOOR     = 0.0316f;  // -30 dBFS

// The fold's depth: the input to sine_folder_bounded() peaks at F.  Below 1
// nothing folds (a sine-shaped saturator); above it the peaks fold back.
// F = 2 would fold a peak all the way to zero, and a sine's fundamental
// reaches its null at 2.44.  At 1.75 a 60 Hz tone comes out 69% THD with its
// 3rd harmonic 3.6 dB under the fundamental, and a kick's sub 2 dB down
// after the level matching; at 1.9 the sub lost 4 dB and the band sat 1.3 dB
// under its input, the folded wave's higher peaks holding the matcher's
// peak ceiling down.
constexpr float MB_FOLD_DEPTH_MIN   = 0.8f;     // DRIVE 0
constexpr float MB_FOLD_DEPTH_MAX   = 1.75f;    // DRIVE 100
// Release of the low band's envelope.  It has to span a few periods of the
// lowest note: shorter, and it sags between a 40 Hz cycle's peaks, which
// reshapes the waveform before it reaches the fold.
constexpr float MB_FOLD_ENV_MS      = 50.0f;

// The exciter adds the even half of Dist2 (dist2_even_d) at a fixed depth --
// the band's peaks reach MB_EXCITE_SHAPE on the curve -- and DRIVE sets how
// much of it: up to MB_EXCITE_AMOUNT_MAX times the curve, scaled back by the
// band's level.  Even harmonics only and the fundamental untouched; at the
// top of the knob a tone's 2nd harmonic is 13 dB under it and the 4th 14 dB
// further down.  Deeper into the curve buys more 4th and 6th, not more 2nd.
constexpr float MB_EXCITE_SHAPE      = 1.0f;
constexpr float MB_EXCITE_AMOUNT_MAX = 3.0f;
constexpr float MB_EXCITE_ENV_MS     = 10.0f;   // the band starts at 1 kHz at the lowest
// What the exciter adds goes through a 12 dB/oct high-pass an octave under the
// high split.  An even curve rectifies: on a hat it leaves the hat's envelope
// behind -- a low thump under every hit, 10 dB under the hat itself at DRIVE
// 100 -- along with the difference tones between its partials, and none of
// that belongs in the high band.  The band's own signal does not go through it.
constexpr float MB_EXCITE_HPF_RATIO  = 0.5f;

// The mid band's triode voicing (stage 2's positive and negative shape).
constexpr float MB_TUBE_SHAPE_POS   = 5.5f;
constexpr float MB_TUBE_SHAPE_NEG   = 1.8f;

// ----------------------------------------------------------------------------
// The Overlord tone stack: BASS, TREBLE and PRESENCE (filters.h, tone_stack_t)
// ----------------------------------------------------------------------------
constexpr float TONE_BASS_HZ      = 100.0f;    // low shelf
constexpr float TONE_TREBLE_HZ    = 10000.0f;  // high shelf
// The presence shelf must sit at one frequency for both entry points.  The
// EQ-only path used 5 kHz and the drive path 5.5 kHz while sharing one biquad
// state, so every crossing between them (DRIVE stepping off or onto zero, or a
// COMP MODE change) recomputed the coefficients under a live delay line and
// landed as a click.
constexpr float TONE_PRESENCE_HZ  = 5000.0f;   // high shelf
constexpr float TONE_RANGE_DB     = 12.0f;     // each knob: -12 dB at 0, flat at 50, +12 dB at 100
constexpr int   TONE_KNOB_FLAT    = 50;
constexpr float TONE_FLAT_DB      = 0.01f;     // closer to flat than this: bypassed

// ============================================================================
// NEON Vector Constants
// ============================================================================

constexpr int NEON_LANES = 4;                       // 4 floats per vector
constexpr int VECTOR_ALIGN = 16;                    // 16-byte alignment

// ============================================================================
// DSP State Constants
// ============================================================================

constexpr float EPSILON = 1e-12f;                   // Prevent denormals
constexpr float DB_COEFF = 8.6858896f;              // 20 / ln(10)
constexpr float INV_DB_COEFF = 0.11512925f;         // ln(10) / 20
