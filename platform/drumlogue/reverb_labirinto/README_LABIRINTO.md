# NeonLabirinto – Labyrinthine Resonant Reverb for drumlogue

> **Disclaimer:** NeonLabirinto is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../README.md#disclaimer) for full terms.

**NeonLabirinto** is a character-rich, highly optimized Feedback Delay Network (FDN) reverb for the KORG drumlogue. Moving far beyond transparent room simulation, it transforms ordinary sounds into immersive, evolving textures using physical material resonances, chaotic spatial routing, and exotic microtonal shimmering.

## Core Architecture

- **8-Channel FDN** mixed via a **Fully Vectorized Fast Walsh-Hadamard Transform (FWHT)**. This O(N log N) algorithm distributes energy perfectly across all 8 channels using zero multiplications, executing in a fraction of a microsecond.
- **Vectorized Interleaved Delay Line**: Stores all 8 FDN channels in a single time-aligned frame so one channel's four consecutive taps are a short walk rather than a scatter. Reading the lines is the most expensive stage in the callback and the one that gains least from NEON — every channel wants a different part of the buffer at a different fractional offset — so it is where saved work is worth most. Two things make it cheap: the modulation LFO is evaluated once per channel per block instead of once per output sample (it runs below 10 Hz; over one block it moves the read pointer by at most 0.04 samples, a third of what the interpolation can represent), which leaves the four read positions exactly one sample apart, so a single index and fraction serve all four lanes and neighbouring lanes share a tap — five loads where there were eight, and one index calculation where there were four. The five taps go straight into NEON lanes and the four interpolations are one multiply-accumulate, and the LFO phases, sines and read positions of all eight channels are computed as two vectors; in scalar this stage alone was 38% of the unit's instructions.
- **Active Partial Counting (APC)**: A CPU-saving algorithm that continuously monitors the decay envelope. When the reverb tail drops below -100 dBFS, the heavy FDN calculations are instantly bypassed while preserving dry signal flow.
- **Tape-Style Interpolated Pre-Delay**: A 1-pole slew limiter wraps the pre-delay read head. Adjusting the pre-delay acts like physically speeding up or slowing down magnetic tape, bending the pitch seamlessly without zipper noise or clicks, while linear interpolation provides natural tape-head high-frequency damping. The FDN delay lengths are slewed the same way, so changing the ping-pong bounce time glides instead of clicking.

## The DSP Features

