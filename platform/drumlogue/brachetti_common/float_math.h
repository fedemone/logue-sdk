/*
    BSD 3-Clause License

    Copyright (c) 2018, KORG INC.
    All rights reserved.

    Redistribution and use in source and binary forms, with or without
    modification, are permitted provided that the following conditions are met:

    * Redistributions of source code must retain the above copyright notice, this
      list of conditions and the following disclaimer.

    * Redistributions in binary form must reproduce the above copyright notice,
      this list of conditions and the following disclaimer in the documentation
      and/or other materials provided with the distribution.

    * Neither the name of the copyright holder nor the names of its
      contributors may be used to endorse or promote products derived from
      this software without specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
    AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
    IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
    FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
    DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
    SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
    CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
    OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
    OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

//*/

/**
 * @file    float_math.h
 * @brief   Floating Point Math Utilities.
 *
 * @addtogroup utils Utils
 * @{
 *
 * @addtogroup utils_float_math Floating-Point Math
 * @{
 *
 */

#ifndef __float_math_h
#define __float_math_h

#ifdef fmax
#undef fmax
#endif
#ifdef fmin
#undef fmin
#endif
#include <math.h>
#include <stdint.h>
#include <string.h>
#if defined(__arm__) || defined(__aarch64__)
#include <arm_neon.h>
#endif

// this is stdfloat.h content
#ifdef __cplusplus

using float32_t = float;
using float64_t = float;

#else

typedef float  float32_t;
typedef float float64_t;

#endif // __cplusplus
// end of stdfloat.h content

/*===========================================================================*/
/* Constants.                                                                */
/*===========================================================================*/

/**
 * @name    Constants
 * @{
 */

#ifndef M_E
#define M_E 2.718281828459045f
#endif

#ifndef M_LOG2E
#define M_LOG2E  1.44269504088896f
#endif

#ifndef M_LOG10E
#define M_LOG10E 0.4342944819032518f
#endif

#ifndef M_LN2
#define M_LN2   0.6931471805599453094f
#endif

#ifndef M_LN10
#define M_LN10  2.30258509299404568402f
#endif

#ifndef M_THREELN10
#define M_THREELN10  6.90775528f
#endif

#ifndef M_LN100
#define M_LN100 4.60517018598809136804f
#endif

#ifndef M_TWOLN100
#define M_TWOLN100 9.21034037197618273608f
#endif

#ifndef M_PI
#define M_PI    3.141592653589793f
#endif

#ifndef M_TWOPI
#define M_TWOPI 6.283185307179586f
#endif

#ifndef M_3_PI_2
#define M_3_PI_2 4.71238898038469f
#endif

#ifndef M_PI_2
#define M_PI_2 1.5707963267948966f
#endif

#ifndef M_PI_4
#define M_PI_4 0.7853981633974483f
#endif

#ifndef M_1_PI
#define M_1_PI 0.3183098861837907f
#endif

#ifndef M_2_PI
#define M_2_PI 0.6366197723675814f
#endif

#ifndef M_4_PI
#define M_4_PI 1.2732395447351627f
#endif

#ifndef M_1_TWOPI
#define M_1_TWOPI 0.15915494309189534f
#endif

#ifndef M_2_SQRTPI
#define M_2_SQRTPI 1.1283791670955126f
#endif

#ifndef M_4_PI2
#define M_4_PI2 0.40528473456935109f
#endif

#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880f
#endif

#ifndef M_1_SQRT2
#define M_1_SQRT2 0.7071067811865475f
#endif

#ifndef M_LOG2_E
#define M_LOG2_E 1.4426950408889634f
#endif

// ln(2) = 1 / ln(e)
#ifndef M_INV_LOG2_E
#define M_INV_LOG2_E 0.6931471805599453f
#endif

// 20 / ln(10)
#ifndef M_LOGTODB
#define M_LOGTODB 8.6858896380650365530225783783321f
#endif

#ifndef M_DBTOLOG
#define M_DBTOLOG 0.11512925464970228420089957273422f
#endif

// Constants for optimized logarithmic scaling
#define FASTERLOGF_10000      9.204111f
#define FASTERLOGF_50         3.89179f
#define INV_FASTERLOGF_10000  0.10857362f // 1.0f / 9.21034037f (ln(10000))
#define INV_FASTERLOGF_50     0.25562225f // 1.0f / 3.91202301f (ln(50))

/** @} */

/*===========================================================================*/
/* Macros.                                                                   */
/*===========================================================================*/

/**
 * @name    Macros
 * @{
 */

#define F32_FRAC_MASK ((1L<<23)-1)
#define F32_EXP_MASK  (((1L<<9)-1)<<23)
#define F32_SIGN_MASK (0x80000000)

//Note: need to pass an integer representation
#define f32_frac_bits(f) ((f) & F32_FRAC_MASK)
#define f32_exp_bits(f)  ((f) & F32_EXP_MASK)
#define f32_sign_bit(f)  ((f) & F32_SIGN_MASK)

/** @} */

/*===========================================================================*/
/* Types.                                                                    */
/*===========================================================================*/

/**
 * @name    Types
 * @{
 */

typedef union {
  float f;
  uint32_t i;
} f32_t;

typedef struct {
  float a;
  float b;
} f32pair_t;

/** Make a float pair.
 */
