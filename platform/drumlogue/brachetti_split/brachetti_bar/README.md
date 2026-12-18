# Brachetti Bar (`BrcBar`)

> **Disclaimer:** Brachetti Bar is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

One of eight drumlogue synth units split out of the 40-preset
[`brachetti`](https://github.com/fedemone/logue-sdk/blob/original_brachetti/platform/drumlogue/brachetti/) physical-modelling percussion unit, one per
instrument family, so each can be browsed, used and improved on its own.  The
original unit stays as it is; see [Brachetti family](../../tools/brachetti_equiv/README.md)
for the whole set and the tools that check them.

This unit holds mallet and struck-bar instruments on the free-bar modal bank: Marimba, Tubular Bell, Vibraphone, Woodblock, Kalimba, Steel Pan, Claves, Glass Bowl, Slit Drum and Glass Bottle, and 9 wood, bamboo, clay and kalimba tines voiced after the [Pelle e Legno](../../pelle_legno/) samples (WdBlkHi, TmplBlk, SltDrHi, SltDrLo, Bamboo, Coconut, UduTone, KlmbE4, KlmbA4).

| | |
|---|---|
| Unit name on the drumlogue | `BrcBar` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x42724272` ('BrBr') |
| Engine | free-bar modal bank + mallet exciter (`ENGINE_BAR`) |
| Presets | 19 (10 from the original, 9 added) |
| Knobs | 24 |
| ARM size (cross-built, `arm_size.sh`) | .text 26260 · .rodata 4196 · .data.rel.ro 156 · .data 4880 · .bss 5696 (the engine twice: ring-over) |

## Presets

| # | Name | Root | Sound |
|---|---|---|---|
| 0 | Marmba | 72 | marimba |
| 1 | TblrBel | 72 | tubular bell |
| 2 | Vibrph | 72 | vibraphone |
| 3 | Wodblk | 48 | woodblock |
| 4 | Kalimba | 65 | kalimba |
| 5 | StelPan | 60 | steel pan (with a metallic FM chirp on the strike) |
| 6 | Claves | 79 | claves |
| 7 | GlsBwl | 76 | glass bowl |
| 8 | SltDrm | 60 | slit drum |
| 9 | GlsBotl | 88 | glass bottle |

### Added: voiced after the Pelle e Legno samples

Voiced by measurement against each sample with `tools/brachetti_equiv/match_samples.py` (specs in `match_specs.py`); the method is described in [BrcTom's README](../brachetti_tom/README.md#how-the-added-presets-were-voiced). No code changed for them.

| # | Name | Root | Sound | Voiced after |
|---|---|---|---|---|
| 10 | WdBlkHi | 85 | high wood block: 1.15 kHz over a 1.11 kHz partner | `044_WoodBlockHi.wav` |
| 11 | TmplBlk | 72 | temple block (mokugyo): a hollow carved wood bell around C5 | `046_TempleBlock.wav` |
| 12 | SltDrHi | 64 | log-drum tongue, E4, rubber mallet, over the trunk's cavity | `047_SlitDrumHi.wav` |
| 13 | SltDrLo | 57 | log-drum tongue, A3 | `048_SlitDrumLo.wav` |
| 14 | Bamboo | 64 | bamboo tube knocked with a stick: odd air-column harmonics over the wall | `049_BambooKnock.wav` |
| 15 | Coconut | 73 | two coconut half-shells clapped: a hollow clop | `050_Coconut.wav` |
| 16 | UduTone | 45 | udu: a fingertip on the clay belly over the pot's 112 Hz air | `052_UduTone.wav` |
| 17 | KlmbE4 | 64 | kalimba tine, E4: a clamped-free bar, its 'ping' 6.37x up | `055_KalimbaE4.wav` |
| 18 | KlmbA4 | 69 | kalimba tine, A4 | `056_KalimbaA4.wav` |

**Coconut, re-voiced after the hardware test.**  First voiced with four modes
at 544-613 Hz, it beat: the clop swelled for 50 ms (−27 dB at 5 ms, −20 dB at
50 ms) and rang 250 ms, a tuned block rather than two shells clapped.  It is
now the shell cavity's air (~555 Hz, mode 1) and the shell wall (1.18 kHz and
its ×1.43 / ×2.2 / ×3.1 overtones), all short, under a hard click: loudest at
the stroke and −21 dB by 50 ms, as the sample (−8 / −21 / −41 dB at 5 / 50 /
100 ms against −15 / −33 / −43).

The original presets (0-9) render **bit-identically** to
the same preset in the original `brachetti` — through the sequencer gate, MIDI
notes, stacked strokes, Program changes over ringing voices, Reset / Suspend,
pitch bend and every knob at its ends and in between (see Verification).

## Knobs

Pages 1-2 hold the **common knobs**: the same slots, names and meaning on all twelve Brachetti units.  Pages 3 onward hold this family's **dedicated knobs**.

| Page | | Knobs |
|---|---|---|
| 1 | common | `Program` · `Pitch` · `File` · `Action` |
| 2 | common | `Tone` · `Cutoff` · `Resnc` · `Gain` |
| 3 | dedicated | `MlltRes` · `MlltStif` · `Punch` · `VlMllStf` |
| 4 | dedicated | `Partls` · `Model` · `Dkay` · `Rel` |
| 5 | dedicated | `Mterl` · `HitPos` · `Inharm` · `TubRad` |
| 6 | dedicated | `NzMix` · `NzRes` · `NzFltr` · `NzFltFrq` |

**What the panel shows.**  Every knob a Program change sets (`Gain` and every dedicated knob) is an offset on the panel: its middle is the instrument's own value, and its text shows the real value, the instrument's plus how far you moved it, and once you move it, the move too, signed, after the value: `1400+200` is 1400, 200 above the instrument's own (`36.1+0.1`, `20%-5`, `ClsTub+2`).  Where both do not fit the panel's 8 characters, the value loses its unit (`1.6k+0.8`), or only the move shows, in brackets (`(+0.25)`: `HitPos` shows this, its value taking 4 or 5 characters).  So after a `Program` turn, or a file loaded from it, the next page you open shows the new instrument's values: the drumlogue reads a unit's knob numbers back only after a preset or program load, but asks for a knob's text each time it draws it.  A knob you moved stays moved by as much across a `Program` turn, and a file loaded from `Program` takes the file's values as the instrument's, with the moves still on the panel on top: right after a save with knobs moved, loading that file shows `1600+200` where you saved 1400; turn the knob back to its value alone to hear the file as saved.  At the end of a knob's range the value stops while the move keeps counting (`2000+30`) ([Offset knobs](../../brachetti_common/README.md#offset-knobs)).

### Common knobs

| Knob | |
|---|---|
| `Program` | the instrument, then your eight files: turned onto a file, it loads it |
| `Pitch` | semitones from the preset's root |
| File | which of your eight files `Action` saves into: its number and name (`3 Kick2`), `Empty 3`, or `Bad3 jsn` (a file the unit refuses, and why) |
| Action | `Saved` · `Save?` · `--`, resting on `--`: turned down to `Saved`, it saves every knob into `File`'s file (`Err 28`: the write failed).  `Program` loads them: past the instruments come your eight files (`1 Kick2`, `Empty 2`, …), and turned onto one it plays the file's instrument with the file's values.  The unit has no presets ([The player's files](../../brachetti_common/README.md#the-players-files)).  These two slots held `Touch` and `Velocity`.  The unit plays two voices (where Poly shipped), and a Program change keeps within them (the instrument ringing out gives its voices up as the new one is struck); every strike stacks (for a bar the overlap is the sound) |
| `Tone` | tilt EQ |
| `Cutoff` / `Resnc` | master low-pass (0.1 kHz steps) and its Q |
| `Gain` | drive |

`Pitch`, `Tone`, `Cutoff` and `Resnc` are performance knobs the host owns: a Program change leaves them where they are.  `Gain` loads with the preset (it is part of its gain staging).  The common knobs are [`brachetti_common/common_knobs.h`](../../brachetti_common/common_knobs.h).

### Dedicated knobs

| Knob | Is | In this unit |
|---|---|---|
| `MlltRes` | `MlltRes` | modal presence |
| `MlltStif` | `MlltStif` | mallet hardness: upper-mode brightness |
| `Punch` | **own** | the transient (see below): + the hit kept and the ring dropped after it, a sharper onset ramp; − a slower onset, up to a 60 ms swell (a bowed vibraphone, a rubbed glass bowl) |
| `VlMllStf` | `VlMllStf` | velocity → mallet stiffness |
| `Partls` | `Partls` | mode count around the preset's own (the display shows the count) |
| `Model` | `Model` | modal ratio template (free bar, marimba bar, tube, plate, …) |
| `Dkay / Rel` | `Dkay` / `Rel` | ring length (coarse / fine) |
| `Mterl` | `Mterl` | upper-mode material damping |
| `HitPos` | `HitPos` | strike position tilt (end vs centre of the bar) |
| `Inharm` | `Inharm` | overtone spread |
| `TubRad` | `TubRad` | whole-body ring length |
| `NzMix / NzRes / NzFltr / NzFltFrq` | the noise knobs | the strike noise (the filter knobs only matter where `NzMix` is up) |

**Is** names the standard modal-engine knob a dedicated knob is (renamed where it does something specific here), or **own** for a knob of this family in that slot.  Every dedicated knob (but a host-owned one, which keeps its place across a Program change) loads with the preset, and is REFERENCE-ANCHORED on the value it shipped with: a preset plays its calibrated sound at its own knob positions, and only movement alters it.  The knobs this unit's own knobs replaced keep playing at each preset's shipped value, so every preset sounds exactly as it did.

### Punch: the transient shaper

`Punch` is a gain curve over each voice, started by its strike (a drum synth knows the sample its transient starts on, so nothing has to be detected).  **Up**, the first 5 ms pass untouched and then the ring drops (τ 30 ms), down to −15 dB at the top of the knob.  **Down**, the voice fades in from almost nothing over 2-20 ms: a rounder, softer strike.  At **0**, where every preset ships, it is off and the preset plays exactly as voiced.

It never boosts the attack.  The unit ends in a peak limiter that already takes 5-25 dB off its hard strikes and would take a boost straight back off; lowering what follows the strike is the contrast it cannot undo.  So more `Punch` is also a quieter part: raise the drumlogue's part level to compensate.  Measured at velocity 110, `Punch` +100 lowers the body by 11-15 dB with the strike's peak unchanged.  It is `brc::Punch`, shared by all nine units.

### Human touch, accent and ratchets

Every strike varies a little, as a player's does: velocity by up to ±6 %, level by up to ±0.6 dB and the hit position by up to ±0.05, drawn fresh on every hit, so a pattern on one note does not sound like one sample looped.  It has no knob: every strike takes the incoming velocity, with this touch.

**Accent.** Past velocity 102 a hit is an accent, more so the harder it is: at 127 it is up to 6 dB louder, brighter (Tone up to +6 for its ring), and its attack is driven into a soft clip for 10 ms where the limiter would otherwise turn the whole hit down — a smash, where before the limiter took most of a hard hit back. Below 102 only the touch varies a hit. The sequencer's accent sends a higher velocity, so an accented step does this.

**Ratchets and rolls.** Each stroke takes the next voice, as before, so a roll rings each stroke out; a stroke that lands on a voice still ringing the same note (a fast ratchet, or the round-robin wrapping onto it) joins its ring instead of restarting it — the ring keeps 70 % of its energy and the new stroke adds to it. Strokes on the same note less than 100 ms apart (a ratchet) are glued: their attacks go through the same soft clip, so the limiter no longer ducks the ring at every stroke, the cut-up sound ratchets had.

### Knob review

`VlMllRes` (velocity → noise-attack speed) did nothing on the 14 bars that ship no noise.  Its slot is now `Punch`, which reaches every preset.  Every other knob is live, and keeps its standard name.

Measured with [`knob_liveness.py`](../../tools/brachetti_equiv/knob_liveness.py), which moves each knob to both ends on every preset and scores how much the sound changes.

## Build

```
build --drumlogue drumlogue/brachetti_split/brachetti_bar
```

(`--drumlogue` because the unit sits in `brachetti_split/`; `build drumlogue/brachetti_split`
builds all twelve family units, and the [`brachetti`](../../brachetti/README.md) unit plays
this family as one of its twelve presets.)

(see [the drumlogue README](../../README.md) for the Docker build environment).
The product is `brachetti_bar.drmlgunit`; copy it to the drumlogue's `Units/Synths`
folder.  Not yet tested on hardware.

## Verification

Equivalence with the original, bit-for-bit on the host:

```
cd ../../tools/brachetti_equiv && ./run_equiv.sh ../../brachetti_split/brachetti_bar
```

and the same comparison cross-built for the Cortex-A7 with NEON and
`-ffast-math`, run under qemu (float-rounding-level differences expected):

```
cd ../../tools/brachetti_equiv && ./arm_equiv.sh ../../brachetti_split/brachetti_bar --fuzz 20 --knob-points 1
```

## Code

| File | What it holds |
|---|---|
| `presets.h` | the presets, their free-bar modal configs, each preset's voicing and output trim |
| `voice.h` | one voice: the exciter, the modal bank, Steel Pan's chirp and the onset ramp |
| `synth_engine.h` | the bar on the shared modal engine: the strike recipe and the per-sample voice |

The parts the modal units share — the 24-knob layout, preset loading, the knob mappings, note routing, the exciter, the modal bank, the voice life cycle and the master stage — are in [`brachetti_common`](../../brachetti_common/) (`modal_synth.h` is the engine), whose README has the rules for changing them.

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
