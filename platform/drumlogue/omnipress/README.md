# README.md - OmniPress Master Compressor for KORG drumlogue

> **Disclaimer:** OmniPress is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../README.md#disclaimer) for full terms.

## Overview

**OmniPress** is a character master bus compressor for the KORG drumlogue, loosely inspired by the **Eventide Omnipressor**. The panel offers **two compression modes** — Standard, and Multiband, which runs Standard's curve once per band and gives DRIVE a different shaper in each band — and takes advantage of the drumlogue's 4-channel master effect input for external sidechain processing.

A third engine, modelled on the **Empirical Labs EL8 Distressor**, is still in the source and on the bench but no longer on the panel: see [Shelved: the Distressor engine](#shelved-the-distressor-engine).

### Key Features

| Feature | Description |
|---------|-------------|
| **2 Compression Modes** | Standard (Omnipressor transfer curve) and Multiband (the same curve, per band, 3 bands) |
| **External Sidechain** | 4-channel input for ducking/pumping — add 4 to the DETECT parameter (ID 11) to key from SC L/R instead of the main bus. In Multiband the key is split by its own crossover, so it ducks the bands the key actually occupies |
| **Drive** | Standard: an input transformer whose core saturates on the lows, then the Overlord tube, broadband. Multiband: a shaper per band — a wavefold on the lows, the Overlord tube on the mids, an even-harmonic exciter on the highs. Level-matched everywhere, so DRIVE changes the character and not the level |
| **Overlord EQ** | 3-band semi-parametric EQ (Bass/Treble/Presence) in the dynamics chain |
| **Multiband on the panel** | Page 1 sets every band; one offset and one ratio knob per band move it from there; two independent crossover points, and a Solo/Mute selector |
| **Omnipressor ballistics** | Standard and every Multiband band run the Eventide 2830's detector: ATTACK charges it in the log domain while the level is above it, and it falls at a constant 10 dB per RELEASE time — see [How close is it to the Omnipressor?](#how-close-is-it-to-the-omnipressor) |
| **Bad-sample guard** | A NaN, infinity or absurd sample on the bus cannot latch the master; a watchdog clears the state if anything goes wrong inside |
| **NEON Optimization** | Fully vectorized for ARM Cortex-A7 |
| **24 User Parameters** | Every slot the SDK allows, across 6 control pages |
| **24dB/oct Crossover** | Linkwitz-Riley, phase-compensated so the three bands sum flat |

---

## Compression Modes

### Mode 0: Standard Compressor
An Omnipressor-style function knob over one broadband detector:
- **Threshold**: -60 to 0 dB — the pivot of the curve
- **SLOPE**: the FUNCTION knob — a 1:9.4 expansion (a gate) at full left →
  1:1 → compression → limiting → reverse (10 dB louder in comes out 30 dB
  quieter at full right), on both sides of the pivot (below it, compression
  lifts quiet material toward the threshold), bounded by **ATT LMT** and
  **GAIN LMT**
- **Attack**: 0.1 to 100 ms, **Release**: 10 to 2000 ms, as the 2830 defines
  them: ATTACK charges the log detector (a 10 dB step moves the gain 9 dB in
  about the ATTACK time), RELEASE lets it fall at 10 dB per RELEASE time
- **Peak/RMS detection** with blend, ahead of the detector

### Mode 1: Multiband — Standard, per band
Three bands split by Linkwitz-Riley 24 dB/oct crossovers, each running
**Standard's curve on its own level**. Page 1 means the same thing in both
modes, so switching COMP MODE keeps the character and moves it into the bands:

| Control | In Multiband |
|---------|--------------|
| **THRESH** | Every band's pivot. **Lo/Mid/Hi Thresh** are offsets from it, −30…+30 dB; at +0.0 a band pivots where Standard would |
| **SLOPE** | Every band's curve. **Lo/Mid/Hi Ratio** is a second ratio in series on top: at 1.0:1 a band follows SLOPE exactly, at 4.0:1 it compresses four times harder than SLOPE alone (SLOPE 2:1 + Ratio 2:1 measures 3.9:1) |
| **ATT LMT / GAIN LMT** | Every band's limits. GAIN LMT 0 makes the bands downward-only |
| **ATTACK / RELEASE** | Every band's detector |
| **DRIVE** | A different shaper per band — fold on the lows, Standard's tube on the mids, an exciter on the highs — level-matched band by band; see [Multiband DRIVE](#multiband-drive-a-shaper-per-band) |
| **MAKEUP, MIX, BASS/TREBLE/PRESENCE** | After the bands, as in Standard |

| Band | Default range |
|------|---------------|
| **Low** | up to 250 Hz |
| **Mid** | 250 Hz – 2.5 kHz |
| **High** | above 2.5 kHz |

- **Xover Lo** moves the low/mid split over 62.5 Hz – 1 kHz, **Xover Hi** the
  mid/high split over 1 kHz – 16 kHz. The ranges meet only at 1 kHz, so the
  splits can never cross.
- **SoloMute** solos or mutes one band at a time: Off, Lo-Solo, Mi-Solo,
  Hi-Solo, Lo-Mute, Mi-Mute, Hi-Mute. It acts after the drive stage, so muting
  a band does not disturb its tube.
- Each band runs Standard's 2830 detector on max(|L|, |R|) of the band.

At the factory settings a −20 dBFS 1 kHz tone comes out of Multiband within
0.3 dB of Standard, and each band, soloed, follows Standard's curve within
0.5 dB at every SLOPE from Exp to Rev (bench M8). What Multiband adds is that
each band finds its own level: a band with little in it is lifted toward the
threshold just as Standard lifts a quiet passage, so with GAIN LMT open the
quiet parts of the spectrum come up (the "upward" half of an upward/downward
multiband), and a pure tone's −32 dB spill into the next band comes up with
it. GAIN LMT is the knob for how far.

**What a band's Thresh and Ratio do.** The curve has one slope on both sides of
the pivot, so a band's Thresh offset sets where that band sits on it, not how
hard it works. Above 0, the band sits under its pivot and is lifted toward
GAIN LMT. A Ratio steepens the lift, so the band comes forward and its body
thickens. Below 0, the band sits over its pivot and is pushed down toward ATT
LMT. Its hits keep some of their attack, so it gets quieter and more
transient, not denser. On a 1 kHz hit (mid band soloed, factory page 1; onset
is the first 5 ms):

| Mid Thresh, Ratio | hit onset | hit body (100–150 ms) | before the 2830 detector |
|---|---|---|---|
| +0, 1:1 | +0.9 dB | −0.6 dB | +2.9 / −0.9 dB |
| +10, 1:1 | +2.9 dB | +1.4 dB | +3.8 / +1.1 dB |
| +10, 3:1 | +5.5 dB | +5.5 dB | +4.4 / +3.2 dB |
| +20, 3:1 | +5.5 dB | +5.8 dB | +5.5 / +5.8 dB |
| −20, 3:1 | −9.0 dB | −16.2 dB | −3.0 / −17.3 dB |

Mid and Hi Thresh above 0 with a moderate Ratio is the setting that gave punch
on the drumlogue. Bench M10 holds it. **Listen to it again** after this pass:
with the 2830's detector, which falls in a straight line between hits, a band
at +10 / 3:1 comes up harder (+5.5 dB on the body where it was +3.2), but its
onset no longer stands 1.2 dB proud of the body, and a band under its pivot
(−20 / 3:1) has its onset caught 6 dB sooner.

**Tried and reverted: the Distressor's compressor as the band Ratio.** The
Ratio was briefly made downward-only: 1:1 below the pivot, r:1 above it, with
the Distressor's soft knee and program-dependent release. The aim was a
negative Thresh that compresses harder. On the hardware it was worse. At
positive offsets the band sits under its pivot, where a downward Ratio does
nothing, so the lift above was lost: +10 / 3:1 measured +0.9 dB on the hit's
body instead of +3.2. Only extreme settings (20:1, ±20 dB) were audible, and
not impressively. M10 fails on that version.

**Why it changed.** On the drumlogue the previous Multiband seemed not to
compress and DRIVE seemed to do nothing, and both were true at bus level:

* Its bands only compressed *downward*, above absolute thresholds of −20 dB, and
  a band carries only part of the bus — on a −26 dBFS drum bus going from 4:1
  to 20:1 changed the output by 0.2 dB. THRESH and SLOPE, the two knobs that
  made Standard audible, did nothing there.
* Its per-band triodes ran a third of Standard's distortion at the same DRIVE
  (4–18% THD at −20 dBFS against 6–44%) and moved the level by +5 dB on quiet
  material and −5 dB on loud, so DRIVE read as a volume change; DRIVE 1 was a
  dead first step.
* The low band skipped the all-pass that a three-band Linkwitz-Riley tree needs
  to sum flat (the mid and high bands get it from the second split), and a 38 Hz
  DC blocker sat on the output: about ±0.35 dB of ripple around the splits and
  −0.6 dB at 100 Hz even at 1:1. Both are gone; the sum is flat to 0.02 dB.

Before this, per-band controls sat behind a band selector (MBand); then one
absolute threshold and one downward-only ratio per band. Programs saved with
either layout load with their old values in IDs 16-22 clamped to the new
ranges.

---

## How close is it to the Omnipressor?

Closer than it was, and still a drum-bus unit rather than a clone. The Eventide
2830, from its manual (the [Omnipressor 2830\*Au user guide](https://cdn.eventideaudio.com/uploads/2023/10/Omnipressor2830-Au_UserGuide.pdf))
and the [Sound On Sound review](https://www.soundonsound.com/reviews/eventide-omnipressor)
of the reissue:

- It is open loop. A log detector feeds a VCA through an inverting amplifier
  whose gain is the FUNCTION knob, so the curve is a straight line in dB
  through the threshold, on both sides of it.
- FUNCTION sweeps that gain continuously, "parabolically, to give spread near
  center": expansion up to 10:1 (a gate) at full left, 1:1 at 12 o'clock, ∞:1
  at about half past two, and on past it into reversal, where louder comes out
  quieter; fully clockwise attenuates everything above the threshold.
- ATTEN LIMIT and GAIN LIMIT clamp how far the amplifier may swing, 0–30 dB
  each way, after the detector.
- The detector is a peak detector: an op-amp charges a capacitor through the
  ATTACK resistor while the level is above it, and the release circuit
  discharges it at a set *rate*. The manual defines both times as the time to
  move the gain 10 dB after a 10 dB step at infinite compression: ATTACK
  100 µs–100 ms, RELEASE 1 ms–1 s. At fast settings it follows the waveform,
  and the review notes what that does to low frequencies.
- BASS CUT is a 200 Hz high-pass in the detector only.

OmniPress had the control concept — the threshold pivot, FUNCTION from
expansion through reversal, the two limits — around a generic modern core.
This pass put the 2830's detector and FUNCTION range in:

| | 2830 | OmniPress before | OmniPress now |
|---|---|---|---|
| Detector | log domain; RC charge, constant-rate discharge | linear peak follower with a 10 ms hold and an exponential release, then an exponential gain smoother | log domain: charges through ATTACK as an RC, falls at a constant 10 dB per RELEASE |
| Release | a constant rate in dB | exponential | a constant rate in dB: a 10 dB step recovers in exactly RELEASE |
| Limits | on the amplifier, after the detector | before the smoother | after the detector |
| FUNCTION | 10:1 expansion → 1:1 → ∞ → reversal | 1:4 expansion → 1:1 → ∞ → k = 2 ("Rev 1.0") | 1:9.4 expansion → 1:1 → ∞ → k = 4 ("Rev 0.3") |
| Fast times | the detector rides the waveform | smoothed away | the detector rides the waveform |
| VCA, transformers | a VCA trimmed for low distortion; 600 Ω transformers | not modelled | VCA not modelled; an input transformer in Standard's DRIVE (below) |

The detector is `omni_detect()` and the curve `omni_gain_db()` in `filters.h`,
the knob law `k_slope` in `masterfx.h`, the constants under "The Omnipressor's
detector" in `constants.h`. Multiband runs the same detector per band, the
three bands in the lanes of one register.

What you will hear on a drum bus:

- **The release is a ramp.** After a hit the gain comes back at a constant
  10 dB per RELEASE, so recovery is even instead of fast-then-slow: a 10 dB
  step at RELEASE 200 recovers in 200 ms and is done, where the old smoother
  was still 0.7 dB short after 2.5 s. Bench H1 shows it as equal steps
  (Standard, RELEASE 200: −10.2, −6.4, −2.7, +1.0, +4.7 dB per 100 ms).
- **More comes up between hits.** Below THRESH the curve lifts (GAIN LMT allows
  +6 dB by default), and the straight-line release reaches the quiet parts
  sooner. At the factory settings the bench drum loop's mean gain is −0.4 dB
  where it was −1.5, and its peaks stay put.
- **A hit after silence comes through at GAIN LMT** until ATTACK catches it:
  in silence the detector rests at its floor, as the 2830's does. At fast
  ATTACK that is a click's worth; at 15 ms it is the front of the hit, louder.
  Starting the drumlogue's sequencer after a stop does this.
- **Fast times grit.** At ATTACK 1 ms / RELEASE 20 ms the detector rides a
  kick's fundamental and the gain modulates it: limiting a 60 Hz tone there
  gives 6% THD (H3 −25 dB), where the old smoother gave 0.3%. Slower times
  take it away.
- **SLOPE's outer thirds go further.** Full left is a gate (1:9.4); full right
  puts loud hits under the quiet parts (k = 4: 10 dB louder in comes out
  30 dB quieter). The middle third, 1:1 to ∞, is unchanged knob for knob, so
  programs saved there keep their ratio. The outer thirds follow a square law,
  the manual's spread near centre.
- **THRESH, SLOPE and the limits glide** with a 20 ms time constant. They used
  to step and let the gain smoother hide it; with the smoother gone they would
  click.

Not modelled: the 2830's VCA and its residual distortion, its noise, the
output transformer, and the tolerances of its analogue log detector. BASS CUT
is the SC HPF here (20–500 Hz, 12 dB/oct), not the 2830's fixed 200 Hz.

To hear any setting without the hardware: `bench/make_drum_loop.py loop.wav`
writes a fixed 120 bpm drum bus (a synthesised kit with the pelle_legno hand
percussion over it), and `bench/render_wav.cpp` runs any WAV through the real
`MasterFX::Process()` in 64-frame renders, taking raw panel values
(`render_wav loop.wav out.wav thresh=-300 slope=66 attack=10 release=50`).

---

## DRIVE: character, not level

Every shaper behind DRIVE is bounded, so once it saturates its output level is
its own ceiling, whatever went in: DRIVE was a volume knob. On a −20 dBFS bus the
Overlord tube that Standard's DRIVE reaches added **+18.7 dB** by DRIVE 100 (and
+5 dB on a −6 dBFS one), so turning it up mostly bought loudness, and the ear
discounts loudness. No fixed makeup law can fix that, because how far a shaper
saturates depends on the programme — this unit's history is 1/g (driving harder
made it quieter), then 1/√g (still quieter), then none (louder).

So the drive stage measures its own input and output and hands back the ratio
(`level_match_process()` in `filters.h`, constants `DRIVE_LEVEL_*`). Two
estimates of that ratio run side by side, and the smaller one wins:

* **The level** is the ratio of the two sides' *average* power over ~500 ms
  (symmetric one-poles, identical on both sides). Average power is what
  loudness follows, and with both sides averaged alike the ratio is the stage's
  gain, not anything about the programme's rhythm, so the beat does not pump.
* **A ceiling** is the ratio of *peak* power, from followers with an instant
  attack and a 200 ms release. It notices DRIVE going up within the same
  4-sample block, which the 500 ms average could not, so turning the knob never
  pushes peaks above where they were. On its own it would match peaks, and a
  saturating stage lowers the peak-to-average ratio, so drums came out 4–5 dB
  louder on average; as a ceiling that bias only lifts it out of the way.
* The gain is clamped to −70…+12 dB. The floor has to reach below the stage's
  own small-signal gain (up to ~60 dB at DRIVE 100) or quiet material still
  linear in the shaper — a reverb tail — comes back louder than it went in: at
  −40 dB a −60 dBFS tone came out 13.6 dB hot.

The tube is matched on its wet path, before the parallel fade-in at the bottom of
the knob and before the tone stack, so BASS/TREBLE/PRESENCE still change the
level they are meant to. Its DC blocker now starts where it settles with no
signal: the triode idles at a −0.18 bias, and from a zeroed state the blocker
turned that into a 5 ms DC transient every time the tube first engaged, which
the level matching then took for programme and turned quiet material down for a
second or two.

Measured:

| | before | now |
|---|---|---|
| Standard, −20 dBFS sine, DRIVE 0 → 100 | +18.7 dB | within 0.03 dB (THD 0 → 42%) |
| Standard, −6 dBFS sine, DRIVE 0 → 100 | +5.0 dB | within 0.03 dB (THD 0 → 48%) |
| Synthetic drum bus, DRIVE 0 → 100 | +5.5 dB | +0.4 dB (and peaks 1.00 → 0.37) |
| Reported chain on the ARM build (Rings → NeonLabirinto → OmniPress), DRIVE 0 → 67 | +11.4 dB | −17.3 → −17.0 dBFS, peaks 1.00 → 0.32 |

Two things you will hear. At equal loudness, heavy drive trades punch for
density: on a drum bus the kick's attack sits up to ~8 dB lower relative to the
rest of the beat at DRIVE 100, which is what saturation does and what the old
level jump was hiding. And an *instant* jump in DRIVE — a program recall, not
turning the encoder — lets the body of the first beat through up to ~6 dB
fuller for a few hundred ms while the 500 ms average catches up (the kick's
peak does not move: that is the ceiling's job); from the second beat it has
settled. Turning the knob moves in steps the average follows, at most ~2 dB
fuller while it moves.

Multiband's three shapers are matched the same way, one band at a time (the
three matchers run side by side in NEON lanes), so DRIVE never moves the
balance between the bands either — see
[Multiband DRIVE](#multiband-drive-a-shaper-per-band).

### Standard's input transformer

Standard's DRIVE now goes through a transformer before the tube. The tube
saturates whatever it is given alike. A transformer's core saturates on flux,
the integral of the voltage, so it reaches its knee on low notes long before
high ones: a kick's sub thickens into odd harmonics and compresses while the
snare and hats go through clean. That is the character the tube alone could
not give, and the iron in front of the glass is what most transformer-coupled
valve gear sounds like. DRIVE moves the knee up geometrically, from where a
full-scale 50 Hz sine just reaches it to 320 Hz.

On a kick whose 48 Hz sub reaches the drive at −11 dBFS (the bench drum loop
under the factory compression), and on two higher tones for comparison:

| DRIVE | kick sub: H3 | kick sub: level | 200 Hz at −10 dBFS: H3 | 1 kHz at −6 dBFS: H3 |
|---|---|---|---|---|
| 25 | −31 dB | −0.2 dB | −66 dB | −100 dB |
| 50 | −21 dB | −0.7 dB | −54 dB | −88 dB |
| 75 | −13 dB | −2.6 dB | −42 dB | −76 dB |
| 100 | −9 dB | −5.6 dB | −30 dB | −64 dB |

The core sits outside the tube's level matching on purpose. Matched, the sag
on each kick would come back as broadband gain, pumping the hats up on every
hit. So the low end does get quieter toward the top of the knob — the core's
own compression, which BASS can give back. On the bench drum loop the
transformer's difference from the tube alone sits 18 dB under the output at
DRIVE 30 and 9 dB under at 60; at 100 everything from 20 Hz to 2 kHz comes out
1.3–1.6 dB lower (the kick drives the tube less hard, so the tube makes less
of its mid-range out of it) and the hats are unchanged. Bench N4: a kick's sub
at DRIVE 100 is now 2.9 dB under DRIVE 0 (it was 0.5).

It fades in with the tube across the bottom tenth of DRIVE, and it is
Standard's alone: the Distressor's fall-through to the same tube adds a slam
bias in front of it, DC that the core's low cut would strip. Both channels run
in one D register, one explicit step per sample, held stable by clamping the
flux at three knees (`overlord_transformer()` in `operation_overlord.h`,
`XFMR_*` in `constants.h`; the cost is under [CPU, third pass](#cpu-third-pass-latency-the-transformer-and-the-last-leftovers)).

Bench: `./test_levels panel` M6 (pass/fail, Standard and each Multiband band:
within 1 dB of DRIVE 0 from −60 to −6 dBFS while THD climbs), G3, G4.

---

## Multiband DRIVE: a shaper per band

Multiband's DRIVE used to run Standard's Overlord tube three times, once per
band, with only the triode's shape constants changed. Switching COMP MODE moved
the distortion into the bands but did not change what it sounded like. The
bands are already split, so DRIVE now gives each one the stage that suits what
lives in it. Two of the three come from the shelved Distressor:

| Band | Shaper | What it does | Taken from |
|------|--------|--------------|------------|
| **Low** | Sine wavefold | Folds kicks and bass into odd harmonics two to four octaves up: growl a small speaker can play. The sub stays | `sine_folder()`, `wavefolder.h` |
| **Mid** | Overlord tube | Standard's tube and drive law: the same THD within 0.4 points | `operation_overlord.h` |
| **High** | Even-harmonic exciter | Adds the 2nd harmonic (and a little 4th) of hats and cymbals on top of the untouched band | the even half of Dist2, `distressor_mode.h` |

The low band is also the one place a folder cannot alias: the harmonics it
makes of anything under the low split are nowhere near Nyquist.

Tones at −20 dBFS, no gain reduction (`./test_levels mbdrive`, N1):

| DRIVE | Low 60 Hz: THD, H3 | Mid 1 kHz: THD | High 5 kHz: THD, H2 | Standard 1 kHz: THD |
|-------|--------------------|----------------|---------------------|---------------------|
| 23 | 12.7%, −18.1 dB | 6.2% | 5.1%, −26.0 dB | 5.8% |
| 50 | 23.0%, −13.0 dB | 27.9% | 11.2%, −19.2 dB | 27.8% |
| 67 | 32.8%, −9.9 dB | 34.9% | 15.1%, −16.6 dB | 35.3% |
| 100 | 68.6%, −3.6 dB | 41.6% | 22.9%, −13.0 dB | 41.6% |

The fold makes no even harmonics (H2 under −70 dB). The exciter makes no odd
ones: H3 is under −46 dB at −20 dBFS, and the −38 dB it reaches at −6 dBFS is
the mid band's tube working on the tone's spill across the crossover. The tube
makes both.

**Each shaper is normalised to its band's own envelope.** The fold and the
exciter run on their band divided by a peak follower of it. The attack is
instant, so the ratio never exceeds 1; the release is 50 ms on the lows (it has
to span a few cycles of the lowest note) and 10 ms on the highs. DRIVE alone
then sets the depth, whatever the level: at DRIVE 100 a 60 Hz tone reads 68.6%
THD from −24 to −3 dBFS (N2). Below −30 dBFS the follower stops counting and
the depth falls with the level, so tails and noise come out cleaner (3.3% THD
at −40 dBFS).

That is what makes a folder usable on a master bus. A folded sine's
fundamental passes through nulls as the depth grows, so a fold driven by
absolute level changes depth through every kick's decay and drops the sub
partway through every tail. The first design, modelled before it was built, put
the tube's preamp in front of the fold: at −4 dBFS and DRIVE 50 a 100 Hz tone's
fundamental all but vanished (2,760% THD).

**The fold stops short of folding the sub away.** The fold's input peaks at
0.8 at DRIVE 0, where nothing folds and it is a sine-shaped saturator, rising
to 1.75 at DRIVE 100, where the peaks fold back toward zero. At 2 a peak folds
all the way to zero, and a sine's fundamental reaches its null at 2.44. At 1.75
the 3rd harmonic is 3.6 dB under the fundamental, and a kick through the bus
keeps its sub (N4: energy under 100 Hz −0.4 dB at DRIVE 67, −2.0 dB at 100). A
ceiling of 1.9 cost the sub 4 dB and left the band 1.3 dB under its input level:
the folded wave's higher peaks hold the level matcher's peak ceiling down.

The fold is symmetric, so it leaves no DC, and the low band has no DC blocker
any more. The old low tube needed one at 30 Hz, which put 50 Hz 1.0–1.2 dB
under 200 Hz even where the tube was still linear (now within 0.05 dB), and it
still left −0.0016 of DC on a −6 dBFS 60 Hz tone at DRIVE 67 (now none).

**The exciter uses only the even half of Dist2.** Whole Dist2, driven hard
enough to be an exciter, takes a 5 kHz tone's fundamental down 10 dB and makes
as much 3rd harmonic as 2nd: fizz, on hats. Its even half,
(dist2(z) + dist2(−z)) / 2 = 0.75 z² / ((1 + |z|/2)(1 + 2|z|)), is everything
the asymmetry contributes, the 2nd harmonic with the 4th 14 dB under it, and
none of the compression. DRIVE sets how much of it is added, up to three times
the curve. The band itself passes through untouched, so the crossover still
sums flat under it.

**What the exciter adds is high-passed.** An even curve rectifies. On a hat it
leaves the hat's envelope behind (a thump under every hit) along with the
difference tones between its partials. So what the exciter adds goes through a
12 dB/oct high-pass an octave under the high split, following Xover Hi.
Noise-burst hats, high band soloed (N3), energy under 300 Hz relative to the
output:

| DRIVE | with the high-pass | without |
|-------|--------------------|---------|
| 23 | −65.6 dB | −22.1 dB |
| 67 | −57.5 dB | −13.2 dB |
| 100 | −54.8 dB | −10.1 dB |

**Level.** Every band stays level-matched: from −60 to −6 dBFS, the fold within
0.55 dB of DRIVE 0, the tube within 0.2 dB and the exciter within 0.7 dB (M6,
now one row per band).

**Cost.** Each band's shaper runs on that band's own [L R] pair in 64-bit NEON
vectors. Before, the bands ran in two 128-bit vectors, and the high band's
vector was half empty. Measured on the ARM build under QEMU with the same
harness before and after (GCC 13, `-O3`): Multiband at DRIVE 23 went from 33.9k
to 35.7k instructions per 64-frame render (+5%), and DRIVE 0 is unchanged.

`./test_levels panel` M9 is pass/fail. It checks that the fold makes odd
harmonics at a depth that does not follow the level, never nulls the
fundamental and leaves a kick its sub; that the mid band is Standard's tube;
that the exciter adds even harmonics and no thump; that no band leaves DC; and
that the two-lane curves match the Distressor's own within 1e-5. The panel and
recover sections also pass on an ARM build of the bench run under `qemu-arm`,
with the hardware's reciprocal estimates in place of the shim's exact ones. No
parameter changed, so stored programs load as before and just sound different
with DRIVE up in Multiband.

---

## Shelved: the Distressor engine

The Distressor (EL8-style ratios, Opto and NUKE, nine DstrDist distortion types,
the slam region) was taken off the panel because its distortion was not pleasant
in any setting. Its code stays — `distressor_mode.h`, `drive_slam.h`,
`wavefolder.h` and its branches in `masterfx.h` — fixed, documented and measured
by the bench, so it can be reused or brought back:

* **Two of its curves work in Multiband now.** `sine_folder()`'s fold drives the
  low band and the even half of Dist2 the high band (see
  [Multiband DRIVE](#multiband-drive-a-shaper-per-band)). Their two-lane
  versions sit next to the originals, and bench M9 checks the two still agree.
* **Reaching it.** The drumlogue only ever calls `setParameter()`, and no panel
  value selects it (bench section M4 checks that). `MasterFX::setEngineMode(
  COMP_MODE_DISTRESSOR)` and `MasterFX::setDistressorDistortion(0..8)` do, and
  that is how `test_levels` keeps measuring it.
* **Putting it back on the panel** needs a slot for DstrDist (ID 15 is SoloMute
  now) and COMP MODE's maximum raised to 2 with the panel-to-engine mapping in
  `setParameter(k_compressor_mode)` extended. Programs saved before the change
  stored 1 = Distressor; they now load as Multiband.
* **Fixed before shelving.** Its gain smoother now carries ATTACK, RELEASE, the
  Opto release and the program-dependent release exactly (they never worked
  before), and every DstrDist shaper has a DC blocker and level matching behind
  it — see [Drive stage output](#drive-stage-output-dc-blocker-and-level-matching).

| Feature | Implementation |
|---------|---------------|
| **8 Ratios** | 1:1 (warm), 2:1, 3:1, 4:1, 6:1, 10:1 (opto), 20:1, NUKE |
| **Distortion Modes** | Dist2 (2nd harmonic), Dist3 (3rd harmonic), Both, plus 5 wavefolder shapes |
| **Opto Mode** | Release 5.7× the RELEASE setting |
| **Program-dependent release** | Blends toward 3× longer as gain reduction deepens toward −20 dB |
| **NUKE Mode** | Brick-wall limiting |
| **Soft knee** | Ratio-dependent: wide at 2:1, tightening to a brick wall at NUKE |

The next three sections describe its drive stage.

---

## Distressor Drive/Wavefolder (5 Modes, shelved)

The drive stage offers 5 distinct character modes, controllable via the DRIVE parameter (0-100%):

| Mode | Name | Description | Character |
|------|------|-------------|-----------|
| **0** | Soft Clip | Tanh approximation | Tube-like saturation |
| **1** | Hard Clip | Brick-wall limiter | Digital distortion |
| **2** | Triangle Folder | Wavefolding | Synth-like aggression |
| **3** | Sine Folder | Sinusoidal folding | Smooth, complex harmonics |
| **4** | Sub-Octave | Zero-crossing square wave | Gritty, synth bass |

The drive amount controls both the input gain to the waveshaper and the dry/wet blend for parallel processing.

---

## The Slam Region (Distressor, DRIVE above 60, shelved)

Every shaper in the unit is bounded — soft clip, both harmonic saturators and
the tube all converge on ±1, and the folders on their fold pattern — while the
drive law feeding them was linear in the knob (`g = 1 + 19d` for the wavefolder,
`1 + 39d` for the harmonic saturators). The whole top half of DRIVE was
therefore worth about 4 dB of extra push, which on a −20 dBFS bus left the
shapers barely into their knee: DRIVE 60 → 100 moved Soft from 12.8% to 16.9%
THD. What little did change arrived mostly as level — +17 dB of fundamental
across the knob — and the ear discounts level, so the knob read as a volume
control with a bit of thickening.

From **DRIVE 60 up, in Distressor mode only**, three things change:

| | What it does | Why a bounded shaper needs it |
|---|---|---|
| **Geometric pre-gain** | Up to ×24 on top of the old law (×960 total for the harmonic saturators) | Linear gain gives a vanishing number of dB per click near the top. Geometric gain makes every click worth the same push, which is what carries each saturating type from its knee into the square-wave regime |
| **Program-dependent bias** | A DC offset ahead of the shaper, tracking the drive stage's envelope (15 ms attack, 250 ms release) | Once a stage is fully saturated more gain genuinely cannot change the waveform — a square is a square. Moving the level it clips *around* still can: it shifts the duty cycle, which brings in the even harmonics and the hollow, nasal quality of a hard-biased fuzz. A fixed offset would be nothing next to a few hundred times gain, so it has to follow the envelope — which also makes it breathe with the program, the way grid blocking does in the tube stage next door |
| **Output trim** | None any more | It was there so the region bought character rather than level. Every drive stage is level-matched now (see [DRIVE: character, not level](#drive-character-not-level)), which a fixed trim in front of it could not change, so no voicing asks for one |

Below 60 all three are inert, and Standard and Multiband — which never arm the
slam — are untouched.

### Drive stage output: DC blocker and level matching

Every DstrDist shaper (everything but Off) now runs through
`distressor_drive_output()` at **every** DRIVE setting, not only in the slam
region:

* **DC blocker** (≈11 Hz, the slam's corner). Dist2 and Both are asymmetric by
  design and leave an offset at any drive. Below the knee nothing used to remove
  it: on the reported chain Dist2 parked up to +0.22 of DC on the master bus
  (+20–25% of peak between DRIVE 10 and 60).
* **Level matching**, the same `level_match_t` the tube uses (see
  [DRIVE: character, not level](#drive-character-not-level)). Unmatched, the old
  law turned a −20 dBFS bus into a −4 dBFS one by DRIVE 60, and at SLAM 67 the
  whole bus into a full-scale square pinned on the output limiter.

DRIVE now changes the character and not the level: THD climbs exactly as it did
(Dist2 24% → 52% from 60 to 100) while the six saturating types come out
within 0.3 dB of where they went in (the folders and SubOct within 1.6 dB:
their output is spikier than their input, so the peak ceiling holds them a
little under).

The nine DstrDist settings reach three structurally different stages, so each
takes its own share (`drive_slam_voicing` in `constants.h`):

| Family | DstrDist | Pre-gain | Bias | Trim |
|--------|----------|----------|------|------|
| **SAT** | Dist2, Dist3, Both, Soft, Hard, SubOct | ×24 | full | none (level matched) |
| **FOLD** | Trg, Sine | ×1 | 15% | none (level matched) |
| **TUBE** | Off (Overlord fall-through) | ×6 | 50% | none (level matched) |

The folders need no extra gain: their transfer curve is periodic, so gain adds
folds linearly and they are already past 100% THD at the top of the knob — only
a little bias, to break the fold pattern's symmetry. The tube is two cascaded
stages that compound and carries its own bias tracker, so it needs less of
everything than a bare saturator.

Measured on a 1 kHz sine at −20 dBFS, Distressor at 1:1 so the compressor is out
of the picture (`./test_levels slam`):

| DstrDist | THD at 60 | THD at 100 | out at 60 | out at 100 | before level matching (60 / 100) |
|----------|-----------|------------|-----------|------------|------------|
| Off (tube) | 32.7% | 49.6% | −23.0 dBFS | −22.7 dBFS | −5.2 / −6.1 dBFS |
| Dist2 | 24.0% | 52.1% | −23.0 dBFS | −23.0 dBFS | −3.9 / −2.6 dBFS |
| Dist3 | 18.7% | 58.1% | −23.0 dBFS | −23.0 dBFS | −4.6 / −4.4 dBFS |
| Both | 17.9% | 56.7% | −23.0 dBFS | −23.0 dBFS | −4.0 / −3.4 dBFS |
| Soft | 12.8% | 54.8% | −23.0 dBFS | −23.0 dBFS | −7.2 / −4.7 dBFS |
| Hard | 8.7% | 63.6% | −23.0 dBFS | −23.0 dBFS | −2.0 / −4.1 dBFS |
| SubOct | 12.8% | 54.8% | −23.9 dBFS | −24.4 dBFS | −7.1 / −4.5 dBFS |

(A −20 dBFS-peak sine is −23 dBFS RMS, so every stage now comes out where the
signal went in; the tube reads −22.7 at DRIVE 100 because the slam's bias rides
in on its input and the matcher counts that DC as input power, and SubOct sits
lower because its output is spikier than its input and the peak ceiling holds
it under.) A
symmetric square wave is 48% THD, so the saturating families cross into and
past it.

---

## Parameter Reference

OmniPress uses all **24 parameters** the SDK allows (`UNIT_MAX_PARAM_COUNT`),
across 6 pages of 4. IDs below match `header.c`.

### Page 1: Core Dynamics

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 0 | THRESH | -60.0 to 0.0 dB | Threshold (x0.1 dB) — Standard, and every Multiband band's pivot |
| 1 | SLOPE | 1 to 100 | Omnipressor FUNCTION knob: 1:9.4 expansion (a gate) → 1:1 → limiting → reverse — Standard, and every Multiband band |
| 2 | ATTACK | 0.1 to 100.0 ms | The detector's attack: a 10 dB step moves the gain 9 dB in about this time — Standard and every Multiband band |
| 3 | RELEASE | 10 to 2000 ms | The detector's release: it falls 10 dB per RELEASE time — Standard and every Multiband band |

### Page 2: Character & Output

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 4 | MAKEUP | 0.0 to 24.0 dB | Output makeup gain (x0.1 dB) |
| 5 | DRIVE | 0 to 100% | Level-matched, so the knob changes the character and not the level. Standard: the Overlord tube, broadband. Multiband: a fold on the lows, the tube on the mids, an exciter on the highs |
| 6 | MIX | -100 to +100 | Dry/wet balance (-100=dry, 0=balanced, +100=wet) |
| 7 | SC HPF | 20 to 500 Hz | Sidechain high-pass filter cutoff |

### Page 3: Mode, Limits & Detector

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 8 | COMP MODE | 0–1 | 0=Standard, 1=Multiband (a program stored as 2 also loads Multiband) |
| 9 | ATT LMT | -30.0 to 0.0 dB | Omnipressor attenuation limit: how far the VCA may duck — both modes, every band |
| 10 | GAIN LMT | 0.0 to 30.0 dB | Omnipressor gain limit: how far it may boost below threshold — both modes, every band (0 = Multiband downward-only) |
| 11 | DETECT | 0–7 | Standard: 0=Peak, 1=RMS, 2=Blend · **+4 keys from the external sidechain input** (Multiband reads only the +4) |

### Page 4: Overlord EQ & Solo/Mute

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 12 | BASS | 0–100% | Overlord EQ low shelf (50 = flat) |
| 13 | TREBLE | 0–100% | Overlord EQ high shelf (50 = flat) |
| 14 | PRESENCE | 0–100% | Overlord EQ presence shelf (50 = flat) |
| 15 | SoloMute | 0–6 | Multiband: Off, Lo-Solo, Mi-Solo, Hi-Solo, Lo-Mute, Mi-Mute, Hi-Mute (was DstrDist) |

### Page 5: Multiband Thresholds

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 16 | Lo Thresh | -30.0 to +30.0 dB | Low band pivot, relative to THRESH |
| 17 | Mid Thresh | -30.0 to +30.0 dB | Mid band pivot, relative to THRESH |
| 18 | Hi Thresh | -30.0 to +30.0 dB | High band pivot, relative to THRESH |
| 19 | Xover Lo | 0–100 | Low/mid split, 62.5 Hz – 1 kHz, logarithmic. 50 = 250 Hz |

### Page 6: Multiband Ratios

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 20 | Lo Ratio | 1.0 to 20.0 | Low band ratio, in series with SLOPE (1.0 = SLOPE alone) |
| 21 | Mid Ratio | 1.0 to 20.0 | Mid band ratio, in series with SLOPE |
| 22 | Hi Ratio | 1.0 to 20.0 | High band ratio, in series with SLOPE |
| 23 | Xover Hi | 0–100 | Mid/high split, 1 kHz – 16 kHz, logarithmic. 33 = 2.5 kHz |

Offsets default to +0.0 dB and ratios to 1.0:1, so a default Multiband is
Standard's curve in each band.

---

## Signal Flow Diagram

```
┌─────────────────────────────────────────────────────────────────┐
│                         INPUT (4-channel)                         │
│              [Main L, Main R, Sidechain L, Sidechain R]           │
└─────────────────────────┬───────────────────────────────────────┘
                          ▼
┌─────────────────────────────────────────────────────────────────┐
│                         INPUT GUARD                               │
│        NaN / Inf -> silence, everything clamped to +-16           │
└─────────────────────────┬───────────────────────────────────────┘
                          ▼
┌─────────────────────────────────────────────────────────────────┐
│                      SIDECHAIN SELECT                             │
│              External (SC L/R) or Internal (Main L/R)             │
└─────────────────────────┬───────────────────────────────────────┘
                          ▼
┌─────────────────────────────────────────────────────────────────┐
│                      SIDECHAIN HPF (20-500 Hz)                    │
│                    12dB/oct Bessel filter                         │
└─────────────────────────┬───────────────────────────────────────┘
                          ▼
┌─────────────────────────────────────────────────────────────────┐
│                        MODE SELECTOR                              │
│  ┌──────────────────────────┐   ┌──────────────────────────┐     │
│  │  STANDARD                │   │  MULTIBAND               │     │
│  │  • Peak/RMS/Blend level  │   │  • LR4 split, Xover Lo/Hi│     │
│  │  • 2830 log detector:    │   │    (+ low-band all-pass) │     │
│  │    ATTACK charges it,    │   │  • the 2830 detector per │     │
│  │    RELEASE falls in dB   │   │    band                  │     │
│  │  • Omnipressor curve     │   │  • the same curve per    │     │
│  │    (THRESH, SLOPE, LMTs) │   │    band, + offset, Ratio │     │
│  │                          │   │  • DRIVE per band: fold, │     │
│  │                          │   │    tube, exciter; matched│     │
│  │                          │   │  • SoloMute              │     │
│  └────────────┬─────────────┘   └────────────┬─────────────┘     │
└───────────────┼──────────────────────────────┼───────────────────┘
                ▼                              ▼
┌──────────────────────────────┐               │
│  INPUT TRANSFORMER, then the │               │
│  OVERLORD TUBE (DRIVE > 0)   │               │
└───────────────┬──────────────┘               │
                └──────────────┬───────────────┘
                               ▼
┌─────────────────────────────────────────────────────────────────┐
│                   OVERLORD EQ (BASS/TREBLE/PRESENCE)              │
└─────────────────────────┬───────────────────────────────────────┘
                          ▼
┌─────────────────────────────────────────────────────────────────┐
│               DRY/WET MIX, MAKEUP GAIN, OUTPUT LIMITER            │
└─────────────────────────┬───────────────────────────────────────┘
                          ▼
┌─────────────────────────────────────────────────────────────────┐
│     WATCHDOG: non-finite wet path or detector state ->            │
│     clear the audio-rate state, keep the settings                 │
└─────────────────────────┬───────────────────────────────────────┘
                          ▼
                   OUTPUT (Stereo)
```

---

## NEON Optimization Strategy

All processing is vectorized to process **4 samples simultaneously**:

```c
// Load 4 stereo frames with sidechain
float32x4x4_t interleaved = vld4q_f32(in_p);
float32x4_t main_l = interleaved.val[0];  // L0, L1, L2, L3
float32x4_t main_r = interleaved.val[1];  // R0, R1, R2, R3
float32x4_t sc_l   = interleaved.val[2];  // SC L0, SC L1, SC L2, SC L3
float32x4_t sc_r   = interleaved.val[3];  // SC R0, SC R1, SC R2, SC R3

// Standard: all 4 samples in parallel, the detector's recursion lane by lane
float32x4_t level  = envelope_level(&envelope_, sidechain);           // Peak / RMS / Blend
float32x4_t det_db = omni_detect(&omni_det_, omni_level_db(level));   // the 2830's detector
float32x4_t gain   = db_to_gain(omni_gain_db(det_db, curve_));        // FUNCTION, THRESH, limits
```

### CPU

The drumlogue runs the synth, both send effects, this unit and its own engine
on one audio thread. With Rings at polyphony 4 beside NeonLabirinto (polyphony 2
on its *labirinto* preset) it crackled and then stopped, so every instruction
here is someone else's headroom. Measured on the ARM build under QEMU, in
instructions per 64-frame render (the budget is 1.33 ms):

| Mode | before | NEON Multiband, -Os | now (-O3) |
|------|--------|-----|-----|
| Standard, DRIVE 0 (the factory default) | 7,000 | 7,800 | 7,100 |
| Standard, DRIVE 23 | 11,200 | 14,700 | 14,200 |
| Multiband, DRIVE 0 | 33,700 | 19,300 | 17,700 |
| Multiband, DRIVE 23 | 37,700 | 32,600 | 31,300 |

(These replace an earlier table that was up to 8x too low: the script that read
QEMU's trace counted at most eight instructions per basic block.)

The per-band shapers were measured with a different harness (GCC 13, no LTO),
which reads higher across the board, so as a before/after pair: Multiband at
DRIVE 23 went from 33.9k to 35.7k (+5%); Multiband at DRIVE 0 and Standard
moved by under 1.5%.

Multiband used to run its sixteen crossover biquads per sample one at a time in
scalar code. They now run four at a time (L/R × low-pass/high-pass in one
vector), and the detectors, gain smoothers, DC blockers and level matchers run
the three bands side by side. That pays for the per-band tubes, their level
matching and the low band's all-pass and still halves the mode without DRIVE,
and takes 14% off it with DRIVE 23. Standard costs more than it did: 11% for
the input guard and the watchdog, and with DRIVE up, the tube's level matching
(+31% at DRIVE 23) -- the price of DRIVE not moving the level.

And the unit is now built at `-O3`. `config.mk` always asked for it, but in
`UCFLAGS`, which the SDK Makefile never reads — it reads `OPTIM`, and defaults
to `-Os` — so every build so far shipped size-optimised. `OPTIM = -O3` takes
another 3–9% off (`-O2` is within a few percent of it), and the output matches
the `-Os` build to −64 dB or better in every mode.

For scale, at the same measure: Rings at SympStrQ is about 48,000 at
polyphony 4 as it ships (`-Os`) and 21,000 at `-O3`; NeonLabirinto went from
29,000–31,000 to 6,800–8,500.

### CPU, second pass: float_math.h and NEON on the A7

The bench now carries its own CPU harness. `bench/cpu_bench.cpp` plays a fixed
0.5 s drum bus (kick, snare, hats, a pad, a kick on SC L/R) through the real
`MasterFX::Process()` in 64-frame renders; `bench/arm_cpu.sh` cross-builds it
with the SDK's flags for this unit (`-O3`, LTO, `-ffast-math`, NEON-VFPv4),
counts every instruction the renders execute under `qemu-arm`, and subtracts a
run without the renders. It prints two figures per render: ARM instructions,
and **~A7**, the same count weighted for the Cortex-A7, whose NEON unit is 64
bits wide — a Q-register operation issues in two cycles, VDIV/VSQRT in 14.
There is no pipeline model in it (no latencies, no dual issue, no cache), so
compare builds with each other, not with the clock. `--profile` attributes the
cost to source functions through the DWARF line table, and `--keep DIR` keeps
each scenario's output for `bench/null_test.py`, which nulls two builds
against each other.

| Scenario | instr before | instr now | ~A7 before | ~A7 now | |
|----------|------:|------:|------:|------:|------:|
| Standard, DRIVE 0 (factory default) | 7,346 | 5,250 | 8,725 | 6,565 | −25% |
| Standard, DRIVE 23 | 14,178 | 9,814 | 17,029 | 12,409 | −27% |
| Standard, DRIVE 67 + BASS/TREBLE/PRESENCE | 21,556 | 11,782 | 24,408 | 14,458 | −41% |
| Standard, DRIVE 0 + BASS/TREBLE/PRESENCE | 15,828 | 7,219 | 17,208 | 8,615 | −50% |
| Standard, RMS detection | 7,470 | 5,843 | 9,681 | 7,398 | −24% |
| Standard, Blend from the SC input | 7,833 | 6,114 | 10,044 | 7,845 | −22% |
| Multiband, DRIVE 0 | 18,392 | 12,693 | 23,531 | 17,609 | −25% |
| Multiband, DRIVE 23 | 34,504 | 25,948 | 41,484 | 32,208 | −22% |
| Multiband, DRIVE 67 + EQ, band knobs off centre | 42,986 | 27,918 | 49,966 | 34,258 | −31% |
| Multiband, keyed from the SC input | 23,208 | 15,861 | 28,347 | 21,049 | −26% |

(The instruction counts come from a different harness than the table above, so
read them as before/after pairs.)

**What float_math.h could and could not do.** Its scalar approximations
(`fasterlog2`, `fasterpowf`, `fastercosfullf`, …) have no work left to do at
audio rate: everything per sample already runs in NEON. Its NEON functions
were the ones in use — `neon_log2q_f32` (exponent field plus a minimax cubic,
0.005 dB, 10 Q operations) and `neon_expq_f32` ((1 + x/1024)^1024, 11 Q
operations). An exponent-field exp2 with a cubic or quartic costs the same 10–11
operations, so swapping either function would change the sound (the exp is
0.05 dB off at 30 dB of reduction; a polynomial would be 0.001 dB) for no
saving, and they stay. (The third pass measured the exp's latency, which this
figure cannot see, and it still stays.) Where float_math.h did help:

- The RMS/Blend detector's `sqrtf` per sample became `neon_sqrtq_f32` over
  four samples (one Newton step, 2e-5 low: 0.0002 dB), and the level matcher's
  two `sqrtf(in/out)` — a VDIV and a VSQRT, 14 cycles each, per block — became
  reciprocal and reciprocal-square-root estimates with two Newton steps each,
  good to a couple of float ulps.
- Its NEON helpers were not always inlined (`bl` calls in the hot loop); they
  are now `always_inline`.
- `flush_denormal_neon()`, `_neon_q()` and `_neon_d()`: ARMv7's NEON flushes
  subnormals to zero whatever FPSCR says, so on the drumlogue a state that
  NEON computed can never hold one, and the flush — on the VFP a compare and a
  flags transfer (VMRS) per state — is skipped. The x86 bench keeps the test,
  and lets NaN through it as the hardware does, so the watchdog bench (R2)
  still sees a poisoned state. State the scalar VFP computes keeps
  `flush_denormal()`: the VFP does not flush by itself.
  On the unit this also mends R2. Under `-ffast-math` the compiler may assume
  there are no NaNs, and `fabsf(x) < floor ? 0 : x` comes out as zero for a
  NaN, so in the old build for ARM the flush wiped a poisoned envelope,
  Distressor envelope, tube level or drive level before the watchdog could
  see it. The output stayed finite, but the watchdog never tripped and the
  bench failed those four rows (the host bench, built without `-ffast-math`,
  passed). With the flush gone, the poison reaches the watchdog, and the ARM
  build of the bench passes every row.

**What the NEON rewrite did.** Most of the cost was not arithmetic but its
plumbing: scalar recursions that stored a vector to memory and ran four
dependent steps, float compares steering branches (each one a VMRS), and
register spills.

- The sidechain HPF is a block-form biquad: four outputs at once from the
  impulse response and the two states, instead of four dependent scalar steps.
- The envelope follower and Standard's gain smoother run their per-sample
  recursion in a NEON register with selects instead of branches; the RMS mean
  square and the DC blockers use a recursive-doubling one-pole prefix, four
  steps in five vector operations, with the DC poles' powers folded to
  constants.
- BASS, TREBLE and PRESENCE run as one tone stack with both channels in the
  lanes of one register: three biquads instead of six, coefficients held in
  NEON registers and used by lane (as plain floats each multiply-by-scalar went
  core register → NEON lane, which stalls the A7), and the shelves are
  redesigned only when a knob has actually moved — a revision count, one
  integer compare per block.
- Multiband's crossover keeps two coefficient vectors and one [a1 a2] pair per
  split instead of five vectors per stage: a Butterworth low-pass and
  high-pass share their poles, and each has b2 = b0 exactly. The all-pass runs
  from its [a1 a2] alone (its b0 = a2, b1 = a1, b2 = 1 exactly). The arithmetic
  is the old one operation for operation.
- Multiband's phases — split, per-band gain, drive, sum — hand the block on
  through small buffers in memory. As register arrays, all four samples' bands
  stayed live from one phase into the next, past the 16 Q registers, and about
  a third of every block was the compiler spilling and reloading them.
- Settings that steer every block (the external key, whether DRIVE reaches the
  tube, Multiband's DRIVE and crossover changes) are read once per render or
  checked as integers and bools rather than float compares. The SC input is
  guarded only when DETECT reads it, and the sidechain HPF runs only where its
  output is used (not for Multiband's own band detectors or the Distressor's
  stereo link); one that sat out restarts from a cleared delay line.

**What it does to the sound.** Measured on the ARM build against the build
before this pass, over the same drum bus (`bench/null_test.py`):

| Scenario | null | level |
|----------|-----:|------:|
| Multiband, DRIVE 0 and DRIVE 23 | bit-identical | 0 |
| Multiband, DRIVE 67 + EQ | −88 dB | 0.000 dB |
| Standard (every scenario), keyed Multiband | −69 to −75 dB | −0.001 to −0.002 dB |

For scale, the build before this pass nulls against *its own* host build at
−57 to −76 dB in Standard (−96 dB in plain Multiband): those residues are the
rounding of `-ffast-math`, which fuses some multiply-adds on the A7 and not on
x86, and this pass sits inside them. On the host build, where nothing is
fused, the rest is bit-identical to the old code except four places: the
sidechain HPF, the tone stack (whose coefficients are bit-identical on the
unit's build), the RMS square root (−104 dB) and the level matcher's ratio
(−102 dB). The HPF rounds differently from the old direct form but no worse:
−77 dB against a double-precision reference at 20 Hz, where the old one was
−76 dB.

That rounding shows in exactly one bench table, H1 (release after a 200 ms
steady sine): the 10 ms hold re-arms only when a peak sample is strictly above
the stored envelope, and once the envelope has settled on a steady tone that
comes down to the last bit of the HPF's output. So the moment the release
starts moves by up to the hold time either way: the first 100 ms window at
RELEASE 10 reads 2.7 dB before and 3.5 dB after on the host (2.8 and 3.1 on
the ARM build, where the old code already disagreed with its own host build).
Putting the old HPF back into the new code restores the table exactly. On
program material the effect is the −70 dB residue above.  Every other bench
number is unchanged to its printed precision, bar residues already 126 dB
or more down.

What was left on the table — Multiband's log2 and exp on a lane nobody reads,
the dynamics loop's constant reloads, and the latency of `neon_expq_f32` — is
taken up in the third pass below. (The detector and gain smoother described
above have since been replaced by the 2830's detector, and with the 10 ms hold
gone, H1 now shows the straight-line release instead.)

### CPU, third pass: latency, the transformer and the last leftovers

**A latency model.** The ~A7 figure counts issue slots, so a chain of dependent
instructions costs it no more than the same instructions side by side. The A7
issues in order and waits for each operand, so on the hardware the chain costs
a latency per link. `bench/a7_latency.py` is an in-order scoreboard over the
executed instruction stream: an instruction issues once its sources are ready
and the one before it has issued; NEON and VFP share one 64-bit pipe (a
Q-register operation holds it two cycles), integer instructions have their
own; results arrive after the A7's latencies (float add and multiply 4,
multiply-accumulate 8, bitwise and permutes 3, loads 3, VDIV 18, …). `arm_cpu.sh
--latency` adds its figure as a third column, **lat**. It is a model as well —
no caches, no branch prediction, estimated latencies — so compare builds with
each other; but it is the first figure here that sees a dependency chain, and
it reads 10–50% above ~A7.

| Scenario | instr before | instr now | ~A7 before | ~A7 now | lat before | lat now | lat |
|----------|------:|------:|------:|------:|------:|------:|------:|
| Standard, DRIVE 0 (factory default) | 5,250 | 4,202 | 6,565 | 5,562 | 9,512 | 8,383 | −12% |
| Standard, DRIVE 23 | 9,814 | 10,813 | 12,409 | 13,581 | 17,582 | 20,532 | +17% |
| Standard, DRIVE 67 + BASS/TREBLE/PRESENCE | 11,782 | 12,782 | 14,458 | 15,630 | 21,744 | 24,695 | +14% |
| Standard, DRIVE 0 + BASS/TREBLE/PRESENCE | 7,219 | 6,171 | 8,615 | 7,611 | 13,723 | 12,594 | −8% |
| Standard, RMS detection | 5,843 | 4,794 | 7,398 | 6,394 | 10,777 | 9,679 | −10% |
| Standard, Blend from the SC input | 6,114 | 5,051 | 7,845 | 6,827 | 11,304 | 10,143 | −10% |
| Multiband, DRIVE 0 | 12,693 | 12,605 | 17,609 | 17,198 | 23,022 | 18,820 | −18% |
| Multiband, DRIVE 23 | 25,948 | 25,892 | 32,208 | 31,829 | 45,062 | 40,830 | −9% |
| Multiband, DRIVE 67 + EQ, band knobs off centre | 27,917 | 27,862 | 34,257 | 33,879 | 49,274 | 45,041 | −9% |
| Multiband, keyed from the SC input | 15,861 | 15,709 | 21,049 | 20,574 | 28,222 | 24,148 | −14% |

("before" is the end of the second pass.) What moved:

- **The 2830's detector is cheaper** than the peak follower, hold and gain
  smoother it replaced: one recursion per sample instead of two, and no hold
  counter. That is the −10 to −12% in Standard without DRIVE, and most of
  Multiband's.
- **The transformer costs about 4,000 cycles** per render in the latency model
  (2,200 in ~A7), which turns Standard with DRIVE from cheaper into +14–17%: a
  per-sample recursion whose chain — flux, clamp, the curve, the update — is
  about 40 cycles long, 64 times a render. That is 0.3% of the render. A
  semi-implicit step was tried first and cost 6,000: its reciprocal added 24
  cycles to each link of the chain for a difference of 0.03 dB.
- **Multiband's log2 and exp run on the bands' rows**: three bands × four
  samples in three vectors, transposed in and out around the detector's
  recursion, instead of four vectors with an empty lane. −2.4% in ~A7. On the
  host it is bit-identical; on the ARM build two of four scenarios are
  bit-identical and two null at −135 dB (`-ffast-math` contracting a
  multiply-add differently).
- **The exp stays.** A shorter-chained exp2 (the exponent field for 2^n and a
  cubic, 0.0009 dB, about 50 cycles of latency against 60) measured −2% in
  Standard and +6% in Multiband, where its constants crowd the band loop's
  registers. The first version of it used immediates, which the compiler
  fetched from the literal pool one by one: thirteen loads a call. That is
  the "constant reloads" leftover, and it was worst in the new code, not the
  old.
- The transformer's flux is flushed like every other state, so silence costs
  no more than signal (G9: it read 2.2× before the flush).

**What it does to the sound.** Multiband is the 2830 detector's change and
nothing else; Standard is that plus, with DRIVE up, the transformer. Both are
meant to be heard — see [How close is it to the Omnipressor?](#how-close-is-it-to-the-omnipressor)
and [Standard's input transformer](#standards-input-transformer). The bench
passes on the host and on the ARM build. Tables that moved: H1 (the release is
a straight line now), M8 and M10 (above), N4 (the kick's sub under the
transformer), D2 and N1's Standard columns at DRIVE 70 and up, and the tone
gains in B, C, G2 and N1–N2, which read 0.1–0.5 dB differently through a
log-domain detector.

---

## Parameter String Display

| Parameter | Values Displayed |
|-----------|------------------|
| COMP MODE | "Stndrd", "Mltibnd" |
| DETECT | "Peak"/"RMS"/"Blend" (+"SC" variants) |
| SoloMute | "Off", "Lo-Solo", "Mi-Solo", "Hi-Solo", "Lo-Mute", "Mi-Mute", "Hi-Mute" |
| Xover Lo | "63Hz" … "250Hz" … "1000Hz" |
| Xover Hi | "1.0kHz" … "2.5kHz" … "16.0kHz" |
| Lo/Mid/Hi Ratio | "4.0:1" |
| Lo/Mid/Hi Thresh | "+0.0dB", "-6.0dB" (offset from THRESH) |
| SLOPE | "Exp 9.4" … "Exp 1.5" / "2.0:1" / "Limit" / "Rev 10.0" … "Rev 0.3" (Rev n is a reversal of −n:1) |
| MIX | "DRY" (-100), "BAL" (0), "WET" (+100) |
| DRIVE | "45%" |

---

## Bug Fixes Applied

| Bug | Symptom | Fix |
|-----|---------|-----|
| Multiband gain-reduction polarity inverted | Multiband mode acted as a downward expander (attenuated quiet signals, passed loud ones) | `excess = env_dB − threshold_dB` with clamp to ≥ 0; was `thresh − env` |
| ratio=0 hard-limit returned +100 dB | NUKE mode at ratio=0 blew up output | `gain_red = 100.0f` before negation; was `-100.0f` |
| Multiband 7 dB quieter than the other modes | Switching COMP MODE to Multiband dropped the level | `MASTER_SUM_SCALING` 0.45 → 1.0; the Linkwitz-Riley tree already reconstructs to unity |
| Detector fed `L+R` instead of `0.5*(L+R)` | Threshold 6 dB optimistic on mono material, and different from Multiband's per-band detector | Average the sidechain in `process_block` |
| MAKEUP built from `fasterpowf` | 0.25 dB insertion loss at MAKEUP=0, 24.0 dB delivered as 23.69 dB | `e_expff(dB * INV_DB_COEFF)` — 0.033 dB worst case (master, per-band, and the shelving-filter gain) |
| `linear_to_db` interpolated the raw mantissa | 0.52 dB of error landing straight on the Standard/Distressor threshold; Multiband duplicated the same bit-trick at 0.17 dB | Shared `neon_log2q_f32` in float_math.h, minimax cubic, 0.005 dB |
| Wavefolder applied the drive gain twice | Total gain `(1+19d)²` = +52 dB at DRIVE=100, pinning everything to the output limiter | Makeup is `Q_rsqrt(g)`, so net small-signal gain is `sqrt(g)` (+13 dB across the knob) |
| Triangle folder inverted polarity | `y = -x` throughout the linear region, so the wet path cancelled the dry one at partial MIX (-37 dB at BAL) | Return `1 - |…|` instead of `|…| - 1` |
| Triangle folder never folded negative peaks | `vcvtq_s32_f32` truncates toward zero, so the modulo went negative; mode was indistinguishable from Hard clip | Floor the quotient before the modulo |
| Sine folder used a 2-term Taylor series over ±π | Returned -2.03 instead of 0 at the fold; fundamental collapsed above DRIVE 15 | `sin_ps` from float_math.h, whose Cephes range reduction lets the fold keep folding — no clamp needed |
| Distortion types not level-matched | Sine ran +3.9 dB hot, SubOct 2 dB quiet, at DRIVE=0 | Sine scaled by 2/π, SubOct mix renormalised — every shaper now has unity small-signal gain |
| DRIVE=1 did nothing; DRIVE=2 stepped ~2 dB | Gate `drive_ > 0.01f`, plus the Overlord EQ never ran below DRIVE=2 | DRIVE=0 takes the EQ-only path; the tube blend fades in over the bottom tenth of the knob |
| DRIVE was a dead knob on the factory default | Distressor bypasses its shaper at DstrDist=None (the init value) and the broadband tube was gated off for every non-Standard mode, so DRIVE 0→100 changed nothing at all in the mode most users reach for | Distressor falls through to the Overlord tube when DstrDist is None, matching Standard row for row (bench section G8) |
| Denormals stalled the audio thread on silence | Every decaying IIR parks its delay line in the subnormal range and stays there. Multiband holds 64 crossover states alone, and measured **44× more CPU to process silence than signal** — clicks between drum hits, and an overrun on a loaded machine | `flush_denormal` / `flush_denormal_q` at each state store; the ratio is now 1.0× (bench section G9). State that NEON computes needs none on the unit — ARMv7's NEON flushes subnormals itself — so it uses `flush_denormal_neon*`, which test only on the host |
| Shelving filter left a stale delay line when flat | `fabsf(gain_db) < 0.01f` returned early without updating state, so moving BASS/TREBLE/PRESENCE back off flat resumed the filter from however long ago it was last active — a click | Clear the state on bypass. At 0 dB the shelf's b coefficients equal its a coefficients, so the identity filter's steady state really is zero — resuming is continuous |
| Presence shelf ran at two frequencies | 5 kHz in the EQ-only path, 5.5 kHz in the drive path, sharing one biquad state, so crossing between them recomputed coefficients under a live delay line | One `TONE_PRESENCE_HZ` for both |
| BASS, TREBLE and PRESENCE 49 and 51 did nothing at DRIVE 0 | The EQ-only path bypassed the whole stack while all three knobs sat within 0.01 of centre, so the first click either side of 50 (±0.24 dB) was dead until DRIVE came up; the drive path never had the gate | The stack bypasses only shelves that are flat (under 0.01 dB), the test each shelf always applied |
| `multiband_init` never cleared its filter state | Crossover, envelope, gain, tube-bias and DC-blocker state survived a Reset — they were only ever zeroed by landing in `.bss` at load, so nothing could clear them afterwards | Zero all of it in `multiband_init` |
| `Reset()` wiped the parameters it had just set | `multiband_init` ran *after* the per-band `setParameter` calls, so every band came back on its hardcoded defaults rather than the header's | Clear DSP state first, then apply defaults |
| Wavefolder makeup scaled the saturated ceiling | Every shaper saturates at ±1, so a `1/sqrt(g)` makeup scaled the ceiling with it: peak fell to 0.224 at DRIVE=100 while the harmonic saturators reached 1.000. Driving harder made those five modes **quieter** — on a drum bus Sine sat 15.3 dB below DstrDist=Off | Apply the drive once and don't compensate. Worst-case spread across the nine types drops from 16.1 dB to 4.7 dB (bench G4b) |
| DstrDist switched a filter into the detector | Selecting a wavefolder mode also enabled the detector's 100 Hz HPF, so on a kick-heavy bus gain reduction backed off and the output jumped ~4 dB — the distortion selector was changing the compression | Detector shaping belongs to DETECT (which has Emph for this); DstrDist no longer touches `detector_mode` |
| SLOPE gave no readout of what it selected | Typed `k_unit_param_type_none`, so the host showed a bare 0.01–1.00 while the knob was really selecting 8 Distressor ratios or an Omnipressor curve | Typed `k_unit_param_type_strings` so the existing per-mode display is used: "2.0:1", "Limit", "Rev 1.5", or the Distressor ratio by name |
| SLOPE evaluated against the previous COMP MODE | A host replaying parameters in ID order sets SLOPE (ID 1) before COMP MODE (ID 8), so the Distressor ratio stayed at its 4:1 init | `k_compressor_mode` re-applies the stored SLOPE |
| DstrDist max was 9 | Value 9 is rejected by `setParameter` and has no display string | Max is 8 in `header.c` |
| Peak detector latched | Hold counter incremented once per 4-sample block, so the "10 ms hold" was 417 ms and expiry applied a single 0.999 step — ~0.009 dB of decay per 417 ms. Gain reduction never recovered after a transient and RELEASE did nothing in Peak mode, the default | Rectify, then let the attack/release one-pole provide ballistics, with the intended 10 ms hold implemented in samples |
| Blend detection was 0.3 × RMS | Its branch read `peak_hold`, which only the Peak branch wrote — and a `switch` runs one branch, so peak stayed 0 and the envelope sat 10.5 dB low, pivoting into upward gain | Blend derives peak locally |
| Detector and Distressor gain smoother ran 4× slow | State was `float32x4_t`, giving each lane its own history advanced once per block, so per-sample coefficients were applied at 12 kHz | Sequential scalar state, as the crossovers and `standard_process` already use |
| DRIVE went dead above about 60% | Every shaper is bounded, and the drive law was linear in the knob, so the top 40% was worth ~4 dB of push. At a −20 dBFS bus level DRIVE 60 → 100 moved Soft from 12.8% to 16.9% THD, and most of what did change arrived as +17 dB of level rather than harmonics — the knob read as a volume control | A slam region above DRIVE 60 in Distressor mode: geometric pre-gain, a program-dependent bias that shifts the duty cycle once the shaper is saturated, and an output trim so the region buys character instead of level. THD at DRIVE 100 goes 16.9% → 54.8% on Soft, 23.6% → 63.6% on Hard, at the same loudness and off the output limiter (bench section S) |
| External sidechain unreachable | `use_external_sc_` was only ever assigned 0; the 4-channel input the unit asks for could not be selected | DETECT + 4 selects it (all 24 SDK parameter slots were already taken). Multiband splits the key through its own mono crossover so it ducks per band |
| One bad sample on the bus could silence the drumlogue | Nothing guarded the input or the state. Every stage is an IIR, the detector takes any finite value at face value, and the master FX sees every other unit's output: measured on the shipped ARM build, one +Inf sample left Multiband at -300 dBFS until the unit was reloaded and one 1e20 sample silenced Distressor (Dist2, DRIVE 67, WET) for 9 s. Whether a NaN washes out was left to what `-ffast-math` made of each comparison: Standard and Distressor happened to recover on ARM, and a host build of the same source latched in every mode | An input guard drops non-finite samples and clamps the rest to ±16 (+24 dBFS), with the test on the exponent bits so `-ffast-math` cannot fold it. A watchdog checks the wet path and the detector state once per render; if anything has gone non-finite it clears the audio-rate state, keeping every parameter including the per-band Multiband values, and outputs one silent buffer instead of a dead unit (bench section R) |
| ATTACK and RELEASE did nothing in the gain smoother | Standard and Distressor built the smoother's coefficients with `fasterexpf`, a piecewise-linear fit that cannot exceed 0.9713 — a 0.7 ms time constant whatever the knob said — and Standard's smoother was written `y += c·(x − y)`, which with c near 1 jumps almost all the way every sample. The detectors carried the user's times instead, so ATTACK/RELEASE acted on the level rather than the gain, and the Distressor's Opto release and program-dependent release never did anything | One structure in every mode, as Multiband always had: the detector is a plain level follower (0.05 ms attack, 10 ms hold, 10 ms release) and the gain smoother carries ATTACK and RELEASE, once, exactly. Opto now really releases 5.7× slower (bench H1). Steady-state levels moved by at most 0.02 dB |
| Long releases froze gain reduction for good | `e_expff` forms `1 + x/1024` first, which rounds to exactly 1.0 once \|x\| < 3·10⁻⁵, so every time constant past ~0.7 s came out as a coefficient of 1.0: in Multiband, RELEASE ≥ 700 ms let a band's gain reduction deepen on every hit and never recover. Shorter ones were quantised (224 ms ran as 171 ms) | Every time-constant coefficient now comes from `ballistics_coeff()` (libm `expf`, parameter changes only) |
| Dist2 put DC on the bus and turned it into a square wave | Dist2 and Both are asymmetric and nothing removed their offset below the slam knee (up to +0.22 of DC, +25% of peak); and with no makeup a saturated shaper outputs its ceiling, so DRIVE was a +16–20 dB volume knob that ended in a full-scale square on the output limiter | `distressor_drive_output()`: a DC blocker and programme-dependent level matching behind every DstrDist shaper at every DRIVE (see *Drive stage output*). Bench S3 now sweeps the whole knob for DC instead of only DRIVE 100 |
| Standard's DRIVE was a volume knob | The Overlord tube has no makeup and saturates to its own ceiling, so DRIVE 100 took a −20 dBFS bus up 18.7 dB (+5 dB at −6 dBFS, +11.4 dB on the reported chain at DRIVE 67); its DC blocker also started from zero, so the triode's −0.18 idle bias came out as a 5 ms DC thump the first time the tube engaged | The tube is level-matched on its wet path by the same `level_match_t` the Distressor's shapers use: average power over ~500 ms sets the level, an instant peak ceiling catches every turn of the knob (see *DRIVE: character, not level*). Within 0.03 dB of DRIVE 0 from −60 to −6 dBFS while THD still climbs to 42–48%; the reported chain stays at −17 dBFS. The DC blocker starts at the idle value, so engaging the tube is silent (bench M6, G3, G4) |
| A hit after a quiet passage rode in on RELEASE | The gain smoother called it "attack" when the gain moved away from 0 dB. That is right above the threshold and wrong below it: after a quiet passage the gain sits at +GAIN LMT, a hit landing just over the threshold asks for a gain nearer 0 dB, and it got the RELEASE time — at Rev 9.8 a hit 3 dB over came out ~9 dB above the curve for 200 ms. An expander likewise closed on ATTACK and opened on RELEASE | Attack while the level is rising, whichever way that moves the gain (the sign of the curve says which). Both modes; 20 ms after such a hit both now sit on the static curve (bench M8) |
| Multiband barely compressed on the drumlogue | Downward-only bands above absolute −20 dB thresholds: a band carries part of the bus, so at bus level little crossed them — 4:1 vs 20:1 was 0.2 dB on a −26 dBFS drum bus — and THRESH and SLOPE did nothing in this mode | Standard's curve per band: THRESH + offset is each pivot, SLOPE the curve with each band's Ratio in series, the limits shared. A default Multiband lands within 0.3 dB of Standard on a tone; on the drum bus the ratio knobs now span −1.4 to −6.3 dB |
| Multiband did not sum flat | The low band missed the all-pass the second split puts on the other two, and a 38 Hz DC blocker sat on the output: ±0.35 dB around the splits, −0.6 dB at 100 Hz, at 1:1 | All-pass on the low band at the high split; DC blockers only behind the tubes. Flat to 0.02 dB, 40 Hz – 12 kHz |
| Multiband's DRIVE was weak and moved the level | One triode stage per band at a third of Standard's drive, with a static makeup: 4–18% THD at −20 dBFS against Standard's 6–44%, +5 dB on quiet material, −5 dB on loud; DRIVE 1 gated off | The Overlord's two-stage law per band, level-matched band by band, faded in over the bottom tenth of the knob like Standard's. Same THD as Standard within a few percent, level within 0.35 dB, live from DRIVE 1 |
| Multiband cost four times Standard | Sixteen scalar biquads per sample | NEON, four filters per vector and the bands in lanes: 33.7k → 17.7k instructions per render (37.7k → 31.3k with DRIVE 23) |
| Multiband's DRIVE sounded like Standard's | The same Overlord tube ran in every band, with only its shape constants changed, so switching mode moved the distortion into the bands without changing what it sounded like. The low band's tube also sat behind a 30 Hz DC blocker that put 50 Hz 1.0–1.2 dB under 200 Hz even with the tube still linear, and it left DC | A shaper per band: a sine fold on the lows, the even half of Dist2 as an exciter on the highs (both normalised to their band's own envelope), Standard's tube on the mids. No DC blocker on the lows. See [Multiband DRIVE](#multiband-drive-a-shaper-per-band) (bench M9, N) |
| Lo/Mid/Hi Thresh showed negative offsets as huge positive numbers | The firmware hands the readout callback the 16-bit value zero-extended, so −30.0 dB arrived as 65236 and read "+6523.6dB". If the settings path gets the same form, every negative offset was clamped to +30 dB | `setParameter` and `getParameterStrValue` sign-extend from 16 bits on entry. Every header range fits in `int16_t`, so a value that already arrives signed is unchanged (bench check M7) |

Verified by `test_levels.cpp`, which drives the real `MasterFX::Process()` loop:

```
g++ -std=c++14 -O2 -I test_portable -I . -I ../common -o test_levels test_levels.cpp -lm
./test_levels
```

All three engines — Standard, Multiband and the shelved Distressor, which the
bench still selects through `setEngineMode()` — measure 0.00 dB insertion
gain, and all nine distortion types sit within 0.9 dB of each other at
DRIVE=0.

`./test_levels slam` covers the slam region on its own: the sweep across the
knee, the proof that Standard and Multiband are unaffected, that a host
replaying parameters in ID order arms it identically, and that nothing leaves
DC on the bus.

`./test_levels panel` is pass/fail and sets the exit status: every SoloMute
value plays exactly the bands it names, each threshold and ratio knob
compresses its own band and no other, each crossover moves its own split,
programs stored under the old COMP MODE numbering load a panel mode, no panel
value reaches the Distressor, page-1 RELEASE reaches every band, DRIVE holds
the level in Standard and in each Multiband band (M6), and Multiband follows
page 1 (M8): each band, soloed, on Standard's curve at every SLOPE; THRESH
moving every pivot; a band Ratio stacking on SLOPE; the bands summing flat from
40 Hz to 12 kHz; and a hit after silence taking the ATTACK time in both modes.
Multiband's DRIVE gives each band its own shaper and each does its job (M9):
see [Multiband DRIVE](#multiband-drive-a-shaper-per-band). Mid Thresh above 0
with a Ratio lifts the band (M10), the setting the hardware liked.

`./test_levels mbdrive` measures Multiband's DRIVE band by band: harmonic
profiles against Standard's tube (N1), the fold against level (N2), the
exciter's high-pass on hats (N3) and a kick's sub (N4).

`./test_levels recover` is pass/fail and sets the exit status too: one NaN, ±Inf,
1e30 or 1e20 sample on the bus in each mode, with the output three seconds
later required to match an untouched run, and NaN planted directly in the
detector, tube, transformer, slam, crossover and per-band drive state to prove
the watchdog clears it. The
NEON shim propagates NaN through `vmaxq_f32`/`vminq_f32` the way the hardware
does, tested on the bits, since the DSP is compiled `Ofast` and an `x != x`
test would be folded away.

## Future Expansion

The architecture supports easy addition of:

1. **More band parameters** (Attack, Release per band)
2. **Knee control** (0-100% softness)
3. **Detection mode** (Peak/RMS/Blend)
4. **Stereo link** adjustment
5. **Lookahead** (up to 10ms)
6. **Sidechain listen** mode
7. **8 factory presets** for common use cases

---

## Technical Specifications

| Specification | Value |
|---------------|-------|
| Sample Rate | 48 kHz fixed |
| Input Channels | 4 (Main L/R + Sidechain L/R) |
| Output Channels | 2 (Stereo) |
| Parameters | 24 |
| CPU Target | < 2% @ 1GHz |
| Memory | ~4 KB |
| Crossover | Linkwitz-Riley 24dB/oct |
| Drive | Overlord tube, broadband (Standard); fold / tube / exciter per band (Multiband) |

---

## Credits & Inspiration

- **Eventide Omnipressor** (1970s) - Reverse compression concept
- **Empirical Labs EL8 Distressor** - Ratio modes and harmonic distortion (shelved engine)
- **SSL Console** - Multiband architecture
- **SHARC Audio Elements** - DSP building block patterns

---

**OmniPress** brings studio-grade dynamics processing to the KORG drumlogue: an Omnipressor-style compressor and a three-band compressor in one unit.