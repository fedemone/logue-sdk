# Brachetti (all twelve families in one unit)

> **Disclaimer:** Brachetti is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../README.md#disclaimer) for full terms.

Physical-modelling percussion: the twelve Brachetti instrument families —
120 instruments — in **one** drumlogue synth unit.  The drumlogue holds only
so many units, so this is the one to install for the whole set; the twelve
single-family units it is built from stay available in
[`brachetti_split`](../brachetti_split/) for anyone who wants just one family.

- **The unit's presets are the families.**  Pick one in the drumlogue's
  preset list (where the unit is chosen) and its instruments are on the
  `Program` knob, which then shows the instrument actually playing (Kick2,
  Djambe, Marmba, …).  The drumlogue shows the preset name only in that list,
  so the family is not on the panel while you play; the table below is where
  the families are written down.
  After the twelve families come eight more presets, your own files
  (`1 Kick2`, `Empty 2`, …): `File` and `Action` on page 1 save every knob
  and the family into one, and selecting it loads them back
  ([The player's files](../brachetti_common/README.md#the-players-files)).
- **Every family plays exactly as its own unit.**  The engines are the
  family units' code, compiled in unchanged (`families.h`), and
  [`brachetti_check.sh`](../tools/brachetti_equiv/brachetti_check.sh) checks
  that every instrument, at every knob setting it tries, renders bit for bit
  as in the family unit (below).

| | |
|---|---|
| Unit name on the drumlogue | `Brachetti` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x4272416C` ('BrAl') — a new id, so it installs next to the twelve family units and to the original 40-preset `Brachetti` ('Reso') |
| Presets | 12, one per family, then the player's 8 files |
| Instruments | 120, on `Program` |
| Knobs | 24 |
| ARM size (cross-built, `arm_size.sh`) | .text 193,580 · .rodata 99,104 · .data.rel.ro 3,220 · .data 55,536 · .bss 365,216 (every engine twice: *Ringing on*; per-sample code inlined in every family: *The CPU budget*) |

## The presets: one per family

| # | Preset (family) | Single-family unit | Instruments on `Program` |
|---|---|---|---|
| 0 | Kick | [`BrcKick`](../brachetti_split/brachetti_kick/README.md) | Kick2, 808Sub, Kick, Boom |
| 1 | Tom | [`BrcTom`](../brachetti_split/brachetti_tom/README.md) | Djambe, Ac Tom, DeepBs, Conga, Handpn, Bongo, RackTom, DjmTone, DjmSlap, DjmBass, CngOpen, CngMute, CngSlap, CngHeel, Tumba, BngMach, BngHmbr, TblaNa, TblaTin, TblaTun, TblaGe, TblGeBd, TblaKe, DrbDoum, DrbTek, DrbKa, TalkUp, TalkDn, SurdOpn, SurdMut, Tambrim, UduBass |
| 2 | Kernel | [`BrcKernel`](../brachetti_split/brachetti_kernel/README.md) | Timpni, Taiko, Odaiko, GrCassa, FlrTom, Tenor, DkTenor |
| 3 | Snare | [`BrcSnare`](../brachetti_split/brachetti_snare/README.md) | AcSnre, MrchSnr, BrshSnr, RimShot, BndDoum, BndTek, CajBass, CajSlap |
| 4 | Bar | [`BrcBar`](../brachetti_split/brachetti_bar/README.md) | Marmba, TblrBel, Vibrph, Wodblk, Kalimba, StelPan, Claves, GlsBwl, SltDrm, GlsBotl, WdBlkHi, TmplBlk, SltDrHi, SltDrLo, Bamboo, Coconut, UduTone, KlmbE4, KlmbA4 |
| 5 | Plate | [`BrcPlate`](../brachetti_split/brachetti_plate/README.md) | Cowbel, Trngle, BelTre, Tick, AgogoHi, AgogoLo, Zills |
| 6 | Cymbal | [`BrcCymbal`](../brachetti_split/brachetti_cymbal/README.md) | Cymbal, Gong, HHat-O, Ride, RidBel, Splash |
| 7 | Noise | [`BrcNoise`](../brachetti_split/brachetti_noise/README.md) | Clap, Shaker, HHat-C, ShkFwd, ShkBack, Maracas, Caxixi, Cabasa |
| 8 | World | [`BrcWorld`](../brachetti_split/brachetti_world/README.md) | Cuica, Berimbu, BerimHi, BalafnC, BalafnG, Riq, Pandeir, Shekere, Rainstk |
| 9 | Lippa | [`BrcLippa`](../brachetti_split/brachetti_lippa/README.md) | Snare, SnrHvy, Bendir, MmSnare, MmKick, MmSnr2, MmTom, MmFloor |
| 10 | Pizzico | [`BrcPizzico`](../brachetti_split/brachetti_pizzico/README.md) | Harp, Oud, Fretls, Guitar, BassPiz |
| 11 | Cordiera | [`BrcCordiera`](../brachetti_split/brachetti_cordiera/README.md) | Tabor, Daf, MbiraBz, TomBuzz, Marranz, Spring, Gopichd |

What each instrument is, how it was voiced and what its knobs do in detail
is in its family unit's README (linked above); the engines are summarised in
the [repository README](../../../README.md#brachetti-documents).

### Choosing a family and an instrument

- **Loading a preset** switches to that family on its first instrument, its
  offset knobs back to the middle (the instrument's own values: the drumlogue
  re-reads every knob after a preset load).  The performance and master knobs —
  `Pitch`, `Tone`, `Cutoff`, `Resnc` — keep where you left them; `Gain` and the dedicated knobs (pages 3-6) load with the
  instrument.  What the family left behind was playing **rings on** until it
  dies away, under its own settings, while the new family plays.
- **Re-loading the preset already selected** goes back to the family's first
  instrument.
- **`Program`** picks the instrument inside the selected family, exactly as
  on the family unit.  **A sound still ringing rings on:** the next strike
  plays the new instrument and the ringing one dies away under its own
  instrument and knobs (see *Ringing on*, below).  The next page you open
  shows the new instrument's values (the offset knobs, below), and a knob you
  moved stays moved by as much.  Its range is 0-31 (Tom has 32 instruments, the most);
  in a smaller family the positions past its last instrument play, and show,
  the last one.
- **Saved with a project:** the drumlogue stores the preset (the family) and
  every knob, and on loading applies the preset first and the knobs after
  it (SDK README, *Presets*), so a part comes back on its family, instrument
  and knob settings.  Saved on one of your files, it reads that file first:
  the family is then the one the file names at the time (an empty or broken
  file leaves the family that was playing), and the knobs are the project's.
- **Why offsets.**  No unit can tell the drumlogue that its knobs changed:
  it reads a unit's knob numbers back only after a program or preset load
  (on hardware, not on entering a page, nor after a `Program` turn).  But it
  asks the unit for a strings knob's text every time it draws it.  So the
  knobs a `Program` change sets hold how far you moved them, which a
  `Program` change does not alter, and show the real value as text, which
  follows the instrument ([Offset knobs](../brachetti_common/README.md#offset-knobs)).

## The knobs

The drumlogue reads the knobs' names and ranges once, from `header.c`, so
they are the same whatever the family.

**Pages 1-2 — common** (the same slots, ranges and meanings on every family
unit): `Program` · `Pitch` · `File` · `Action`, then `Tone` · `Cutoff` ·
`Resnc` · `Gain`.  `File` and `Action` save every knob's real value, and
the family, into one of your eight files, and the presets after the twelve
families load them ([The player's files](../brachetti_common/README.md#the-players-files):
a file loads its family, its instrument, then its knobs, the offsets back to
the middle); they held `Touch` and `Velocity`, and before
them `Poly`: every family plays two voices (where Poly shipped), and a Program
change keeps within them (*The CPU budget*).  A strike takes the incoming
velocity as it is, with the human touch (below).  Noise has no `Pitch` (nothing in a noise
voice follows the note): there the knob does nothing (it shows `---`).

**Pages 3-6 — the family's dedicated knobs.**  Each slot carries the
standard Brachetti knob of its name; a family that relabels or re-purposes a
knob keeps it in its slot, and the three families with fewer knobs (Kernel,
Cymbal, Noise) have each knob in the slot of its kind.  The display always
shows **the family knob's own value, formatted as on the family unit** — so
on Tom the `Rel` slot shows the Punch amount, on Snare `MlltRes` shows the
Buzz — or `---` where the family has no knob there.

- **Offset slots** (`Gain` and every dedicated slot), as on the family units:
  a strings knob running 0 .. 2·S, its middle the instrument's own value, its
  text the real value (the instrument's plus how far you moved it, clamped to
  the knob's range) and, once moved, the move, signed, after it: `1400+200`,
  `36.1+0.1`, `ClsTub+2`, or the move alone in brackets where both do not
  fit the panel's 8 characters (`(+0.25)`: `HitPos`), as on the family units
  ([Offset knobs](../brachetti_common/README.md#offset-knobs)).  The move is
  the slot's own clicks, so past a narrower family knob's end it keeps
  counting while the value stays (`6 md+150`).  S is the span of the widest family knob in the slot
  (the ± in the tables below).  A family knob as wide as that turns step for
  step over its whole range from any instrument.  A narrower one (marked †)
  turns step for step around the middle too, one partial or one model per
  click, and past its end turning further changes nothing but the move's
  count.  The knob a
  `Program` change leaves in `VlMllRes`' slot (‡: the velocity or strike
  knob of six families) is no offset: its own value, its 0 at the slot's
  middle.
- **The drumlogue passes a strings knob's value unsigned** (16 bits: a −1
  arrives as 65535), so these slots run 0 .. 2·S, never negative.
- **Cutoff and NzFltFrq step 0.1 kHz**, here and on the family units alike
  ([`knob_steps.h`](../brachetti_common/knob_steps.h)): the engine keeps its
  10 Hz values, and a preset whose noise-filter frequency is off the 0.1 kHz
  grid plays it exactly but shows the nearest step, at most 50 Hz away;
  every preset's Cutoff is fully open, on the grid.
- **Built with `-DBRC_ABSOLUTE_KNOBS`** (the check tools that compare sound)
  every slot is the absolute row it was before the offsets, and a family
  knob narrower than its slot is spread over the slot's travel;
  `brachetti_check.sh` checks both builds.

| Page 3 | `MlltRes` (0..1000; ±1000) | `MlltStif` (0..50; ±50) | `VlMllRes` (−100..100; ±200) | `VlMllStf` (−100..100; ±200) |
|---|---|---|---|---|
| Kick | Thump | Snap | VelThmp ‡ | VelSnap |
| Tom | MlltRes | MlltStif | Slap ‡ | SlapSnp |
| Kernel | Knock | MlltStif | VlMllRes ‡ | VlMllStf |
| Snare | Buzz | BuzzTon | Crack ‡ | Tight |
| Bar | MlltRes | MlltStif | Punch | VlMllStf |
| Plate | MlltRes | MlltStif | Chirp | VlMllStf |
| Cymbal | MlltRes | MlltStif | Tang ‡ | VlMllStf |
| Noise | GrnDpth | GrnRate | GrnFade | Swell |
| World | MlltRes | MlltStif | Rattle | VlMllStf |
| Lippa | MlltRes | MlltStif | Bend | VlMllStf |
| Pizzico | MlltRes | MlltStif | Bend | VlMllStf |
| Cordiera | Buzz | BuzzTon | Crack ‡ | Tight |

| Page 4 | `Partls` (−100..100 unless marked; ±200) | `Model` (−100..100 unless marked; ±200) | `Dkay` (0..200; ±200) | `Rel` (−100..100 unless marked; ±200) |
|---|---|---|---|---|
| Kick | DiveTm | Punch | Dkay | Rel (0..20) † |
| Tom | Partls (0..4) † | Model (0..8) † | Dkay | Punch |
| Kernel | Fill (0..4) † | Punch | Dkay | Rel (0..20) † |
| Snare | Punch | Model (0..8) † | Dkay | BuzzLen (0..20) † |
| Bar | Partls (0..4) † | Model (0..8) † | Dkay | Rel (0..20) † |
| Plate | Partls (0..4) † | Model (0..8) † | Dkay | Punch |
| Cymbal | Density (0..7) † | Punch | Dkay | Rel (0..20) † |
| Noise | Band | VelTone | — | Punch |
| World | Partls (0..4) † | Model (0..8) † | Dkay | Punch |
| Lippa | BendTm | Snares | Dkay | Punch |
| Pizzico | BendTm | Buzz | Dkay | Punch |
| Cordiera | Punch | Model (0..8) † | Dkay | BuzzLen (0..20) † |

| Page 5 | `Mterl` (−10..30; ±40) | `HitPos` (−98..98; ±196) | `Inharm` (−100..100; ±200) | `TubRad` (0..20; ±20) |
|---|---|---|---|---|
| Kick | Weight | Click | Dive | Tune |
| Tom | Mterl | HitPos | Inharm | TubRad |
| Kernel | Mterl | HitPos | Inharm | TubRad |
| Snare | Mterl | HitPos | Inharm | TubRad |
| Bar | Mterl | HitPos | Inharm | TubRad |
| Plate | Mterl | HitPos | Inharm | TubRad |
| Cymbal | Mterl | HitPos | Inharm | TubRad |
| Noise | — | — | — | Rel |
| World | Mterl | HitPos | Inharm | TubRad |
| Lippa | Mterl | HitPos | Inharm | ApDelay |
| Pizzico | Mterl | HitPos | Inharm | ApDelay |
| Cordiera | Mterl | HitPos | Inharm | TubRad |

| Page 6 | `NzMix` (0..100; ±100) | `NzRes` (0..1000 unless marked; ±1000) | `NzFltr` (−100..100 unless marked; ±200) | `NzFltFrq` (0.1 kHz steps; ±199) |
|---|---|---|---|---|
| Kick | NzMix | NzRes | NzFltr (0..2) † | NzFltFrq |
| Tom | NzMix | NzRes | NzFltr (0..2) † | NzFltFrq |
| Kernel | NzMix | Depth (50..300) † | — | NzFltFrq |
| Snare | NzMix | NzRes | NzFltr (0..2) † | NzFltFrq |
| Bar | NzMix | NzRes | NzFltr (0..2) † | NzFltFrq |
| Plate | NzMix | NzRes | NzFltr (0..2) † | NzFltFrq |
| Cymbal | — | — | — | — |
| Noise | NzMix | NzRes | NzFltr (0..2) † | NzFltFrq |
| World | NzMix | NzRes | NzFltr (0..2) † | NzFltFrq |
| Lippa | NzMix | Blend (0..100) † | SnrTone | NzFltFrq |
| Pizzico | NzMix | Blend (0..100) † | BuzzTon | NzFltFrq |
| Cordiera | NzMix | NzRes | NzFltr (0..2) † | NzFltFrq |

`Gain` (page 2) is an offset slot as well (0..100; ±100).

What every knob does in a family is in that family unit's README (*Knobs*).

### Human touch, accent and ratchets

Every strike varies a little, as a player's does: velocity by up to ±6 %, level by up to ±0.6 dB and the hit position by up to ±0.05, drawn fresh on every hit, so a pattern on one note does not sound like one sample looped.  It has no knob.

**Accent.** Past velocity 102 a hit is an accent, more so the harder it is: at 127 it is up to 6 dB louder, brighter (Tone up to +6 for its ring; on Kernel it fades over half a second), and its attack is driven into a soft clip for 10 ms where the limiter would otherwise turn the whole hit down — a smash, where before the limiter took most of a hard hit back. Below 102 only the touch varies a hit. The sequencer's accent sends a higher velocity, so an accented step does this.

**Ratchets and rolls.** A stroke on the drum families (Kick, Tom, Snare, Cordiera's heads) that lands on a drum still ringing joins its ring instead of restarting it: the ring keeps 70 % of its energy and the new stroke adds to it, so a roll builds and never chokes. Bars, plates, strings and World take the next voice, as before, and join a ring only when that voice still rings the same note; a cymbal still ringing is excited again and keeps 75 % of its ring; Kernel's kettles retrigger in place, as before. Strokes on the same note less than 100 ms apart (a ratchet) are glued: their attacks go through the same soft clip, so the limiter no longer ducks the ring at every stroke, the cut-up sound ratchets had. Each family unit's README has its own details.

## How it is built

| File | What it holds |
|---|---|
| `header.c` | the unit header: 12 presets (then the 8 files), the 24 knobs (the offset slots; the absolute rows under `-DBRC_ABSOLUTE_KNOBS`) |
| `unit.cc` | the drumlogue callbacks, routed to `brachetti::Synth`; `File`, `Action` and the file presets to `brc::UserFiles` (`../brachetti_common/user_files.h`) |
| `brachetti_synth.h` | the routing: the family table (`kFamilies`: preset name, engine, which family knob sits in each slot), the knob translation, the family switch and its fade |
| `families.h` | the twelve family engines, each family unit's `synth_engine.h` included inside a namespace of its own (`fam_kick` … `fam_cordiera`) |
| `family_headers.c` | each family unit's own `header.c`, compiled twice under other names: `brc_hdr_<family>` (its panel, the offset rows) and `brc_real_<family>` (its knobs' own rows, as `header_real.c` gives the family unit): the knob ranges, types and names the translation reads |

Nothing of a family is copied: a change in a family unit's folder (or in
[`brachetti_common`](../brachetti_common/README.md)) reaches Brachetti with
the next build, and `brachetti_check.sh` then says whether Brachetti still
plays it exactly as the family unit.

All twelve engines are resident and initialised at start-up: a family
switch constructs nothing and allocates nothing.  Only the selected family
renders, plus whatever is still ringing from before a change, and the
voices of the two together never exceed one instrument's (*The CPU budget*,
below), so the CPU cost is the family unit's.  The memory is the twelve units'
together (most of `.bss` is BrcLippa's and BrcPizzico's loop delay lines,
BrcCordiera's and BrcWorld's wires, the kernel's modes).

### Ringing on

A family engine cannot keep a voice through a Program change: its voices
read the current instrument's tables while they ring.  So every family (in
Brachetti and in each single-family unit alike) runs as **two copies** of
its engine, [`brc::RingOver`](../brachetti_common/ring_over.h).  New strikes
and the knobs go to the current copy.  A Program change while the current
copy still sounds hands the new instrument, with the panel's knobs, to the
other copy; the first rings out untouched — its instrument, knobs and master
stage — until it is silent, giving voices up only as the new instrument needs
them (*The CPU budget*, below).  A held gate is released on the copy it struck.
A change while nothing rings is exactly the old Program change.  At most two
instruments of a family sound at once: a third change while both still ring
fades the older one in ~10 ms, as before.  A family switch works the same
way one level up: the family left behind keeps rendering until it is
silent, or until the new family is struck.
The price is memory: the engines and their delay lines are there twice.

### The CPU budget

The drumlogue's audio stops when a synth unit needs about twice what one
heavy instrument costs: the original unit hit that twice (a Timpani note
change running two full kettle banks, a cymbal build), and the first ring-over
build hit it again on hardware, with clicks and then a dead audio interface,
soonest on the snares.  Measured with
[`unit_cycles.sh`](../tools/brachetti_equiv/unit_cycles.sh) (estimated
Cortex-A7 cycles per frame; BrcKernel's Timpani struck twice, ~2,080, is known
to run on the device):

| | before | now |
|---|---|---|
| Snare AcSnre ×4, family unit | 1,937 | 1,842 |
| Snare AcSnre ×4, Brachetti | 2,356 | 1,846 |
| ×4, Program change while they ring, ×4 again — family unit | 3,366 | 1,538 |
| the same in Brachetti | 4,097 | 1,542 |

Two causes, both fixed:
- **Brachetti cost 20 % more per voice** than the family units.  With nine
  families in one translation unit, GCC (`-Os`) stopped inlining the shared
  per-sample building blocks (the modal bank, the exciter, the voice layers,
  the filters) and called them for every sample of every voice.  They are now
  `force_inline` in the library, so every family's voice loop is the same code
  in Brachetti as in its own unit — and both got 5 % cheaper.  All twelve
  families now cost the same in Brachetti as in their unit, within 1 %.
- **A ring-over could run two instruments' voices.**  The two copies now share
  one instrument's budget: the old sound rings on untouched until the new
  instrument is struck, and each strike of the new one fades the old copy's
  oldest voice first (the ~10 ms preset-change fade), so the two together
  never hold more than two voices (`brc::kVoices`).  The kernel's budget is one full bank, as
  inside one copy: the new instrument's strike damps the old kettle's fill and
  its pitched skeleton rings on.  After a family switch, the family left
  behind rings on until the new one is struck, then fades the same way.
  [`ring_budget_check.sh`](../tools/brachetti_equiv/ring_budget_check.sh)
  checks it after every strike, on all twelve families and on Brachetti's
  family switch.

Later, NEON lowered every family that rings a mode bank: four modes per
vector, and in the kernel four samples per pass (the families' own READMEs
have the details).  Brachetti still costs what each family unit does.  The
×4 rows (four notes struck at once) halved again when Poly went: every unit
now plays two voices, so they ring two of the four:

| `unit_cycles.sh` | before | now (Brachetti / family unit) |
|---|---|---|
| Kernel GrCassa → Timpani (the heaviest case) | 3,030 | 1,270 / 1,274 |
| Kernel Timpani ×2 | 2,135 | 781 / 781 |
| Cordiera ×4 | 1,971 | 812 / 808 |
| Kick ×4 | 1,673 | 749 / 745 |
| Snare ×4, Program change, ×4 | 1,579 | 753 / 749 |
| Bar ×4 | 1,094 | 449 / 445 |

The drumlogue may call the knob and preset callbacks from another thread
than the audio: a preset load sets the new engine up completely and then
publishes it with one atomic store; the audio thread picks it up at its next
block, so no engine renders half set up.

## Build

```
build drumlogue/brachetti
```

(see [the drumlogue README](../README.md) for the Docker build environment).
The product is `brachetti.drmlgunit`; copy it to the drumlogue's
`Units/Synths` folder.  **Tested on hardware**: it loads and plays every
family (at 106 KB of code, and at 120 KB with ringing on).  With the
per-sample code inlined in every family it is 158 KB of code and about 400 KB
of memory (`.data` + `.bss`).

## Verification

```
cd ../tools/brachetti_equiv
./brachetti_check.sh          # host, bit-exact
./arm_brachetti_check.sh      # Cortex-A7 build under qemu-arm, NEON paths
./multi_load.sh               # loaded next to the twelve family units
./ring_budget_check.sh        # a ring-over never holds more than one instrument's voices
./unit_cycles.sh ../../brachetti 3 0 4 4800 1   # CPU: Snare x4, Program change, x4
./arm_size.sh ../../brachetti # sizes; fails on a GNU-unique symbol
```

`brachetti_check.sh` builds Brachetti and the twelve family units as host
libraries, loads them as the drumlogue does, and for every family and every
instrument checks that every knob reads back as the family's own value with
its display text, and that gate and MIDI strikes at several velocities render
bit for bit as on the family unit — at the shipped settings and with every
dedicated knob at its ends, centre and two random points.  It also checks the
header defaults (what the first preset loads), that every slot is wide enough
for its knobs and loses none of their values, that every family knob is
placed exactly once, that `Program` stops at a family's last instrument,
that a sound still ringing rings on through a Program change and a family
switch (two instances of each unit with the same history, one of them
changed while a held gate rings: the outputs must stay identical, and the
next strike must play the new instrument) and
that the common knobs survive a family switch.  It runs twice: with the
absolute knobs (`-DBRC_ABSOLUTE_KNOBS`, every slot as before the offsets)
and with the offset knobs as shipped, where it also checks that every
offset slot fits its family knobs around the middle.  Result:

```
brachetti (absolute knobs): IDENTICAL — 12 families, 37620 renders, 202474 knob read-backs compared with the family units (0 texts past a family knob's span), 36 ring-over cases
brachetti (offset knobs): IDENTICAL — 12 families, 37620 renders, 202474 knob read-backs compared with the family units (1274 texts past a family knob's span), 36 ring-over cases
```

In the offset run each moved slot's text is checked at the panel's own
number, also past a narrower family knob's span, against the text the
family unit's absolute build gives for the real value with the move after
it (`offset_text.h`); so the check takes the twelve absolute family builds
too.

`arm_brachetti_check.sh` runs the same check on the ARM build (`-Os
-ffast-math`, NEON) under qemu: there the compiler may fuse float operations
differently in a different translation unit, so samples are compared within
dB limit per render and the worst render is printed; knob read-backs and
display strings must still match exactly.  Result (each dedicated knob at its two ends; `-90 dB` limit per render):
14,564 of 14,568 renders agree within −94 dB of their signal (float
reordering); the 4 that do not are the Gong with `Tang` (the cymbal's
`VlMllRes` slot) at +100, at −38 dB from the first sample.  That is the
cymbal engine's own `-ffast-math` sensitivity (BrcCymbal against the
original measures −51 dB in its worst render, [arm_equiv](../tools/brachetti_equiv/README.md#the-neon-paths-on-arm)):
built for ARM without `-ffast-math`, Brachetti is **bit-identical** to the
family units on all 14,568 renders, the Gong included.

Since `knob_exp2` became `fastpow2f` (a few more float operations in every
knob curve), a second case does the same: Lippa's SnrHvy with `Mterl` at
−10, −33 dB in its worst render.  Which of these two fail depends on how the
compiler happens to schedule the build (on the build with FlrTom and Tenor,
2 SnrHvy renders of 15,164 and no Gong; with the touch, accent and ratchets,
4 Gong renders, the worst at −26.5 dB, and 3 SnrHvy renders at about −80 dB,
of 15,280; with `Touch` and the shell's air, the same 4 and 3 of 15,336, the
worst at −30.2 dB; with the offset knobs, the same 4 and 3 in each build,
absolute and offset, the worst again at −30.2 dB, and the same with the
moves shown, where every moved slot's text, 654 of them past a family
knob's span, matches the family unit's on ARM too).  Without `-ffast-math` all 15,164 renders are again
bit-identical.  BrcKernel's strike setup (`ArmStrike`) is kept out of line
for the same reason: inlined, the products with the touch's level were
ordered differently here and in the unit, and a kettle struck again while it
rang grew the last-bit difference to −67 dB.

**`-ffp-contract=off`.**  This check first found every modal family
differing on ARM by −30…−50 dB from the first sample: with GCC's default
contraction, `a*b+c` is fused into one VFMA wherever inlining puts the two
together, and Brachetti's single translation unit inlines differently from a
family unit's.  Some coefficients are sensitive to that rounding.  All
thirteen units (Brachetti and the twelve family units, `config.mk`) are now
built with `-ffp-contract=off`, which brought them back to agreement and
keeps the ARM builds close to the host renders the presets were voiced
against; it costs +0.1–0.3 % instructions (`arm_cpu.sh`: BrcBar 712.0 →
714.4, BrcTom 858.7 → 861.2, BrcLippa 945.2 → 946.2).

`multi_load.sh` (Brachetti with the twelve family units, each family preset
walked): `independent: 13 units loaded together show the same 1202848 display
strings as alone`.

## Credits

The instruments, engines and voicing are the Brachetti family units' — see
[the Brachetti family](../tools/brachetti_equiv/README.md) and each family
unit's README, which credit their sources (Miguel Moreno's Karplus-Strong
drums and mymembrane~ for BrcLippa, the Pelle e Legno samples the added
presets were voiced after, …).
