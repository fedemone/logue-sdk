# Brachetti Epico (`BrcEpico`)

> **Disclaimer:** Brachetti Epico is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

Cinematic ensemble drums: **one strike is a whole drum section.**  Up to six
drummers strike drums tuned a few cents apart, landing a few milliseconds
apart, over a diving sub boom and a little of the room's air.  The other
Brachetti families play one instrument per strike; the "epic" sound of a
trailer is many players at once, which no preset of theirs can give (see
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
| Engine | the modal engine (`ModalSynth`) with an ensemble voice: one 24-lane modal bank (4 modes × 6 players), a stick (`brc::Contact`) per player, a diving sub boom, the exciter's noise burst as the air |
| Presets | 5 |
| Knobs | 24 (`Poly` 1-3) |
| ARM size (cross-built, `arm_size.sh`) | .text 19468 · .rodata 1528 · .data.rel.ro 100 · .data 13280 · .bss 292 |

## Presets

| # | Name | Root | Players · Spread · Detune | Sound |
|---|---|---|---|---|
| 0 | Taikos | 40 (82 Hz) | 5 · 36 ms · 12 ct | a taiko ensemble: hardwood bachi (1.2 ms contacts, a 700 Hz knock), a 48 Hz sub, T60 ~1.5 s |
| 1 | Odaikos | 33 (55 Hz) | 3 · 18 ms · 8 ct | three great drums, tight, big wrapped bachi (2.2 ms), the heaviest sub (38 Hz), ~1.7 s |
| 2 | WarToms | 50 (147 Hz) | 6 · 66 ms · 18 ct | six war toms, loose and tuned well apart, sticks (0.8 ms, a 1.1 kHz knock), little sub |
| 3 | Impact | 36 (65 Hz) | 2 · 5 ms · 6 ct | the trailer hit: two drums as one, a felt beater (3 ms), the deepest sub dive (126 → 36 Hz), a short dark burst of air |
| 4 | Thunder | 31 (49 Hz) | 6 · 120 ms · 24 ct | six low drums over 120 ms under soft mallets (4 ms): a rolling rumble, ~1.8 s |

Levels are gain-staged like every Brachetti unit (`kOutTrim`, `preset_probe
calib`): each preset's body sits on the same target into the limiter.
Measured on the host at velocity 127 (`-60 dB` time, dominant frequency):
Taikos 1.46 s / 83 Hz, Odaikos 1.74 s / 55 Hz, WarToms 0.81 s / 148 Hz,
Impact 1.30 s / 65 Hz, Thunder 1.84 s / 49 Hz.  The players land where the
spread puts them: one Taikos strike's sticks peak at 6, 10, 14 and 24 ms,
WarToms' at a dozen points over 106 ms, Thunder's over 128 ms.

## How a strike plays

- **The lead** (player 0) strikes at once: the preset's drum, a four-mode
  membrane (DeepBs' ratios, 1 : 1.59 : 2.14 : 2.90), struck and shaped by
  every modal knob exactly as on BrcTom.
- **The other players** ring the same struck drum — its modes read back from
  the bank (k = 2 cos w), so every knob's shaping is kept — each retuned by
  its share of `Detune` (`kPlayerDetune`: +0.8, −0.6, +0.35, −1, +0.55 of
  it), at its loudness (`kPlayerVel`: 0.74-0.93 of the lead), landing at its
  place in `Spread` (`kPlayerTime`: not evenly spaced — an even spread reads
  as a flam or a roll, an uneven one as several people).
- **Every player's stick** is a `brc::Contact`: a force pulse lasting the
  contact time (per preset, 0.8-4 ms; a softer strike touches longer, so it
  is darker by itself), sounded as its thud, a short knock (the wood and the
  slap of skin: 280 Hz-1.1 kHz, T60 10-30 ms) and a little grain only while
  stick and head touch.  The exciter's own mallet — an impulse well under a
  millisecond, heard as a digital tick — is not heard.
- **The sub**: a sine boom diving from (`sub_hz` + `dive_hz`) to `sub_hz`
  down a pitch envelope, following the played note from the preset's root.
- **The air**: the exciter's noise burst (`NzMix`, `NzFltFrq`), dark (low-
  passed at 1-2 kHz, 600 Hz on Thunder) and short (each preset's fixed `Rel`,
  18-19: ~20-40 ms after the sequencer's instant gate-off).  It is a hint of a
  room, not the room: put the part through the drumlogue's reverb
  (NeonLabirinto, LuceAlNeon) for the space.

### Why the strike changed

The first build was heard as "noisy, artificial" on every hit.  Measured: on
Taikos the band above 800 Hz sat 4-16 dB under the whole signal for the
first 20 ms and above 2.5 kHz for 31 ms — five white-noise stick bursts
(each ringing ~30 ms) plus a long white air burst, and the mallet's tick.
With the contact sticks and the darker, shorter air (velocity 127; share of
the first 40 ms above 800 Hz, and how long the band above 2.5 kHz stays
within 20 dB of its peak):

| | before | now |
|---|---|---|
| Taikos | −12.5 dB, 31 ms | −18.1 dB, 12 ms |
| Odaikos | −21.9 dB, 13 ms | −21.1 dB, 8 ms |
| WarToms | −15.3 dB, 38 ms | −15.7 dB, 20 ms |
| Impact | −14.6 dB, 40 ms | −23.4 dB, 17 ms |
| Thunder | −18.7 dB, 7 ms | −23.3 dB, 3 ms |

A reverb or a short delay inside the unit would have blurred the hiss into a
room rather than removed it, at the cost of a delay line per engine copy;
the drumlogue's reverb bus does the room far better.

## The human touch

Always on, from the engine's `brc::HumanTouch` (one generator per engine,
never reset: a fresh unit renders the same every time, a performance does
not repeat from one play to the next).  Every strike varies, by triangular
draws (small deviations common, the extremes rare):

| | range | on |
|---|---|---|
| the section's velocity | ±6 % | louder and brighter together, as a harder hand |
| the section's level | ±0.5 dB | the voice's output |
| where the section lands | ±0.04 of HitPos's travel | the struck drum's mode balance (`brc::nudge_hit_pos`) |
| each player's hit position | ±0.06 more | each player's drum |
| each player's loudness | ±5-18 % (`vel_jitter`) | each player's drum and stick |
| each player's timing | ±2-10 % of its place (`time_jitter`) | when it lands |

The timing stays small on purpose.  The players' drums are only cents apart,
so their landing times decide whether their fundamentals add or cancel for
the whole first ~300 ms: at ±30 % (as first voiced) one strike could be 6 dB
louder than the next (Taikos, RMS over 10-300 ms, eight strikes).  Now
(eight isolated strikes at velocity 127): Taikos varies 1.3 dB, Odaikos 1.0,
WarToms 2.1 (±2 %: its 147 Hz cycle is the shortest), Impact 0.7, Thunder
0.5; the peaks within 0.3 dB.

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

`Poly` runs 1-3, 2 by default: a voice is a whole section, and the CPU stops
it at three (below).  The engine clamps it too, so a host that passes 4
(Brachetti's common slot) gets three.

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
(octave bands from 150 Hz) on the first build: every knob live on every
preset but these, which the tool cannot see — `Sub` (it lives under 150 Hz:
on Taikos, 0 / 50 / 100 puts the 20-70 Hz band at −15 / −6 / −2 dB against
70-300 Hz), `Detune` (it changes how the drums beat, not the bands' energy)
and `NzMix` / `NzFltFrq` where the air is quiet; with the air now short, turn
`NzMix` up for more of it.

## The CPU budget

A voice is up to six drums, so it is heavier than a modal unit's: measured
with [`unit_cycles.sh`](../../tools/brachetti_equiv/unit_cycles.sh)
(estimated Cortex-A7 cycles per frame; BrcKernel's Timpani struck twice,
~2,080, is known to run on the drumlogue, and ~3,366 once stopped its
audio):

| Case | cycles |
|---|---|
| Taikos ×2 (Poly 2, the default) | ~970 |
| WarToms / Thunder ×3 (Poly 3, the most) | ~1,560 / ~1,780 |
| ×3, Program change while they ring, ×3 again (worst: WarToms → Thunder) | ~2,050 |
| for scale: BrcTom DeepBs ×4 | ~1,460 |

The first build gave each player a `brc::ModalBank` of its own: a voice cost
~1,000, four voices ~3,700-4,000, past the limit.  The players' modes now
ring as ONE bank of 24 lanes stepped four at a time (`EnsembleBank`,
`voice.h`, NEON on the drumlogue): a voice ~550.  At Poly 4 the worst
ring-over was ~2,560; Poly stops at 3, which brings it to ~2,050.  The
ring-over budget is `ModalSynth`'s (one Poly across the two copies);
`ring_budget_check.sh` passes (at most 3 live voices).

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
- The ARM build (NEON, `-ffast-math`, under qemu) renders every preset, four
  strikes each, as the host build does within −116 dB.
- After a change, render the presets before and after (`preset_probe
  render`) and compare; after a voicing change re-run `preset_probe calib`
  and update `kOutTrim`.  calib measures the first strike after boot, which
  the human touch varies a little (≤ ~1 dB, above).

## Code

| File | What it holds |
|---|---|
| `presets.h` | the knob layout (the five own knobs), the presets, their drums (`kModalConfigs`), voicing (`kVoicing`: the sub, the sticks, the players' jitter), the ensemble's shape (`kPlayerTime`, `kPlayerDetune`, `kPlayerVel`), the human touch's ranges (`kTouch*`) and trims |
| `voice.h` | one voice: `EnsembleBank` (the players' drums), the sticks, the sub |
| `synth_engine.h` | the Poly cap, the strike (the human touch, `strike_players`, `strike_sub`), the players landing, the per-sample voice |

The parts every Brachetti unit shares — the modal engine, the knob helpers,
the master stage, the voice layers (`Contact` and `HumanTouch` among them) —
are in [`brachetti_common`](../../brachetti_common/README.md).  The ensemble
bank is this unit's own layer.