### 1. Material Body Resonance (Double Filters)
Instead of standard 1-pole high-frequency damping, NeonLabirinto utilizes true 2nd-order Direct-Form II Transposed Biquad filters inside the feedback loop to emulate the physical body resonance of different acoustic materials:
* **Wood** (Preset 0 *foresta*, and 5 *cinema*): Warm, highly-damped low-mid resonance (a Q 0.5 low-pass: on cinema, at about 7.8 kHz, the hall's air).
* **Stone** (Preset 1 *tempio*): Dark, heavy, and highly reflective.
* **Metal** (Preset 2 *labirinto*): Glassy, inharmonic ringing with high-frequency retention.
* **Crystal** (Preset 3 *esotico*): Bright allpass-like shimmer; medium-Q bandpass for microtonal shimmer character. Like metal, its resonance is kept deliberately small (`CRYSTAL_RESONANCE`) and allowed to compound over many passes rather than being made showy in one — the whole loop is scaled down by whatever the colour peaks at, so a louder resonance is paid for in decay time at every other frequency.
* **Noise** (Preset 4 *stellare*): Internal noise generator acting as the acoustic resonator source.

The material filter is selected automatically when loading a preset; it cannot be changed independently of preset selection.

Every colour stage is normalised to unity broadband gain, so the material changes the *timbre* of the tail without changing how long it lasts — TIME means the same thing in all five modes.

### 2. Frequency-Dependent Decay
TIME sets a real mid-band RT60. Inside the feedback loop the signal is split at the **DAMP** crossover into a low and a high band, each with its own feedback gain, so **LOW** and **HIGH** lengthen or shorten their band relative to the mid. Both are neutral at their centre position (50).

### 3. True Ping-Pong Routing (PILL = 1)
The 8 channels are split into a left bank (0–3) and a right bank (4–7). Each bank is mixed with its own orthonormal 4-point Hadamard and then written into the **opposite** bank's delay lines, so energy physically crosses the stereo field once per bounce and returns one bounce later.

The input is injected into one bank at a time, and which one changes as you play. That is not decoration. Because the matrix writes each bank into the other, energy put into the left bank surfaces at the *right* output one delay later — so a fixed injection point makes one side carry every odd bounce and the other every even one, and over any tail that side is ahead by a full bounce's worth of decay. Measured on labirinto it was 10.2 dB, and 17.5 dB at BNCE 500. Solving for a static split that balances gives "feed both banks equally", which is a symmetric network with no bounce left in it, so the split has to move instead. Both the interval and the bank are drawn fresh at each handover — the interval so that a bounce locked to the tempo cannot keep step with hits on the grid, the bank so that no count of handovers can predict a side either. What you hear is that the speaker a hit takes off from varies. How hard it bounces does not: that is the matrix's doing.

**BNCE** sets the bounce time directly in milliseconds (60–500 ms). A small bank-to-bank bleed keeps the quiet side from dropping out entirely between bounces; it is scaled with BNCE so the leakage per second stays constant and a fast bounce reads as crisply as a slow one.

**SYNC** locks the bounce to the host tempo instead: 1/16, 1/8T, 1/8, 1/8. or 1/4. On a drum machine this is usually what you want — a bounce at a note division is part of the pattern, a bounce at some millisecond value drifts against it. Dotted eighth is the classic ping-pong delay setting, landing off the beat and pulling against the groove. While SYNC is on BNCE is ignored, and turning SYNC back off restores it. Changing the bounce time glides rather than clicking, so tempo changes bend the tail like tape.

A division longer than the delay lines can hold simply clamps at 500 ms — a quarter note at 60 BPM would be 1000 ms — so the bounce stops tracking rather than folding to something arbitrary. All five presets ship with SYNC off, so a preset sounds the same whatever the project tempo is; locking to the transport is opt-in.

### 4. Coloured Noise Injection
When the filter mode is set to **Noise** (*stellare* preset), the reverb acts as an acoustic resonator for an internal pseudo-random noise generator. The noise color sweeps smoothly from deep Brown, through Pink and Grey (notched), up to harsh Violet. Use **DFSN** (diffusion) to shape the noise density and **DAMP** to control the noise injection gain.

### 5. Cochrane 18-EDO Microtonal Shimmer
The *esotico* preset subjects the 8 delay lines to deep, independent Doppler pitch-shifts locked to an 18-EDO (Equal Division of the Octave) microtonal scale. When these echoes collide in the Hadamard matrix, they generate massive, non-Western acoustic beating and dense harmonic interference. Both *esotico* and *stellare* additionally use PILL = 4, which ring-modulates a copy of the wet signal back into the last two channels; **SHMR** sets that modulation frequency (3–55 Hz). SHMR has no effect in the other routing modes.

### 6. Hall Routing (PILL = 5) and the *cinema* preset
A big hall is what makes drums sound epic, and the 8-channel network alone does not make one: it has no early reflections, its tail starts at full density, and every hit reaches both speakers the same way. PILL = 5 is the full network plus a hall stage in front of it:

* **Early reflections, different in each ear.** Sixteen reflections a side off the pre-delayed input, between 7 and 95 ms, louder early (falling as e^(-t/45 ms)), each side its own pattern. That left/right difference is what reads as a room; the same delays summed into one channel read as a flanger. Each side's reflections are smeared into a wash by two Schroeder all-passes (2.9/4.3 ms left, 3.3/4.9 ms right, g 0.6) and darkened at 5.5 kHz, the walls' absorption. They join the wet output after WIDE, since they are decorrelated already.
* **A tail that blooms and glues.** The network is fed through four all-passes in series (4.77, 3.59, 12.73 and 9.31 ms, Dattorro's input-diffusion lengths and gains), from the source *and* the reflections, so its density builds as the room fills instead of starting at full. It is fed hot (the source ×1.2, the reflections ×0.9, against which the reflections themselves play at ×0.6), so the tail carries the hit and fills the gaps between hits — the glue of a scoring stage, behind the drums rather than beside them.
* **A tail different in each ear, too.** The network's output taps sum each bank after the Hadamard, and the only injected channel whose column reaches an output on the first pass (channel 0) reaches both alike: the tail's first echo, 42 ms after its input, is the same in both speakers — an L/R correlation of 0.89 over 40-100 ms on a stick click, a slap in the centre that, fed this hot, is as loud as the reflections. Two more all-passes a side on the tail's output (5.5/8.3 ms left, 6.5/9.5 ms right, g 0.6) take it to 0.2 and below, and the late tail from -0.3..-0.5 (anti-phase) to about 0. They are crossfaded on their input over a PILL change: their lines start empty under a tail that is already ringing, and faded at the output, each line's first return was a step (22 % of level entering PILL 5).
* **A send cut below 150 Hz.** The stage's input, for the reflections and the tail alike, is high-passed at 150 Hz (second order), as a mixing engineer cuts a reverb send at 150-250 Hz: fed a kick's or a taiko's 40-100 Hz, the hall rang it for seconds under every hit, and that was most of what made the tail long and dark. The drums' 125-500 Hz body still reaches the room. The filter runs one sample after another, like the reflections' one-pole; over a host block shorter than four frames both run on its real frames only (`hallLanes`): the padding is a step to silence, which a high-pass passes at full level (one frame per call left cinema at a third of its level).

The reflections are read four samples to a load from a line that carries a mirror of its first block past its end; the stage costs nothing when PILL is anything else, and fades in and out over a PILL change like the ping-pong matrix does. A stage that sat idle starts again from silence rather than replaying what it last heard.

**cinema** (preset 5) is a scoring stage for drums on this routing: TIME 62 (a 2.3 s mid-band RT60), LOW 55 and HIGH 45 either side of a 250 Hz crossover (×1.05 and ×0.94), the wood colour's gentle low-pass (about 7.8 kHz here), 22 ms of pre-delay, WIDE 140 %, the send cut below 150 Hz, and a wet trim that puts its peak on a hit where the other presets' are. Measured on an impulse (Schroeder, -5 to -25 dB, from 60 ms after the pre-delay): RT60 2.5 s at 60-250 Hz, 2.3 s at 250 Hz-1 kHz, 2.0 s at 1-4 kHz; per octave 2.7 s at 125 Hz, 2.3 s at 500 Hz-1 kHz and 1.6 s at 4 kHz, a bass ratio of 1.09 and a treble ratio of 0.79, a warm hall's (the version before, at TIME 82, LOW 80, HIGH 20 and DAMP 90, measured 5.6 / 4.3 / 2.9 s, a bass ratio of 1.37 and a treble ratio of 0.58: long lows under a dark top); L/R correlation 0.12 over the first 100 ms after the pre-delay; C80 of the wet -1 dB. On a tom pattern at 95 bpm the wet falls 20 dB in 0.65 s after the last hit (1.25 s before); at a send of 1 the level between the hits sits 16 dB below the hits, A-weighted (12 dB before, 21 dB before cinema was made to glue; 19 / 13 / 22 dB unweighted). A shorter tail at the same peak level fills less between the hits: raise the send to glue more. DAMP acts as damping here: up, the crossover rises and the wood low-pass falls, so the treble dies sooner (DAMP 1000: 0.9 s at 4 kHz, 0.4 s at 8 kHz) while the body keeps its length. Any other preset can be put on hall routing with PILL = 5, and cinema off it with PILL = 3.

### 7. Output Ceiling
This is a send effect, so the wet output passes through a soft limiter with a hard knee at 0.8: exactly transparent below that level, gently compressing above it, and bounded at ~0.93 whatever TIME, DAMP and DFSN are set to.

## Parameter Guide

NeonLabirinto has **13 parameters** across 4 pages.

### Page 1: Main Controls

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 0 | Preset | 0–5 | Loads a factory preset (see Presets section) |
| 1 | TIME | 1–100 | Mid-frequency RT60, roughly 0.5 s to 8 s (exponential) |
| 2 | LOW | 1–100 | Low-frequency RT60 multiplier, 0.51–1.50 (neutral at 50) |
| 3 | HIGH | 1–100 | High-frequency RT60 multiplier, 0.41–1.60 (neutral at 50) |

### Page 2: Advanced Controls

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 4 | DAMP | 20–1000 | Crossover between the LOW and HIGH decay bands (×10 → 200–10000 Hz) |
| 5 | WIDE | 0–200% | Stereo width of the reverb tail (no effect at PILL=0, which folds to mono) |
| 6 | DFSN | 0–100% | Diffusion / complexity — depth of the delay-line modulation |
| 7 | PILL | 0–5 | Routing macro: 0=sparse(2ch), 1=ping-pong, 2=stone(6ch), 3=full(8ch), 4=shimmer, 5=hall (8ch + early reflections and input diffusion) |

### Page 3: Routing & Shimmer

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 8 | SHMR | 0–100 | Shimmer frequency, 3–55 Hz (PILL=4 only) |
| 9 | PDLY | 0–200 ms | Slew-limited pre-delay (tape-style interpolation avoids zipper noise) |
| 10 | VIBR | 1–30 | LFO speed for random diffusion matrix modulation (×0.1 → 0.1–3.0 Hz) |
| 11 | BNCE | 60–500 ms | Ping-pong bounce time (PILL=1 only, ignored while SYNC is on) |

### Page 4: Tempo

| ID | Name | Range | Description |
|----|------|-------|-------------|
| 12 | SYNC | OFF, 1/16, 1/8T, 1/8, 1/8., 1/4 | Locks the bounce to a note division of the host tempo instead of BNCE |

## Factory Presets

| # | Name | Filter | PILL | Character |
|---|------|--------|------|-----------|
| 0 | foresta | Wood | 3 (full) | Warm, mellow room; short decay, moderate diffusion |
| 1 | tempio | Stone | 2 (stone) | Dark, heavy; long lows, tight highs, wide stereo |
| 2 | labirinto | Metal | 1 (ping-pong) | Glassy tail bouncing between the speakers every 190 ms |
| 3 | esotico | Crystal | 4 (shimmer) | Microtonal shimmer; bright, exotic, non-Western character |
| 4 | stellare | Noise | 4 (shimmer) | Long, spacey; noise-seeded reverb with deep shimmer tail |
| 5 | cinema | Wood | 5 (hall) | A scoring stage for drums: early reflections a side, a 2.3 s tail that blooms and glues the hits, warm (the send cut below 150 Hz) |

> **Note:** `num_presets` is 0 in `header.c`, so the presets are not exposed through the SDK's preset-recall slots. All six are selected with the **Preset** parameter (ID 0) instead.

## Technical & Build Notes

- **Scalar vs. Vector Segregation:** While 90% of the DSP (delay reading/writing, mixdown, modulation) runs in parallel via ARM NEON intrinsics, Infinite Impulse Response (IIR) states like the material biquads and noise filters are calculated channel-parallel via a transpose to avoid NEON comb-filtering artifacts.
- **One DSP path:** The engine exists only in its 4-wide form. The SDK permits render calls shorter than `frames_per_buffer`, so a frame count that is not a multiple of 4 is zero-padded to a full block and the write heads are then wound back to advance by exactly the frames requested — the surplus is overwritten by the next call, and the reverb cannot run fast. There is deliberately no second, scalar implementation of the network to drift out of step with this one.
- **Branchless DSP:** Buffer wrapping and phase accumulations utilize float/bitwise arithmetic rather than `while` loops, completely eliminating Cortex-A7 branch-prediction pipeline stalls.
- **Wet means wet.** The stereo mixdown is taken from the network state *before* the input is injected into it. Summing after injection put an undelayed copy of the dry signal into the output — and into one channel only, since both injection points sit in the left bank. It measured 0.99 correlation with the dry input on labirinto and drove that channel to the limiter ceiling on every impulse, which on a wet-only send reads as a unit whose left side is dry and whose right side has the reverb on it. Moving the tap up skips the in-loop saturator, which the output limiter already duplicates, and the shimmer, which injects `+s` into channel 6 and `-s` into channel 7 and so sums to zero in the output regardless.
- **Fast-math is not a neutral flag.** The platform builds this unit with `-ffast-math`, which implies `-ffinite-math-only`: the compiler may then assume no value is ever NaN or infinite, and it does. Compiled that way `!(x < 1e30f)` is false for a NaN, `!(x >= 0.0f && x < k)` is false for a NaN, and `!std::isfinite(x)` is false for a NaN *and* an infinity — every float-comparison spelling of "is this finite" quietly stops testing. The watchdog therefore asks on the exponent bits (`isNotFinite`), where integer arithmetic carries no such assumption. The test suite is built twice for the same reason; at plain `-O2` the watchdog test passed while the shipping build let a NaN through and never recovered.
- **Denormal Safety:** The engine turns on `Flush-to-Zero` and `Default-NaN` in the ARM FPSCR for the duration of each render, so CPU usage never spikes when the reverb tail decays into subnormal values, and puts the caller's mode back on the way out. The audio thread is shared with the synth, the master FX and the firmware's own engine, and it is not this unit's to reconfigure. It used to be: the code set bit 22 believing it was DN, but on ARMv7 DN is bit 25 and bit 22 selects round-towards-plus-infinity, and nothing was ever restored, so from the first block after the reverb was selected every scalar float operation on the drumlogue's audio thread rounded up until a power cycle. The host build compiles this out, so only the ARM binary shows it: under QEMU, FPSCR read `0x0140xxxx` after a render before the fix and is unchanged by one now.
- **Reset keeps the modulation.** `clear()` (behind `unit_reset()`, `unit_suspend()` and the watchdog) used to zero the per-channel LFO rates along with their phases, and only `init()` rebuilt them, so after the first reset every preset lost its swirl and *esotico* its 18-EDO Doppler shimmer until the unit was reloaded. The rates are constants of the sample rate; `clear()` now restarts the LFOs from the same table `init()` builds.
- **Watchdog:** The APC already sums the squares of everything in the delay lines every block, so that one number sees the whole feedback state. If it is not finite, or has run away, the delay lines are cleared. A NaN inside an FDN never washes out — it recirculates for ever and goes out to the mix bus — so the choice is between a few milliseconds of drop-out and a unit that needs a power cycle. The audio path also contains no loop whose trip count depends on a float; a hung callback is not a glitch, it is a dead output.
- **Stability:** Both feedback matrices are orthonormal, and the per-pass gain is derived from the requested RT60 divided by everything else in the loop that is not unity (cross-feedback, resonant colour), capped so the round trip never exceeds 0.985. The colour figures in that division are *measured*, not estimated, and a test sweeps each stage and fails if any mode declares less gain than it can produce — understating one does not lengthen a tail, it makes the round trip exceed unity at that colour's resonant frequency, and the reverb becomes an oscillator. The output limiter hides that: the howl is bounded, so every check that asks "is it finite" or "is it under the ceiling" passes. What separates a reverb from an oscillator is that its tail keeps getting quieter, so that is checked directly, at the longest decay on offer.
- **Delay memory:** The ring buffer is 2¹⁵ frames × 8 channels = 1 MB, sized against the longest delay the engine can request (one ping-pong bank at BNCE 500 ms × 1.147 ≈ 0.57 s) with room for the modulation. A `static_assert` holds the two in step, so the buffer cannot be shrunk below what BNCE can reach without the build failing.
- **Nothing steps.** A knob is a staircase — the drumlogue sends one value per encoder detent — so every quantity that lands on live signal is glided once per block rather than assigned: the injection and feedback gains, the stereo width, the wet trim, the filter cutoff, the band-split crossover, the modulation depth, the cross-feedback amount and the per-channel mixdown weights. The things that switch rather than move are crossfaded over the same ~50 ms: the two feedback matrices, the input injection pattern, the cross-feedback wiring, and the whole material colour stage, which runs the outgoing filter alongside the incoming one for the duration. Delay lengths get a rate limit on top of their glide, capping the read pointer at half speed to one-and-a-half so a large move bends like tape instead of stalling and running backwards. A glide that has landed costs nothing: each one-pole stalls on a fixed point a few ulps from its target, so the first block of every render that moves no value skips the rest of that render's glide steps — bit-identical to running them — and the next render re-arms them, so a new target is picked up within 1.3 ms.
- **Except when nothing is playing.** All of that exists to avoid bending audio that is already sounding. On the first block after silence there is none, so the engine snaps every glide to its target — a preset chosen while the pattern is stopped is fully in force on the first hit, rather than sliding into place underneath it.

## Building for drumlogue

Place `NeonAdvancedLabirinto.h`, `constants.h` (every constant the engine uses, the routing-mode enum among them: look there before writing a number into the code), `unit.cc`, and `header.c` in your SDK project. Ensure `float_math.h` is available. Compile with `-O3 -mcpu=cortex-a7 -mfpu=neon-vfpv4` (or appropriate for drumlogue's ARM processor).

## CPU

The drumlogue runs the synth, both send effects, the master effect and its own engine on one audio thread, and a polyphonic user synth can take that thread to the edge: with Rings at polyphony 4 (2 on the *labirinto* preset) beside this reverb and a master compressor, the output crackled and then stopped. Measured on the ARM build under QEMU, in instructions per 64-frame render:

| Preset | before | code changes, -Os | now (-O3) |
|--------|--------|-----|-----|
| foresta | 50,500 | 31,300 | 27,100 |
| labirinto | 51,900 | 32,600 | 27,800 |
| esotico | 54,200 | 35,100 | 29,500 |
| stellare | 68,100 | 49,000 | 34,500 |

(These replace an earlier table that was up to 4x too low: the script that read QEMU's trace counted at most eight instructions per basic block. The conclusion stands -- the unit runs in a little over half the instructions it did -- but -O3's share of that is 15-30%, not the half the old table showed.)

Four changes, none of which changes the sound (each build's output matches the one before it to -79 dB or better; the residue is rounding, mostly the slow LFO's phase):

- the delay-line taps are interpolated on NEON instead of in scalar (above);
- the panel glides are skipped once they have landed (above);
- `unit_render` de-interleaves and re-interleaves with `vld2q_f32`/`vst2q_f32`;
- the unit is built at `-O3`. `config.mk` always asked for it, through `UDEFS`, but the `UDEFS =` further down reset it, and the SDK Makefile takes the level from `OPTIM` (default `-Os`) anyway — so every build so far shipped size-optimised. `OPTIM = -O3` does it.

**cinema** (PILL = 5, the hall stage) was measured against the others with one bench of its own (the real unit under QEMU, a kick every 0.3 s over a quiet tone; its absolute counts are not the table's, so compare the rows). Built `-O3` as shipped: foresta 41,823, stellare 48,583, cinema 53,042 instructions per 64-frame render — cinema 9 % over stellare, the heaviest preset before it (the tail's output all-passes cost it 2 %, the send's low cut 1.9 %; the other presets moved by 16 instructions, 0.04 %, with the code's layout). Three things got it there. The first build ran the hall stage's all-passes one sample at a time and cost 15 % over stellare; every all-pass delay is at least 139 samples, far longer than a block, so all four lanes of a block read samples written by earlier blocks and are computed together on NEON — only the 5.5 kHz one-pole on the reflections and the send's low cut are still serial (in two loops: one loop for both measured 240 instructions more). The stage is out of line (`processHall4`, `hallOutput4`). And `process4Samples` is compiled twice, with the hall stage and without, the caller picking on `hallBlend`: with the stage's two calls in the one function, the five presets that never take them paid 1 % for them (the calls change how the rest of the function keeps its registers), and the copy without them renders bit-identically to the unit before the stage existed — at 1-3 % fewer instructions than the one-copy build had (foresta 42,235, stellare 49,891 there). The price is 14.6 KB of code, and the output all-passes' lines 16.5 KB of `.bss`.

## Tests

`test/` builds the real engine header on the development machine — no cross toolchain, no hardware — by putting a scalar stand-in for `<arm_neon.h>` and `float_math.h` ahead of the SDK ones on the include path:

```sh
cd test && make
```

The suite is built and run twice: once at plain `-O2`, and once with `-ffast-math` added, because that is what the platform compiles the unit with and it changes what the safety checks mean. See the note on it below — the version that shipped passed the strict build and failed the real one.

It checks that both feedback matrices are energy-preserving, that the limiter is transparent below its knee and bounded above it, that RT60 tracks TIME, that PILL=1 produces a periodic left/right bounce at the period BNCE asks for (and that the diffuse modes do not), and that no preset can diverge or exceed the output ceiling at extreme settings.

It also pins four things that had drifted from what the panel claims: that VIBR delivers the rate in Hz that it advertises, that the output does not depend on the phase of the internal filter-coefficient update cycle (nothing may ride along on that flag), that PILL and DFSN commute — setting them in either order must leave the same modulation depth, shimmer gain and modulation rate — and that the reverb does not depend on the host's block size, checked by rendering every preset one frame per call and comparing the energy against whole buffers.

Two checks cover what the unit sends to each speaker: that no preset's output correlates with its own input at a short lag (a send effect returns wet, and an undelayed copy of the input is both dry and, given where the injection lands, one-sided), and that neither channel is systematically quieter than the other — across every preset, every routing mode, and a drum pattern whose hits land on an exact multiple of the bounce time, which is the case a handover scheme that keeps step with the grid gets wrong.

Hall routing (PILL = 5) has checks of its own: that its reflections come before the tail's first echo — the first 40 ms after the pre-delay, where PILL = 3 has nothing yet, hold 17 % of the first 100 ms on cinema (the check once took their share of a whole 3 s render, which measured how short the tail was as much as how loud the reflections were) — that the first 100 ms differ between the two sides (L/R correlation -0.15 on the test's kick), that switching cinema to PILL = 3 changes the output (the stage is what PILL = 5 adds), and that entering hall routing after the stage sat idle replays nothing. Its reflections are delayed copies of the input by design, so for PILL = 5 the dry-leak check looks at lags up to 1 ms short of the first reflection (22 ms of pre-delay plus 5.9 ms) instead of the full 40 ms; cinema reads 0.010 there. The click hunt adds PILL 3 → 5 (2.1 % of level) and 5 → 3 (0.8 %). Hall to ping-pong (5 → 1) measures 4.9 %, against the 5 % ceiling: entering ping-pong already measures 4.9 % from PILL 3 or 4; the whole cinema → labirinto preset change measures 3.0 %, within the 8 % preset ceiling.

For SYNC it checks that each note division actually bounces at its note length, that the tempo moves the bounce when locked and cannot reach it when not, that SYNC and the tempo may arrive in either order, that a division past the buffer clamps, and that BNCE goes inert while synced and resumes afterwards.

Finally it hunts for clicks. A steady tone keeps the tail alive, a control is moved mid-ring, and the worst |y[n] − 2y[n−1] + y[n−2]| in the 400 ms that follow is compared against the level of the tail it lands on — a click is a step, and that is what the second difference is largest on. Every knob and all twenty preset transitions must stay near the 0.1% roughness the engine shows when nobody touches anything; before the de-clicking work these read 12% for TIME, 9% for PDLY, 28% for the Preset knob off *labirinto* and 167% for *stellare* to *esotico*. Two more checks cover the mechanism rather than the symptom: that no delay length ever moves faster than the rate cap (which is what keeps the read pointer from reversing), and that a preset chosen while the engine is silent is fully in force on the first block that carries signal.