static inline __attribute__((optimize("Ofast"),always_inline))
f32pair_t f32pair(const float a, const float b) {
  return (f32pair_t){a, b};
}

/** @} */

/*===========================================================================*/
/* Operations.                                                               */
/*===========================================================================*/

/**
 * @name    Operations
 * @{
 */

/** FSEL construct
 */
static inline __attribute__((optimize("Ofast"),always_inline))
float fsel(const float a, const float b, const float c) {
  return (a >= 0) ? b : c;
}

/** FSEL boolean construct
 */
static inline __attribute__((optimize("Ofast"),always_inline))
uint8_t fselb(const float a) {
  return (a >= 0) ? 1 : 0;
}

/** Sign bit check.
 */
static inline __attribute__((always_inline))
uint8_t float_is_neg(const f32_t f) {
  return (f.i >> 31) != 0;
}

/** Obtain mantissa
 */
static inline __attribute__((always_inline))
int32_t float_mantissa(f32_t f) {
  return f.i & ((1 << 23) - 1);
}

/** Obtain exponent
 */
static inline __attribute__((always_inline))
int32_t float_exponent(f32_t f) {
  return (f.i >> 23) & 0xFF;
}

/** Pair-wise addition
 */
static inline __attribute__((optimize("Ofast"),always_inline))
f32pair_t f32pair_add(const f32pair_t p0, const f32pair_t p1) {
  return (f32pair_t){p0.a + p1.a, p0.b + p1.b};
}

/** Pair-wise subtraction
 */
static inline __attribute__((optimize("Ofast"),always_inline))
f32pair_t f32pair_sub(const f32pair_t p0, const f32pair_t p1) {
  return (f32pair_t){p0.a - p1.a, p0.b - p1.b};
}

/** Pair-wise scalar addition
 */
static inline __attribute__((optimize("Ofast"),always_inline))
f32pair_t f32pair_addscal(const f32pair_t p, const float scl) {
  return (f32pair_t){p.a + scl, p.b + scl};
}

/** Pair-wise product
 */
static inline __attribute__((optimize("Ofast"),always_inline))
f32pair_t f32pair_mul(const f32pair_t p0, const f32pair_t p1) {
  return (f32pair_t){p0.a * p1.a, p0.b * p1.b};
}

/** Pair-wise scalar product
 */
static inline __attribute__((optimize("Ofast"),always_inline))
f32pair_t f32pair_mulscal(const f32pair_t p, const float scl) {
  return (f32pair_t){p.a * scl, p.b * scl};
}

/** Pair-wise linear interpolation
 */
static inline __attribute__((optimize("Ofast"),always_inline))
f32pair_t f32pair_linint(const float fr, const f32pair_t p0, const f32pair_t p1) {
  const float frinv = 1.f - fr;
  return (f32pair_t){ frinv * p0.a + fr * p1.a, frinv * p0.b + fr * p1.b };
}

/** Return x with sign of y applied
 */
static inline __attribute__((optimize("Ofast"),always_inline))
float si_copysignf(const float x, const float y)
{
  f32_t xs = {x};
  f32_t ys = {y};

  xs.i &= 0x7fffffff;
  xs.i |= ys.i & 0x80000000;

  return xs.f;
}

/** Absolute value
 */
static inline __attribute__((optimize("Ofast"),always_inline))
float si_fabsf(float x)
{
  f32_t xs = {x};
  xs.i &= 0x7fffffff;
  return xs.f;
}

/** Floor function
 */
static inline __attribute__((optimize("Ofast"),always_inline))
float si_floorf(float x)
{
  return (float)((uint32_t)x);
}

/** Ceiling function
 */
static inline __attribute__((optimize("Ofast"),always_inline))
float si_ceilf(float x)
{
  return (float)((uint32_t)x + 1);
}

/** Round to nearest integer.
 */
static inline __attribute__((optimize("Ofast"),always_inline))
float si_roundf(float x)
{
  return (float)((int32_t)(x + si_copysignf(0.5f,x)));
}

static inline __attribute__((optimize("Ofast"), always_inline))
float clampfsel(const float min, float x, const float max)
{
  x = fsel(x - min, x, min);
  return fsel(x - max, max, x);
}

static inline __attribute__((optimize("Ofast"), always_inline))
float clampminfsel(const float min, const float x)
{
  return fsel(x - min, x, min);
}

static inline __attribute__((optimize("Ofast"), always_inline))
float clampmaxfsel(const float x, const float max)
{
  return fsel(x - max, max, x);
}

#if defined(FLOAT_CLIP_NOFSEL)

