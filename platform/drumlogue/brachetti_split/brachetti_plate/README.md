# Brachetti Plate (`BrcPlate`)

> **Disclaimer:** Brachetti Plate is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

One of eight drumlogue synth units split out of the 40-preset
[`brachetti`](https://github.com/fedemone/logue-sdk/blob/original_brachetti/platform/drumlogue/brachetti/) physical-modelling percussion unit, one per
instrument family, so each can be browsed, used and improved on its own.  The
original unit stays as it is; see [Brachetti family](../../tools/brachetti_equiv/README.md)
for the whole set and the tools that check them.

This unit holds small metal percussion on the inharmonic plate modal bank: Cowbell, Triangle, Bell Tree and Tick, and 3 cone bells and finger cymbals voiced after the [Pelle e Legno](../../pelle_legno/) samples (AgogoHi, AgogoLo, Zills).

| | |
|---|---|
| Unit name on the drumlogue | `BrcPlate` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x4272506C` ('BrPl') |
| Engine | inharmonic plate modal bank + ring-coupled noise (`ENGINE_PLATE`) |
| Presets | 7 (4 from the original, 3 added) |
| Knobs | 24 |
| ARM size (cross-built, `arm_size.sh`) | .text 27180 · .rodata 2660 · .data.rel.ro 108 · .data 5392 · .bss 5696 |

## Presets

| # | Name | Root | Sound |
|---|---|---|---|
| 0 | Cowbel | 67 | cowbell: a short, bright clank |
| 1 | Trngle | 69 | triangle: six modes with the >5 kHz metal sheen |
| 2 | BelTre | 84 | bell tree |
| 3 | Tick | 79 | a metallic closed-hat chick with a low clack under it |

### Added: voiced after the Pelle e Legno samples

Voiced by measurement against each sample with `tools/brachetti_equiv/match_samples.py` (specs in `match_specs.py`); the method is described in [BrcTom's README](../brachetti_tom/README.md#how-the-added-presets-were-voiced). No code changed for them.

| # | Name | Root | Sound | Voiced after |
|---|---|---|---|---|
| 4 | AgogoHi | 82 | agogo, the high cone bell, A#5 | `053_AgogoHi.wav` |
| 5 | AgogoLo | 77 | agogo, the low cone bell, F5 | `054_AgogoLo.wav` |
| 6 | Zills | 99 | finger cymbals clashed: slowly beating partials from 2.5 kHz | `059_Zills.wav` |

The original presets (0-3) render **bit-identically** to
the same preset in the original `brachetti` — through the sequencer gate, MIDI
notes, stacked strokes, Program changes over ringing voices, Reset / Suspend,
pitch bend and every knob at its ends and in between (see Verification).

**Retuned by ear on the drumlogue.**  Zills' `Dkay` now ships at 1300 (was
1750): the preset now plays what that knob position played before (the knob
keeps its old reference point, `kRetuned` in `presets.h`), and the rest of
the knob's travel sounds as it did.

## Knobs

Pages 1-2 hold the **common knobs**: the same slots, names and meaning on all twelve Brachetti units.  Pages 3 onward hold this family's **dedicated knobs**.

| Page | | Knobs |
|---|---|---|
| 1 | common | `Program` · `Pitch` · `File` · `Action` |
| 2 | common | `Tone` · `Cutoff` · `Resnc` · `Gain` |
| 3 | dedicated | `MlltRes` · `MlltStif` · `Chirp` · `VlMllStf` |
| 4 | dedicated | `Partls` · `Model` · `Dkay` · `Punch` |
| 5 | dedicated | `Mterl` · `HitPos` · `Inharm` · `TubRad` |
| 6 | dedicated | `NzMix` · `NzRes` · `NzFltr` · `NzFltFrq` |

**What the panel shows.**  Every knob a Program change sets (`Gain` and every dedicated knob) is an offset on the panel: its middle is the instrument's own value, and its text shows the real value, the instrument's plus how far you moved it, and once you move it, the move too, signed, after the value: `1400+200` is 1400, 200 above the instrument's own (`36.1+0.1`, `20%-5`, `ClsTub+2`).  Where both do not fit the panel's 8 characters, the value loses its unit (`1.6k+0.8`), or only the move shows, in brackets (`(+0.25)`: `HitPos` shows this, its value taking 4 or 5 characters).  So after a `Program` turn, or a file loaded from it, the next page you open shows the new instrument's values: the drumlogue reads a unit's knob numbers back only after a preset or program load, but asks for a knob's text each time it draws it.  A knob you moved stays moved by as much across a `Program` turn, and a file loaded from `Program` takes the file's values as the instrument's, with the moves still on the panel on top: right after a save with knobs moved, loading that file shows `1600+200` where you saved 1400; turn the knob back to its value alone to hear the file as saved.  At the end of a knob's range the value stops while the move keeps counting (`2000+30`) ([Offset knobs](../../brachetti_common/README.md#offset-knobs)).

### Common knobs

| Knob | |
|---|---|
| `Program` | the instrument, then your eight files: turned onto a file, it loads it |
| `Pitch` | semitones from the preset's root |
| File | which of your eight files `Action` saves into: its number and name (`3 Kick2`), `Empty 3`, or `Bad3 jsn` (a file the unit refuses, and why) |
| Action | `Saved` · `Save?` · `--`, resting on `--`: turned down to `Saved`, it saves every knob into `File`'s file (`Err 28`: the write failed).  `Program` loads them: past the instruments come your eight files (`1 Kick2`, `Empty 2`, …), and turned onto one it plays the file's instrument with the file's values.  The unit has no presets ([The player's files](../../brachetti_common/README.md#the-players-files)).  These two slots held `Touch` and `Velocity`.  The unit plays two voices (where Poly shipped), and a Program change keeps within them (the instrument ringing out gives its voices up as the new one is struck); every strike stacks |
| `Tone` | tilt EQ |
| `Cutoff` / `Resnc` | master low-pass (0.1 kHz steps) and its Q |
| `Gain` | drive |

`Pitch`, `Tone`, `Cutoff` and `Resnc` are performance knobs the host owns: a Program change leaves them where they are.  `Gain` loads with the preset (it is part of its gain staging).  The common knobs are [`brachetti_common/common_knobs.h`](../../brachetti_common/common_knobs.h).

### Dedicated knobs

| Knob | Is | In this unit |
|---|---|---|
| `MlltRes` | `MlltRes` | modal presence |
| `MlltStif` | `MlltStif` | beater hardness: upper-mode brightness |
| `Chirp` | **own** | the metallic FM chirp on the strike: − subtler, + deeper (×8) and up to 4× longer; BelTre, which ships none, gets one at 1.5 kHz |
| `VlMllStf` | `VlMllStf` | velocity → beater stiffness |
| `Partls` | `Partls` | mode count around the preset's own (the display shows the count) |
| `Model` | `Model` | modal ratio template |
| `Dkay` | `Dkay` | ring length; the noise follows the ring down |
| `Punch` | **own** (in `Rel`'s slot) | the transient shaper (see below) |
| `Mterl` | `Mterl` | upper-mode material damping |
| `HitPos` | `HitPos` | strike position tilt |
| `Inharm` | `Inharm` | overtone spread |
| `TubRad` | `TubRad` | whole-body ring length |
| `NzMix / NzRes / NzFltr / NzFltFrq` | the noise knobs | the strike noise |

**Is** names the standard modal-engine knob a dedicated knob is (renamed where it does something specific here), or **own** for a knob of this family in that slot.  Every dedicated knob (but a host-owned one, which keeps its place across a Program change) loads with the preset, and is REFERENCE-ANCHORED on the value it shipped with: a preset plays its calibrated sound at its own knob positions, and only movement alters it.  The knobs this unit's own knobs replaced keep playing at each preset's shipped value, so every preset sounds exactly as it did.

### Punch: the transient shaper

`Punch` is a gain curve over each voice, started by its strike (a drum synth knows the sample its transient starts on, so nothing has to be detected).  **Up**, the first 5 ms pass untouched and then the ring drops (τ 30 ms), down to −15 dB at the top of the knob.  **Down**, the voice fades in from almost nothing over 2-20 ms: a rounder, softer strike.  At **0**, where every preset ships, it is off and the preset plays exactly as voiced.

It never boosts the attack.  The unit ends in a peak limiter that already takes 5-25 dB off its hard strikes and would take a boost straight back off; lowering what follows the strike is the contrast it cannot undo.  So more `Punch` is also a quieter part: raise the drumlogue's part level to compensate.  Measured at velocity 110, `Punch` +100 lowers the body by 11-15 dB with the strike's peak unchanged.  It is `brc::Punch`, shared by all nine units.

### Human touch, accent and ratchets

Every strike varies a little, as a player's does: velocity by up to ±6 %, level by up to ±0.6 dB and the hit position by up to ±0.05, drawn fresh on every hit, so a pattern on one note does not sound like one sample looped.  It has no knob: every strike takes the incoming velocity, with this touch.

**Accent.** Past velocity 102 a hit is an accent, more so the harder it is: at 127 it is up to 6 dB louder, brighter (Tone up to +6 for its ring), and its attack is driven into a soft clip for 10 ms where the limiter would otherwise turn the whole hit down — a smash, where before the limiter took most of a hard hit back. Below 102 only the touch varies a hit. The sequencer's accent sends a higher velocity, so an accented step does this.

**Ratchets and rolls.** Each stroke takes the next voice, as before, so a roll rings each stroke out; a stroke that lands on a voice still ringing the same note (a fast ratchet, or the round-robin wrapping onto it) joins its ring instead of restarting it — the ring keeps 70 % of its energy and the new stroke adds to it. Strokes on the same note less than 100 ms apart (a ratchet) are glued: their attacks go through the same soft clip, so the limiter no longer ducks the ring at every stroke, the cut-up sound ratchets had.

### Knob review

`VlMllRes` (velocity → noise-attack speed) reached only Tick.  Its slot is now `Chirp`, the strike's metallic FM chirp, strongest on Cowbel and Tick (on the agogôs and zills the bank, voiced loud, covers most of it).  `Rel`, a second and finer ring length beside `Dkay`, gave its slot to `Punch` (it plays at each preset's shipped value).

Measured with [`knob_liveness.py`](../../tools/brachetti_equiv/knob_liveness.py), which moves each knob to both ends on every preset and scores how much the sound changes.

## Build

```
build --drumlogue drumlogue/brachetti_split/brachetti_plate
```

(`--drumlogue` because the unit sits in `brachetti_split/`; `build drumlogue/brachetti_split`
builds all twelve family units, and the [`brachetti`](../../brachetti/README.md) unit plays
this family as one of its twelve presets.)

(see [the drumlogue README](../../README.md) for the Docker build environment).
The product is `brachetti_plate.drmlgunit`; copy it to the drumlogue's `Units/Synths`
folder.  Not yet tested on hardware.

## Verification

Equivalence with the original, bit-for-bit on the host:

```
cd ../../tools/brachetti_equiv && ./run_equiv.sh ../../brachetti_split/brachetti_plate
```

and the same comparison cross-built for the Cortex-A7 with NEON and
`-ffast-math`, run under qemu (float-rounding-level differences expected):

```
cd ../../tools/brachetti_equiv && ./arm_equiv.sh ../../brachetti_split/brachetti_plate --fuzz 20 --knob-points 1
```

## Code

| File | What it holds |
|---|---|
| `presets.h` | the presets, their plate modal configs, each preset's voicing (chirp, shimmer, Tick's hat filter) and output trim |
| `voice.h` | one voice: the exciter with its noise following the ring down, the modal bank, the chirp, the shimmer and Tick's hat filter |
| `synth_engine.h` | the plate on the shared modal engine: the strike recipe and the per-sample voice |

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
