# Brachetti World (`BrcWorld`)

> **Disclaimer:** Brachetti World is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

The ninth unit of the [Brachetti family](../../tools/brachetti_equiv/README.md),
for the instruments no other family engine can make: the cuíca, the
berimbau, the balafon, the riq, the pandeiro, the shekere and the rainstick.
It is the family's shared modal engine (`brachetti_common/modal_synth.h`)
plus five layers of its own, each switched on by a preset's table.  Unlike
the other eight it was not split from the original `brachetti`: its presets
were voiced after the [Pelle e Legno](../../pelle_legno/) samples.

| | |
|---|---|
| Unit name on the drumlogue | `BrcWorld` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x42725764` ('BrWd') |
| Engine | modal bank + friction voice, wire, buzz, jingles, particles |
| Presets | 9 |
| Knobs | 24 (the modal units' layout) |
| ARM size (cross-built, `arm_size.sh`) | .text 34184 · .rodata 4516 · .data.rel.ro 116 · .data 40 · .bss 49184 |

**See also [BrcCordiera](../brachetti_cordiera/README.md)**: this unit's berimbau wire made stiff (the berimbau samples' upper partials run sharp; this unit's wire is harmonic), tuned through its loss filter (here it plays 8 cents flat at the root, flatter higher up) and able to bend, for instruments of its own — a marranzano, a spring drum, a gopichand.

## Presets

| # | Name | Root | Layers | Sound | Voiced after |
|---|---|---|---|---|---|
| 0 | Cuica | 69 | friction | cuica: the stick-slip voice, the thumb bending it up and back (the 'laugh') | `031_Cuica.wav` |
| 1 | Berimbu | 46 | wire | berimbau: a struck steel wire, its gourd swung away and back -- the 'wah' | `060_Berimbau.wav` |
| 2 | BerimHi | 48 | wire | berimbau with the coin pressed on the wire: a whole tone up, shorter | `061_BerimbauHi.wav` |
| 3 | BalafnC | 60 | bank + buzz | balafon, C4: a rosewood bar over a gourd with a buzzing mirliton | `057_BalafonC4.wav` |
| 4 | BalafnG | 67 | bank + buzz | balafon, G4 | `058_BalafonG4.wav` |
| 5 | Riq | 63 | bank + jingles | riq: a finger 'tek' on the small head, five pairs of brass jingles bouncing | `022_Riq.wav` |
| 6 | Pandeir | 53 | bank + jingles | pandeiro: the thumb on the edge, then the cupped platinelas | `030_Pandeiro.wav` |
| 7 | Shekere | 54 | bank + particles | shekere: the heel on the gourd's base, the bead net thrown | `038_ShekereHit.wav` |
| 8 | Rainstk | 72 | particles | rainstick: pebbles cascading through the thorns of a dried cactus tube | `040_Rainstick.wav` |

## The layers

All in `voice.h`; each is idle until its level in the preset's voicing row
is above 0, and its pitched frequencies follow the played note from the
preset's root (so `Pitch` and MIDI notes transpose them).

| Layer | What it models | How |
|---|---|---|
| **Friction** | the cuíca: a wet cloth rubbed along a stick fixed to the head, which drives it by stick-slip | a band-limited (polyBLEP) sawtooth whose pitch two S-curves (`brc::GlideCurve`) bend up and back — the thumb pressing, then releasing — through two head formants, with a little rubbing noise |
| **Wire** | the berimbau: a steel wire struck by a thin stick, its gourd swung away from the belly and back | a Karplus-Strong loop (one-pole loss, linear-interpolated period) struck by a Hann-windowed noise burst, under a gourd resonance swept up and back by two S-curves |
| **Buzz** | the balafon's mirliton (a spider-egg-case membrane on the gourd) rattling against the vibrating air | noise gated by how far the modal bank's own output rises above a fraction of its level at the strike, ringing a resonance: it buzzes at the bar's period and dies before the tone |
| **Jingles** | the riq's and pandeiro's pairs of brass discs | five pairs, three plate modes each drawn at every strike from the preset's band; each pair is struck by an impulse when its discs meet and bounces every few ms, quieter each time, with a short noise scrape beside it |
| **Particles** | the shekere's bead net, the rainstick's pebbles | random collisions under an attack / hold / decay envelope, each a short noise click through two shell resonances (PhISEM-style, after Perry Cook) |

A voice whose layer is still building up (the rainstick's pebbles start
slowly) is not retired by the family's level squelch while the layer plays.

## The human touch

No two strikes are the same, as with a player: every strike varies, by
triangular draws from the engine's `brc::HumanTouch` (small deviations
common, the extremes rare), always on —

| | range | on |
|---|---|---|
| velocity | ±6 % | louder and brighter together (the exciter's shape, the bank, every layer) |
| level | ±0.6 dB | the voice's output |
| hit position | ±0.05 of HitPos's travel | the modal bank's balance (`brc::nudge_hit_pos`, HitPos's own mapping) |

Zero-mean, so the trims still hold (`preset_probe calib` measures the first
strike after boot, a single draw).  One generator per engine, never reset: a
fresh unit renders the same every time, a performance does not repeat from
one play to the next.  Eight strikes at velocity 110 (RMS and spectral
centroid of each hit's first 100 ms, before → after): BalafnC 0.01 → 0.9 dB
and 0 → 2.9 %; Pandeir 0.4 → 0.6 dB; the Cuica's level is held by the
limiter (0.1 dB); the Riq, Pandeiro and Rainstick already varied by nature
(their jingles and pebbles are random).  CPU unchanged (`unit_cycles.sh`).

## Knobs

Pages 1-2 hold the **common knobs**: the same slots, names and meaning on all twelve Brachetti units.  Pages 3 onward hold this family's **dedicated knobs**.

| Page | | Knobs |
|---|---|---|
| 1 | common | `Program` · `Pitch` · `File` · `Action` |
| 2 | common | `Tone` · `Cutoff` · `Resnc` · `Gain` |
| 3 | dedicated | `MlltRes` · `MlltStif` · `Rattle` · `VlMllStf` |
| 4 | dedicated | `Partls` · `Model` · `Dkay` · `Punch` |
| 5 | dedicated | `Mterl` · `HitPos` · `Inharm` · `TubRad` |
| 6 | dedicated | `NzMix` · `NzRes` · `NzFltr` · `NzFltFrq` |

**What the panel shows.**  Every knob a Program change sets (`Gain` and every dedicated knob) is an offset on the panel: its middle is the instrument's own value, and its text shows the real value, the instrument's plus how far you moved it, and once you move it, the move too, signed, after the value: `1400+200` is 1400, 200 above the instrument's own (`36.1+0.1`, `20%-5`, `ClsTub+2`).  Where both do not fit the panel's 8 characters, the value loses its unit (`1.6k+0.8`), or only the move shows, in brackets (`(+0.25)`: `HitPos` shows this, its value taking 4 or 5 characters).  So after a `Program` turn, or a file loaded from it, the next page you open shows the new instrument's values: the drumlogue reads a unit's knob numbers back only after a preset or program load, but asks for a knob's text each time it draws it.  A knob you moved stays moved by as much across a `Program` turn, and a file loaded from `Program` takes the file's values as the instrument's, with the moves still on the panel on top: right after a save with knobs moved, loading that file shows `1600+200` where you saved 1400; turn the knob back to its value alone to hear the file as saved.  At the end of a knob's range the value stops while the move keeps counting (`2000+30`) ([Offset knobs](../../brachetti_common/README.md#offset-knobs)).

### Common knobs

| Knob | |
|---|---|
| `Program` | the instrument, then your eight files: turned onto a file, it loads it |
| `Pitch` | semitones from the preset's root: the bank and every pitched layer (the cuica, the wire, the mirliton, the jingles' band, the beads' resonances) follow the played note |
| File | which of your eight files `Action` saves into: its number and name (`3 Kick2`), `Empty 3`, or `Bad3 jsn` (a file the unit refuses, and why) |
| Action | `Saved` · `Save?` · `--`, resting on `--`: turned down to `Saved`, it saves every knob into `File`'s file (`Err 28`: the write failed).  `Program` loads them: past the instruments come your eight files (`1 Kick2`, `Empty 2`, …), and turned onto one it plays the file's instrument with the file's values.  The unit has no presets ([The player's files](../../brachetti_common/README.md#the-players-files)).  These two slots held `Touch` and `Velocity`.  The unit plays two voices (where Poly shipped), and a Program change keeps within them (the instrument ringing out gives its voices up as the new one is struck); every strike stacks |
| `Tone` | tilt EQ |
| `Cutoff` / `Resnc` | master low-pass (0.1 kHz steps) and its Q |
| `Gain` | drive |

`Pitch`, `Tone`, `Cutoff` and `Resnc` are performance knobs the host owns: a Program change leaves them where they are.  `Gain` loads with the preset.  The common knobs are [`brachetti_common/common_knobs.h`](../../brachetti_common/common_knobs.h).

### Dedicated knobs

The modal engine's knobs act on the bank and the exciter as on the other modal units (see [BrcTom's README](../brachetti_tom/README.md#knobs)): on the balafons, riq, pandeiro and shekere.  Six of them also move **the layers**, each with the meaning it already has on the bank, and `Rattle`, a knob of BrcWorld's own in `VlMllRes`' slot, moves only the layers.  That is what makes them useful on Cuica, Rainstk and the berimbaus, which have no bank and almost no exciter.  At the preset's shipped value each mapping is a factor of exactly 1 (`Rattle` ships 0), so a preset sounds as voiced until a knob moves:

| Knob | On the layers | Up turns it |
|---|---|---|
| `Dkay` | **length**: the cuica's stroke (hold, decay, the thumb's timing); the wire's ring and the gourd's swing; the jingles' ring and the spread of their bounces; the beads' cascade (the rainstick's fall) | longer |
| `Inharm` | **bend**: the cuica's rise and fall, the depth of the berimbau gourd's wah | deeper |
| `TubRad` | **body**: the cuica's formants, the gourd, the shells, the mirliton, the jingles' band | lower: a bigger body |
| `Mterl` | **material**: the wire's brightness, the beads' click length, the cuica stick's rub noise | brighter, drier |
| `MlltStif` | **density**: the beads' collision rate, the jingles' bounce speed; the attack of the cuica's stroke and of the berimbau's stick | denser, harder |
| `MlltRes` | **presence**: the layers' level, as it is the bank's | louder |
| `Rattle` | **contact noise**: the balafons' mirliton buzz (it buzzes from a lower level), the jingles' clash (louder, longer), the beads' and the wire's dry contact (added where a preset ships none), the cuica stick's rub | rattlier; down cleaner (×¼ .. ×4) |

(`Rel`, a second and finer ring length beside `Dkay`, gave its slot to `Punch`; it plays at each preset's shipped value.)

`Inharm` has nothing to bend on the riq, the pandeiro, the shekere and the rainstick (jingles and beads have no glide).  `Partls`, `Model`, `VlMllStf` and `HitPos` act on the bank and the exciter only, so they do nothing on Cuica, the berimbaus and Rainstk.

### Punch: the transient shaper

`Punch` is a gain curve over each voice, started by its strike (a drum synth knows the sample its transient starts on, so nothing has to be detected).  **Up**, the first 5 ms pass untouched and then the body drops (τ 15 ms), down to −15 dB at the top of the knob.  **Down**, the voice fades in from almost nothing over 2-20 ms: a rounder, softer strike.  At **0**, where every preset ships, it is off and the preset plays exactly as voiced.

It never boosts the attack.  The unit ends in a peak limiter that already takes 5-25 dB off its hard strikes and would take a boost straight back off; lowering what follows the strike is the contrast it cannot undo.  So more `Punch` is also a quieter part: raise the drumlogue's part level to compensate.  Measured at velocity 110, `Punch` +100 lowers the body by 11-15 dB with the strike's peak unchanged.  It is `brc::Punch`, shared by all nine units.

### Human touch, accent and ratchets

Every strike varies a little, as a player's does: velocity by up to ±6 %, level by up to ±0.6 dB and the hit position by up to ±0.05, drawn fresh on every hit, so a pattern on one note does not sound like one sample looped.  It has no knob: every strike takes the incoming velocity, with this touch.

**Accent.** Past velocity 102 a hit is an accent, more so the harder it is: at 127 it is up to 6 dB louder, brighter (Tone up to +6 for its ring), and its attack is driven into a soft clip for 10 ms where the limiter would otherwise turn the whole hit down — a smash, where before the limiter took most of a hard hit back. Below 102 only the touch varies a hit. The sequencer's accent sends a higher velocity, so an accented step does this.

**Ratchets and rolls.** Each stroke takes the next voice, as before, so a roll rings each stroke out; a stroke that lands on a voice still ringing the same note (a fast ratchet, or the round-robin wrapping onto it) joins its ring instead of restarting it — the ring keeps 70 % of its energy and the new stroke adds to it. Strokes on the same note less than 100 ms apart (a ratchet) are glued: their attacks go through the same soft clip, so the limiter no longer ducks the ring at every stroke, the cut-up sound ratchets had.

### Knob review

`VlMllRes` (velocity → noise-attack speed) did nothing on any preset: the layers have no noise attack for it to speed up, and the bank presets ship little noise.  Its slot is now `Rattle`.  `Pitch` did not reach the rainstick at all, and moved only the bank of the riq, pandeiro and shekere: the jingles, beads and mirliton now follow the played note too (at the root, nothing changes).  Measured with [`knob_liveness.py`](../../tools/brachetti_equiv/knob_liveness.py), which moves each knob to both ends on every preset and scores how much the sound changes.

## How the presets were voiced

As BrcTom's added presets ([its README](../brachetti_tom/README.md#how-the-added-presets-were-voiced)):
`tools/brachetti_equiv/match_samples.py match_specs.py world` walks each
preset's free values downhill against its Pelle e Legno sample (energy over
time, band balance, 40 dB decay, strongest partial and, on the cuíca, the
pitch track), comparing the voice before the master limiter; trims by the
family's body-target method (`preset_probe calib` reprints them).

Measured, preset vs sample (velocity 110, sequencer gate):

| Preset | t40, ms | strongest partial, Hz | note |
|---|---:|---:|---|
| Cuica | 375 / 380 | 746 / 744 | pitch track 488/685/747/673 vs 501/679/743/674 Hz |
| Berimbu | 425 / 420 | 467 / 589 | band balance matches; the gourd peak sits lower |
| BerimHi | 240 / 215 | 525 / 531 | |
| BalafnC | 385 / 370 | 261 / 261 | |
| BalafnG | 365 / 360 | 392 / 392 | |
| Riq | 150 / 150 | 3067 / 5950 | jingles in the right band, their strongest mode lower |
| Pandeir | 140 / 135 | 175 / 366 | the head leads where the sample's jingles do |
| Shekere | 125 / 155 | 185 / 171 | |
| Rainstk | 955 / 925 | 4016 / 4087 | |

## Build

```
build --drumlogue drumlogue/brachetti_split/brachetti_world
```

(`--drumlogue` because the unit sits in `brachetti_split/`; `build drumlogue/brachetti_split`
builds all twelve family units, and the [`brachetti`](../../brachetti/README.md) unit plays
this family as one of its twelve presets.)

(see [the drumlogue README](../../README.md) for the Docker build environment).
The product is `brachetti_world.drmlgunit`; copy it to the drumlogue's
`Units/Synths` folder.  Not yet tested on hardware; its CPU per block has not
been measured on ARM (`arm_cpu.sh` needs qemu).

## Code

| File | What it holds |
|---|---|
| `presets.h` | the presets, their modal banks and each one's layer settings and output trim |
| `constants.h` | the family's constants: the human touch's ranges (`kTouch*`) |
| `voice.h` | one voice: the exciter, the modal bank and the five layers |
| `synth_engine.h` | the strike (the human touch, then each layer set up from the table) and the per-sample voice; the wires' delay lines |

Shared with the other units: [`brachetti_common`](../../brachetti_common/)
(`modal_synth.h` is the engine; `GlideCurve` the S-curve the friction voice
and the gourd use).