/** Clip upper bound of x to m (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clipmaxf(const float x, const float m)
{ return (((x)>=m)?m:(x)); }

/** Clip lower bound of x to m (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clipminf(const float  m, const float x)
{ return (((x)<=m)?m:(x)); }

/** Clip x to min and max (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clipminmaxf(const float min, const float x, const float max)
{ return (((x)>=max)?max:((x)<=min)?min:(x)); }

/** Clip lower bound of x to 0.f (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clip0f(const float x)
{ return (((x)<0.f)?0.f:(x)); }

/** Clip upper bound of x to 1.f (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clip1f(const float x)
{ return (((x)>1.f)?1.f:(x)); }

/** Clip x to [0.f, 1.f] (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clip01f(const float x)
{ return (((x)>1.f)?1.f:((x)<0.f)?0.f:(x)); }

/** Clip lower bound of x to -1.f (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clipm1f(const float x)
{ return (((x)<-1.f)?-1.f:(x)); }

/** Clip x to [-1.f, 1.f] (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clip1m1f(const float x)
{ return (((x)>1.f)?1.f:((x)<-1.f)?-1.f:(x)); }

#else

/** Clip upper bound of x to m (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clipmaxf(const float x, const float m)
{ return clampmaxfsel(x, m); }

/** Clip lower bound of x to m (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clipminf(const float  m, const float x)
{ return clampminfsel(m, x); }

/** Clip x to min and max (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clipminmaxf(const float min, const float x, const float max)
{ return clampfsel(min, x, max); }

/** Clip lower bound of x to 0.f (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clip0f(const float x)
{ return clampminfsel(0, x); }

/** Clip upper bound of x to 1.f (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clip1f(const float x)
{ return clampmaxfsel(x, 1); }

/** Clip x to [0.f, 1.f] (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clip01f(const float x)
{ return clampfsel(0, x, 1); }

/** Clip lower bound of x to -1.f (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clipm1f(const float x)
{ return clampminfsel(-1, x); }

/** Clip x to [-1.f, 1.f] (inclusive)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float clip1m1f(const float x)
{ return clampfsel(-1, x, 1); }

#endif

/** @} */

/*===========================================================================*/
/* Useful Functions.                                                         */
/*===========================================================================*/

/**
 * @name    Faster direct approximations of common trigonometric functions
 * @note    Use with care. Depending on optimizations and targets these can provide little benefit over libc versions.
 * @{
 */

/*=====================================================================*
 *                                                                     *
 *  fastersinf, fastercosf, fastersinfullf, fastercosfullf,            *
 *  fastertanfullf, fasterpow2f, fasterexpf, fasterlog2f,              *
 *  and fasterpowf adapted from FastFloat code with the following      *
 *  disclaimer:                                                        *
 *                                                                     *
 *                                                                     *
 *                   Copyright (C) 2011 Paul Mineiro                   *
 * All rights reserved.                                                *
 *                                                                     *
 * Redistribution and use in source and binary forms, with             *
 * or without modification, are permitted provided that the            *
 * following conditions are met:                                       *
 *                                                                     *
 *     * Redistributions of source code must retain the                *
 *     above copyright notice, this list of conditions and             *
 *     the following disclaimer.                                       *
 *                                                                     *
 *     * Redistributions in binary form must reproduce the             *
 *     above copyright notice, this list of conditions and             *
 *     the following disclaimer in the documentation and/or            *
 *     other materials provided with the distribution.                 *
 *                                                                     *
 *     * Neither the name of Paul Mineiro nor the names                *
 *     of other contributors may be used to endorse or promote         *
 *     products derived from this software without specific            *
 *     prior written permission.                                       *
 *                                                                     *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND              *
 * CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,         *
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES               *
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE             *
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER               *
 * OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,                 *
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES            *
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE           *
 * GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR                *
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF          *
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT           *
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY              *
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE             *
 * POSSIBILITY OF SUCH DAMAGE.                                         *
 *                                                                     *
 * Contact: Paul Mineiro <paul@mineiro.com>                            *
 *=====================================================================*/

