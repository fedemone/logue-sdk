# Coding guide

The rules every unit in this repository follows when its code is written or
changed — the Brachetti family, the reverbs, the delays, the master effects,
and anything new.  New code follows them now; existing code is brought in
line as it is touched, and the last section is the plan for doing that across
the whole code base.

Each rule says what to do and why; the measurements quoted are from this
repository's units.

## 1. No magic numbers: `constants.h`

**Every non-trivial number a function uses is a named constant** — a
`constexpr`, a macro where the unit already uses macros, or an enumerator —
**and lives in the project's `constants.h`.**

- **Look before you add.**  Before writing a number, look for it in the
  project's `constants.h` (and, in a family of units, the shared one: for
  Brachetti, `brachetti_common/constants.h`, then the family's own
  `brachetti_<family>/constants.h`).  If it is missing, add it there.
- **Name it for what it is, with its unit**: `kBoomBaseFreqHz`,
  `kContactDcTailSec`, `kInvDbPerDoubling`.  Give the derivation in its
  comment when it is computed (`kContactDcCoef = 1 - e^(-2π·40/48000)`: the
  40 Hz DC blocker's coefficient).
- **Exempt**: the presets' own values — each instrument's or factory
  preset's knob row and voicing table (`presets.h`, `k_presets[]`), which are
  data, not code — and trivial arithmetic (0, 1, 2 as structure, 0.5 for a
  half or a mean, −1).
- **A value that differs per instrument belongs in the preset/voicing
  table**, not in a branch: `if (preset == X) f = 55.0f` hides a voicing
  value inside the code.
- **Counts and modes are enumerations with a closing `_count`**, and that
  enumerator sizes every array indexed by the mode and bounds the parameter:
  `crossGain[k_pillar_count]`, `std::min(value, k_pillar_count - 1)`.  A new
  mode is then one line, and the compiler asks for the missing table rows.
- **Tests read the engine's constants**, not copies of them
  (`k_preset_names`, `k_pillar_count`): a copy goes stale silently (a test
  once read a sixth preset name past the end of its own five-name list).
- **Name intermediate values** so a line reads as what it computes:

  ```cpp
  const float bottom_frequency_in_hz = (m_preset_idx == k_Boom) ? kBoomBaseFreqHz : kSub808BaseFreqHz;
  v.boom.set_freq((bottom_frequency_in_hz + v.pitch.amount * v.pitch.env) * v.boom.tune);
  ```

## 2. Fast approximations (`float_math.h`), where an error is tolerated

`float_math.h` has fast versions of sin, cos, exp, 2^x, log, square root.
Use them where an error cannot be heard or does not compound; use the exact
functions where it can.

- **Tolerated**: random offsets (jitter, the human touch), the level of a
  noise-like layer, an LFO, a control-rate sweep, a display value, a tone
  control set once per strike.
- **Not tolerated**: any coefficient that rings or recurs — an oscillator's
  `2 cos w`, a resonator's pole radius, a per-sample decay multiplier, a
  tuning ratio; anything inside a feedback loop (an error there compounds
  every pass); anything a bit-identity check covers.  `fastercosfullf`'s
  ~1e-3 error moves a small `2 cos w` enough to detune or destabilise an
  oscillator; `fasterexpf` is badly wrong for |x| < 0.001, exactly where
  decay coefficients live.
- **Measure the approximation on the inputs it will get, and look for bias,
  not only the worst error.**  Measured here:

  | function | error | consequence |
  |---|---|---|
  | `fasterpow2f` | 2.7-3.0 % LOW for \|x\| ≤ 0.05 (≈ −0.25 dB), ±2-3 % elsewhere | a zero-mean random level through it comes out quieter on average |
  | `fastpow2f` | under 0.007 % worst, −0.002 % mean over [−10, 10]; 1.00002 at 0 | unbiased: the choice for a knob curve (one division, so per strike or per block, not per sample).  Until this round it added Mineiro's offset for every x and was up to 30 % high for positive fractions (+6.7 % at 0.1, +29.7 % at 0.5); the fix left every non-positive input bit-identical |
  | `fasterSqrt` | a few % (one bit-shift estimate) | fine for a rough level normalisation |
  | `Q_rsqrt` | one Newton step, ~0.2 % | reads the float through `int32_t` and `memcpy` (it used `long`, 8 bytes on the 64-bit host: undefined behaviour) |
  | `fast_recipf` / `fast_recip4` | worst 1.98 ulp, mean −0.04 ulp (every float in [1, 4), 1e-30…1e30, on ARM) | NEON's `vrecpe` estimate plus two Newton steps: about 6 cycles against a division's 14, four lanes at once |
  | `fast_rsqrtf` / `fast_rsqrt4` | worst 2.20 ulp, mean −0.04 ulp | `vrsqrte` plus two Newton steps |
  | `fast_sqrtf` / `fast_sqrt4` | worst 1.98 ulp, mean −0.03 ulp; exactly 0 at 0 | x times the reciprocal square root |
  | `cos_0_pi`, `cos_sin_0_pi` (+ four-lane `_4`) | as close to cos as `cosf` is: the same float as correctly rounded cos in 99 % below 0.3 and in 98.7 % above 2.83; between, a frequency error under 4e-7 (`cosf`'s own rounding: 3.4e-7); the sine within 3e-7 | a degree-5 polynomial in x² (no table, no branch), for x in [0, π] only.  The one approximation accurate enough for a ringing coefficient: the Brachetti kernel tunes its modes with it (it differs from the `cosf` build at −74 dB, the phase drift of equally rounded long-ringing modes) |

  `float_math_test.cpp` (in `tools/brachetti_equiv`) sweeps all of these;
  run it after changing any of them, on the host and on ARM (its header has
  both commands).  Without NEON they fall back to the exact operation.

  **There is one `float_math.h`**, in `platform/drumlogue/common/`, on every
  unit's include path: the union of the nine copies the units used to carry.
  Add to it rather than to a unit; check that a new name does not collide
  with a unit's own function, and build every unit (the merge found one:
  scruta_astri's `fast_tanh`, now the header's).  `fastertanhf` is the SDK's,
  valid for x ≥ 0 only; EffeMD's odd variant is `fastertanhf_signed`.

- **For small arguments a short polynomial is both fast and exact enough**:
  `exp2_near0` (Brachetti's `dsp_math.h`) is the series of 2^x to its cubic
  term — three multiply-adds, error under 4e-5 for |x| ≤ 0.25, exactly 1 at
  0 — and replaced a biased `fasterpow2f` in the human touch.
- **Where code runs matters more than which function it calls**: per sample
  ≫ per block ≫ per strike.  An exact `expf` once per strike costs nothing
  worth approximating; one per sample per voice is the budget.

## 3. Multiply by a precomputed inverse, not divide

A division costs about 14 cycles on the Cortex-A7, a multiplication one.

- **Constant divisors**: keep the inverse as a constant
  (`kInvSampleRate`, `kInv6 = 1.0f / 6.0f`) and multiply.  Under the units'
  `-ffast-math` GCC already turns a division by a compile-time constant into
  a multiplication on ARM — but not in a host build without fast-math, so an
  explicit inverse also keeps the host and the device computing the same
  thing.
- **Variable divisors**: compute `1 / x` once (per block, per strike) and
  reuse it (`Contact::trigger` computes `1 / len` once for two uses).
- **Exception — precision**: a coefficient that rings for seconds can drift
  measurably on the rounding step a reciprocal introduces (the Brachetti
  kernel keeps its sample rate in a variable for exactly this reason).
  There, keep the division, or compute the inverse in double.

## 4. Hot paths

- **Hoist** everything that does not change per sample out of the sample
  loop: per-strike work to the strike, per-block work to the block; copy
  member values into locals once per block.
- **Use the four NEON lanes**: four samples or four channels per operation.
  A recursive filter is serial in time but parallel across channels
  (transpose).  A delay line whose delay is at least four samples can be
  processed four samples at a time, because the four reads come from
  earlier blocks (NeonLabirinto's hall all-passes: 15 % → 2 % over its
  heaviest preset).
- **A bank of resonators is parallel across modes and serial in time**:
  four modes per NEON vector, and four samples per pass kept in registers
  (the kernel's `RingBank4`, the shared `ModalBank`).  Two groups of four
  modes in one pass hide the multiply's latency on the in-order Cortex-A7
  (one group stalls on its own result).  Run the bank first for the block
  into a buffer, then the per-sample code that reads it.  Loop only over the
  modes still alive (`live_hi`), not the whole table.
- **Under `-ffast-math` NEON intrinsics do not fix the order of the
  arithmetic**: GCC's `arm_neon.h` writes `vaddq_f32` as `a + b`, so it may
  regroup `(a + b) + c`.  Where the order matters (a sum that must equal
  the scalar code's, or `π − x` split in two parts, which fast-math folds
  into one), pin the intermediate with an empty `asm` (`AddInOrder` in the
  kernel; `brc::as_written` for a scalar float).
- **At `-Os` GCC turns a chain of multiplies into a call** (`__powisf2` for
  x⁵⁰: 84 cycles per frame in Lippa).  Write the squarings out and pin them
  (`brc::pow50`).
- **Mirror a ring buffer's start past its end** so a four-sample read never
  wraps.
- **Put a rarely used path out of line** (`__attribute__((noinline))`), so it
  does not grow the common path's code: inlined, the hall stage made the
  five presets that never run it 1-3 % slower.
- **Skip an idle layer by branch** (blend 0, envelope under the silence
  threshold), do not multiply it by zero.
- **Nothing on the audio thread allocates, locks or calls virtually**; no
  static locals in inline functions or templates (they become
  `STB_GNU_UNIQUE` and the loader shares them between units); no
  constructors on objects that must stay constant-initialised.
- **Measure, before and after**: ARM instructions per render under QEMU
  (`tools/brachetti_equiv/unit_cycles.sh`, or a trace count of the real
  unit).  Keep each unit's CPU table current; the drumlogue runs the synth,
  both send effects, the master effect and its own engine on one thread.

## 5. Less complexity

- **Table-driven, one code path**: per-preset behaviour in table fields, not
  in `if (preset == …)` branches.
- **One definition**: a helper two places need goes in the shared library
  (check its helper index first); a constant two files need goes in
  `constants.h`.
- **One DSP path**: no scalar twin of a vector path (it drifts); remainder
  frames go through the vector path, padded.
- **Remove what nothing reads**: dead parameters, unreachable branches,
  stale comments.
- **Small functions with one job**, named for what they return.

## 6. Verifying a change

- **A refactor is bit-identical**: render before and after on the host and
  compare bytes (the Brachetti equivalence tools, `preset_probe render`, a
  unit's own dump).  Constants with the same float value keep it.
- **On ARM** (QEMU), rounding differences from changed code generation are
  expected; tell them (below −100 dB) apart from real ones (tens of dB).
- **An intentional change of sound is checked against an approved
  reference** — each band's level and ring time against a sound the user has
  approved — not only against metrics; send renders before building a whole
  unit on an idea nobody has heard.
- **Tests build twice**: strict IEEE and `-ffast-math` (what the units ship
  with: it changes what NaN checks mean).

## 7. Bringing the whole code base in line (not done yet)

The rules above were applied to the code this round touched.  What remains,
unit by unit:

1. **Find the literals**: `grep -nE '[^A-Za-z_0-9.][0-9]+\.[0-9]*f' *.h *.cc`
   and sort each into preset data (leave), a constant (move to
   `constants.h`), or trivial (leave).  Moving a literal into a constant of
   the same value is bit-identical: check it with the unit's equivalence
   tool after each file.
2. **Brachetti**: the knob mappings' slopes in `modal_bank.h`
   (`shape_modal`, `strike_modal`: 4.5, 3.2, 3.4, 1.75, 1.9 …), the
   exciter's and the voice layers' coefficients, the families' per-preset
   branches that carry voicing values in code (BrcKick's `shape_dive`: 87
   Hz, 0.0006 …).  The eight split units must stay IDENTICAL to the original
   (`run_equiv.sh`) and Brachetti to them (`brachetti_check.sh`).
3. **Done: `knob_exp2`** now uses the repaired `fastpow2f` instead of
   `fasterpow2f` (~3 % low just off zero, up to 3.9 % elsewhere): the shipped
   presets are unchanged (the anchor is exact), every knob position off an
   anchor moved by up to 3.9 % toward its intended curve.  Still to do: a
   listening pass on hardware.
4. **Done: `float_math.h`** is one file in `common/` (`fastpow2f`'s
   positive-fraction error and `Q_rsqrt`'s `long` fixed in it); the nine
   copies are gone, and every unit compiles to the same ARM code as with its
   own copy.
5. **NeonLabirinto**: the older routing comparisons still written as numbers
   (`pillar_ == 1`) → `k_pillar_*`; the blend rails (`0.0001f`, `0.9999f`).
6. **The units with a `constants.h` already** (EffeMD, OmniPress,
   delay_tribal, EffeESP32): audit their functions against these rules.
7. **NEON, still serial**: World's tambourine jingles (15 resonators, one at
   a time, only while a jingle preset sounds); every voice's envelopes and
   filters (serial in time, and each voice is its own object: four voices
   per vector would need the voices stored lane by lane).
