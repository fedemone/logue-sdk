# Brachetti family — one unit per instrument family, and the tools that check them

> **Disclaimer:** the Brachetti units are unofficial, independently developed units, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from their use. See the [repository disclaimer](../../../../README.md#disclaimer) for full terms.

**Documents, top-down** (the repository README's [documentation map](../../../../README.md#documentation-map) has them all):
this file → each unit's `README.md` (presets, knobs) and `CLAUDE.md` (rules
for changing it) → [`brachetti_common/README.md`](../../brachetti_common/README.md)
(the shared library and its helper index) → the original's documents (the
voicing history).

The 40-preset [`brachetti`](https://github.com/fedemone/logue-sdk/blob/original_brachetti/platform/drumlogue/brachetti/) unit grew one synth engine with
six sound models, a cymbal port and a separate drum kernel inside it, and every
knob ended up wired into every model.  Its percussion is split here into
**eight units, one per instrument family**, so each can be browsed, used and
improved on its own.  The original unit is untouched (it now lives on the
`original_brachetti` branch).

The family units live in [`brachetti_split`](../../brachetti_split/)
(`build drumlogue/brachetti_split` builds all twelve).  Because the
drumlogue holds only so many units, they are also played together by one
unit, [**`brachetti`**](../../brachetti/README.md) (`Brachetti` on the
drumlogue): its twelve presets are the twelve families, and `Program` picks
the instrument in the selected family — the family units' code compiled in
unchanged, checked bit-identical to them by `brachetti_check.sh` (below,
*Brachetti: all twelve in one unit*).

| Unit (directory) | On the drumlogue | Presets | Knobs | Engine |
|---|---|---|---|---|
| [`brachetti_kick`](../../brachetti_split/brachetti_kick/) | `BrcKick` | Kick2, 808Sub, Kick; added: Boom | 24 | membrane modes + boom + thump |
| [`brachetti_tom`](../../brachetti_split/brachetti_tom/) | `BrcTom` | Djambe, Ac Tom, DeepBs, Conga, Handpn, Bongo, RackTom; added: DjmTone, DjmSlap, DjmBass, CngOpen, CngMute, CngSlap, CngHeel, Tumba, BngMach, BngHmbr, TblaNa, TblaTin, TblaTun, TblaGe, TblGeBd, TblaKe, DrbDoum, DrbTek, DrbKa, TalkUp, TalkDn, SurdOpn, SurdMut, Tambrim, UduBass | 24 | membrane modes + boom + strike transient |
| [`brachetti_kernel`](../../brachetti_split/brachetti_kernel/) | `BrcKernel` | Timpni, Taiko; added: Odaiko, GrCassa, FlrTom, Tenor, DkTenor | 21 (+1 blank) | dense coupled-resonator drum kernel |
| [`brachetti_snare`](../../brachetti_split/brachetti_snare/) | `BrcSnare` | AcSnre, MrchSnr, BrshSnr, RimShot; added: BndDoum, BndTek, CajBass, CajSlap | 24 | modal head + snare-wire resonators |
| [`brachetti_bar`](../../brachetti_split/brachetti_bar/) | `BrcBar` | Marmba, TblrBel, Vibrph, Wodblk, Kalimba, StelPan, Claves, GlsBwl, SltDrm, GlsBotl; added: WdBlkHi, TmplBlk, SltDrHi, SltDrLo, Bamboo, Coconut, UduTone, KlmbE4, KlmbA4 | 24 | free-bar modes + mallet |
| [`brachetti_plate`](../../brachetti_split/brachetti_plate/) | `BrcPlate` | Cowbel, Trngle, BelTre, Tick; added: AgogoHi, AgogoLo, Zills | 24 | plate modes + ring-coupled noise |
| [`brachetti_cymbal`](../../brachetti_split/brachetti_cymbal/) | `BrcCymbal` | Cymbal, Gong, HHat-O, Ride, RidBel, Splash | 20 | dense-resonator cymbal |
| [`brachetti_noise`](../../brachetti_split/brachetti_noise/) | `BrcNoise` | Clap, Shaker, HHat-C; added: ShkFwd, ShkBack, Maracas, Caxixi, Cabasa | 19 (+1 blank) | shaped noise + AM gating |
| [`brachetti_world`](../../brachetti_split/brachetti_world/) | `BrcWorld` | Cuica, Berimbu, BerimHi, BalafnC, BalafnG, Riq, Pandeir, Shekere, Rainstk (all added) | 24 | modal bank + friction voice, wire, buzz, jingles, particles |
| [`brachetti_cordiera`](../../brachetti_split/brachetti_cordiera/) | `BrcCordiera` | Tabor, Daf, MbiraBz, TomBuzz, Marranz, Spring, Gopichd (all new) | 24 | BrcSnare's engine with the wires on the head; BrcWorld's wire, stiff and bending |
| [`brachetti_lippa`](../../brachetti_split/brachetti_lippa/) | `BrcLippa` | Snare, SnrHvy, Bendir, MmSnare, MmKick, MmSnr2, MmTom, MmFloor (all added) | 24 | Karplus-Strong loop + all-pass (after Miguel Moreno), tension glide, snares; Moreno's mymembrane~ |
| [`brachetti_pizzico`](../../brachetti_split/brachetti_pizzico/) | `BrcPizzico` | Harp, Oud, Fretls, Guitar, BassPiz (all added) | 24 | BrcLippa's Karplus-Strong loop, as plucked strings |

All twelve are `dev_id` 'FeDe' with their own `unit_id` ('BrKk', 'BrTm',
'BrKn', 'BrSn', 'BrBr', 'BrPl', 'BrCy', 'BrNz', 'BrWd', 'BrLp', 'BrCd', 'BrPz'), so they
install next to the original and next to each other (`multi_load.sh` fails a
set with a duplicated id).  The first eight were split from the
original; the ninth, **BrcWorld**, was built after the split for the
instruments no family engine can make (the cuica's friction voice, the
berimbau's wire, the balafon's buzz, bouncing jingles, bead and pebble
cascades), on the same modal engine and library.  The tenth, **BrcLippa**, is
a synthesis family the others do not have: drums from a delay loop, a
Karplus-Strong loop with a Schroeder all-pass inside it, after Miguel
Moreno's [*Realistic drums with karplus-strong synthesis*](https://mikemorenodsp.github.io/posts/Realistic-drums-with-karplus-strong-synthesis/)
(2022; its [README](../../brachetti_split/brachetti_lippa/README.md#credits-and-sources) has
the design and every source), voiced after the original's reference
recordings of a real kit (it began as BrcLoop); five more presets play a
port of Moreno's own Pd instrument, mymembrane~, with his settings, checked
against Pd.  The eleventh, **BrcCordiera**
(*cordiera*: a drum's snare wire), holds what that work offered two other units
without changing them, on their engines and with instruments of its own: BrcSnare's
wires driven by the head (the article's snares, the crackle of its Pd patch) for
a tabor, a daf, an mbira with buzzers and a tom with the snares on; BrcWorld's
wire made stiff and able to bend for a marranzano, a spring drum and a
gopichand; its engines were first checked bit-identical to BrcSnare's and
BrcWorld's with the additions off.  The twelfth, **BrcPizzico** (*pizzico*:
a pluck), holds five of BrcLippa's first presets: voiced there as drums after
a rack tom, a floor tom, a kick, a taiko and a surdo, they rang like plucked
strings, so they became strings — named for the string each comes closest
to, at the exact pitch of its root — on a verbatim copy of BrcLippa's loop.
The families are the ones the original's README already used for its "which
knobs are live" matrix.

**Not split out: the Koto.**  The original's one string preset (a dual
Karplus-Strong waveguide) is outside the percussion these units focus on, so
it has no family unit; it stays playable in the original.  The waveguide
engine lives on there too.  (The berimbau did get a struck wire: BrcWorld's
`Wire` layer, a single Karplus-Strong loop written for it; BrcLippa makes
drums from the same kind of loop, and BrcPizzico plucked strings: a harp, an
oud, a fretless bass, a guitar and a double bass, not the koto.)

## Presets added after the split

46 presets have been added to five of the units, and BrcWorld's 9 built with it, all voiced after the
[Pelle e Legno](../../pelle_legno/) samples (organic, skin and ethnic
percussion): 25 hand-drum strokes in BrcTom, 9 in BrcBar, 3 in BrcPlate, 5 in
BrcNoise and 4 in BrcSnare.  They have no counterpart in the original, so
`run_equiv.sh` and `arm_equiv.sh` name them and compare every other preset,
which still renders bit-identically.  How they were voiced (measured modal
banks, the attack searched against each sample, trims by the original's
method) is in [BrcTom's README](../../brachetti_split/brachetti_tom/README.md#how-the-added-presets-were-voiced);
the tools are [`match_samples.py`](match_samples.py), its specs
[`match_specs.py`](match_specs.py) and [`preset_probe.cpp`](preset_probe.cpp)
(render / match / calib for any family unit — the family's replacement for
the original's `calib_probe.cpp`).  BrcLippa's presets were voiced the same way, after the
original's reference recordings (`BRACHETTI_ORIG`, below); for them
`match_samples.py` learned to resample 44.1 kHz references and to compare
each band's decay after 300 ms where a spec asks (`late`) — both inert for
the specs that do not.

The original is no longer on main: it lives on the `original_brachetti`
branch.  The scripts find it through `BRACHETTI_ORIG`:

```
git worktree add /tmp/brachetti_orig origin/original_brachetti
BRACHETTI_ORIG=/tmp/brachetti_orig/platform/drumlogue/brachetti ./run_equiv.sh ../../brachetti_split/brachetti_tom
```

## How the units were derived

Each unit is the original's code with everything its family never reaches
taken out, and nothing else changed in what it renders:

- **Other engines.**  Each family runs exactly one engine, so the engine
  routing (`kPresetEngine`, the per-voice engine latch) is gone, and so is
  every other engine's code and per-voice state: the Karplus-Strong waveguide
  (64 KB of delay lines), the dense-resonator cymbal, the Timpani/Taiko kernel
  and its 31 KB of mode tables.
- **Other families' branches.**  Every `if (preset == …)` branch for a preset
  the unit does not hold.
- **Layers no preset of the family can switch on.**  E.g. the boom oscillator
  on the bars (every bar preset ships `boom_env` 0), the snare wires outside
  the snares, the metallic FM chirp on the snares and noise voices.  The table
  columns that only fed them went with them.
- **Knobs that do nothing on the family** (below).

The knob names (`k_param*`) and the REFERENCE-ANCHOR design are kept.  The
comments were then rewritten per unit: each describes its own family only,
and the history of how the sounds were voiced stays in the original's
`README.md` and `CLAUDE.md`.  Each unit has its own `README.md` (presets, knob
pages, what every knob does there, its files) and `CLAUDE.md` (the rules for
changing it).

### Knobs removed

Measured with [`dead_params.py`](dead_params.py) on the original: every knob,
on every preset of a family, swept across its whole range (nine points) in ten
contexts — the shipped settings, noise opened up, the master filter closed,
Partls / Model / Dkay moved, Velocity at both ends, random knob states — and
each session renders a gate strike, a held MIDI note and an AllNoteOff.  A knob
is removed when every render was bit-identical.

| Unit | Removed | Why there is nothing for it to do |
|---|---|---|
| kernel | Poly, Model, NzRes, NzFltr | the kernel always has two kettles and no modal template or exciter noise path |
| cymbal | Model, NzMix, NzRes, NzFltr, NzFltFrq | the cymbal configures its own noise drivers per preset; no modal template |
| noise | Pitch, Partls, Dkay, Mterl, Inharm, TubRad | no modal body, nothing depends on the note; Dkay only set how fast AllNoteOff fades a voice, kept exact as a per-preset constant |
| kick, tom, snare, bar, plate | — | every knob is live (the original wired each knob into each family on purpose) |

Poly's slot has since become blank on every unit (below): each plays two
voices (`brc::kVoices`).  On kick, tom, snare, bar and plate `Partls` keeps
only positions 0-4: in the original, 5-7 select which resonator of the Koto
string the knobs edit.

### Knobs: common, then dedicated

Each unit puts the same eight **common knobs** on its first two pages —
`Program` · `Pitch` · (blank) · (blank), then `Tone` · `Cutoff` · `Resnc` ·
`Gain` — and its family's **dedicated knobs** from page 3 on
([`common_knobs.h`](../../brachetti_common/common_knobs.h); a unit without
one of the common knobs leaves its slot blank, so they are in the same place
on all twelve).  The dedicated knobs were then reviewed family by family with
[`knob_liveness.py`](knob_liveness.py), which moves every knob to both ends on
every preset and scores how much the sound changes.  Where a knob did nothing
(or next to nothing) on most of a family, its slot got a job of that family's;
where a standard name hid what a knob does in a family, it was relabelled:

| Unit | New knobs (in the slot of) | Punch (in the slot of) | Relabelled |
|---|---|---|---|
| kick | `DiveTm` (Partls); `Dive` (Inharm) now dives all three kicks | Model (with the kick's onset and boom rise) | `Thump` `Snap` `VelThmp` `VelSnap` `Weight` `Click` `Tune` |
| tom | — | Rel | `Slap` `SlapSnp` |
| snare | `Crack` (VlMllRes) now lengthens the crack and adds one where a preset has none | Partls | `Buzz` `BuzzTon` `Tight` `BuzzLen` |
| bar | — | VlMllRes (with the bar's onset swell) | — |
| plate | `Chirp` (VlMllRes) | Rel | — |
| noise | `GrnFade` (HitPos), `Swell` (VlMllStf), `Band` (Model), `VelTone` (VlMllRes); `GrnDpth` adds grains | a slot of its own | `GrnRate` |
| world | `Rattle` (VlMllRes); `Pitch` now moves the jingles, beads and mirliton too | Rel | — |
| cordiera | — (BrcSnare's knobs; on the wire instruments they keep BrcWorld's meanings, `Tight` the stiffness) | Partls | `Buzz` `BuzzTon` `Crack` `Tight` `BuzzLen` |
| lippa | `Bend` (VlMllRes), `BendTm` (Partls), `Snares` (Model), `Blend` (NzRes), `SnrTone` (NzFltr) | Rel | `ApDelay` |
| pizzico | BrcLippa's, the snares named `Buzz` (Model) and `BuzzTon` (NzFltr) | Rel | `ApDelay` |
| cymbal | — | a slot of its own | `Tang` `Density` |
| kernel | `Depth` (a slot of its own: the shell's air on FlrTom and DkTenor) | a slot of its own | `Knock` `Fill` |

The common slots 2-3 are `File` and `Action` on every unit: the player's
own files, which the unit's `unit.cc` handles and the engine never sees
(`brachetti_common/user_files.h`; [The player's files](#the-players-files)
below).  The tools that compare sound build them out (`-DBRC_NO_USER_FILES`:
both slots blank, the unit's own presets alone: the instruments, Brachetti's
families).  They held `Poly`, then
`Touch` and `Velocity`: with a restroke joining the ring it lands on, the voice count no
longer shaped a ratchet, so every unit plays two voices (`brc::kVoices`), and
a strike takes the incoming velocity as it is, with the human touch as
shipped (`-DBRC_NO_TOUCH` builds it out, for the tools that compare two
strikes).

**Punch** is the transient shaper all twelve share (`brc::Punch`): a gain curve
from each strike that lets the attack through and lowers the body after it
(up), or softens the attack (down), off at 0.  It never boosts the attack:
each unit ends in a peak limiter that takes 5-25 dB off its hard strikes
(measured, velocity 127: 808Sub −23 dB, Marmba −18 dB, TblaNa −21 dB; the
body untouched), so the contrast has to come from what follows the strike.
Where a 24-knob unit had no free slot, Punch took the weakest knob: Rel, a
second, finer ring length beside Dkay (tom, plate, world), Partls on the snare
(the head's mode count, under 0.5 dB on the classic snares), and the kick's
and bar's Attack knobs grew into it.

Every new knob is REFERENCE-ANCHORED and ships at the identity, and the
standard knob it displaced keeps playing at each preset's shipped value, so
every preset renders exactly as before; each unit's README has its knob
table and review.  For `run_equiv.sh` a relabelled knob is the same knob:
[`aliases.txt`](aliases.txt) names it, and the original's driver finds it
under its old name (`EQUIV_ALIASES`).  A knob with a new job has no
counterpart in the original: the script leaves it out and names it, as it
does the added presets.

### Then restructured onto a common library

With each unit holding only its family, what the eight still had in common —
the same knob mappings, exciter, voice life cycle and master stage, and for
the five modal units the same engine — was written out eight times.  It now
lives once, in [`brachetti_common`](../../brachetti_common/), and each unit
keeps only its family:

- `presets.h` — the knob layout, the presets and their voicing tables;
- `voice.h` — one voice and the layers the family uses;
- `synth_engine.h` — the family's strike recipe, knob mappings and render
  (the five modal units derive it from the shared engine, `modal_synth.h`).

The kernel keeps its drum in `modal_drum_kernel.h` in place of `voice.h`.

Long functions were split into named steps in their original order — every
unit's `NoteOn` into voice choice, shaping and the strike; the cymbal voice's
per-sample function into envelopes, control rate, drivers, subsonic guard,
bank and output stage; the kernel's block render into rebuild, retirement,
glide, one kettle and the silence gate — and code nothing reached was
removed.  The library's [README](../../brachetti_common/README.md) lists what
is where, the rules for changing it, the quirks kept on purpose and what was
removed (and where it still lives).

Every step was checked with `run_equiv.sh`: the restructured units render
bit-identically to the original exactly as before (below).  On ARM the render
costs are within 0.2 % of before or below (CPU), and the code is smaller in
six of the eight; every unit now also carries 288 bytes of display buffers of
its own (Units loaded together).

## Verification

### Bit-identical on the host

[`run_equiv.sh`](run_equiv.sh) builds [`equiv_driver.cpp`](equiv_driver.cpp)
against the original and a family unit, writes a script from the family
unit's own preset and knob listing ([`gen_scenarios.py`](gen_scenarios.py)) and
plays it through both.  Everything is addressed by name, so the same script
drives the 40-preset original and the renumbered family unit.  The script
covers every preset at four velocities, a held gate, MIDI notes and chords,
every knob at its ends, centre, default and random points (set before the
strike and again while the voice rings), stacked strokes at roll, flam and slow
spacings with Pitch moving, Program changes over ringing voices,
Reset / Suspend / AllNoteOff / pitch bend mid-ring, and 120 random sessions.
Both builds are host builds without `-ffast-math`, so any difference at all in
the output is a real one.

The family units play a few things the original never did: the human touch
on every strike, the accent past velocity 0.8, a restroke that joins the
ring it lands on and the ratchet's glue (brachetti_common README:
`StrikeFeel`, `RollClock`, `ModalSynth::strike_voice`).  `run_equiv.sh` and
`arm_equiv.sh` therefore build both sides with `-DBRC_PLAY_AS_BEFORE`, under
which `brc::kPlayAsBefore` turns all of it off (BrcWorld keeps its touch,
which the original had), so the comparison stays the one it was; the units
ship with it on.  With the flag, all twelve units rendered bit-identically
to the commit before those changes (62,627 renders, `--fuzz 150 --seed 5`).

The original has a Poly knob and the family units two voices, so both
scripts open every scenario with `param_if Poly 2` (`gen_scenarios.py
--their-boot Poly=2`): `param_if` sets a knob only on a unit that has it.
A unit with no preset in common with the original (World, Cordiera, Lippa,
Pizzico) has nothing to compare, and both scripts say so and pass.

```
./run_equiv.sh ../../brachetti_split/brachetti_kick        # or any of the eight
```

The work directory (binaries, script, hashes) is removed after an IDENTICAL
run; `KEEP_WORK=1` keeps it, and a difference always does.

Result for the restructured tree: **IDENTICAL on all eight** — 9,023
scenarios, 23,248 rendered spans with the default seed, and again with three
more seeds and 300 random sessions each (`--seed 7 / 2024 / 31337 --fuzz 300
--knob-points 2`): 24 of 24 runs identical, 29,421 more scenarios and
102,827 more rendered spans.

With the common / dedicated layout, the knobs of the families' own left out
(see above) and the added presets named, the default seed gives:

| Unit | Scenarios | Renders | Left out (the family's own) |
|---|---|---|---|
| kick | 695 | 2,174 | DiveTm, Punch, Dive |
| tom | 1,600 | 3,887 | Punch |
| kernel | 483 | 1,627 | Punch |
| snare | 940 | 2,578 | Crack, Punch |
| bar | 2,196 | 4,963 | Punch |
| plate | 922 | 2,586 | Chirp, Punch |
| cymbal | 1,185 | 3,165 | Punch |
| noise | 488 | 1,828 | GrnDpth, GrnFade, Swell, Band, VelTone, Punch |

all IDENTICAL.

### Known differences

Two, both reachable only by **re-selecting the preset that is already
selected while one of its voices still rings** — the original's `LoadPreset`
then rewrites that ringing voice's per-voice state from the preset tables:

- **Kick:** the original writes Kick's `snare_wire_mix` (0.03) into the
  ringing voice, which switches on a faint snare-wire layer on a kick drum.
  The kick unit has no snare-wire code.
- **Shaker:** the original re-strikes the ringing voice's modal bank at its
  config mix, bringing back the woodblock "tok" the preset removed.  The noise
  unit has no modal bank.

`run_equiv.sh` therefore never re-selects Kick or Shaker while they ring.  To
show that these writes are the ONLY differences, a scratch copy of the
original was made with just those two writes skipped (snare-wire writes only
for snare presets, no modal re-strike on noise presets); the kick and noise
units are bit-identical to it on every render with re-selects included.

### The NEON paths, on ARM

The host build never compiles the `__ARM_NEON` code (the modal bank, the
cymbal bank, the kernel).  [`arm_equiv.sh`](arm_equiv.sh) cross-builds both
units for the Cortex-A7 with the SDK Makefile's flags (`-Os -ffast-math`,
NEON-VFPv4, its inlining limits), runs the same kind of script under
`qemu-arm` and compares the
samples ([`compare_dumps.py`](compare_dumps.py)).  Under `-ffast-math` the
compiler may fuse and reorder float operations differently around different
code, so bit-identity is not expected; float-rounding-level differences are.

```
./arm_equiv.sh ../../brachetti_split/brachetti_kick --fuzz 20 --knob-points 1
```

| Unit | max abs diff | diff / signal (overall, worst render) |
|---|---|---|
| kick | 1.0e-06 | −142 dB, −118 dB |
| tom | 4.8e-07 | −144 dB, −113 dB |
| kernel | 6.0e-07 | −149 dB, −111 dB |
| snare | 1.1e-06 | −135 dB, −110 dB |
| bar | 4.2e-07 | −151 dB, −119 dB |
| plate | 3.6e-07 | −152 dB, −122 dB |
| cymbal | 1.8e-03 | −77 dB, −51 dB |
| noise | 6.0e-07 | −139 dB, −118 dB |

The cymbal is the exception, and it is the compiler's: its source arithmetic
is unchanged (the host build is bit-identical), but in the original's bank
build GCC merges `exp2f(detune / 12) · exp2f(octave · 0.17)` into one
`exp2f(a + b)` under `-ffast-math`, and in the restructured build it does
not.  The second-octave lanes' frequencies then differ by 1-3 ULP, which over
a long tail is a slow phase drift — what the −77 dB measures; inaudible.
Forcing the merged form in the source would break the host bit-identity
(the original computes the product).  The kernel shows the same mechanism
can bite: with its sample rate a compile-time constant, GCC turned every
`x / fs` into `x · (1/fs)` and the kernel measured −82 dB, so it keeps the
rate in a variable (`m_sr`) and measures −149 dB, as before the
restructuring.

Later the modal bank (`ModalBank`) and the kernel's bank gained wider NEON
paths (four modes per vector, the kernel four samples per pass) and Lippa's
x⁵⁰ lost its `__powisf2` call.  Against the build before them, measured with
the same driver on the same script, the host renders are bit-identical, and
on ARM the modal families differ at rounding level (worst render: kick
−121 dB, bar −104, plate −104, snare −103, world −106, cordiera −112, tom
−105; Lippa and Pizzico bit-identical).  The kernel's bank is bit-identical
on ARM too; its shipped build now tunes its modes with `cos_0_pi`
(`float_math.h`) instead of `cosf`, −74 dB from the `cosf` build on the host
and on ARM (−56 dB in the worst render: the phase drift of long-ringing
high modes rounded differently, as the cymbal above).  Under
`-DBRC_PLAY_AS_BEFORE`, which `run_equiv.sh` and `arm_equiv.sh` build with,
it keeps `cosf`.

[`float_math_test.cpp`](float_math_test.cpp) measures the approximations
those paths use (the reciprocal, square-root and cosine functions in
`common/float_math.h`, the copy every drumlogue unit includes) over every float in their ranges, and that
each four-lane version equals the scalar one; build it for the host and for
ARM (its header has both commands) after changing any of them.

### Units loaded together

The drumlogue runs several units in one process.  [`multi_load.sh`](multi_load.sh)
builds the units as host shared libraries and prints every display string —
every "strings" parameter at every value, for every preset — once with each
unit loaded alone and once with all of them loaded together, each with
`RTLD_LOCAL` as a plugin host loads them; the two must be identical.  It
found the family units' first hardware bug: each unit's preset-name table was
a static local of an inline function, which GCC makes `STB_GNU_UNIQUE`, and
the loader keeps one copy of such a symbol across libraries — so every unit
showed the first-loaded unit's Program names (BrcKernel read "Marmba",
"TblrBel" for Timpni and Taiko), and the display buffers were shared too.
Each table is now private to its unit, and `arm_size.sh` fails any unit with a
unique symbol.

It then loads all of them again with `RTLD_GLOBAL`, in case the drumlogue
loads units so.  The family units share C++ names (`BrachettiSynth`,
`brc::RingOver<BrachettiSynth>`), and their calls that were not inlined —
`NoteOn`, `processBlock`, `getParameterValue` — went through the dynamic
linker by name: with global binding BrcKick showed BrcBar's instruments, and
BrcBar loaded after BrcKick crashed.  Every unit's `config.mk` now links with
`-Wl,-Bsymbolic`, and `arm_size.sh` fails a unit that still leaves a call of
its own to the dynamic linker.

```
./multi_load.sh          # Brachetti + all twelve; exit 1 and the differing strings, or a duplicated unit_id
```

Result: 420,458 display strings identical alone and together (nine units,
with the presets added after the split); with BrcLippa, 457,040 (ten
units); with BrcCordiera, 503,100 (eleven); with BrcCordiera's instruments
and BrcLippa's mymembrane~ presets, 512,286; with BrcPizzico, 512,206
(twelve: the same thirteen loop presets in two units, eighty fewer Program
names).  With Brachetti added (thirteen units; it is walked preset by preset,
every Program of every family): 1,196,872 (fewer since Brachetti's number slots stopped being strings knobs and Cutoff / NzFltFrq became 1-200).
With the player's files built in (as shipped: `File`'s and `Action`'s
texts, Brachetti walked through its eight file presets too, and every
preset's name; a family unit's presets are its instruments, which the
Program walk already plays, so it is walked once): 1,932,865.  With the
offset knobs (no presets on the family units, and the text of every
position of every offset knob, which now comes from the unit):
7,486,587.

### The player's files

[`user_files_check.sh`](user_files_check.sh) builds each of the thirteen
units as a host shared library whose files go to an empty folder of its own
(`-DBRC_USER_DIR`), and drives it through its SDK callbacks
([`user_files_check.cpp`](user_files_check.cpp)): `File` and `Action`
(names, texts, ranges).  A family unit: no presets; `Program` runs past the
instruments onto the eight files, with their labels; a save, then `Program`
turned onto the file from another state, plays and shows every knob's saved
value (its real value: an offset knob's text, the offset rows checked
against `brc_real_header`; the units are built with
`-DBRC_SHOW_REAL_VALUES`, so an offset knob's text is its real value's, not
its move); an offset set before the load
stays on top of the file's value, and carries across a `Program` turn; a program load's
burst that sets `Program` onto a file loads it.  Brachetti: its twelve
families, then one preset per file; a file preset loads its family and
every knob, the offsets back to the middle.  Both: a burst of sets never
saves and leaves `Action` resting, nor does `Action` save just after a
preset load, and (Brachetti) a file preset right after a burst is skipped;
the reader's refusals, each with its reason and changing nothing, and its
leniency (a name in another case, an unknown knob, a value out of range,
the instrument by number, a copy under another number); Brachetti's preset
index follows the preset loaded last, and the `Program` knob after it.  Then
every file a save wrote must read as JSON, and no temporary file may be
left.

```
./user_files_check.sh    # ~5 s a unit (the guard's waits); exit 0 = all thirteen pass
```

### The offset knobs

[`offset_knobs_check.sh`](offset_knobs_check.sh) builds each of the twelve
family units twice, as it ships (every knob a Program change sets an offset
on the panel: [`panel_knobs.h`](../../brachetti_common/panel_knobs.h)) and
with `-DBRC_ABSOLUTE_KNOBS` (every knob its own row, as before the offsets),
and runs [`offset_knobs_check.cpp`](offset_knobs_check.cpp) on the pair: the
offset knobs must be exactly the knobs a Program change sets (on a separate
instance: a knob whose value after a Program change does not depend on what
it was); after each `Program`, every offset knob reads back its middle and
every offset knob shows `0` (or the absolute knob's `---`) and every other
knob the absolute panel's text; every offset position shows the move
(`offset_text.h`), in brackets exactly where the instrument's value plus
the offset passes the absolute knob's end, and a third build, with
`-DBRC_SHOW_REAL_VALUES`, shows there the text the absolute knob shows at
the instrument's value plus that offset, clamped (the value the unit
plays); struck at the shipped settings, at each knob's two ends and at a
random offset, both builds render the same samples; an offset carried
across a Program change, quiet or while the old instrument rings, plays as
the absolute knob set to the new instrument's value plus the offset.  With
`OFFSET_BASE=<drumlogue dir>` it also builds each unit from a checkout from
before the offsets, which the absolute build must match bit for bit.

```
./offset_knobs_check.sh                         # exit 0 = all twelve IDENTICAL
OFFSET_BASE=<worktree>/platform/drumlogue ./offset_knobs_check.sh
```

[`offset_text_check.sh`](offset_text_check.sh) checks what an offset knob
shows ([`offset_text.h`](../../brachetti_common/offset_text.h): its move,
in clicks): first its cases (`0`, `+1`, `-12`, a name's move, `(+7)` past
the knob's end, `---`, `--- +3`, and the shorter forms where those do not
fit); then it builds the thirteen units as they ship and turns every offset
knob of every instrument (on Brachetti, of every family) over its whole
panel range: at the middle a knob must show `0` (or its `---`), moved its
move, alone, in brackets or after the `---`, no text longer than
`kKnobTextFit` (7), and the brackets, once started on a side of the middle,
must go on to the panel's end.  It prints how many texts are past the
knob's end:

```
./offset_text_check.sh       # exit 0 = the cases and all thirteen units pass
BrcBar       ok: 134482 moved texts, longest 7, 67241 past the knob's end (in brackets)
```

The sound tools (`run_equiv.sh`, `equiv_driver.cpp`, `arm_*`,
`ring_budget_check.sh`) build with `-DBRC_ABSOLUTE_KNOBS` (and
`-DBRC_NO_USER_FILES`), so they set every knob to its own value, as before
(`unit_cycles.sh` builds the panel as shipped: it only changes instruments); `knob_liveness.py` reads `BRC_INSTRUMENT_KNOB` rows as the knob's own
row, and `match_samples.py` writes a family's instrument count into
`header.c`'s `BRC_NUM_PROGRAMS`.

### Brachetti: all twelve in one unit

[`brachetti`](../../brachetti/README.md) compiles the twelve family engines
into one unit (each family's `synth_engine.h` inside a namespace of its
own), with the families as its presets and each family's dedicated knobs
placed in its 24 fixed slots (its README has the tables).
[`brachetti_check.sh`](brachetti_check.sh) builds it and the twelve family
units as host libraries, loads them as the drumlogue does and runs
[`brachetti_check.cpp`](brachetti_check.cpp): for every family and every
instrument, every knob must read back as the family's own value with its
display text, and gate and MIDI strikes at several velocities must render
bit for bit as on the family unit — at the shipped settings and with every
dedicated knob at its ends, centre and two random points.  It also checks
the header defaults, that every slot is wide enough for its knobs and loses
none of their values, that every family knob is placed once, Program's
clamping and that the common knobs survive a family switch.  Both scripts
run it twice: with the absolute knobs (`-DBRC_ABSOLUTE_KNOBS`) and with the
offset knobs as shipped, where every offset slot must also fit its family
knobs around the middle, and every slot's text, read at the panel's own
number (past a narrower family knob's span too, where the family's knob
stops but the move counts on), must be the slot's move (`offset_text.h`),
in brackets exactly where the family unit's absolute build stops at the
knob's end; so the offset run is also handed the twelve absolute family
builds.  `BRACHETTI_KNOBS=offset` (or
`=absolute`) runs one.

```
./brachetti_check.sh         # host, bit-exact
./arm_brachetti_check.sh     # ARM build under qemu-arm (NEON), -90 dB per render
```

It also checks ringing on ([`ring_over.h`](../../brachetti_common/ring_over.h):
a Program change, or Brachetti's family switch, lets the ringing sound ring
out): two fresh instances of each unit, the same history, one changed while
a held gate rings — the outputs must stay identical, and the next strike
must play the new instrument.

Result: `IDENTICAL — 12 families, 37480 renders, 219485 knob read-backs, 36 ring-over cases`.

**The CPU budget.**  [`ring_budget_check.sh`](ring_budget_check.sh) builds
[`ring_budget_check.cpp`](ring_budget_check.cpp) against every family unit:
every instrument at the voice cap, a Program change while it rings, the next
instrument struck as often; after every strike the two copies must hold no
more live voices than one instrument's budget (`kVoices`; one full bank on the
kernel), and the old sound must ring until the first strike.  Against
Brachetti it checks the family switch: the family left behind has no live
voice after the new one's first strike.  Without the budget it measures 8
voices on every voice family and two full kernel banks — the level that
stopped the drumlogue's audio.

[`unit_cycles.sh`](unit_cycles.sh) estimates a whole unit's Cortex-A7 cycles
per frame (through its callbacks: RingOver, knob steps and all) for one
instrument, or a ring-over (with [`unit_bench.cpp`](unit_bench.cpp)).  It is
how Brachetti's +20 % per voice was found (the shared per-sample code left out
of line; now `force_inline`) and how its parity with the family units is
checked: within 1 % on all twelve.

```
./ring_budget_check.sh
./unit_cycles.sh ../../brachetti 3 0 4               # Brachetti, Snare, AcSnre x4: ~1846
./unit_cycles.sh ../../brachetti_split/brachetti_snare -1 0 4 4800 1   # ring-over: ~1538
```

`run_equiv.sh` drives the engines directly, not through `RingOver`, so its
Program changes over ringing voices still compare the engine's own fade with
the original's (IDENTICAL); what the units do on the device there is the
ring-over, checked by `brachetti_check.sh`.
Result (each dedicated knob at its two ends; `-90 dB` limit per render):
14,564 of 14,568 renders agree within −94 dB of their signal (float
reordering); the 4 that do not are the Gong with `Tang` (the cymbal's
`VlMllRes` slot) at +100, at −38 dB from the first sample.  That is the
cymbal engine's own `-ffast-math` sensitivity (BrcCymbal against the
original measures −51 dB in its worst render, [arm_equiv](#the-neon-paths-on-arm)):
built for ARM without `-ffast-math`, Brachetti is **bit-identical** to the
family units on all 14,568 renders, the Gong included.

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

### Sizes

[`arm_size.sh`](arm_size.sh) cross-compiles a unit the way the SDK Makefile
does and prints its sections (gcc 13 here, not the vendor gcc 6.5, so `.text`
moves a little between toolchains; data sections are exact):

| Unit | .text | .rodata | .data | .bss | total, before → after the restructuring |
|---|---|---|---|---|---|
| brachetti (original) | 53,628 | 34,508 | 4 | 108,124 | |
| kick | 15,560 | 912 | 1,952 | 292 | 19,266 → 18,776 |
| tom | 14,152 | 1,644 | 1,872 | 292 | 18,768 → 18,036 |
| kernel | 10,724 | 31,248 | 4 | 15,664 | 57,216 → 57,784 |
| snare | 15,492 | 1,288 | 2,000 | 292 | 19,844 → 19,136 |
| bar | 12,476 | 1,840 | 1,584 | 292 | 16,918 → 16,280 |
| plate | 12,996 | 1,080 | 1,808 | 292 | 16,650 → 16,240 |
| cymbal | 11,136 | 684 | 11,936 | 292 | 24,420 → 24,552 |
| noise | 7,500 | 300 | 992 | 292 | 8,672 → 9,144 |

(These are the restructuring's figures.  With the presets added after the
split, each unit's README carries its current sizes; BrcWorld measures
.text 20,496 · .rodata 3,516 · .data 4 · .bss 21,296, the 16 KB of wire
delay lines in `.bss`; BrcLippa .text 23,492 · .rodata 2,400 · .data 4 ·
.bss 52,784, its 48 KB of loop and all-pass delay lines in `.bss`; BrcPizzico
.text 19,492 · .rodata 1,508 · .data 4 · .bss 51,824, the same lines; BrcCordiera
.text 23,172 · .rodata 2,652 · .data 4 · .bss 36,048.)

(The totals include `.data.rel.ro`.)  The restructuring moved the preset
tables from `.data` to `.rodata` (`static const`): the original's notes
record 34.5 KB of `.rodata` loading on hardware, so the old rule of keeping
tables out of `.rodata` is not needed.

The synth object sits in `.data` in seven of the eight (every member has a
constant initialiser).  In the original, and in the kernel unit, it sits in
`.bss`: the kernel's mode arrays have no initialiser.  The original's own
notes record both placements loading on hardware.  None of the eight has run
on a drumlogue yet.

### CPU

[`arm_cpu.sh`](arm_cpu.sh) counts the ARM instructions a unit executes per
rendered frame: it builds the driver with the SDK flags, strikes every preset
as a four-note stack and renders 25 ms of it and of the idle path after it,
under `qemu-arm` with an instruction trace, and subtracts a run of the same
script without the renders (start-up and preset loading cancel out).  It
counts instructions, not cycles, so it is a regression check — compare a
unit with itself, never two units with each other.

```
./arm_cpu.sh ../../brachetti_split/brachetti_kick
```

| Unit | before the restructuring | after |
|---|---|---|
| kick | 752.0 | 747.1 |
| tom | 903.7 | 892.2 |
| kernel | 1009.7 | 1006.6 |
| snare | 893.5 | 887.6 |
| bar | 698.5 | 693.4 |
| plate | 926.0 | 926.7 |
| cymbal | 653.6 | 627.5 |
| noise | 525.5 | 526.4 |

The driver's `render_only` command renders without hashing or dumping, so the
count is the unit's own work.

[`arm_cycles.sh`](arm_cycles.sh) estimates cycles for one preset struck as N
stacked notes: the same trace, each instruction weighted by its kind on the
Cortex-A7 (a VDIV or VSQRT 14 cycles, the rest 1).  An instruction count
hides a division's cost, and a voice with divisions in its per-sample path
(BrcLippa's mymembrane~) is heavier than it reads.  Still a model, for
comparing presets and units with each other:

```
./arm_cycles.sh ../../brachetti_split/brachetti_lippa MmFloor 4      # ~1510; Gong x2 ~1810, Timpni x2 ~1900
```

## Maintaining the units

A unit's family code is its own: a change in its folder cannot reach another
unit.  A change in [`brachetti_common`](../../brachetti_common/) reaches all
twelve, so check them all.  BrcWorld, BrcLippa, BrcPizzico and BrcCordiera
have no original to compare with: check each against itself (render its
presets with `preset_probe render` before and after, and compare), and
BrcLippa's mymembrane~ presets against Pd too
([`mymembrane_check.py`](mymembrane_check.py)); and the other eight with:

```
for u in kick tom kernel snare bar plate cymbal noise; do ./run_equiv.sh ../../brachetti_split/brachetti_$u; done
```

**Knob steps.**  Cutoff and NzFltFrq step 0.1 kHz on every unit's panel
(header.c: 1-200) while the engines keep 10 Hz values
([`knob_steps.h`](../../brachetti_common/knob_steps.h), applied by each
unit's `RingOver`).  The tools drive the engines directly, in the engine's
units: `equiv_driver --list` gives those knobs the engine's own range, and
the boot defaults are translated (`header_to_engine`), so `run_equiv.sh`
covers them as before.

Any change in a family unit or in the library also reaches Brachetti:
`./brachetti_check.sh` must stay IDENTICAL.  A family's code is compiled
inside a namespace there, so it must not qualify its own names with a bare
`::`, and a header it includes from outside its folder must be in
`brachetti/families.h`'s list ([its CLAUDE.md](../../brachetti/CLAUDE.md)).

Each unit file opens with a `From brachetti_common` block listing the library
helpers it uses; [`lib_uses.py`](lib_uses.py) keeps those blocks true
(`--write` after using or dropping a helper, `--check` before a commit,
`--index` for helper → units).  The library's
[README](../../brachetti_common/README.md#helper-index) indexes every helper:
look there before writing one.

Before a refactor, `run_equiv.sh` is the check that it changed nothing; once a
unit's voicing is changed on purpose it will (rightly) start to differ from
the original, and the script then shows exactly which presets and knobs
moved.  The original keeps its own code, so a fix that also applies to it has
to be made there by hand.

`run_equiv.sh` can also compare a unit with another family unit instead of
the original (`BRACHETTI_ORIG` names any unit directory): BrcCordiera's
engines were first checked against BrcSnare and BrcWorld that way.
`EQUIV_ALIASES_FILE` gives it a knob alias list other than `aliases.txt` (the
knobs' names in the unit compared with), and `EQUIV_CXXFLAGS` extra flags for
the family unit's build only (a copy-check flag, for one).

`match_samples.py`'s score has, besides its default features, four a spec
can ask for: `late` (each band's decay after the first 100 ms), `sparsity`
(how impulsive the 2-8 kHz band is: snares), `stretch` (how far the
partials sit from harmonic: a stiff wire) and `periodic` (how string-like a
sound is: its autocorrelation at its period).  BrcLippa's and BrcCordiera's READMEs
say why each was needed.

[`dead_params.py`](dead_params.py) works on any unit's driver, so it can show
whether a knob has become dead after a change; [`knob_liveness.py`](knob_liveness.py)
shows how much each knob moves each preset (`./knob_liveness.py tom noise`).
[`restrike_check.py`](restrike_check.py) strikes each preset twice on one
voice (it builds with `-DBRC_VOICES=1`, and `-DBRC_NO_TOUCH` so the two
strikes are alike), 30-600 ms apart, and compares the second strike's high frequencies
with the same strike on a silent voice plus the ring: a restrike that clicks
stands out (BrcLippa's MmFloor did, 2.9x; `./restrike_check.py lippa
pizzico`).  It builds [`strike_roll.cpp`](strike_roll.cpp), which renders any
unit's output for a series of strikes.
A knob a unit relabels goes in [`aliases.txt`](aliases.txt), so `run_equiv.sh`
keeps comparing it.  Python 3 with numpy is needed
for `compare_dumps.py`; the ARM scripts need
`apt-get install g++-arm-linux-gnueabihf qemu-user`.