/** "Fast" sine approximation, valid for x in [-M_PI, M_PI]
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastsinf(float x) {
  static const float q = 0.78444488374548933f;
  union { float f; uint32_t i; } p = { 0.20363937680730309f };
  union { float f; uint32_t i; } r = { 0.015124940802184233f };
  union { float f; uint32_t i; } s = { -0.0032225901625579573f };

  union { float f; uint32_t i; } vx = { x };
  uint32_t sign = vx.i & 0x80000000;
  vx.i = vx.i & 0x7FFFFFFF;

  float qpprox = M_4_PI * x - M_4_PI2 * x * vx.f;
  float qpproxsq = qpprox * qpprox;

  p.i |= sign;
  r.i |= sign;
  s.i ^= sign;

  return q * qpprox + qpproxsq * (p.f + qpproxsq * (r.f + qpproxsq * s.f));
}

/** "Faster" sine approximation, valid for x in [-M_PI, M_PI]
 * @note Adapted from Paul Mineiro's FastFloat
 * @note Warning: can be slower than libc version!
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastersinf(float x) {
  static const float q = 0.77633023248007499f;
  union { float f; uint32_t i; } p = { 0.22308510060189463f };
  union { float f; uint32_t i; } vx = { x };
  const uint32_t sign = vx.i & 0x80000000;
  vx.i &= 0x7FFFFFFF;
  const float qpprox = M_4_PI * x - M_4_PI2 * x * vx.f;
  p.i |= sign;
  return fmaxf(-1.0f, fminf(1.0f, qpprox * (q + p.f * qpprox)));
}

/** "Fast" sine approximation, valid on full x domain
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastersinfullf(float x) {
  const int32_t k = (int32_t)(x * M_1_TWOPI);
  const float half = (x < 0) ? -0.5f : 0.5f;
  return fastsinf((half + k) * M_TWOPI - x);
}


/** "Fast" cosine approximation, valid for x in [-M_PI, M_PI]
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastcosf(float x) {
  const float halfpiminustwopi = -4.7123889803846899f;
  float offset = (x > M_PI_2) ? halfpiminustwopi : M_PI_2;
  return fastsinf(x + offset);
}

/** "Faster" cosine approximation, valid for x in [-M_PI, M_PI]
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastercosf(float x) {
  static const float p = 0.54641335845679634f;
  union { float f; uint32_t i; } vx = { x };
  vx.i &= 0x7FFFFFFF;
  const float qpprox = 1.0f - M_2_PI * vx.f;
  return qpprox + p * qpprox * (1.0f - qpprox * qpprox);
}


/** "Faster" cosine approximation, valid on full x domain
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastercosfullf(float x) {
  return fastersinfullf(x + M_PI_2);
}

/** "Fast" tangent approximation, valid for x in [-M_PI_2, M_PI_2]
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasttanf(float x) {
  return fastsinf(x) / fastsinf(x + M_PI_2);
}

/** "Faster" tangent approximation, valid for x in [-M_PI_2, M_PI_2]
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastertanf(float x) {
  return fastcosf(x) / fastercosf(x);
}

/** "Fast" tangent approximation, valid on full x domain, except where tangent diverges.
 * @note Adapted from Paul Mineiro's FastFloat
 * @note Warning: can be slower than libc version!
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasttanfullf(float x) {
  const int32_t k = (int32_t)(x * M_1_TWOPI);
  const float half = (x < 0) ? -0.5f : 0.5f;
  const float xnew = x - (half + k) * M_TWOPI;
  return fastsinf(xnew)/fastcosf(xnew);
}

/** "Faster" tangent approximation, valid on full x domain, except where tangent diverges.
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastertanfullf(float x) {
  const int32_t k = (int32_t)(x * M_1_TWOPI);
  const float half = (x < 0) ? -0.5f : 0.5f;
  const float xnew = x - (half + k) * M_TWOPI;
  return fastersinf(xnew)/fastercosf(xnew);
}

/** "Fast" log base 2 approximation, valid for positive x as precision allows.
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastlog2f(float x) {
  union { float f; uint32_t i; } vx = { x };
  union { uint32_t i; float f; } mx = { (vx.i & 0x007FFFFF) | 0x3f000000 };
  float y = vx.i;
  y *= 1.1920928955078125e-7f;

  return y - 124.22551499f
           - 1.498030302f * mx.f
           - 1.72587999f / (0.3520887068f + mx.f);
}

/** "Faster" log base 2 approximation, valid for positive x as precision allows.
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasterlog2f(float x) {
  union { float f; uint32_t i; } vx = { x };
  float y = (float)(vx.i);
  y *= 1.1920928955078125e-7f;
  return y - 126.94269504f;
}

/** "Fast" natural logarithm (log) approximation, valid for positive x as precision allows.
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastlogf(float x) {
  return M_LN2 * fastlog2f(x);
}

/** "Faster" natural logarithm approximation, valid for positive x as precision allows.
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasterlogf(float x) {
  return M_LN2 * fasterlog2f(x);
}

// Real-time Audio (Frequency modulation, envelopes).
static inline float fast_pow2(float p) {
    // 2^p approximation using IEEE-754 floating point trick
    // 8388608.0f = 2^23
    // 1065353216 = 127 << 23 (exponent bias)
    union { float f; int32_t i; } u;
    u.i = (int32_t)(p * 8388608.0f) + 1065353216;
    return u.f;
}


/** "Fast" power of 2 approximation, valid for x in [ -126, ... as precision allows.
 * @note Adapted from Paul Mineiro's FastFloat
 * Precision-critical math (e.g. tuning tables).
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastpow2f(float p) {
  // Mineiro's offset: truncation rounds toward zero, so for a negative p the
  // fraction is counted from floor(p) and 1 is added back; for a positive p
  // it is p's own fraction.  This copy used to add 1 for every p, which kept
  // negative p right but made positive fractions up to 30 % high (+6.7 % at
  // 0.1, +29.7 % at 0.5).  At p == 0 both offsets give 2^0 to within 2e-5;
  // `<=` keeps 0 on the branch it always took, so no non-positive input moves.
  float offset = (p <= 0.0f) ? 1.0f : 0.0f;
  float clipp = (p < -126) ? -126.0f : p;
  int w = clipp;
  float z = clipp - w + offset;
  union { uint32_t i; float f; } v = { (uint32_t) ( (1 << 23) *
      (clipp + 121.2740575f + 27.7280233f / (4.84252568f - z) - 1.49012907f * z)
      ) };

  return v.f;
}

/** "Faster" power of 2 approximation, valid for x in [ -126, ... as precision allows.
 * @note Adapted from Paul Mineiro's FastFloat
 * General purpose where input might be $-\infty$.
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasterpow2f(float p) {
  float clipp = (p < -126) ? -126.0f : p;
  union { uint32_t i; float f; } v = { (uint32_t)( (1 << 23) * (clipp + 126.94269504f) ) };
  return v.f;
}

/** "Fast" x to the power of p approximation
 * @note Adapted from Paul Mineiro's FastFloat
 * @note Warning: Seems to have divergent segments with discontinuities for some base/exponent combinations
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastpowf(float x, float p) {
  return fastpow2f(p * fastlog2f(x));
}

/** "Faster" x to the power of p approximation
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasterpowf(float x, float p) {
  return fasterpow2f(p * fasterlog2f(x));
}

/** "Fast" exponential approximation, valid for x in [ ~ -87, ... as precision allows.
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastexpf(float p) {
  return fastpow2f(M_LOG2E * p);
}

/** "Faster" exponential approximation, valid for x in [ ~ -87, ... as precision allows.
 * @note Adapted from Paul Mineiro's FastFloat
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasterexpf(float p) {
  return fasterpow2f(M_LOG2E * p);
}

/** "Fast" natural exponential approximation
 * @note Adapted from https://codingforspeed.com/using-faster-exponential-approximation/
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float e_expf(float x) {
  x = 1.0 + x / 256.0;
  x *= x; x *= x; x *= x; x *= x;
  x *= x; x *= x; x *= x; x *= x;
  return x;
}

/** More precise natural exponential approximation
 * @note Adapted from https://codingforspeed.com/using-faster-exponential-approximation/
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float e_expff(float x) {
  /* (1 + x/1024)^1024 converges to exp(x) only while the base stays
   * non-negative.  Below x = -2048 the base is < -1, and the *even* power turns
   * a decaying exponential back into a growing one: e_expff(-2047) returns
   * 0.3677 -- exp(-1), a plausible wrong answer rather than an obvious one --
   * e_expff(-2048) returns exactly 1, e_expff(-2057) returns 7790, and it is
   * +Inf by -2500.  A short time constant is all it takes to walk in there;
   * this cost EffeMD's clap a full-scale DC blast and then NaN.  exp(-1024) is
   * already 0 in single precision, so the clamp is exact everywhere the series
   * was valid, and it maps a -Inf argument (a zero time constant) to 0 rather
   * than +Inf. */
  if (x <= -1024.0f) return 0.0f;
  x = 1.0 + x / 1024;
  x *= x; x *= x; x *= x; x *= x;
  x *= x; x *= x; x *= x; x *= x;
  x *= x; x *= x;
  return x;
}

