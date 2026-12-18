# Brachetti Kernel (`BrcKernel`)

> **Disclaimer:** Brachetti Kernel is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

One of eight drumlogue synth units split out of the 40-preset
[`brachetti`](https://github.com/fedemone/logue-sdk/blob/original_brachetti/platform/drumlogue/brachetti/) physical-modelling percussion unit, one per
instrument family, so each can be browsed, used and improved on its own.  The
original unit stays as it is; see [Brachetti family](../../tools/brachetti_equiv/README.md)
for the whole set and the tools that check them.

This unit holds Timpani and Taiko on the dense coupled-resonator drum kernel,
and five cinematic drums added after the split: Odaiko and GrCassa, built
from the same measured tables, FlrTom and Tenor, measured from tom
recordings of their own, and DkTenor, a darker tenor drum on FlrTom's
measured drum.

| | |
|---|---|
| Unit name on the drumlogue | `BrcKernel` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x42724B6E` ('BrKn') |
| Engine | dense coupled-resonator drum kernel (`ModalDrumKernel`, ~280 modes) |
| Presets | 7 (2 from the original, 5 added) |
| Knobs | 23 |
| ARM size (cross-built, `arm_size.sh`) | .text 27980 · .rodata 61444 · .data.rel.ro 704 · .data 40 · .bss 37216 |

## Presets

| # | Name | Root | Sound |
|---|---|---|---|
| 0 | Timpni | 52 | timpani: measured kettle modes plus a dense membrane fill, two kettles |
| 1 | Taiko | 41 | taiko: the same kernel with a noise wedge for the broadband decay |
| 2 | Odaiko | 34 | added — the great taiko of a trailer hit: Taiko's modes a fifth down (58 Hz), ringing ~2.5× longer (T60 ~3 s), a slower bloom, a heavier knock, a long dark air |
| 3 | GrCassa | 36 | added — concert bass drum (gran cassa): Timpani's modes 16 semitones down (66 Hz) under a felt beater, with a dark rumble; its first 100 modes only (below) |
| 4 | FlrTom | 41 | added — floor tom: a loose-headed tom measured from a recording, 5.7 semitones down (87 Hz); a big strike pitch drop (the batter head bends 41 % at full velocity, over ~80 ms), a stick attack; its low modes ring, a noise wash plays the rest; two heads and the shell's air (`Depth`) |
| 5 | Tenor | 50 | added — tenor drum: a tight-headed tom measured from a recording, 8 semitones down (147 Hz); little glide, a bright stick attack, a shorter ring than FlrTom; its modes ring to 405 Hz, a noise wash above |
| 6 | DkTenor | 48 | added — dark tenor drum: FlrTom's drum tuned up to 131 Hz with a tighter head, darker, a soft stick; more boom than Tenor, ringing twice as long; the shell's air as FlrTom (`Depth`) |

The five added presets have no counterpart in the original: each is a recipe
of its own in `presets.h`.  Odaiko and GrCassa (`kOdaikoRecipe`,
`kGranCassaRecipe`) play the measured tables of the other two, transposed by
their root column.  GrCassa
plays only the first 100 of Timpani's 280 modes (the 56 measured ones, 99.8 %
of the energy, and the fill up to 4.4 kHz): transposed down and under a felt
beater the rest of the fill moved no octave band by 1 dB, and with all 280 a
Program change between GrCassa and Timpani put two full banks in play
(~3,690 cycles per frame on `unit_cycles.sh`, above the 3,366 that once
stopped the drumlogue's audio).  At 100 it costs what Taiko → Timpani does.
The table under *CPU* has every preset's cost.

FlrTom and Tenor (`kFloorTomRecipe`, `kTenorRecipe`) play tables of their
own, `modal_drum_data_toms.h`, measured from two tom recordings of the
original's reference samples by
[`tools/kernel_tables/kernel_table.py`](../../tools/kernel_tables/README.md):
the modes up to 1.5 kHz with their levels, decays and polarity, a
third-octave fill above them, the knock (the recording's first 70 ms less
the modes) and the strike's pitch glide (84 and 81 resonators).  The glide
is a recipe field (`glide_amount`, `glide_decay`) since they came: a loose
tom bends far more than a kettle, and the other four keep the constants they
had (0.10, 45/s).  The gains put a velocity-127 strike at the root on ~0.95
like the others.

FlrTom rings only the table's first 36 modes, up to 610 Hz.  Above that a
mode rings as a steady tone where the recording has a noise-like wash that
is gone by ~0.5 s: with the whole table the floor tom sounded synthetic.  The
noise wedge plays that band instead, bright to dark over ~1 s, and the head
loses energy fastest while the strike still stretches it (`glide_damp`: an
extra decay per unit of glide).  Both were fitted to the recording band by
band (four bands, eight windows from 0 to 1.5 s): the mean gap is 1.5 dB,
against 3.2 with the whole table and no wedge.  What remains is the first
10 ms under 150 Hz, ~10 dB hotter than the recording, whose 1.5 ms stick
spike the knock does not carry.

Tenor rings only its table's first 26 modes, up to 642 Hz (405 Hz at its
root), and the noise wedge plays the band above, as on FlrTom.  With the
whole table, two close modes at 1,015 and 1,043 Hz (640 and 660 Hz at the
root) rang on alone, beating, where the recording has a noise-like wash: a
metallic ring, plain in a ratchet, where each stroke built it up.  The
wedge and `glide_damp` were fitted to the recording as FlrTom's were (six
bands, eight windows to 1.4 s, levels taken against the first 10-100 ms):
mean gap 2.6 dB, 3.5 with the whole table.  Between 600 Hz and 2 kHz the
strongest partial now stands 12 dB over the band's median at 0.15-0.45 s
(the recording: 18 dB; the whole table: 33 dB).  At the shipped `TubRad`
(10.0) and Tenor's root, struck at velocity 100: the strongest partial above
500 Hz is now 50 dB under the strike's peak (27 before), a four-stroke
ratchet's 600-1500 Hz band falls 30 dB in 0.33 s (0.53 before), and the
band under 200 Hz rings as before (0.46 s, 0.47).  The early level, over
the first 300 ms, is 1.7 dB lower, the late ring's 4 dB: the mid ring that
went.  `Mterl` acts on the modes above 300 Hz (`material_hz`).  Its attack
peak depends on the pitch, because its knock and its modes add or cancel:
at the root they partly cancel, so the kernel's limiter takes up to ~8 dB
off the attack at other pitches (at Pitch +9).

DkTenor (`kDarkTenorRecipe`) is the darker tenor drum with more boom.
Tenor's own drum cannot give it: its main partial sits in a cluster of close
modes that beat its low ring away in ~0.4 s.  So it plays FlrTom's drum
1.3 semitones above the recording (131 Hz), with less glide (30 %, a tighter
head), the modes tilted down 9 dB per octave above the fundamental
(`amp_tilt`), a quarter of the stick's knock and a darker wedge.  Against
Tenor as it was first voiced (its whole table), over the first 300 ms and relative to its 150-600 Hz band: under
150 Hz +5 dB, 0.6-2 kHz −20 dB, 2-8 kHz −15 dB, and the low band rings
~2× longer (0.9 s to −30 dB, Tenor's 0.43).  On these two `Mterl` acts on
the modes above 250 Hz (`material_hz`; 300 on Tenor, 700 Hz on the others),
since none rings above 610.

Struck twice, FlrTom and DkTenor cost ~70 cycles per frame more than Tenor
(their shell's air, below), and a Program change from any of the three to
Timpani costs about what Taiko → Timpani does (the table under *CPU*).

### The shell's air (FlrTom, DkTenor and `Depth`)

In the floor-tom recording the 169 Hz partial barely bends with the strike
and the 405 Hz one does not bend at all, where every head mode does.  They
are the drum's other head and the air inside its shell: a closed shell's air
couples the two heads like a spring, and the column between them resonates
at the speed of sound over twice its depth (405 Hz: a ~16.7-inch shell).  So
on FlrTom and DkTenor (`kLowTomCavity` in `presets.h`) the table's 121 Hz and
169 Hz partials play as two heads coupled through the air — the batter,
which bends with the strike, and the resonant head, which does not — and its
405 Hz partial as the air column.  Each kettle runs the pair as two coupled
oscillators (`ModalDrumKernel::Heads`), struck by the same excitation as the
modes; the column is a mode of the bank, retuned by the depth instead of by
the strike.  FlrTom's glide was refit with it (the batter now bends 41 % at
full velocity; it was 65 % with every mode bending alike), and both fits
match the recording band by band about as closely as before (mean gap
1.6-1.8 dB, 1.5 before): the air gets the partials that do not bend right,
but brings the drum no closer overall.  At FlrTom's pitch (87 Hz, 5.7
semitones under the recording) its boom rings shorter than before the air
(0.47 s, 0.77 before): the air's spring does not soften with the head.

**`Depth`** (page 6) is the shell's depth, 5-30 inches, shipped at 16.7.  A
deeper shell holds more air: a softer spring, so the heads couple less (the
coupling goes as 1/√depth) and the column drops (as 1/depth).  Measured on
the demo renders, velocity 127, the time the band under 200 Hz takes to fall
30 dB:

| `Depth` | air column | FlrTom | DkTenor |
|---|---|---|---|
| 8.0 in | 844 Hz | 0.21 s | 0.68 s |
| 16.7 in (shipped) | 404 Hz | 0.45 s | 0.77 s |
| 26.0 in | 260 Hz | 0.46 s | 0.79 s |

A short shell chokes the boom; past the shipped depth it grows little, since
the heads' own losses then set the ring.  In a shell shorter than the
shipped one the column also loses more per second as it rises (the same
number of cycles to die away as at 16.7 in: `DeriveAirMode`).  With the
table's loss alone, a short shell's column (847 Hz at 8 in, 1,350 Hz at 5)
rang on over the drum for 0.8-1.3 s, only 13-16 dB under it, a metallic
tone; it now dies with the drum, 25-30 dB under it on FlrTom.  At 16.7 in
and deeper nothing changed (a deeper shell keeps the table's loss: a
constant Q there would let its low column ring ~25 dB longer, a boom the
drum never had), and the band under 200 Hz rings as in the table at every
depth.  A change reaches a ringing kettle
at its next strike.  On the other five presets `Depth` does nothing and the
display shows `---` (so it does on Timpani, which the unit loads first):
their recipes model no second head and no shell air (*For a later release*,
below).

At the knob values each preset ships with, the original two render **bit-identically** to
the same preset in the original `brachetti` when built as before
(`-DBRC_PLAY_AS_BEFORE`: no human touch or accent, the exact `cosf` tuning) —
through the sequencer gate, MIDI notes, stacked strokes, Program changes over
ringing voices, Reset / Suspend and pitch bend (see Verification).  A knob
moved off its shipped value follows the repaired `knob_exp2` curve, which
differs from the original's by up to 3.9 %.  The shipped build tunes its
modes with `cos_0_pi`, as accurate as `cosf`: −74 dB from the `cosf` build.

### For a later release: the shell's air on the other drums

Proposed in December 2026 and left for a later release; not started.
Tenor, GrCassa, Taiko and Odaiko are double-headed drums with a closed
shell, so they could get the shell's air and a live `Depth` too.  Timpani
stays out: a kettle has one head over a closed bowl, a different system,
and its measured modes already include it.  What it would take, per drum:

1. **Find the partials that do not bend with the strike**: the resonant
   head's and the air column's (on the floor tom, 169 and 405 Hz).  Tenor
   and Taiko have their recordings among the original's reference samples
   (`Tom1-001-CloseRoom.wav`, `Taiko-Hit.wav`, on the `original_brachetti`
   branch).  Odaiko and GrCassa play Taiko's and Timpani's tables
   transposed, and there is no recording of either drum here: they need
   dry single hits at several velocities, with the shell's depth and
   diameter if known.  Tenor's main partial sits in a cluster of close
   modes (above), so its pair may be harder to tell apart than the floor
   tom's.
2. **A `ModalDrumCavity` for each** (as `kLowTomCavity`: the two head modes
   and the column's mode in its table, the heads alone, the fitted depth,
   the coupling, the losses, the force), and the recipe's glide refit with
   it, as FlrTom's was.  `Depth` then shows its value on that preset
   (the display reads `recipe->cavity`); nothing else in the knobs changes.
3. **Listen before shipping.**  The air changes a preset's sound at the
   shipped `Depth` too (FlrTom's boom rang shorter at its own pitch with
   it), so each needs renders and a hardware check.  Taiko would then
   differ from the original by design (`run_equiv.sh` compares it today):
   say so in the commit.

Cost: ~25 model cycles per frame per struck kettle, as on FlrTom.  The
heaviest Program change (GrCassa → Timpani, ~1,275, table below) stays far
under the ~2,900 ceiling.  Brachetti picks it up with the family code.

### CPU

Estimated Cortex-A7 cycles per frame (`unit_cycles.sh`; a model, not the
device's clock: Timpani struck twice, ~2,080 before the NEON bank, is known
to run on the drumlogue).  The bank now rings four samples per NEON pass
and the retune computes four cosines at once (*NEON* in CLAUDE.md).  The
shell's air adds ~25 per struck kettle on FlrTom and DkTenor:

| | before | now |
|---|---|---|
| Timpani ×2 | 2,131 | 781 |
| Taiko ×2 | 780 | 444 |
| Odaiko ×2 | 795 | 453 |
| GrCassa ×2 | 968 | 501 |
| FlrTom ×2 | 540 | 420 |
| Tenor ×2 | 755 | 356 |
| DkTenor ×2 | 554 | 431 |
| Timpani → FlrTom (Program change while it rings, then ×2) | 1,953 | 930 |
| Taiko → Timpani | 2,917 | 1,247 |
| GrCassa → Timpani (the heaviest) | 3,026 | 1,274 |
| FlrTom → Timpani | 2,772 | 1,260 |
| Tenor → Timpani | 2,853 | 1,208 |
| DkTenor → Timpani | 2,785 | 1,272 |

**Retuned by ear on the drumlogue.**  Odaiko's `Dkay` now ships at 1030 (was
1600), GrCassa's at 1200 (was 1700), and Tenor's `TubRad` at 10.0 (was 7.0):
each preset now plays what that knob position played before (the knob keeps
its old reference point, `kRetuned` in `presets.h`), and the rest of the
knob's travel sounds as it did.

## Knobs

Pages 1-2 hold the **common knobs**: the same slots, names and meaning on all twelve Brachetti units.  Pages 3 onward hold this family's **dedicated knobs**.

| Page | | Knobs |
|---|---|---|
| 1 | common | `Program` · `Pitch` · `File` · `Action` |
| 2 | common | `Tone` · `Cutoff` · `Resnc` · `Gain` |
| 3 | dedicated | `Knock` · `MlltStif` · `VlMllRes` · `VlMllStf` |
| 4 | dedicated | `Fill` · `Dkay` · `Rel` · `Mterl` |
| 5 | dedicated | `HitPos` · `Inharm` · `TubRad` · `Punch` |
| 6 | dedicated | `NzMix` · `NzFltFrq` · `Depth` |

**What the panel shows.**  Every knob a Program change sets (`Gain` and every dedicated knob but `VlMllRes`) is an offset on the panel: its middle is the instrument's own value, and its text shows the real value, the instrument's plus how far you moved it, and once you move it, the move too, signed, after the value: `1400+200` is 1400, 200 above the instrument's own (`36.1+0.1`, `20%-5`, `ClsTub+2`).  Where both do not fit the panel's 8 characters, the value loses its unit (`1.6k+0.8`), or only the move shows, in brackets (`(+0.25)`: `HitPos` shows this, its value taking 4 or 5 characters).  So after a `Program` turn, or a file loaded from it, the next page you open shows the new instrument's values: the drumlogue reads a unit's knob numbers back only after a preset or program load, but asks for a knob's text each time it draws it.  A knob you moved stays moved by as much across a `Program` turn, and a file loaded from `Program` takes the file's values as the instrument's, with the moves still on the panel on top: right after a save with knobs moved, loading that file shows `1600+200` where you saved 1400; turn the knob back to its value alone to hear the file as saved.  At the end of a knob's range the value stops while the move keeps counting (`2000+30`) ([Offset knobs](../../brachetti_common/README.md#offset-knobs)).

### Common knobs

| Knob | |
|---|---|
| `Program` | the instrument, then your eight files: turned onto a file, it loads it |
| `Pitch` | semitones from the root: retunes a kettle (a new note takes the second kettle) |
| File | which of your eight files `Action` saves into: its number and name (`3 Kick2`), `Empty 3`, or `Bad3 jsn` (a file the unit refuses, and why) |
| Action | `Saved` · `Save?` · `--`, resting on `--`: turned down to `Saved`, it saves every knob into `File`'s file (`Err 28`: the write failed).  `Program` loads them: past the instruments come your eight files (`1 Kick2`, `Empty 2`, …), and turned onto one it plays the file's instrument with the file's values.  The unit has no presets ([The player's files](../../brachetti_common/README.md#the-players-files)).  These two slots held `Touch` and `Velocity` |
| `Tone` | tilt EQ |
| `Cutoff` / `Resnc` | master low-pass (0.1 kHz steps) and its Q |
| `Gain` | drive |

`Pitch`, `Tone`, `Cutoff`, `Resnc` and `VlMllRes` are performance knobs the host owns: a Program change leaves them where they are.  `Gain` loads with the preset (it is part of its gain staging).  The common knobs are [`brachetti_common/common_knobs.h`](../../brachetti_common/common_knobs.h).  Slot 2 is where the other units' `Poly` was; the kernel always has its two kettles.

### Dedicated knobs

| Knob | Is | In this unit |
|---|---|---|
| `Knock` | `MlltRes` | the knock ("wham") level |
| `MlltStif` | `MlltStif` | impulse sharpness (a shorter strike is brighter) |
| `VlMllRes` | `VlMllRes` | hit prominence: boosts the knock and flattens its velocity curve (host-owned) |
| `VlMllStf` | `VlMllStf` | velocity → impulse sharpness |
| `Fill` | `Partls` | density of the membrane fill around the measured modes (the display shows the share kept) |
| `Dkay / Rel` | `Dkay` / `Rel` | T60 (coarse / fine) |
| `Mterl` | `Mterl` | material: a brighter material lets the HF modes ring longer |
| `HitPos` | `HitPos` | knock click |
| `Inharm` | `Inharm` | upper-mode stretch |
| `TubRad` | `TubRad` | body size (longer and darker) |
| `Punch` | **own** | the transient shaper (see below); the two kettles share one output, so a strike on either restarts it |
| `NzMix` | `NzMix` | noise-wedge level (Timpani ships none: opening it adds the taiko-style air) |
| `NzFltFrq` | `NzFltFrq` | noise-wedge start cutoff |
| `Depth` | **own** | the shell's depth, 5-30 inches: the heads' coupling and the air column (FlrTom and DkTenor; above) |

**Is** names the original knob a dedicated knob is, or **own** for a knob of this family.  Every dedicated knob (but a host-owned one, which keeps its place across a Program change) loads with the preset, and is REFERENCE-ANCHORED on the value it shipped with: a preset plays its calibrated sound at its own knob positions, and only movement alters it.  The knobs this unit's own knobs replaced keep playing at each preset's shipped value, so every preset sounds exactly as it did.

### Punch: the transient shaper

`Punch` is a gain curve over each voice, started by its strike (a drum synth knows the sample its transient starts on, so nothing has to be detected).  **Up**, the first 8 ms pass untouched and then the kettles' ring drops (τ 30 ms), down to −15 dB at the top of the knob.  **Down**, the voice fades in from almost nothing over 2-20 ms: a rounder, softer strike.  At **0**, where every preset ships, it is off and the preset plays exactly as voiced.

It never boosts the attack.  The unit ends in a peak limiter that already takes 5-25 dB off its hard strikes and would take a boost straight back off; lowering what follows the strike is the contrast it cannot undo.  So more `Punch` is also a quieter part: raise the drumlogue's part level to compensate.  Measured at velocity 110, `Punch` +100 lowers the body by 11-15 dB with the strike's peak unchanged.  It is `brc::Punch`, shared by all nine units.

### Human touch, accent and ratchets

Every strike varies a little, as a player's does: velocity by up to ±6 %, level by up to ±0.6 dB and the hit position by up to ±0.05, drawn fresh on every hit, so a pattern on one note does not sound like one sample looped.  It has no knob: every strike takes the incoming velocity, with this touch.

**Accent.** Past velocity 102 a hit is an accent, more so the harder it is: at 127 it is up to 6 dB louder and brighter (Tone up to +6, fading over half a second); the kernel's own soft knee drives its attack. Below 102 only the touch varies a hit. The sequencer's accent sends a higher velocity, so an accented step does this.

**Rolls.** A stroke on a kettle still ringing retriggers it in place, as before: its ring is kept and the stroke adds to it.

### Knob review

Every knob is live on the kernel (`NzFltFrq` needs `NzMix` up on Timpani, which ships no noise), so none got a new job; two are named for what they do here (`Knock`, `Fill`).  Removed in the split, and still absent: `Poly` (its slot is blank: the kernel always has its two kettles), `Model`, `NzRes` and `NzFltr`.  `Depth` (in `NzRes`'s place in Brachetti) is new, and acts on FlrTom and DkTenor only.  `Gain` is drive re-anchored so the shipped value is transparent.

Measured with [`knob_liveness.py`](../../tools/brachetti_equiv/knob_liveness.py), which moves each knob to both ends on every preset and scores how much the sound changes.

## Build

```
build --drumlogue drumlogue/brachetti_split/brachetti_kernel
```

(`--drumlogue` because the unit sits in `brachetti_split/`; `build drumlogue/brachetti_split`
builds all twelve family units, and the [`brachetti`](../../brachetti/README.md) unit plays
this family as one of its twelve presets.)

(see [the drumlogue README](../../README.md) for the Docker build environment).
The product is `brachetti_kernel.drmlgunit`; copy it to the drumlogue's `Units/Synths`
folder.  Not yet tested on hardware.

## Verification

Equivalence with the original, bit-for-bit on the host:

```
cd ../../tools/brachetti_equiv && ./run_equiv.sh ../../brachetti_split/brachetti_kernel
```

and the same comparison cross-built for the Cortex-A7 with NEON and
`-ffast-math`, run under qemu (float-rounding-level differences expected):

```
cd ../../tools/brachetti_equiv && ./arm_equiv.sh ../../brachetti_split/brachetti_kernel --fuzz 20 --knob-points 1
```

## Code

| File | What it holds |
|---|---|
| `presets.h` | the 23-knob layout, the presets, the kernel recipe behind each and the shell's air (`kLowTomCavity`) |
| `modal_drum_kernel.h` | the drum: two kettles of up to 280 resonators, the knock, the noise wedge, the bloom, the pitch glide, mode retirement, the two heads coupled through the shell's air (`Heads`) |
| `modal_drum_data.h` | the measured mode tables and recorded transients (generated) |
| `modal_drum_data_toms.h` | FlrTom's and Tenor's tables, generated by [`kernel_table.py`](../../tools/kernel_tables/README.md) |
| `synth_engine.h` | the knobs → the kernel's modifiers, and the unit's own master stage |

The parts every family unit shares — the knob helpers, the REFERENCE ANCHORS, note routing and the master stage (the kernel uses its knob half and runs its own limiter) — are in [`brachetti_common`](../../brachetti_common/), whose README has the rules for changing them.

## Relation to the original

The code began as the original's, with everything this family never reaches
taken out: the other engines, the other families' per-preset branches and
voice layers, their table columns and their knobs.  Its comments describe this
unit only; the history of how the sounds were voiced stays with the original
unit's documentation.  It was then restructured onto the common library, with
the renders checked bit-identical at every step.  The names follow the
restructured code (`m_anchor.decay` for the original's `m_modal_dkay_ref`, and
so on), so a fix ports between the two by the mapping it changes rather than
by search and replace.

A change to this unit's sound belongs to this unit.  A change in
`brachetti_common` reaches all eight family units, so check all eight; a fix
that also applies to the original has to be made there too (it keeps its own
code).
