# Brachetti Snare (`BrcSnare`)

> **Disclaimer:** Brachetti Snare is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

One of eight drumlogue synth units split out of the 40-preset
[`brachetti`](https://github.com/fedemone/logue-sdk/blob/original_brachetti/platform/drumlogue/brachetti/) physical-modelling percussion unit, one per
instrument family, so each can be browsed, used and improved on its own.  The
original unit stays as it is; see [Brachetti family](../../tools/brachetti_equiv/README.md)
for the whole set and the tools that check them.

This unit holds the snare drums: a modal head plus three-band snare-wire resonators — AcSnre, MrchSnr, BrshSnr and RimShot, and 4 a frame drum and a cajón, whose snares are their identity voiced after the [Pelle e Legno](../../pelle_legno/) samples (BndDoum, BndTek, CajBass, CajSlap).

| | |
|---|---|
| Unit name on the drumlogue | `BrcSnare` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x4272536E` ('BrSn') |
| Engine | modal head + three-band snare-wire resonators (`ENGINE_SNARE`) |
| Presets | 8 (4 from the original, 4 added) |
| Knobs | 24 |
| ARM size (cross-built, `arm_size.sh`) | .text 29748 · .rodata 3188 · .data.rel.ro 112 · .data 5776 · .bss 5696 |

**See also [BrcCordiera](../brachetti_cordiera/README.md)**: this unit's engine with the wires also driven by the head (and the crackle of Miguel Moreno's mymembrane~), for instruments of its own — a tabor, a daf, an mbira with buzzers, a tom with the snares on.

## Presets

| # | Name | Root | Sound |
|---|---|---|---|
| 0 | AcSnre | 38 | acoustic snare: wire buzz plus a swept body boom |
| 1 | MrchSnr | 65 | marching snare: click and buzz land together, tight buzz |
| 2 | BrshSnr | 55 | brush snare: a swish, not a crack — velocity shapes the stroke |
| 3 | RimShot | 69 | rimshot: an 877 Hz honk and a tight buzz |

### Added: voiced after the Pelle e Legno samples

Voiced by measurement against each sample with `tools/brachetti_equiv/match_samples.py` (specs in `match_specs.py`); the method is described in [BrcTom's README](../brachetti_tom/README.md#how-the-added-presets-were-voiced). No code changed for them.

| # | Name | Root | Sound | Voiced after |
|---|---|---|---|---|
| 4 | BndDoum | 41 | bendir, centre: a large thin head on 88 Hz over its gut snares | `020_BendirDoum.wav` |
| 5 | BndTek | 66 | bendir, edge: the head's upper modes, the snares lighter | `021_BendirTek.wav` |
| 6 | CajBass | 40 | cajon bass: the box's port air and the tapa's low modes | `023_CajonBass.wav` |
| 7 | CajSlap | 65 | cajon slap: the tapa's edge with the snare wires | `024_CajonSlap.wav` |

The original presets (0-3) render **bit-identically** to
the same preset in the original `brachetti` — through the sequencer gate, MIDI
notes, stacked strokes, Program changes over ringing voices, Reset / Suspend,
pitch bend and every knob at its ends and in between (see Verification).

**Retuned by ear on the drumlogue.**  BndDoum's `Dkay` now ships at 1450 (was
1680): the preset now plays what that knob position played before (the knob
keeps its old reference point, `kRetuned` in `presets.h`), and the rest of
the knob's travel sounds as it did.

## Knobs

Pages 1-2 hold the **common knobs**: the same slots, names and meaning on all twelve Brachetti units.  Pages 3 onward hold this family's **dedicated knobs**.

| Page | | Knobs |
|---|---|---|
| 1 | common | `Program` · `Pitch` · `File` · `Action` |
| 2 | common | `Tone` · `Cutoff` · `Resnc` · `Gain` |
| 3 | dedicated | `Buzz` · `BuzzTon` · `Crack` · `Tight` |
| 4 | dedicated | `Punch` · `Model` · `Dkay` · `BuzzLen` |
| 5 | dedicated | `Mterl` · `HitPos` · `Inharm` · `TubRad` |
| 6 | dedicated | `NzMix` · `NzRes` · `NzFltr` · `NzFltFrq` |

**What the panel shows.**  Every knob a Program change sets (`Gain` and every dedicated knob but `Crack`) is an offset on the panel: its middle is the instrument's own value, and its text shows the real value, the instrument's plus how far you moved it, and once you move it, the move too, signed, after the value: `1400+200` is 1400, 200 above the instrument's own (`36.1+0.1`, `20%-5`, `ClsTub+2`).  Where both do not fit the panel's 8 characters, the value loses its unit (`1.6k+0.8`), or only the move shows, in brackets (`(+0.25)`: `HitPos` shows this, its value taking 4 or 5 characters).  So after a `Program` turn, or a file loaded from it, the next page you open shows the new instrument's values: the drumlogue reads a unit's knob numbers back only after a preset or program load, but asks for a knob's text each time it draws it.  A knob you moved stays moved by as much across a `Program` turn, and a file loaded from `Program` takes the file's values as the instrument's, with the moves still on the panel on top: right after a save with knobs moved, loading that file shows `1600+200` where you saved 1400; turn the knob back to its value alone to hear the file as saved.  At the end of a knob's range the value stops while the move keeps counting (`2000+30`) ([Offset knobs](../../brachetti_common/README.md#offset-knobs)).

### Common knobs

| Knob | |
|---|---|
| `Program` | the instrument, then your eight files: turned onto a file, it loads it |
| `Pitch` | semitones from the preset's root: moves the modal head |
| File | which of your eight files `Action` saves into: its number and name (`3 Kick2`), `Empty 3`, or `Bad3 jsn` (a file the unit refuses, and why) |
| Action | `Saved` · `Save?` · `--`, resting on `--`: turned down to `Saved`, it saves every knob into `File`'s file (`Err 28`: the write failed).  `Program` loads them: past the instruments come your eight files (`1 Kick2`, `Empty 2`, …), and turned onto one it plays the file's instrument with the file's values.  The unit has no presets ([The player's files](../../brachetti_common/README.md#the-players-files)).  These two slots held `Touch` and `Velocity`.  The unit plays two voices (where Poly shipped), and a Program change keeps within them (the instrument ringing out gives its voices up as the new one is struck); fast same-note strokes fuse and keep the wires rattling (buzz roll) |
| `Tone` | tilt EQ |
| `Cutoff` / `Resnc` | master low-pass (0.1 kHz steps) and its Q |
| `Gain` | drive |

`Pitch`, `Tone`, `Cutoff`, `Resnc` and `Crack` are performance knobs the host owns: a Program change leaves them where they are.  `Gain` loads with the preset (it is part of its gain staging).  The common knobs are [`brachetti_common/common_knobs.h`](../../brachetti_common/common_knobs.h).

### Dedicated knobs

| Knob | Is | In this unit |
|---|---|---|
| `Buzz` | `MlltRes` | buzz AMOUNT (wire rattle vs plain filtered noise) |
| `BuzzTon` | `MlltStif` | buzz BRIGHTNESS (all three wire bands, ±1.6 octaves) |
| `Crack` | `VlMllRes` | the CRACK: the broadband burst before the wires engage; up also lengthens it (up to 4×) and gives one to the snares that ship none (host-owned) |
| `Tight` | `VlMllStf` | buzz TIGHTNESS (the wires' Q: loose ↔ zingy) |
| `Punch` | **own** (in `Partls`' slot) | the transient shaper (see below) |
| `Model / Mterl / HitPos / Inharm` | the modal knobs | reshape the modal head, as on the toms (the frame drums and cajóns have a real head; on AcSnre, MrchSnr and BrshSnr it is a faint ~10 % layer) |
| `Dkay` | `Dkay` | modal head ring; on BrshSnr also the swish tail (coarse) |
| `BuzzLen` | `Rel` | buzz TAIL length |
| `TubRad` | `TubRad` | body depth: drops the low wire band for a deeper shell (up is capped: it reads toy-ish) |
| `NzMix / NzFltr / NzFltFrq` | the noise knobs | the noise that drives the wires: level, filter mode and cutoff |
| `NzRes` | `NzRes` | buzz decay |

**Is** names the standard modal-engine knob a dedicated knob is (renamed where it does something specific here), or **own** for a knob of this family in that slot.  Every dedicated knob (but a host-owned one, which keeps its place across a Program change) loads with the preset, and is REFERENCE-ANCHORED on the value it shipped with: a preset plays its calibrated sound at its own knob positions, and only movement alters it.  The knobs this unit's own knobs replaced keep playing at each preset's shipped value, so every preset sounds exactly as it did.

### Punch: the transient shaper

`Punch` is a gain curve over each voice, started by its strike (a drum synth knows the sample its transient starts on, so nothing has to be detected).  **Up**, the first 5 ms pass untouched and then the body drops (τ 15 ms), down to −15 dB at the top of the knob.  **Down**, the voice fades in from almost nothing over 2-20 ms: a rounder, softer strike.  At **0**, where every preset ships, it is off and the preset plays exactly as voiced.

It never boosts the attack.  The unit ends in a peak limiter that already takes 5-25 dB off its hard strikes and would take a boost straight back off; lowering what follows the strike is the contrast it cannot undo.  So more `Punch` is also a quieter part: raise the drumlogue's part level to compensate.  Measured at velocity 110, `Punch` +100 lowers the body by 11-15 dB with the strike's peak unchanged.  It is `brc::Punch`, shared by all nine units.

### Human touch, accent and ratchets

Every strike varies a little, as a player's does: velocity by up to ±6 %, level by up to ±0.6 dB and the hit position by up to ±0.05, drawn fresh on every hit, so a pattern on one note does not sound like one sample looped.  It has no knob: every strike takes the incoming velocity, with this touch.

**Accent.** Past velocity 102 a hit is an accent, more so the harder it is: at 127 it is up to 6 dB louder, brighter (Tone up to +6 for its ring), and its attack is driven into a soft clip for 10 ms where the limiter would otherwise turn the whole hit down — a smash, where before the limiter took most of a hard hit back. Below 102 only the touch varies a hit. The sequencer's accent sends a higher velocity, so an accented step does this.

**Ratchets and rolls.** A stroke on a drum that is still ringing joins its ring instead of restarting it: the ring keeps 70 % of its energy and the new stroke adds to it, so a roll builds as on a real drum (by about 3 dB at most) and never chokes. Strokes on the same note less than 100 ms apart (a ratchet) are glued: their attacks go through the same soft clip, so the limiter no longer ducks the ring at every stroke, the cut-up sound ratchets had.

### Knob review

`VlMllRes`, the crack, only changed the first few milliseconds of the three snares that ship a crack phase, and nothing on the others.  It is now `Crack` and also lengthens the crack and adds one where a preset has none.  The wire knobs are named for the wires.  `Model` and `Inharm` read as dead on AcSnre, MrchSnr and BrshSnr, whose head is a faint layer, but they are live on RimShot and the four frame-drum and cajón presets, so they keep their job.  `Partls`, the head's mode count, was the weakest of them (under 0.5 dB on the classic snares) and gave its slot to `Punch` (it plays at each preset's shipped value).

Measured with [`knob_liveness.py`](../../tools/brachetti_equiv/knob_liveness.py), which moves each knob to both ends on every preset and scores how much the sound changes.

## Build

```
build --drumlogue drumlogue/brachetti_split/brachetti_snare
```

(`--drumlogue` because the unit sits in `brachetti_split/`; `build drumlogue/brachetti_split`
builds all twelve family units, and the [`brachetti`](../../brachetti/README.md) unit plays
this family as one of its twelve presets.)

(see [the drumlogue README](../../README.md) for the Docker build environment).
The product is `brachetti_snare.drmlgunit`; copy it to the drumlogue's `Units/Synths`
folder.  Not yet tested on hardware.

## Verification

Equivalence with the original, bit-for-bit on the host:

```
cd ../../tools/brachetti_equiv && ./run_equiv.sh ../../brachetti_split/brachetti_snare
```

and the same comparison cross-built for the Cortex-A7 with NEON and
`-ffast-math`, run under qemu (float-rounding-level differences expected):

```
cd ../../tools/brachetti_equiv && ./arm_equiv.sh ../../brachetti_split/brachetti_snare --fuzz 20 --knob-points 1
```

## Code

| File | What it holds |
|---|---|
| `presets.h` | the presets, their head modal configs, each preset's voicing (wires, boom, swirl, onset) and output trim |
| `voice.h` | one voice: the exciter, the head modal bank, the three-band snare wires, AcSnre's boom, BrshSnr's swirl and the onset ramp |
| `synth_engine.h` | the snare on the shared modal engine: the strike recipe (brush dynamics, the wires, the noise attack), the snare's knob mappings and the per-sample voice |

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