/*= End of FastFloat derived code =====================================*/

/** atan2 approximation
 * @note Adapted from http://dspguru.com/dsp/tricks/fixed-point-atan2-with-self-normalization
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasteratan2f(float y, float x) {
  const float coeff_1 = M_PI_4;
  const float coeff_2 = 3 * coeff_1;
  float abs_y = si_fabsf(y) + 1e-10f; // kludge to prevent 0/0 condition
  float r, angle;
  if (x >= 0) {
    r = (x - abs_y) / (x + abs_y);
    angle = coeff_1 - coeff_1 * r;
  }
  else {
    r = (x + abs_y) / (abs_y - x);
    angle = coeff_2 - coeff_1 * r;
  }
  return (y < 0) ? -angle : angle; // negate if in quad III or IV
}

/** Hyperbolic tangent approximation
 * @note Adapted from http://math.stackexchange.com/questions/107292/rapid-approximation-of-tanhx
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastertanhf(float x) {
  return (-0.67436811832e-5f +
          (0.2468149110712040f +
           (0.583691066395175e-1f + 0.3357335044280075e-1f * x) * x) * x) /
    (0.2464845986383725f +
     (0.609347197060491e-1f +
      (0.1086202599228572f + 0.2874707922475963e-1f * x) * x) * x);
}

/** @} */

/*===========================================================================*/
/* Useful Conversions.                                                       */
/*===========================================================================*/

/**
 * @name    Useful Conversions
 * @note    These can be very slow, use with caution. Should use table lookups in performance critical sections.
 * @{
 */

/** Amplitude to dB
 * @note Will remove low boundary check in future version
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float ampdbf(const float amp) {
  return (amp < 0.f) ? -999.f : 20.f*log10f(amp);
}

/** "Faster" Amplitude to dB
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasterampdbf(const float amp) {
  static const float c = 3.3219280948873626f; // 20.f / log2f(10);
  return c*fasterlog2f(amp);
}

/** dB to ampltitude
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float dbampf(const float db) {
  return powf(10.f,0.05f*db);
}

/** "Faster" dB to ampltitude
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasterdbampf(const float db) {
  return fasterpowf(10.f, 0.05f*db);
}

/** @} */

/*===========================================================================*/
/* Interpolation.                                                            */
/*===========================================================================*/

/**
 * @name    Interpolations
 * @todo    Add cubic/spline interpolations
 * @{
 */

/** Linear interpolation
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float linintf(const float fr, const float x0, const float x1) {
  return x0 + fr * (x1 - x0);
}

/** Cosine interpolation
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float cosintf(const float fr, const float x0, const float x1) {
  const float tmp = (1.f - fastercosfullf(fr * M_PI)) * 0.5f;
  return x0 + tmp * (x1 - x0);
}

/** @} */
/*===========================================================================*/
/* Square root approximation.                                                            */
/*===========================================================================*/

/**
* @name    Euclidean distance
* @{
    */

/** Fast square root approximation based on Newton-Raphson Method
 *
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fastSqrt(float x) {
    if (x == 0) return 0;
    float approx = x / 2.0f; // Initial guess
    for (int i = 0; i < 5; ++i) { // 5 iterations for good precision
        approx = (approx + x / approx) / 2.0f;
    }
    return approx;
}

/** Faster square root approximation SQRT_Blinn_Modified based on this article:
 *  https://link.springer.com/article/10.1007/s11075-024-01932-7
 *  see github https://github.com/pawelgepner/Heron-Square-Root-Function/blob/main/main.cpp#L429
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float fasterSqrt (float x)
{ union { float x; unsigned i; } u;
    u.x = x;
    u.i = (u.i >> 1) + 0x1fbb4f2e;
    return u.x;
}


 /** @} */


