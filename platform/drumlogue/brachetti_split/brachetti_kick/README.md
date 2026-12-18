# Brachetti Kick (`BrcKick`)

> **Disclaimer:** Brachetti Kick is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

One of eight drumlogue synth units split out of the 40-preset
[`brachetti`](https://github.com/fedemone/logue-sdk/blob/original_brachetti/platform/drumlogue/brachetti/) physical-modelling percussion unit, one per
instrument family, so each can be browsed, used and improved on its own.  The
original unit stays as it is; see [Brachetti family](../../tools/brachetti_equiv/README.md)
for the whole set and the tools that check them.

This unit holds the boom-oscillator kick drums: Kick2 (a kettledrum-bodied kick), 808Sub (a TR-808-style pitch-diving sub) and Kick (an acoustic bass drum), and Boom (a cinematic sub drop) added after the split.

| | |
|---|---|
| Unit name on the drumlogue | `BrcKick` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x42724B6B` ('BrKk') |
| Engine | membrane modal bank + boom oscillator + thump layer (`ENGINE_MEMBRANE`, kick block) |
| Presets | 4 (3 from the original, 1 added) |
| Knobs | 24 |
| ARM size (cross-built, `arm_size.sh`) | .text 32000 · .rodata 2260 · .data.rel.ro 96 · .data 6288 · .bss 5696 |

## Presets

| # | Name | Root | Sound |
|---|---|---|---|
| 0 | Kick2 | 36 | kettledrum-bodied kick: a fixed boom under a fundamental-dominant modal body |
| 1 | 808Sub | 36 | TR-808-style sub: boom pitch dive 160→45 Hz (`Dive`, `DiveTm`) |
| 2 | Kick | 36 | acoustic bass drum: swept boom (~90→55 Hz) plus beater thump and click |
| 3 | Boom | 36 | added — cinematic sub drop: 808Sub's dive, deeper (125→35 Hz, τ ≈ 69 ms) and three times as long (T60 ~2.3 s), struck by a big felt beater (a 4 ms contact and the head's 95 Hz punch) |

Boom has no counterpart in the original.  It runs on 808Sub's code path
(`dives_808()` in `synth_engine.h`: the boom follows the pitch envelope from
the strike on, and `DiveTm` stretches it), with its own 35 Hz floor in
`sweep_boom`; the Pitch knob does not move it (the booms are absolute Hz),
`Tune` does.

Its strike is a beater's **contact** (`brc::Contact`, voice_layers.h), not
the exciter's mallet: the mallet is an impulse through two one-poles, a
spike well under a millisecond with a flat spectrum, and on Boom — where
the boom then swells in over ~20 ms — it was heard alone, a digital tick
before the drum (the first 1 ms at full level, then 20-27 dB of gap).  Boom
mutes it (`mallet_gain` 0 in `kVoicing`) and strikes with a felt beater: a
4 ms force pulse (×1.3 longer, so darker, at the softest velocity), its
thud, a 95 Hz knock with a 70 ms T60 (the head's punch) and a touch of grain
while beater and head touch; `NzMix` ships 8 (was 25).  The share of the
first 40 ms above 800 Hz fell from −18 to −25 dB, the tail and the 36 Hz
pitch unchanged.  The original three leave `mallet_gain` 1 and `contact_ms` 0
(their code paths untouched: `run_equiv.sh` IDENTICAL).  Boom costs ~1,160
cycles per frame struck four times (`unit_cycles.sh`; 808Sub ~1,060; Kick2,
the one preset with a modal bank, ~1,410 since the bank's NEON path, from
~1,670).

At the knob values each preset ships with, the original three render **bit-identically** to
the same preset in the original `brachetti` — through the sequencer gate, MIDI
notes, stacked strokes, Program changes over ringing voices, Reset / Suspend,
pitch bend and every knob at its ends and in between (see Verification).

**Retuned by ear on the drumlogue.**  808Sub's `Dkay` now ships at 1800 and
Kick's at 1000 (both were 1950): each preset now plays what that knob
position played before (the knob keeps its old reference point, `kRetuned` in
`presets.h`), and the rest of the knob's travel sounds as it did.  So the two
now match the original with `Dkay` at those values, and only Kick2 matches it
at the shipped values: `run_equiv.sh` names 808Sub and Kick.

## Knobs

Pages 1-2 hold the **common knobs**: the same slots, names and meaning on all twelve Brachetti units.  Pages 3 onward hold this family's **dedicated knobs**.

| Page | | Knobs |
|---|---|---|
| 1 | common | `Program` · `Pitch` · `File` · `Action` |
| 2 | common | `Tone` · `Cutoff` · `Resnc` · `Gain` |
| 3 | dedicated | `Thump` · `Snap` · `VelThmp` · `VelSnap` |
| 4 | dedicated | `DiveTm` · `Punch` · `Dkay` · `Rel` |
| 5 | dedicated | `Weight` · `Click` · `Dive` · `Tune` |
| 6 | dedicated | `NzMix` · `NzRes` · `NzFltr` · `NzFltFrq` |

**What the panel shows.**  Every knob a Program change sets (`Gain` and every dedicated knob but `VelThmp`) is an offset on the panel: its middle is the instrument's own value, and its text shows the real value, the instrument's plus how far you moved it, and once you move it, the move too, signed, after the value: `1400+200` is 1400, 200 above the instrument's own (`36.1+0.1`, `20%-5`, `ClsTub+2`).  Where both do not fit the panel's 8 characters, the value loses its unit (`1.6k+0.8`), or only the move shows, in brackets (`(+0.25)`: `Click` shows this, its value taking 4 or 5 characters).  So after a `Program` turn, or a file loaded from it, the next page you open shows the new instrument's values: the drumlogue reads a unit's knob numbers back only after a preset or program load, but asks for a knob's text each time it draws it.  A knob you moved stays moved by as much across a `Program` turn, and a file loaded from `Program` takes the file's values as the instrument's, with the moves still on the panel on top: right after a save with knobs moved, loading that file shows `1600+200` where you saved 1400; turn the knob back to its value alone to hear the file as saved.  At the end of a knob's range the value stops while the move keeps counting (`2000+30`) ([Offset knobs](../../brachetti_common/README.md#offset-knobs)).

### Common knobs

| Knob | |
|---|---|
| `Program` | the instrument, then your eight files: turned onto a file, it loads it |
| `Pitch` | semitones from the preset's root (the booms are absolute Hz: Pitch moves Kick2's modal body and the roll-fusion note) |
| File | which of your eight files `Action` saves into: its number and name (`3 Kick2`), `Empty 3`, or `Bad3 jsn` (a file the unit refuses, and why) |
| Action | `Saved` · `Save?` · `--`, resting on `--`: turned down to `Saved`, it saves every knob into `File`'s file (`Err 28`: the write failed).  `Program` loads them: past the instruments come your eight files (`1 Kick2`, `Empty 2`, …), and turned onto one it plays the file's instrument with the file's values.  The unit has no presets ([The player's files](../../brachetti_common/README.md#the-players-files)).  These two slots held `Touch` and `Velocity`.  The unit plays two voices (where Poly shipped), and a Program change keeps within them (the instrument ringing out gives its voices up as the new one is struck); same-note strokes inside 80 ms fuse into one voice |
| `Tone` | tilt EQ |
| `Cutoff` / `Resnc` | master low-pass (0.1 kHz steps) and its Q |
| `Gain` | drive |

`Pitch`, `Tone`, `Cutoff`, `Resnc` and `VelThmp` are performance knobs the host owns: a Program change leaves them where they are.  `Gain` loads with the preset (it is part of its gain staging).  The common knobs are [`brachetti_common/common_knobs.h`](../../brachetti_common/common_knobs.h).

### Dedicated knobs

| Knob | Is | In this unit |
|---|---|---|
| `Thump` | `MlltRes` | the thump AMOUNT: a fast pitch-dropping mid punch over the boom (0 at the shipped value) |
| `Snap` | `MlltStif` | the thump's snap and pitch; below the shipped value it stretches the boom's onset (a felt-mallet "whoomp") |
| `VelThmp` | `VlMllRes` | velocity-weighted thump prominence: trades boom for punch (host-owned) |
| `VelSnap` | `VlMllStf` | velocity-weighted beater knock; down = rounder, weightier |
| `DiveTm` | **own** | how fast the pitch dive falls, ×¼ .. ×4: 808Sub's dive, Kick's 90 → 55 Hz sweep, Kick2's dive once `Dive` is up |
| `Punch` | **own** | the transient (see below): + a harder beater (its thump, a faster boom rise, the boom tightened after a 25 ms hit); − softer and slower (808Sub, which ships no onset, gets up to 30 ms) |
| `Dkay` | `Dkay` | boom decay length (coarse); also how fast AllNoteOff fades a voice |
| `Rel` | `Rel` | boom decay length (fine) |
| `Weight` | `Mterl` | boom body WEIGHT, down to silence at the floor (a thump-only kick with `Thump` up) |
| `Click` | `HitPos` | a beater click above the shipped value (the lower half is inert by design) |
| `Dive` | `Inharm` | pitch-dive depth: 808Sub's dive, Kick's sweep depth; up gives Kick2 a dive (up to +87 Hz) on top of spreading its body's overtones |
| `Tune` | `TubRad` | boom base tune (bigger shell = lower) |
| `NzMix / NzRes / NzFltr / NzFltFrq` | the noise knobs | the strike noise: level, envelope, filter mode and cutoff |

**Is** names the standard modal-engine knob a dedicated knob is (renamed where it does something specific here), or **own** for a knob of this family in that slot.  Every dedicated knob (but a host-owned one, which keeps its place across a Program change) loads with the preset, and is REFERENCE-ANCHORED on the value it shipped with: a preset plays its calibrated sound at its own knob positions, and only movement alters it.  The knobs this unit's own knobs replaced keep playing at each preset's shipped value, so every preset sounds exactly as it did.

### Punch: the transient shaper

`Punch` is a gain curve over each voice, started by its strike (a drum synth knows the sample its transient starts on, so nothing has to be detected).  **Up**, it is a harder beater: the first 25 ms pass untouched (the beater's thump and the boom's first cycle) and then the boom tightens (τ 40 ms), down to −15 dB at the top of the knob; the thump (the fast pitch-dropping punch around 115 Hz that `Thump` dials) comes in with it, up to `Thump`'s full amount at the top; and the boom rises faster.  The onset ramp keeps its voiced length: shortening it, as `Punch` first did, let the beater's raw click through (up to +15 dB at 2-9 kHz on Kick2), and the kick sounded struck by a stick (`constants.h`, `kKickPunch*`).  **Down**, the voice fades in from almost nothing over 2-20 ms: a rounder, softer strike.  At **0**, where every preset ships, it is off and the preset plays exactly as voiced.

It never boosts the attack.  The unit ends in a peak limiter that already takes 5-25 dB off its hard strikes and would take a boost straight back off; lowering what follows the strike is the contrast it cannot undo.  So more `Punch` is also a quieter part: raise the drumlogue's part level to compensate.  Measured at velocity 110, `Punch` +100 lowers the body by 13 dB from 120 ms on (4-6 dB over 30-120 ms) with the strike's peak unchanged; the 150-400 Hz thump rises 14 dB in Kick's first 5 ms and 808Sub's first 30, while Kick2 and Boom, which already strike with it, gain under 2 dB there; 2-9 kHz rises at most 2 dB (Boom's first 5 ms).  It is `brc::Punch`, shared by all nine units.

### Human touch, accent and ratchets

Every strike varies a little, as a player's does: velocity by up to ±6 %, level by up to ±0.6 dB and the hit position by up to ±0.05, drawn fresh on every hit, so a pattern on one note does not sound like one sample looped.  It has no knob: every strike takes the incoming velocity, with this touch.

**Accent.** Past velocity 102 a hit is an accent, more so the harder it is: at 127 it is up to 6 dB louder, brighter (Tone up to +6 for its ring), and its attack is driven into a soft clip for 10 ms where the limiter would otherwise turn the whole hit down — a smash, where before the limiter took most of a hard hit back. Below 102 only the touch varies a hit. The sequencer's accent sends a higher velocity, so an accented step does this.

**Ratchets and rolls.** A stroke on a drum that is still ringing joins its ring instead of restarting it: the ring keeps 70 % of its energy and the new stroke adds to it, so a roll builds as on a real drum (by about 3 dB at most) and never chokes. Strokes on the same note less than 100 ms apart (a ratchet) are glued: their attacks go through the same soft clip, so the limiter no longer ducks the ring at every stroke, the cut-up sound ratchets had.

### Knob review

The modal knobs had little to act on: `Partls` and `Model` only reached Kick2's small modal body and the noise band balance (under 1 dB on Kick2, nothing on 808Sub and Kick), and `Inharm` did nothing on Kick.  Their slots now hold `DiveTm` and `Punch`, and `Inharm` became `Dive`, a pitch dive on all three kicks.  The other knobs keep their roles under names that say what they do on a kick.  (`Pitch` still does not move 808Sub's or Kick's boom, whose pitch is absolute; `Tune` is their tuning.)

Measured with [`knob_liveness.py`](../../tools/brachetti_equiv/knob_liveness.py), which moves each knob to both ends on every preset and scores how much the sound changes.

## Build

```
build --drumlogue drumlogue/brachetti_split/brachetti_kick
```

(`--drumlogue` because the unit sits in `brachetti_split/`; `build drumlogue/brachetti_split`
builds all twelve family units, and the [`brachetti`](../../brachetti/README.md) unit plays
this family as one of its twelve presets.)

(see [the drumlogue README](../../README.md) for the Docker build environment).
The product is `brachetti_kick.drmlgunit`; copy it to the drumlogue's `Units/Synths`
folder.  Not yet tested on hardware.

## Verification

Equivalence with the original, bit-for-bit on the host:

```
cd ../../tools/brachetti_equiv && ./run_equiv.sh ../../brachetti_split/brachetti_kick
```

and the same comparison cross-built for the Cortex-A7 with NEON and
`-ffast-math`, run under qemu (float-rounding-level differences expected):

```
cd ../../tools/brachetti_equiv && ./arm_equiv.sh ../../brachetti_split/brachetti_kick --fuzz 20 --knob-points 1
```

### Known difference

Re-selecting **Kick** (the Program knob set to the preset that is already selected) while a Kick voice still rings: the original then writes a stray snare-wire level (0.03) from its preset table into the ringing voice.  This unit has no snare-wire layer, so the re-select changes nothing.  The equivalence scripts therefore never re-select that preset while it rings (`--avoid-reselect`).

## Code

| File | What it holds |
|---|---|
| `presets.h` | the presets (one row of knob values each), Kick2's membrane modal config, each preset's voicing (boom, thump, click, chirp, onset) and output trim |
| `voice.h` | one voice: the exciter, Kick2's modal bank, the boom and its pitch sweep, the beater thump, the beater click, the chirp and the onset ramp |
| `synth_engine.h` | the kick on the shared modal engine: the strike recipe, the kick's knob mappings and the per-sample voice |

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
