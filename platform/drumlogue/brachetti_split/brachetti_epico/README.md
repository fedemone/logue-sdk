# Brachetti Epico (`BrcEpico`)

> **Disclaimer:** Brachetti Epico is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

Cinematic ensemble drums: **one strike is a whole drum section.**  Up to six
drummers strike drums tuned a few cents apart, landing a few milliseconds
apart, over a diving sub boom and the room's air.  The other Brachetti
families play one instrument per strike; the "epic" sound of a trailer is
many players at once, which no preset of theirs can give (see
[the Brachetti family](../../tools/brachetti_equiv/README.md)).

**A prototype.**  It is a family unit of its own, built on the shared
library like the other twelve, but it is not yet one of the families the
all-in-one [`Brachetti`](../../brachetti/README.md) unit plays: it installs
next to it with its own unit id.  It joins Brachetti (as its 13th preset)
once it has passed a hardware test.  Not yet run on hardware.

| | |
|---|---|
| Unit name on the drumlogue | `BrcEpico` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x42724570` ('BrEp') |
| Engine | the modal engine (`ModalSynth`) with an ensemble voice: one 24-lane modal bank (4 modes × 6 players), a stick transient per player, a diving sub boom, the exciter's noise burst as the air |
| Presets | 5 |
| Knobs | 24 |
| ARM size (cross-built, `arm_size.sh`) | .text 18244 · .rodata 1468 · .data.rel.ro 100 · .data 11104 · .bss 292 |

## Presets

| # | Name | Root | Players · Spread · Detune | Sound |
|---|---|---|---|---|
| 0 | Taikos | 40 (82 Hz) | 5 · 36 ms · 12 ct | a taiko ensemble: five drums, a 48 Hz sub under them, T60 ~1.4 s |
| 1 | Odaikos | 33 (55 Hz) | 3 · 18 ms · 8 ct | three great drums, tight, felt sticks, the heaviest sub (38 Hz), ~1.8 s |
| 2 | WarToms | 50 (147 Hz) | 6 · 66 ms · 18 ct | six war toms, loose and tuned well apart, bright sticks, little sub |
| 3 | Impact | 36 (65 Hz) | 2 · 5 ms · 6 ct | the trailer hit: two drums as one, the deepest sub dive (126 → 36 Hz), a burst of bright air |
| 4 | Thunder | 31 (49 Hz) | 6 · 120 ms · 24 ct | six low drums over 120 ms: a rolling rumble, ~2.2 s |

Levels are gain-staged like every Brachetti unit (`kOutTrim`, `preset_probe
calib`): each preset's body sits on the same target into the limiter.
Measured on the host at velocity 127 (`-60 dB` time, dominant frequency):
Taikos 1.41 s / 83 Hz, Odaikos 1.84 s / 55 Hz, WarToms 0.68 s / 148 Hz,
Impact 1.21 s / 65 Hz, Thunder 2.16 s / 49 Hz.  The players land where the
spread puts them: the stick transients of one Taikos strike peak at 4, 8, 14
and 32 ms, WarToms' at eight points over 98 ms, Thunder's over 118 ms.

## How a strike plays

- **The lead** (player 0) strikes at once: the exciter's mallet and the
  preset's drum, a four-mode membrane (DeepBs' ratios, 1 : 1.59 : 2.14 :
  2.90), struck and shaped by every modal knob exactly as on BrcTom.
- **The other players** ring the same struck drum — its modes read back from
  the bank (k = 2 cos w), so every knob's shaping is kept — each retuned by
  its share of `Detune` (`kPlayerDetune`: +0.8, −0.6, +0.35, −1, +0.55 of
  it), at its loudness (`kPlayerVel`: 0.74-0.93 of the lead), landing at its
  place in `Spread` (`kPlayerTime`: not evenly spaced — an even spread reads
  as a flam or a roll, an uneven one as several people).  Each strike varies
  every player's timing and loudness a little (`time_jitter`, `vel_jitter`
  per preset), from the voice's own xorshift32, reset with the unit: a
  render is the same every time.  Each player has its own stick transient.
- **The sub**: a sine boom diving from (`sub_hz` + `dive_hz`) to `sub_hz`
  down a pitch envelope, following the played note from the preset's root.
- **The air**: the exciter's noise burst (`NzMix`, `NzFltFrq`), with a long
  release (each preset's fixed `Rel`, 18-20) so it outlives the sequencer's
  instant gate-off.

## Knobs

Pages 1-2 hold the **common knobs**: the same slots, names and meaning on
all Brachetti units.  Pages 3 onward hold this family's **dedicated knobs**.

| Page | | Knobs |
|---|---|---|
| 1 | common | `Program` · `Pitch` · `Poly` · `Velocity` |
| 2 | common | `Tone` · `Cutoff` · `Resnc` · `Gain` |
| 3 | dedicated | `MlltRes` · `MlltStif` · `VlMllRes` · `VlMllStf` |
| 4 | dedicated | `Players` · `Spread` · `Dkay` · `Punch` |
| 5 | dedicated | `Mterl` · `HitPos` · `Inharm` · `TubRad` |
| 6 | dedicated | `NzMix` · `Detune` · `Sub` · `NzFltFrq` |

`Poly` is 2 by default, as on every Brachetti unit; here a voice is a whole
ensemble, so `Poly` 2 is two sections.

| Knob | Is | In this unit |
|---|---|---|
| `MlltRes`, `MlltStif`, `VlMllStf`, `Dkay`, `Mterl`, `HitPos`, `Inharm`, `TubRad` | standard | the drum, as on the modal units — every player's (they ring the lead's struck drum); `Dkay` also sets the sub's length, `TubRad` its weight |
| `VlMllRes` | standard (host-owned) | velocity → a faster attack of the air |
| `Players` | **own** (Partls' slot) | 1-6 drummers.  The level is kept in power around the preset's own count (more players = denser, not louder) |
| `Spread` | **own** (Model's slot) | how far apart they land, 0-120 ms (shown in ms) |
| `Punch` | **own** (Rel's slot) | the shared transient shaper (`brc::Punch`, hold 10 ms, body τ 40 ms) |
| `Detune` | **own** (NzRes' slot) | how far the drums are tuned apart, 0-40 cents (shown in cents) |
| `Sub` | **own** (NzFltr's slot) | the sub's level around the preset's own: down to silence at 0 (quadratic), up to 2^(2Δ) |
| `NzMix`, `NzFltFrq` | standard | the air's level and colour |

**Own** marks a knob of this family.  The standard knob it displaced plays
at each preset's shipped value (`fixed_knob`: `kShippedPartls`, the
Drumhead model, `kShippedRel`, `kShippedNzRes`, LP): every preset plays as
voiced.  Every dedicated knob (but the host-owned one) loads with the
preset and is REFERENCE-ANCHORED on its shipped value.

Measured with [`knob_liveness.py`](../../tools/brachetti_equiv/knob_liveness.py)
(octave bands from 150 Hz): every knob live on every preset but these, which
the tool cannot see — `Sub` (it lives under 150 Hz: on Taikos, 0 / 50 / 100
puts the 20-70 Hz band at −15 / −6 / −2 dB against 70-300 Hz), `Detune` (it
changes how the drums beat, not the bands' energy) and `NzMix` / `NzFltFrq`
on the presets whose air is quiet (Taikos, WarToms, Thunder: NzMix 100 still
adds +4.5 dB of 0.8-8 kHz on Taikos).

## The CPU budget

A voice is up to six drums, so it is heavier than a modal unit's: measured
with [`unit_cycles.sh`](../../tools/brachetti_equiv/unit_cycles.sh)
(estimated Cortex-A7 cycles per frame; BrcKernel's Timpani struck twice,
~2,080, is known to run on the drumlogue, and ~3,366 once stopped its
audio):

| Case | cycles |
|---|---|
| Taikos ×2 (Poly 2, the default) | ~1,030 |
| Taikos ×4 (Poly 4) | ~1,960 |
| WarToms / Thunder ×4 | ~2,180 / ~2,210 |
| ×4, Program change while they ring, ×4 again (worst: WarToms ↔ Thunder) | ~2,560 |
| for scale: BrcTom DeepBs ×4 | ~1,460 |

The first build gave each player a `brc::ModalBank` of its own: a voice cost
~1,000, four voices ~3,700-4,000, past the limit.  Nearly all of it was the
banks' per-sample bookkeeping, so the players' modes now ring as ONE bank of
24 lanes stepped four at a time (`EnsembleBank`, `voice.h`, NEON on the
drumlogue): a voice ~550.  The ring-over budget is `ModalSynth`'s (one Poly
across the two copies); `ring_budget_check.sh` passes.

## Build

```
build --drumlogue drumlogue/brachetti_split/brachetti_epico
```

(`build drumlogue/brachetti_split` builds it with the twelve family units.)
The product is `brachetti_epico.drmlgunit`; copy it to the drumlogue's
`Units/Synths` folder (see [the drumlogue README](../../README.md) for the
Docker build environment).

## Verification

BrcEpico has no counterpart in the original, so it is checked against
itself and by the family's tools:

- `ring_budget_check.sh`, `multi_load.sh`, `lib_uses.py --check` and
  `arm_size.sh` (no shared symbols) include it.
- The ARM build (NEON, `-ffast-math`, under qemu) renders every preset as the
  host build does within −103 dB (worst, Thunder; float rounding).
- After a change, render the presets before and after (`preset_probe
  render`) and compare; after a voicing change re-run `preset_probe calib`
  and update `kOutTrim`.

## Code

| File | What it holds |
|---|---|
| `presets.h` | the knob layout (the five own knobs), the presets, their drums (`kModalConfigs`), voicing (`kVoicing`), the ensemble's shape (`kPlayerTime`, `kPlayerDetune`, `kPlayerVel`) and trims |
| `voice.h` | one voice: `EnsembleBank` (the players' drums), the sticks, the sub, the humanising generator |
| `synth_engine.h` | the strike (`strike_players`, `strike_sub`), the players landing, the per-sample voice |

The parts every Brachetti unit shares — the modal engine, the knob helpers,
the master stage, the voice layers — are in
[`brachetti_common`](../../brachetti_common/README.md).  BrcEpico adds
nothing there: its ensemble bank is its own layer.