/*===========================================================================*/
/* Euclidean distance.                                                            */
/*===========================================================================*/

/**
 * @name    Euclidean distance
 * @{
 */


/** Fast but imprecise approximation for square root of
 * qudratic sum
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float sqrtsum2(const float dx, const float dy) {
  return (dy > dx) ? (dy + dx * 0.5) : (dx + dy * 0.5);
}

/** More accurate approximation for square root of
 * qudratic sum
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float sqrtsum2acc(const float dx, const float dy) {
//   return (dy > dx) ? (0.41 * dx + 0.941246 * dy) : (0.941246 * dx + 0.41 * dy);
  return (dy > dx) ? (0.41 * dx + 0.96 * dy) : (0.96 * dx + 0.41 * dy);
}


/** Better approximation for square root of
 * qudratic sum
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float sqrtsum2bett(const float dx, const float dy) {
    // const float _40div1024 = 40 / 1024f;
    // const float _441div1024 = 441 / 1024f;
    // const float _1007div1024 = 1007 / 1024f;
    const float _40div1024 = 40.0 / 1024;
    const float _441div1024 = 441.0 / 1024;
    const float _1007div1024 = 1007.0 / 1024;
    //maxD = max(dx,dy); minD = min(dx,dy):
    float maxD, minD;
    if (dx > dy)
    { maxD = dx; minD = dy; }
    else { maxD = dy; minD = dx; }
    auto term3 = (maxD < 16 * minD) ? (maxD * _40div1024) : 0;
    return (maxD * _1007div1024) + (minD * _441div1024) - term3;
}

/** This the famous Fast inverse square root code from Quake III!
 * https://en.wikipedia.org/wiki/Fast_inverse_square_root
 * One Newton step: up to 0.175 % low.  The bits are moved with memcpy into
 * an int32_t: the original read them through a `long`, which is 8 bytes on a
 * 64-bit host (undefined behaviour, garbage in host builds).
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float Q_rsqrt( float number )
{
  // safety check against zero division
  if (number <= 0.0f) {
    number = 1.0e-9f;
  }

	int32_t i;
	float x2, y;
	const float threehalfs = 1.5F;

	x2 = number * 0.5F;
	y  = number;
	memcpy(&i, &y, sizeof(i));                  // the float's bits
	i  = 0x5f3759df - ( i >> 1 );               // the exponent halved and negated
	memcpy(&y, &i, sizeof(y));
	y  = y * ( threehalfs - ( x2 * y * y ) );   // 1st iteration
//	y  = y * ( threehalfs - ( x2 * y * y ) );   // 2nd iteration, this can be removed

	return y;
}

/*===========================================================================*/
/* Square root, inverse square root, reciprocal: NEON estimates.             */
/*===========================================================================*/

/**
 * @name    NEON reciprocal / square-root estimates
 *
 * The Cortex-A7 has no vector divide or square root: VDIV.F32 and VSQRT.F32
 * are scalar and take ~14 cycles each.  NEON's VRECPE / VRSQRTE give an
 * 8-bit estimate in one instruction and VRECPS / VRSQRTS one Newton step
 * each; after two steps, measured over every float in [1, 4) and 1e-30..1e30
 * (tools/brachetti_equiv/float_math_test.cpp, under qemu-arm):
 *   fast_recipf  worst 1.98 ulp, mean -0.040 ulp, the correctly rounded result 59 %
 *   fast_rsqrtf  worst 2.20 ulp, mean -0.037 ulp, 62 %
 *   fast_sqrtf   worst 1.98 ulp, mean -0.032 ulp, 61 %
 * (a bias of a few hundredths of an ulp, low).  The four-lane versions give
 * the same bits as the scalar ones.  Four lanes cost what one lane does.
 *
 * Where the error is tolerated: a gain, a level, a normalisation, a limiter.
 * Not inside a recursion's coefficient (an oscillator's 2 cos w, a pole
 * radius): there a 1-ulp difference compounds every sample.
 *
 * Without NEON (the host builds) the scalar functions are 1.0f / x,
 * 1.0f / sqrtf(x) and sqrtf(x), so host and device agree to about 2 ulp.
 *   fast_recipf(x)    1 / x            x != 0
 *   fast_rsqrtf(x)    1 / sqrt(x)      x > 0
 *   fast_sqrtf(x)     sqrt(x)          x >= 0 (0 gives 0)
 *   fast_recip4 / fast_rsqrt4 / fast_sqrt4   the same on four lanes (NEON)
 * @{
 */
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
static inline __attribute__((always_inline))
float32x4_t fast_recip4(float32x4_t x) {
  float32x4_t r = vrecpeq_f32(x);
  r = vmulq_f32(r, vrecpsq_f32(x, r));
  r = vmulq_f32(r, vrecpsq_f32(x, r));
  return r;
}
static inline __attribute__((always_inline))
float32x4_t fast_rsqrt4(float32x4_t x) {
  float32x4_t r = vrsqrteq_f32(x);
  r = vmulq_f32(r, vrsqrtsq_f32(vmulq_f32(x, r), r));
  r = vmulq_f32(r, vrsqrtsq_f32(vmulq_f32(x, r), r));
  return r;
}
/** sqrt(x) = x / sqrt(x), the second Newton step folded into the product:
 *  x r2 = (x r1) (3 - (x r1) r1) / 2.  Written out so every build multiplies
 *  in this order (under -ffast-math GCC would otherwise regroup x (r1 s) its
 *  own way, differently here and in the scalar copy).  A lane at 0 gives 0
 *  (its estimate is infinite). */
static inline __attribute__((always_inline))
float32x4_t fast_sqrt4(float32x4_t x) {
  const float32x4_t r0 = vrsqrteq_f32(x);
  const float32x4_t r1 = vmulq_f32(r0, vrsqrtsq_f32(vmulq_f32(x, r0), r0));
  const float32x4_t xr1 = vmulq_f32(x, r1);
  const float32x4_t s = vmulq_f32(xr1, vrsqrtsq_f32(xr1, r1));
  return vbslq_f32(vcgtq_f32(x, vdupq_n_f32(0.0f)), s, vdupq_n_f32(0.0f));
}
/* The scalar versions run on two lanes of a D register: the value stays in
   the NEON/VFP register file (no transfer to the integer core). */
static inline __attribute__((always_inline))
float fast_recipf(float x) {
  const float32x2_t v = vdup_n_f32(x);
  float32x2_t r = vrecpe_f32(v);
  r = vmul_f32(r, vrecps_f32(v, r));
  r = vmul_f32(r, vrecps_f32(v, r));
  return vget_lane_f32(r, 0);
}
static inline __attribute__((always_inline))
float fast_rsqrtf(float x) {
  const float32x2_t v = vdup_n_f32(x);
  float32x2_t r = vrsqrte_f32(v);
  r = vmul_f32(r, vrsqrts_f32(vmul_f32(v, r), r));
  r = vmul_f32(r, vrsqrts_f32(vmul_f32(v, r), r));
  return vget_lane_f32(r, 0);
}
static inline __attribute__((always_inline))
float fast_sqrtf(float x) {
  const float32x2_t v = vdup_n_f32(x);
  const float32x2_t r0 = vrsqrte_f32(v);
  const float32x2_t r1 = vmul_f32(r0, vrsqrts_f32(vmul_f32(v, r0), r0));
  const float32x2_t xr1 = vmul_f32(v, r1);
  const float s = vget_lane_f32(vmul_f32(xr1, vrsqrts_f32(xr1, r1)), 0);
  return (x > 0.0f) ? s : 0.0f;
}
#else
static inline __attribute__((always_inline))
float fast_recipf(float x) { return 1.0f / x; }
static inline __attribute__((always_inline))
float fast_rsqrtf(float x) { return 1.0f / sqrtf(x); }
static inline __attribute__((always_inline))
float fast_sqrtf(float x) { return (x > 0.0f) ? sqrtf(x) : 0.0f; }
#endif
/** @} */

/*===========================================================================*/
/* Cosine and sine on [0, pi]: as accurate as cosf for tuning, NEON x4.      */
/*===========================================================================*/

/**
 * @name    cos_0_pi, cos_sin_0_pi
 *
 * For x in [0, pi/2]: cos x = 1 - v, v = 1 - cos x = x^2 Q(x^2) (the
 * versine), Q the degree-5 fit of (1 - cos x) / x^2 on [0, 0.9 pi] (relative
 * error 3.7e-9).  Above pi/2 the same on pi - x (formed with pi split in two
 * floats, so it is exact to about an ulp): cos x = v - 1.  v is accurate
 * RELATIVE to itself, so where cos is near +-1 the result rounds as cosf
 * does, and sin x = sqrt(v (2 - v)) is accurate where it is small.
 *
 * Written for oscillator coefficients (2 r cos w).  What matters there is
 * the frequency the coefficient gives, dw = dcos / sin w.  Measured against
 * the true cosine over [1e-5, pi] (tools/brachetti_equiv/float_math_test.cpp):
 *   x < 0.3          the same float as correctly rounded cos in 99 % (the rest
 *                    one ulp off, near-halfway roundings): no worse than cosf
 *   0.3 .. 2.83      frequency error under 4e-7 (0.0007 cent); the rounding
 *                    of cosf itself: 3.4e-7
 *   2.83 .. pi       the same float in 98.7 %: no worse than cosf
 *   sin (cos_sin)    relative error under 3e-7 (with fast_sqrtf)
 * The scalar and the NEON versions do the same operations in the same order,
 * so a host build and the device compute the same bits (the sine's square
 * root aside: 2 ulp, fast_sqrtf).  About 20 operations for four lanes,
 * against a cosf call per value (a range reduction and a double-precision
 * polynomial).  Not periodic: [0, pi] only.
 * @{
 */
#define COS_0_PI_C0  5.000000000e-01f
#define COS_0_PI_C1 -4.166665301e-02f
#define COS_0_PI_C2  1.388868550e-03f
#define COS_0_PI_C3 -2.479122486e-05f
#define COS_0_PI_C4  2.731535460e-07f
#define COS_0_PI_C5 -1.822139772e-09f
#define COS_0_PI_HALF  1.57079632679f
#define COS_0_PI_PI_HI 3.14159274101f      /* (float)pi */
#define COS_0_PI_PI_LO -8.74227766e-08f    /* pi - (float)pi */
/* x, unchanged, but opaque to the optimiser: -ffast-math would regroup
   (PI_HI - x) + PI_LO into (PI_HI + PI_LO) - x, and PI_LO vanishes into
   PI_HI.  Costs no instruction. */
static inline __attribute__((always_inline))
float cos_0_pi_pin(float x) {
#if defined(__arm__)
  __asm__("" : "+t"(x));
#elif defined(__x86_64__)
  __asm__("" : "+x"(x));
#endif
  return x;
}
/** 1 - cos x for x in [0, pi/2] (fit valid to 0.9 pi). */
static inline __attribute__((always_inline))
float versin_0_pi(float x) {
  const float u = x * x;
  float q = COS_0_PI_C5;
  q = q * u + COS_0_PI_C4;
  q = q * u + COS_0_PI_C3;
  q = q * u + COS_0_PI_C2;
  q = q * u + COS_0_PI_C1;
  q = q * u + COS_0_PI_C0;
  return u * q;
}
/** cos x and sin x, x in [0, pi]. */
static inline __attribute__((always_inline))
void cos_sin_0_pi(float x, float* c, float* s) {
  const int upper = (x > COS_0_PI_HALF);
  const float v = versin_0_pi(upper ? cos_0_pi_pin(COS_0_PI_PI_HI - x) + COS_0_PI_PI_LO : x);
  *c = upper ? v - 1.0f : 1.0f - v;
  *s = fast_sqrtf(v * (2.0f - v));
}
/** cos x, x in [0, pi]. */
static inline __attribute__((always_inline))
float cos_0_pi(float x) {
  const int upper = (x > COS_0_PI_HALF);
  const float v = versin_0_pi(upper ? cos_0_pi_pin(COS_0_PI_PI_HI - x) + COS_0_PI_PI_LO : x);
  return upper ? v - 1.0f : 1.0f - v;
}
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
static inline __attribute__((always_inline))
float32x4_t versin_0_pi4(float32x4_t x) {
  const float32x4_t u = vmulq_f32(x, x);
  float32x4_t q = vdupq_n_f32(COS_0_PI_C5);
  q = vmlaq_f32(vdupq_n_f32(COS_0_PI_C4), q, u);
  q = vmlaq_f32(vdupq_n_f32(COS_0_PI_C3), q, u);
  q = vmlaq_f32(vdupq_n_f32(COS_0_PI_C2), q, u);
  q = vmlaq_f32(vdupq_n_f32(COS_0_PI_C1), q, u);
  q = vmlaq_f32(vdupq_n_f32(COS_0_PI_C0), q, u);
  return vmulq_f32(u, q);
}
/* The versine of x folded into [0, pi/2] (pi - x above it), and the mask of
   the lanes that were folded. */
static inline __attribute__((always_inline))
float32x4_t versin_folded4(float32x4_t x, uint32x4_t* upper) {
  *upper = vcgtq_f32(x, vdupq_n_f32(COS_0_PI_HALF));
  float32x4_t r = vsubq_f32(vdupq_n_f32(COS_0_PI_PI_HI), x);
  __asm__("" : "+w"(r));   /* as cos_0_pi_pin */
  r = vaddq_f32(r, vdupq_n_f32(COS_0_PI_PI_LO));
  return versin_0_pi4(vbslq_f32(*upper, r, x));
}
static inline __attribute__((always_inline))
float32x4_t cos_0_pi4(float32x4_t x) {
  uint32x4_t upper;
  const float32x4_t v = versin_folded4(x, &upper);
  const float32x4_t one = vdupq_n_f32(1.0f);
  return vbslq_f32(upper, vsubq_f32(v, one), vsubq_f32(one, v));
}
static inline __attribute__((always_inline))
void cos_sin_0_pi4(float32x4_t x, float32x4_t* c, float32x4_t* s) {
  uint32x4_t upper;
  const float32x4_t v = versin_folded4(x, &upper);
  const float32x4_t one = vdupq_n_f32(1.0f);
  *c = vbslq_f32(upper, vsubq_f32(v, one), vsubq_f32(one, v));
  *s = fast_sqrt4(vmulq_f32(v, vsubq_f32(vdupq_n_f32(2.0f), v)));
}
#endif
/** @} */


/** Fast but imprecise approximation for the euclidean distance
 * given carthesian coordinates for two points (x1,y1) and (x2,y2)
 * https://en.m.wikibooks.org/wiki/Algorithms/Distance_approximations
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float eucDist1(const float x1, const float y1, const float x2, const float y2) {
    auto dx = fabs(x2 - x1);
    auto dy = fabs(y2 - y1);
    return sqrtsum2(dx, dy);
}


/** A fast approximation of 2D distance based on an octagonal boundary
 * given carthesian coordinates for two points (x1,y1) and (x2,y2)
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float eucDist2(const float x1, const float y1, const float x2, const float y2) {
    auto dx = fabs(x2 - x1);
    auto dy = fabs(y2 - y1);
    return sqrtsum2acc(dx, dy);
}


/** A better approximation for the euclidean distance
 * given carthesian coordinates for two points (x1,y1) and (x2,y2)
 * https://www.flipcode.com/archives/Fast_Approximate_Distance_Functions.shtml
 */
static inline __attribute__((optimize("Ofast"), always_inline))
float eucDist2Bett(const float x1, const float y1, const float x2, const float y2) {
    auto dx = fabs(x2 - x1);
    auto dy = fabs(y2 - y1);
    return sqrtsum2bett(dx, dy);
}




/** @} */

#endif // __float_math_h

/** @} @} */
