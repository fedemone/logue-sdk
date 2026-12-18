# Brachetti common library (`brachetti_common`)

> **Disclaimer:** the Brachetti units are unofficial, independently developed units, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from their use. See the [repository disclaimer](../../../README.md#disclaimer) for full terms.

The code the twelve Brachetti family units share: [`brachetti_kick`](../brachetti_split/brachetti_kick/),
[`brachetti_tom`](../brachetti_split/brachetti_tom/), [`brachetti_kernel`](../brachetti_split/brachetti_kernel/),
[`brachetti_snare`](../brachetti_split/brachetti_snare/), [`brachetti_bar`](../brachetti_split/brachetti_bar/),
[`brachetti_plate`](../brachetti_split/brachetti_plate/), [`brachetti_cymbal`](../brachetti_split/brachetti_cymbal/),
[`brachetti_noise`](../brachetti_split/brachetti_noise/), [`brachetti_world`](../brachetti_split/brachetti_world/),
[`brachetti_lippa`](../brachetti_split/brachetti_lippa/), [`brachetti_pizzico`](../brachetti_split/brachetti_pizzico/) and [`brachetti_cordiera`](../brachetti_split/brachetti_cordiera/) (see
[the Brachetti family](../tools/brachetti_equiv/README.md)), all in
[`brachetti_split`](../brachetti_split/), and the [`brachetti`](../brachetti/README.md)
unit that plays all twelve families as its presets (it compiles every
family's code in one translation unit, each inside a namespace of its own).
It is not a unit: there is no Makefile here, so `build -l` does not list it.
Units include its headers by relative path (`#include "../../brachetti_common/knobs.h"`
from a family unit, `"../brachetti_common/knobs.h"` from `brachetti`), which
works the same in the SDK's Docker build, in `arm_size.sh` and in the
equivalence driver.

The original 40-preset [`brachetti`](https://github.com/fedemone/logue-sdk/blob/original_brachetti/platform/drumlogue/brachetti/) does not use this library;
it keeps its own code.

## What is here

Header-only C++14, everything in namespace `brc` (except the original support
headers' `FastSVF`, `FastNoise`, `FastEnvelope` and the `float_math.h`
functions).  Each header opens with a **Provides** list; the index below has
every helper, what it does and which units use it.

| File | What it holds |
|---|---|
| `constants.h` | every number the library's code uses that is not a preset's own value: the sample rate, decays, the contact layer's, the human touch's, the accent's and the ratchet's constants (look here before writing a number; see the repository's CODING_GUIDE.md) |
| `dsp_math.h` | small math: clamps, anchored 2^x, envelope steps, phase increments (it includes `constants.h`) |
| `common_knobs.h` | the COMMON knobs: pages 1-2, the same slots, names and meaning on all twelve units |
| `knobs.h` | what a knob means: raw value → DSP value, anchors (and a preset's knobs retuned by ear), the knobs the host owns, the played note, display strings |
| `master_stage.h` | the output side: Tone tilt, limiters, bus helpers, `MasterControls`, `MasterStage` |
| `small_filters.h` | one-pole low/high-pass steps and coefficient, the two-pole resonator |
| `noise.h` | random sources: xorshift32, `FastNoise`, an LCG, pink noise |
| `exciter.h` | `Exciter`: the mallet and the two-band noise burst |
| `voice_base.h` | `VoiceBase` and the voice-set helpers |
| `voice_layers.h` | voice layers more than one family uses: chirp, onset, pitch envelope, boom, transient, noise gate |
| `models.h` | the Model knob |
| `modal_bank.h` | the six-mode bank and the knobs that shape it |
| `modal_synth.h` | `ModalSynth`: the engine of the eight modal units |
| `ring_over.h` | `RingOver`: two copies of a unit's engine, so a Program change lets the ringing sound ring out; it also keeps the panel's offset knobs and applies its knob steps |
| `panel_knobs.h` | `BRC_INSTRUMENT_KNOB`: a knob a Program change sets is an offset on the panel, its text the real value ([Offset knobs](#offset-knobs)) |
| `offset_text.h` | what a moved offset knob shows: the real value, then the move, signed ("1400+200"), fitted to the panel's 8 characters ([Offset knobs](#offset-knobs)) |
| `knob_steps.h` | the knobs the panel steps more coarsely than the engine stores (Cutoff, NzFltFrq: 0.1 kHz) |
| `user_files.h`, `user_files_header.h` | the player's own files: page 1's `File` and `Action`, which save every knob into a JSON file; a family unit loads one from `Program`, past its instruments, Brachetti from its presets after the families (the unit's `unit.cc` uses them, never the engine; [The player's files](#the-players-files)) |
| `filter.h`, `envelope.h` (and `float_math.h`, now in `../common`) | the original's support headers: fast math approximations, the TPT state-variable filter, the AR/ADSR envelope |

## Helper index

Before writing a helper, look for it here.  "Used by" names the units whose
own files use it; "library" means it is used inside the library (the five
modal units reach those through `ModalSynth`).  Every unit file opens with a
**From brachetti_common** block listing the helpers it uses — see
[Using and adding helpers](#using-and-adding-helpers).

### `constants.h` — the constants

Every number the library's code uses that is not one preset's own value
lives here, named for what it is and with its unit; a family's own constants
are in its `constants.h`.  Look here before writing a number into code
(the repository's `CODING_GUIDE.md` has the rule).  The ones below are the
platform's and the decays'; the file lists the rest (the hit-position
clamps, the contact layer's, the human touch's `kTouch*`, the accent's
`kAccent*` and its clip curve's `kClip*`, the ratchet's `kRollGlue*`, `kRollTouch*`, `kRollHand*`,
`kRollLag*` and `kStrikeKeep`, the panel's `kKnobTextFit` and
`kKnobNameKeep` (how much of a text it shows, offset_text.h), and
`kPlayAsBefore`, which `-DBRC_PLAY_AS_BEFORE` sets: the equivalence tools
build with it to play the way the original did — no join, touch, accent or
roll glue; and `kHumanTouchOn`, which `-DBRC_NO_TOUCH` clears: every strike
alike and on its tick (no ratchet lag), for the tools that compare two
strikes, `restrike_check.py`).

### `dsp_math.h` — small math (and, through `constants.h`, the constants)

| Helper | What it does | Used by |
|---|---|---|
| `kSampleRate`, `kInvSampleRate` | 48 kHz (the drumlogue's only rate) and its inverse | kernel, snare, plate, cymbal, noise, world, lippa, pizzico, cordiera; library |
| `kLn0001` | ln 0.001: a T60 is a −60 dB decay | cymbal, world, lippa, pizzico, cordiera; library |
| `kSilence` | 1e-5: below this a layer counts as finished | kick, plate, world, lippa, pizzico, cordiera; library |
| `clampf(x, lo, hi)` | clamp, as `fmaxf(lo, fminf(hi, x))` | kick, tom, kernel, snare, cymbal, noise, world, lippa, pizzico, cordiera; library |
| `or_default(value, unset, fallback)` | a voicing-table value, or the fallback when the table leaves it unset (below `unset`) | snare, plate, lippa, pizzico, cordiera |
| `as_written(x)` | returns x, but `-ffast-math` may not regroup across it (an empty `asm` on ARM and x86-64): pins the order of a product or sum where it must stay as written | library (`pow50`) |
| `knob_exp2(x)` | 2^x for anchored knob curves: `fastpow2f` (under 0.007 %, unbiased), but exactly 1.0 at 0 | all twelve; library |
| `env_mul(tau, sr)` | per-sample multiplier of a geometric envelope with time constant tau (exact `expf`) | cymbal; library |
| `phase_inc(hz)` | radians per sample of an oscillator at hz | kick, tom, snare, cymbal, noise, world, lippa, pizzico, cordiera; library |
| `wrap_phase(phase)` | keep a phase inside one turn | kick; library |
| `preset_column_in(table, col, lo, hi)` | compile-time check that a preset-table column stays in range (pins the knobs a preset must not ship) | all twelve |

### `knobs.h` — what a knob means

| Helper | What it does | Used by |
|---|---|---|
| `knob::mallet_res`, `mallet_stiff`, `decay`, `release`, `noise_mix`, `noise_res`, `material`, `inharm`, `hit_pos`, `tube_radius`, `percent`, `shell_depth`, `noise_freq`, `gain_drive`, `clamp_int`, `unit_range` | a knob's raw `header.c` value → the number the DSP uses (ranges in the file) | per knob: kick, tom, kernel, snare, cymbal, noise, cordiera; library |
| `Anchors` | the knob values the current preset was voiced at (REFERENCE ANCHORS) | kernel, cymbal, noise; library |
| `RetunedKnob`, `voiced_at(table, preset, knob, shipped)` | a shipped knob value retuned by ear after the preset was voiced: the row ships the new value and the anchor stays where the preset was voiced (`voiced_at` returns it), so the preset now plays what that knob position played | kick, kernel, lippa, plate, snare, tom; library (`ModalSynth::anchor_at`) |
| `off_anchor(delta)` | has a knob moved off its anchor? (\|knob − anchor\| > 0.001) | kick, tom, cymbal; library |
| `off_unity(factor)` | the same for an anchored factor (exactly 1 at the anchor) | kick; library |
| `HostKnob`, `is_host_knob`, `seed_host_knobs` | the knobs the host owns (Pitch, VlMllRes, Tone, Cutoff, Resnc): one table with their defaults drives both "LoadPreset leaves them alone" and "Init seeds them" | kernel, cymbal, noise; library |
| `midi_velocity(v)` | MIDI velocity 0-127 → 0..1 | kernel, cymbal, noise; library |
| `SequencerNote` | the note the sequencer plays: preset root + Pitch, and what GateOff must release | kernel, cymbal, noise; library |
| `name_at(names, idx, fallback)` | a name from a fixed table, or the fallback; the table must be a namespace-scope `static` array (see the rules) | all twelve; library |
| `knob_text(slot)`, `kKnobTextSize` | the buffer a knob's display string is built in, one per knob slot, private to the unit | kernel, cymbal, noise; library |
| `format_int`, `format_percent`, `format_hz`, `format_tenths` | knob display strings ("40", "Rs40%", "1.2kHz", "16.7in") into the caller's buffer | kernel, cymbal, noise; library |
| `format_number(buf, size, row, value)` | a number knob's value as the drumlogue shows it (its `frac`, `frac_mode` and percent `type`: "-12", "1.25", "40%"): an offset knob's text | library (`RingOver`); brachetti, offset_knobs_check |

### `common_knobs.h` — the common knobs

Every Brachetti unit puts the same eight slots on its first two pages —
`Program` · `Pitch` · `File` · `Action`, then `Tone` · `Cutoff` · `Resnc` ·
`Gain` — and its family's own (DEDICATED) knobs from page 3 on.  A unit
without one of them leaves its slot blank in `header.c` (BrcNoise has no
Pitch), so a common knob is in the same place on every unit.  Slots 2-3
(`k_paramReserved2`, `k_paramReserved3`) are `File` and `Action`, the
player's files ([below](#the-players-files)): the unit's `unit.cc` takes
them, the engine never sees them, and every preset row ships 0 there.
They held `Poly`, then `Touch` and `Velocity`: every unit plays two voices
(`kVoices`), a stroke on a ringing note joins it, and a strike takes the
incoming velocity as it is, with the human touch as shipped.

| Helper | What it does | Used by |
|---|---|---|
| `CommonLayout` | the eight slots (`k_paramProgram` … `k_paramGain`) and `k_firstDedicated` | kernel, cymbal, noise; library |
| `CommonKnobs` | their state (the played note) and `set()`, which also drives the unit's master stage | kernel, cymbal, noise; library |
| `kCommonHostKnobs`, `BRC_COMMON_HOST_KNOBS` | the common knobs the host owns, with their `header.c` defaults (a unit's host-knob table starts with them; the macro is the table's rows) | cymbal (the macro); library |
| `is_common_knob`, `common_knob_text` | is a slot a common knob; its display string | kernel, cymbal, noise; library |

### The player's files

`user_files.h` and `user_files_header.h`.  Every unit saves the player's knobs into eight JSON files and loads them back
(ported from the file prototype on the `claude/happy-thompson-3f13ty` branch:
FileProbe's way of writing, Braquetti's reader, and what those found on the
drumlogue — Braquetti's `PLAN.md`, findings 1-4 and 18-21).

- **`File`** (slot 2): 1-8, the file `Action` saves into.  It shows the
  file's number and name: `3 Kick2`, `Empty 3`, or `Bad3 jsn` (a file the
  reader refuses, and why).
- **`Action`** (slot 3): `Saved` · `Save?` · `--`, resting on `--`.
  Turned down to `Saved`, it saves every knob into the file `File` shows
  (`Err 28` if the write failed: the error's number, 28 is a full disk;
  `Err clk` without a clock).
- **Loading, on a family unit: `Program`.**  Past the instruments, its last
  eight positions are the files, named as `File` shows them.  Turned onto a
  file, it plays the file's instrument with the file's values (no preset:
  the family units have none).  The file's values become the base of the
  offset knobs ([below](#offset-knobs)), with the panel's offsets on top, as
  an instrument's own values would be; the knobs a Program change leaves
  (Pitch, Tone, Cutoff, Resnc, slot 10's Slap, Crack, ...) stay the panel's.
  The next page drawn shows the file's values.  An empty or refused file
  changes nothing.  A program stored on a file comes back on it (`Program`
  is part of the program) and loads it again, with the offsets stored.
- **Loading, on Brachetti: its presets.**  The twelve families, then one per
  file.  Selecting a file loads its family, its instrument and every knob,
  the offsets back to 0 (the drumlogue reads every knob back after a preset
  load), since a file can change the family.
- **Why not from a knob, why not presets on a family unit.**  No unit can
  tell the drumlogue that its knobs changed (every SDK call goes from the
  drumlogue to the unit), and the drumlogue reads a synth unit's knobs back
  only after a preset or program load (finding 3); on hardware it did not
  read them on entering a page, nor after a `Program` turn or a load from a
  knob (BrcBar and Brachetti: the sound changed, the panel kept the old
  numbers).  Instrument presets did put the values on the panel, but only
  from the preset list, and a `Program` turn still left the numbers stale.
  The offset knobs keep the panel's numbers right after any load or
  `Program` turn, since what they hold — how far each knob was moved — does
  not change; only their text, which the drumlogue asks for at every draw,
  does.
- **The files**: `<unit>_<n>.json` (`brckick_1.json` … `brachetti_8.json`),
  straight in `/var/lib/drumlogued/userfs/Programs`, the folder the drumlogue
  shows over USB (a subfolder is not kept in step: finding 20).  The knobs are
  each knob's real value (an offset knob's instrument value plus its
  offset, as its text shows it), by their names on the panel; `user_files.h`
  has the format.  A file can be copied, kept, renamed to another number and
  edited: a knob it leaves out keeps the instrument's value, an unknown name
  is skipped, a value is clamped to its knob's range, the instrument is
  found by name, else by `Program`'s number.  The files are read when the
  unit loads and kept, so turning `Program` (or a sequencer lock on it) never
  reads a file; a save keeps what it wrote.  The reader refuses a file
  (changing nothing) that is not JSON (`jsn`), not `brachetti-knobs`
  version 1 (`fmt`), another unit's (`unt`), names no such family (`fam`)
  or instrument (`prg`), is over 4 KB (`big`) or cannot be read (`rd`).
- **Not the knobs' doing**: a program load sets all 24 knobs in a row
  (finding 4).  A set within `kUserBurstUs` (5 ms) of a set of another
  knob is part of such a burst and never saves, nor does `Action` within
  `kUserQuietUs` (250 ms) of a preset load; `Action` then rests on `--`, so
  the panel reading it back shows no save that never happened.  A family
  unit's `Program` on a file loads it inside a burst too (that is how a
  stored program comes back).  On Brachetti a file preset loaded within
  `kUserQuietUs` after a burst is skipped (the program's knobs win).
- **Brachetti's preset index** (`unit_get_preset_index`) is the preset
  loaded last, a file's too, until `Program` is turned (then the family).
  The drumlogue's preset list reads it back after each step: an index that
  stayed on the unit's own preset sent the menu straight back there, and the
  files could not be reached (found on hardware).  An empty or refused file
  takes the index as well, changing nothing, so the menu steps past it.  A
  program stored on a file preset loads that file, then the program's knobs
  (preset first, then the knobs: SDK README, *Presets*), so it comes back as
  stored, on the family the file names when it loads, and on the family
  playing before if the file is empty or refused by then.
- **Writing**: a temporary file, flushed, renamed over the file, the folder
  flushed (findings 18-19: any time, from the knob thread).  No heap, no
  static locals (see *Nothing shared between units* in the units'
  CLAUDE.md); the audio thread never touches a file.
- **Size** (`arm_size.sh`): about 6.8 KB of `.text` and 4.6 KB of `.bss`
  (the 4 KB file buffer) per unit; the functions stay out of line
  (`BRC_FILE_CODE`), since the SDK's inlining flags would otherwise copy
  them into every caller.
- **Built out** with `-DBRC_NO_USER_FILES`: both slots blank, `Program`
  the instruments alone, Brachetti its families alone.  The check tools that
  compare sound (`run_equiv.sh`, `brachetti_check.sh`, `arm_*`,
  `ring_budget_check.sh`, `unit_cycles.sh`) build so, most of them with
  absolute knobs too ([below](#offset-knobs)); `user_files_check.sh` checks
  the files on all thirteen units, and `multi_load.sh` and `arm_size.sh`
  build them in, as shipped.

| Helper | What it does | Used by |
|---|---|---|
| `BRC_USER_FILES`, `BRC_USER_FILE_PARAMS`, `BRC_USER_FILE_PRESETS`, `BRC_ACTION_*` | `header.c`'s two rows, the files' count (a family unit's `Program` range adds it) and Brachetti's file presets (plain C) | every unit's `header.c` |
| `UserFiles`, `UserFilesHost` | File, Action, `Program`'s files, Brachetti's file presets, the reader and the writer; the unit gives it its knob calls (`RingOver::KnobValue`, `LoadKnobs`), its instruments, and Brachetti its families | every unit's `unit.cc` |
| `kUserBurstUs`, `kUserQuietUs` (`constants.h`) | the burst guard's times | library |

### Offset knobs

`panel_knobs.h` (the `header.c` side) and `ring_over.h` (the unit side).
The drumlogue keeps its own copy of a synth unit's 24 knob numbers and reads
it back from the unit only after a preset or program load (found on
hardware), but it asks the unit for a strings knob's text each time it draws
the knob.  So every knob a Program change sets is an offset on the panel,
and shows its real value as text: after a `Program` turn, or a file loaded
from it, the next page drawn shows the new instrument's values, with no
refresh.  Once moved, a knob shows the move too: the panel's number alone
cannot say it, since the same number gives another value on another
instrument or file.

- **On the panel**: a strings knob, 0 .. 2·span (span = the knob's max −
  min), its middle (span) the instrument's own value.  Its text is the real
  value, the instrument's own plus the offset, clamped to the knob's range
  and shown as the knob itself was: the unit's own text for a strings knob
  (`Model`, `Partls`, `NzFltr`), else the number as the drumlogue would show
  it (`format_number`), on the knob's own steps.  A strings knob never has a
  negative range: the drumlogue passes its value unsigned (−1 arrives as
  65535).
- **Once moved** (`offset_text.h`): the real value, then the move, signed,
  in the value's own units, with no space: `1400+200` (Dkay), `36.1+0.1`
  (MlltRes), `20%-5` (NzMix), `-0.8-0.1` (Mterl), `4 md+1` (Partls),
  `ClsTub+2` (Model).  The move is the panel's offset, not the change it
  made: at a range end it keeps counting (`2000+30`), and back at 0 the text
  is the value alone, as before.  The panel shows about 8 characters
  (`kKnobTextFit`, Braquetti's PLAN.md finding 2), so where both do not fit
  the first of these that does is shown: the number without its unit
  (`1.6k+0.8`, `800-800`; above 10 kHz without its k, `12.1+0.1`), a name
  cut short (`Marimb+2`), the move with the unit (`+15.0kHz`, `+50.0%`), or the move alone in brackets (`(+0.25)`,
  `(+12.5)`: HitPos and Click, whose values take 4 or 5 characters, show
  this).  A knob that does nothing on the instrument shows `--- +25`.  The
  move's units: a number knob's are the drumlogue's own (0.1 for MlltRes,
  0.5 for Rel, 0.25 for HitPos); a strings knob's are its text's, where the
  texts next to the value are evenly spaced numbers (Dkay 10, MlltStif 100,
  NzFltFrq 100 Hz or 0.1 kHz, Depth 0.1 in); elsewhere (names, Fill,
  Partls where the mode count stops it) the move counts clicks.  Value
  first, because a move before it needs a space, and `+0.1 36.1` is 9
  characters.
- **Which knobs**: exactly those a Program change sets — every named knob but
  `Program`, `Pitch`, `Tone`, `Cutoff`, `Resnc`, `File`, `Action`, and slot
  10 where its knob is no instrument setting (Tom's `Slap`, Snare's and
  Cordiera's `Crack`, Cymbal's `Tang`, Kick's `VelThmp`, Kernel's
  `VlMllRes`).  `offset_knobs_check.sh` fails a unit where the two sets
  differ.
- **In `header.c`**: such a knob's row is `BRC_INSTRUMENT_KNOB(min, max,
  center, init, type, frac, frac_mode, name)`, the knob as the unit means it.
  `header.c` makes it the panel's offset row; `header_real.c` compiles
  `header.c` again with `BRC_REAL_KNOBS`, giving `brc_real_header`, the same
  table with the knobs' own rows, marked `BRC_KNOB_OFFSET` (Brachetti's
  `family_headers.c` does the same: `brc_real_<family>`).
- **In the unit**: `SetHeader(&unit_header, &brc_real_header)`.  `RingOver`
  keeps each offset knob's base (the instrument's value, as the engine holds
  it right after loading the instrument, or a file's) and the panel's
  offset, and gives the engine base + offset, clamped.  At offset 0 the
  engine keeps the base exactly.  A Program change loads the instrument,
  takes its values as the base and puts the offsets back on.  `KnobValue`
  gives a knob's real value (what a file saves), `LoadKnobs` sets the bases
  from a file.
- **What it changes for the player**: a knob moved stays moved across
  `Program` turns (the offset carries over, as the panel shows); at the end
  of a knob's range, turning further shows no change, since the real value
  is clamped; a file changed or deleted after a program was stored on it
  changes that program's sound.
- **Brachetti**: a slot where any family's knob is an offset is an offset
  slot (centred translation: the middles meet, one slot step is one family
  step, clamped to the family's range).  Its move is the slot's own offset,
  so past a narrower family knob's range end it keeps counting while the
  value stays at the end (`6 md+150`).  Its families stay presets: a family
  switch puts the target family's offsets back to 0, as the drumlogue reads
  the knobs back after it.
- **Built out** with `-DBRC_ABSOLUTE_KNOBS` (with `BRC_NO_USER_FILES`): every
  knob its own row in both tables, none marked, so the panel is absolute as
  before.  The sound-comparing tools build so; `brachetti_check.sh` runs both
  ways, and `offset_knobs_check.sh` compares the offset build with the
  absolute one; both build each moved knob's expected text from the
  absolute build's texts.  `offset_text_check.sh` checks the forms above and
  sweeps every unit as it ships: no moved text is longer than 8 characters,
  and each click changes it.

| Helper | What it does | Used by |
|---|---|---|
| `BRC_INSTRUMENT_KNOB`, `BRC_KNOB_OFFSET`, `BRC_REAL_KNOBS`, `BRC_ABSOLUTE_KNOBS` | an offset knob's row in each build (plain C) | every unit's `header.c`, `header_real.c`; brachetti's `family_headers.c` |
| `RingOver::SetHeader(panel, real)`, `KnobValue`, `LoadKnobs` | the offset knobs' base and offset; a knob's real value; a file's values as the base | every unit's `unit.cc`; brachetti |
| `RingOver::OffsetText(slot, off)` | an offset knob's text at the panel's offset `off`, which can reach past the knob's span (Brachetti's slots) | library (`getParameterStrValue`); brachetti |
| `offset_text(out, size, row, off, v, text_at[, ctx])` | a moved offset knob's text: the real value `v`'s text (`text_at`), then the move (`offset_text.h`); one out-of-line copy per unit, reached through a function pointer, so Brachetti's twelve engines share it | library; brachetti_check, offset_knobs_check, offset_text_check |
| `offset_knob_text(slot)` | the buffer it is put together in, one per slot (not `knob_text`'s, which the engine's own text may be in) | library |
| `read_text_number(text)`, `TextNumber` | a knob text read as a number and its unit ("1.6kHz" → 16, 1 decimal, "kHz") | library; offset_text_check |
| `format_delta(buf, size, scaled, decimals)` | a move, always signed, with its decimals ("+0.1", "-200") | library; offset_text_check |

### `master_stage.h` — the output side

| Helper | What it does | Used by |
|---|---|---|
| `tone_tilt(x, lp, tone)` | the Tone knob's tilt EQ on one sample | all twelve |
| `brickwall(x)`, `kBrickwall` | the final ±0.99 safety clamp | kernel; library |
| `tanh_knee(x, thr, span, inv_span)` | a peak limiter on one sample: unity below thr, a tanh knee above | kernel |
| `soft_saturate_bus(out, frames, k)` | x / (1 + k·\|x\|) over a bus: soft headroom for stacked voices | cymbal |
| `write_stereo(out, frame, x)` | a mono sample to both channels | kernel; library |
| `MasterControls` | the master knobs alone (Tone, Cutoff / Resnc, Gain) for a unit with its own stage | kernel |
| `MasterStage` | the controls + bus gain, preset trim, preset-change hold, idle guard and the transparent limiter; `accent(amount, ceiling)` arms a soft clip ahead of the limiter for one strike's attack (10 ms, faded over 5 ms), which a hard hit drives and a ratchet's roll glue drives at a 2.0 ceiling (of two at once, the one driving harder, amount ÷ ceiling, wins whole) — the limiter alone would duck the body after the attack spike, the cut heard in ratchets and the smash missing from accents | kick, tom, snare, bar, plate, cymbal, noise, world, lippa, pizzico, cordiera |

### `small_filters.h` — one- and two-pole filters

| Helper | What it does | Used by |
|---|---|---|
| `one_pole_lp(x, a, state)` | one step of a one-pole low-pass, `state += a·(x − state)` | kernel, cymbal, world, lippa, pizzico, cordiera; library |
| `one_pole_hp(x, a, state)` | x minus its one-pole low-pass (two in cascade: a DC blocker) | plate, cymbal, lippa, pizzico; library |
| `one_pole_coeff_fast(hz)` | the one-pole coefficient for a cutoff swept at control rate (fast exp) | cymbal |
| `Resonator2` | a two-pole resonator: `tune(hz, r)`, `ring(x)` | snare, world, lippa, pizzico, cordiera |

### `noise.h` — random sources

| Helper | What it does | Used by |
|---|---|---|
| `xorshift32(state)` | one step of the xorshift32 generator | kernel; library |
| `FastNoise` | white noise in [−1, 1) from xorshift32 | world, lippa, pizzico, cordiera; library (the exciter, `Transient`) |
| `lcg_unit(state)` | one step of an LCG, as a float in [0, 1) | cymbal |
| `PinkFilter` | white → pink noise (Paul Kellet's refined filter) | cymbal |
| `crackle(x)`, `kCrackleMean`, `kCrackleGain` | sparse crackle from uniform noise: x⁵⁰, its mean off and its RMS on white noise's (mymembrane~'s snares, Miguel Moreno, pd-mkmr, BSD-3-Clause) | lippa, pizzico, cordiera |
| `pow50(x)` | x⁵⁰ as six squarings and two products, pinned with `as_written`: the product order GCC used to call `__powisf2` for at `-Os` (84 cycles per frame), so the result is bit for bit the same | lippa; library (`crackle`) |

### The voice

| Helper | Header | What it does | Used by |
|---|---|---|---|
| `Exciter` | `exciter.h` | the mallet and the two-band noise burst, with a setter per knob | noise; library |
| `NoiseBurst` | `exciter.h` | one sample of the noise burst in parts, so a unit can reshape a part | snare, plate, cordiera |
| `noise_filter_name` | `exciter.h` | the NzFltr knob's display names | noise; library |
| `VoiceBase` | `voice_base.h` | what every exciter-driven voice has (the Punch shaper included), and its life cycle | kick, tom, snare, bar, plate, noise, world, lippa, pizzico, cordiera |
| `next_voice`, `fuses_with` | `voice_base.h` | round-robin allocation over the `kVoices`; roll fusion | noise; library |
| `any_fading`, `fade_out_all` | `voice_base.h` | the preset-change fade of the voice set | cymbal, noise; library |
| `set_all_exciters(voices, setter, value)` | `voice_base.h` | one knob into every voice's exciter | noise; library |
| `kNumVoices`, `kVoices`, `kRollFuseSec`, `kPresetFadeTauSec`, `kSquelch*` | `voice_base.h` | the voice slots, the voices played (2; `-DBRC_VOICES=1` for a check tool), roll window, fade and squelch constants | kick, tom, snare, cymbal, noise, world, lippa, pizzico, cordiera; library |
| `MetalChirp`, `Onset`, `PitchEnv`, `Boom`, `Transient`, `NoiseGate`, `GlideCurve` | `voice_layers.h` | shared voice layers (the table in the file says which family uses which); `GlideCurve` is a held, then S-shaped bend | kick, tom, snare, bar, plate, noise, world, lippa, pizzico, cordiera |
| `Contact` | `voice_layers.h` | a physical strike: a half-sine force pulse lasting the contact time (a felt beater 3-6 ms, a stick 0.5-1.5 ms; longer = darker by itself), sounded as its thud, a short knock it rings and a little grain only while the two touch — the alternative to the exciter's sub-millisecond mallet tick, which is heard as a digital click where nothing masks it | kick (Boom) |
| `HumanTouch` | `voice_layers.h` | per-strike jitter, as a player's: `roll()` draws a velocity factor, a level factor (dB) and a hit-position offset, triangular in `kTouchVel` (±6 %), `kTouchGainDb` (±0.6 dB) and `kTouchHit` (±0.05) (no knob: `-DBRC_NO_TOUCH` turns it off for the check tools), BrcWorld's ranges, which it had before every family did; one generator per engine (not per voice: alike seeds repeat), never reset, zero state seeds itself (keeps a synth object in `.bss`) | kernel, cymbal, noise; library (every modal unit, through `ModalSynth::feel`) |
| `StrikeFeel`, `strike_feel`, `accent_amount` | `voice_layers.h` | one strike's feel from its velocity: the touch, then the accent — past `kAccentFrom` (0.8: MIDI 102 and up) a hard hit gains up to +6 dB (growing as the square of the way to 1), a brighter Tone for that voice's ring (`kAccentTone`; the kernel's Tone is the unit's, so its accent fades over 0.5 s) and the master's attack drive (`MasterStage::accent`); below it only the touch varies a stroke.  A ratchet's later strokes (`RollClock::stroke` > 0) take a wider touch, `kRollTouchVel` (±15 %), `kRollTouchGainDb` (±1.5 dB) and `kRollTouchHit` (±0.10), and come from two hands: the odd strokes `kRollHandHit` (+0.05) off the first hand's spot and `kRollHandVel` (0.92) as hard; the draw is the same either way, so a strike that is not a ratchet's plays exactly as before | all twelve (`StrikeFeel`); kernel, cymbal, noise (`strike_feel`); library |
| `RollClock` | `voice_layers.h` | which strokes are a ratchet's: the same note again inside `kRollGlueSec` (100 ms) of the last, numbered (`stroke`: 0 the first, then 1, 2, ...); the engine then glues the stroke (`MasterStage::accent(kRollGlue, kRollClip)`) so the limiter does not cut the ring at every stroke (not the kernel, whose own knee drives the attack), and gives it the ratchet's touch (`strike_feel`) | kernel, cymbal, noise; library (`ModalSynth`, `RingOver`) |
| `carry_ring(bank, old, old_scale, new_scale)`, `carry_boom` | `modal_bank.h`, `voice_layers.h` | a restroke on a ringing voice keeps its ring: each mode's (or the boom's) amplitude becomes the energy sum of `kStrikeKeep` (0.7) of what rang and the new strike, at the phase they sum to — a roll grows by at most +2.9 dB, never to the coherent pile-up | library (`ModalSynth::finish_strike`) |
| `VoiceBase::hand_over(dec)` | `voice_base.h` | the copy of a restruck voice that plays on in a free slot, fading out linearly as the exact complement of the new stroke's onset ramp, so the mallet's raw impulse never passes and the ring never dips | library (`ModalSynth::strike_voice`) |
| `Punch`, `punch_amount` | `voice_layers.h` | the Punch knob's transient shaper: a gain curve from the strike — up, the attack passes and the body drops after it (never a boost: the master limiter would take it back); down, a softened attack; off at 0 (every voice has one in `VoiceBase`) | all twelve |
| `model_name`, `model_noise_band_mix`, the Model enum | `models.h` | the Model knob | noise, lippa, pizzico; library |
| `ModalPresetConfig`, `ModalBank` | `modal_bank.h` | a preset's calibrated bank; the bank itself (NEON path: modes 1-4 in one vector, 5-6 in a second when the preset has them; the renormalisation stays scalar, every 128 samples) | kick, tom, snare, bar, plate, world, lippa, pizzico, cordiera |
| `kModeLanes`, `kModeOutWeight` | `modal_bank.h` | the bank's arrays padded to two vectors (8), and each mode's output weight (the two padding lanes 0) | library (`ModalBank`) |
| `shape_modal`, `strike_modal`, `ModalShape`, `ModalKnobs`, `format_mode_count` | `modal_bank.h` | the knobs on the bank, before and at the strike; Partls' display | library (`ModalSynth`) |
| `nudge_hit_pos(bank, offset)` | `modal_bank.h` | a strike moved toward the rim (+) or the centre (−), in HitPos units: HitPos's own mapping, which `strike_modal` now calls (the same arithmetic, so no unit moved) | world (the human touch); library |
| `ModalLayout`, `kModalHostKnobs`, `kFamilyKnob`, `ModalSynth` | `modal_synth.h` | the 24-knob layout (the common pages, then the standard dedicated set) and the engine of the eight modal units | kick, tom, snare, bar, plate, world, lippa, pizzico, cordiera |

| `KnobStep`, `knob_step`, `header_to_engine`, `engine_to_header` | `knob_steps.h` | Cutoff and NzFltFrq: 1-200 on the panel (0.1 kHz), the engine's /10 value behind it | every unit through `RingOver`; equiv_driver |
| `RingOver<Synth>` | `ring_over.h` | two copies of the engine: on a Program change while one sounds, the other takes the new instrument and the first rings out under its own settings, within one instrument's voice budget (each strike of the new instrument fades the old copy's oldest voice first); an engine with file-scope buffers gives each copy its own (`SetBank`); the engine provides `LiveVoices()`, `VoiceBudget()`, `FadeOldestVoice()`.  The ratchet's lag: a ratchet's later strokes (its own `RollClock`, the gate on a key of its own) are held back 0 to `kRollLagSec` (3 ms), triangular, and `processBlock` cuts the block where one lands; anything that comes first (a note-off, the gate's release, another strike, a Program change) plays it first, Reset and Suspend drop it, and a held stroke counts as sounding (Brachetti renders it); none under `BRC_PLAY_AS_BEFORE` or `BRC_NO_TOUCH` | every unit's `unit.cc` and Brachetti (lippa, pizzico, cordiera and world have `SetBank`) |
| `live_voices`, `fade_out_oldest`, `VoiceBase::age` | `voice_base.h` | the voice budget across a ring-over: voices ringing and not fading; the oldest of them out with the preset-change fade | library (`ModalSynth`), noise, cymbal |

`ModalSynth` also hands its units these building blocks for their `NoteOn`:
`strike_velocity`, `allocate_voice`, `strike_voice`, `feel`, `touch_bank`,
`finish_strike`, `carrying`, `shape_exciter`, `modal_knobs`,
`strike_modal_bank` and `load_modal_bank`.  `strike_voice(note, join,
fuse_before)` picks the voice: with `join` (a family that is one drum per
note: kick, tom, snare, Cordiera's heads) a stroke on the note still ringing
joins its ring at any age; without it (bars, plates, strings, World) the
next of the two voices is struck, joining only when that voice rings the same
note.  A joined voice's ring is carried by `finish_strike` (`carry_ring`,
`carry_boom`) and its copy hands over in a free slot; a unit whose voice
owns a delay line cuts it off the copy (`hand_over_lines`: BrcLippa,
BrcPizzico, BrcCordiera, BrcWorld).

### The original's support headers

| Helper | Header | Used by |
|---|---|---|
| `FastSVF` (TPT state-variable filter) | `filter.h` | plate (Tick's hat filter); library (noise filter, master Cutoff) |
| `FastEnvelope`, `ENV_*` | `envelope.h` | library (the exciter's envelopes) |
| `fastexpf`, `fastsinf`, `fasterpowf`, `fastersinfullf`, `fastertanhf`, `fasterpow2f`, `fastercosfullf`, … | `float_math.h` | cymbal, kick; library.  For a knob's response or an envelope sweep only: tuning and decay coefficients use exact `expf` / `cosf` / `exp2f` |
| `fast_recipf`, `fast_rsqrtf`, `fast_sqrtf` and their four-lane `_4` versions | `float_math.h` | NEON's estimate plus two Newton steps (worst ~2 ulp; the exact operation without NEON) | library (`cos_sin_0_pi`) |
| `cos_0_pi`, `cos_sin_0_pi`, `cos_0_pi4`, `cos_sin_0_pi4` | `float_math.h` | cos (and sin) on [0, π], as close to cos as `cosf` is: the one approximation allowed for a tuning coefficient (`float_math_test.cpp` has the measurements) | kernel |

## Using and adding helpers

- **Look here first.**  If a unit needs a clamp, a one-pole, a resonator, a
  random source, a display string or a knob conversion, it is probably in
  the index above.
- **A unit file lists what it uses.**  Each `presets.h`, `voice.h`,
  `synth_engine.h` (and the kernel's `modal_drum_kernel.h`) opens with a
  `From brachetti_common` block naming every library header it includes and
  the helpers it uses from each.  [`lib_uses.py`](../tools/brachetti_equiv/lib_uses.py)
  keeps those blocks true:

      cd ../tools/brachetti_equiv
      python3 lib_uses.py --write     # after using a new helper, or dropping one
      python3 lib_uses.py --check     # before a commit: exits 1 if a block is stale
      python3 lib_uses.py --index     # helper → the units that use it

- **A new helper goes here** when it is generic (it carries no family's
  voicing) and more than one place could use it — even if only one does
  today.  Add it to its header's **Provides** list and to this index, with
  the exact arithmetic of the code it replaces, then run `run_equiv.sh` on
  every unit that uses it.  A family's own layers (the snare wires, the
  plate's shimmer, the kick's thump, the cymbal and kernel voices) stay in
  their unit.

## How a unit is laid out

```
presets.h        the knob layout, the presets, their voicing tables
voice.h          one voice: VoiceBase + the layers the family uses
synth_engine.h   the family: presets and knobs → voices, voices → the master stage
unit.cc          the SDK callbacks (unchanged from the SDK template)
header.c         the knobs as the drumlogue sees them
```

The eight modal units derive their engine from `ModalSynth` (CRTP: static
dispatch, no virtual calls) and supply only their family: the strike recipe
(`NoteOn`), the per-voice render and what a preset loads into a voice.  The
noise and cymbal units have their own knob layouts and engines built from the
same pieces.  The kernel keeps its drum in `modal_drum_kernel.h` (tables in
`modal_drum_data.h`) instead of `voice.h`.

**The knobs.**  Pages 1-2 are the common knobs (`common_knobs.h`).  On the
eight modal units pages 3-6 are the modal engine's standard DEDICATED set —
page 3 the strike (`MlltRes` `MlltStif` `VlMllRes` `VlMllStf`), page 4 the
bank and its length (`Partls` `Model` `Dkay` `Rel`), page 5 the body
(`Mterl` `HitPos` `Inharm` `TubRad`), page 6 the noise burst (`NzMix`
`NzRes` `NzFltr` `NzFltFrq`) — and each of those enumerators is also a ROLE:
what `ModalSynth` sets or maps for it.  A unit handles the knobs in three
tiers:

- the common knobs, which `ModalSynth` (or the unit's own engine) hands to
  `CommonKnobs`;
- the standard dedicated knobs: each role's setter and strike mapping are in
  the library.  A unit may RELABEL one in `header.c` to say what it does in
  that family (BrcKick's `MlltRes` is `Thump`); the role, the code name and
  the mapping stay;
- FAMILY knobs: a unit may give a standard slot to a knob of its own.  Its
  `role_at(slot)` returns `kFamilyKnob` there (CRTP: it hides
  `ModalSynth::role_at`), the unit reads the knob at the strike, and its
  `family_knob_text` gives a display string if it needs one.  The standard
  knob it displaced still has a value: the preset's own, from the unit's
  `fixed_knob(preset, role)` (default 0), so every preset plays exactly as it
  did.

A knob's anchor is the value its preset was voiced at: the shipped value,
unless the knob was retuned by ear since.  Then the preset row ships the new
value, the unit lists it in `kRetuned` (`RetunedKnob` in `knobs.h`: preset,
knob, the value it was voiced at), and its `voiced_at(preset, role,
shipped)` returns that old value (CRTP, default: the shipped one), so the
preset now plays exactly what that knob position played before, and every
other position too.  BrcKernel captures its anchors through
`brc::voiced_at(kRetuned, …)` itself.

The knobs a host owns (the common Pitch, Tone, Cutoff, Resnc, plus
VlMllRes where a unit keeps it) keep their place across a
Program change; their `header.c` defaults are one table per layout —
`kModalHostKnobs` in `modal_synth.h` for the eight modal units, `kHostKnobs` in
`presets.h` for the others.  A family knob in VlMllRes' slot loads with the
preset, like any sound-design knob.  Each `.h` file opens with its `From brachetti_common`
block (see [Using and adding helpers](#using-and-adding-helpers)).

## Rules

The repository's [`CODING_GUIDE.md`](../../../CODING_GUIDE.md) applies here
too: no magic numbers (`constants.h`, this library's and each family's),
fast approximations only where an error is tolerated, multiplication by
precomputed inverses.  The rules below are this library's own.

- **Every preset split from the original renders bit-identically to it** at the knob values
  it ships with (BrcWorld and the presets added after the split have no
  counterpart there) (the [equivalence check](../tools/brachetti_equiv/README.md)).
  A change in this folder reaches every unit, so check all twelve:

      cd ../tools/brachetti_equiv
      for u in kick tom kernel snare bar plate cymbal noise; do ./run_equiv.sh ../../brachetti_split/brachetti_$u; done

  and BrcWorld and BrcLippa, which have no original, against renders of
  themselves made before the change (`preset_probe render`); BrcPizzico and
  BrcCordiera likewise; BrcLippa's mymembrane~ presets also against Pd
  (`../tools/brachetti_equiv/mymembrane_check.py`).

  Then `./brachetti_check.sh`: Brachetti must still play all twelve
  families bit for bit as the family units.

  A knob a unit relabelled is compared under its original name
  (`../tools/brachetti_equiv/aliases.txt`); a family knob, which has no
  counterpart there, is left out and named.

- **Keep the float operations in their order.**  The host check is built
  without `-ffast-math`, so `(a * b) * c` and `a * (b * c)` are different
  numbers.  Moving a computation into a helper is safe; reordering it is not.
- **Keep a variable divisor a variable.**  Under the units' `-ffast-math` a
  division by a compile-time constant becomes a multiplication by its
  reciprocal, which moves a coefficient by a rounding step — on a resonator
  bank ringing for seconds that is a measurable phase drift on ARM (the
  kernel keeps its sample rate in `m_sr` for this reason).
- **REFERENCE ANCHORS.**  A preset captures its shipped knob values through
  the same `knob::` functions the live mappings read, and every mapping is a
  function of the delta from them, exact at delta 0 (`knob_exp2(0)` is exactly
  1.0; `fastpow2f(0)` is 1.00002).  (The original clamped the HitPos anchor to
  0..1 while the knob is bipolar; every shipped row is >= 0, so the two agree.)
- **Exact math for coefficients.**  Tuning and decay coefficients use exact
  `expf` / `cosf` / `exp2f`: the `faster*` approximations in `float_math.h`
  are badly wrong for small arguments and shift low mode frequencies.
- **Per-sample code must stay inline.**  GCC's size heuristics can leave a
  method the render loop calls every sample out of line, which costs a call
  per sample and shows up in `arm_cpu.sh` (the plate's `excite()` did, at
  +1.7 %).  In Brachetti, where nine families call the same library code, GCC
  (`-Os`) kept ALL of it out of line: +20 % per voice, enough with a ring-over
  to stop the drumlogue's audio.  So every per-sample function in this library
  is `force_inline` (the SDK's `common/attributes.h`): a new one must be too.
  Compare `arm_cpu.sh` before and after any change to code a render loop runs,
  and `unit_cycles.sh` on Brachetti against the family unit (the same cost).
- **Nothing shared between units.**  A static local of an inline function or
  a template — a table, a buffer — gets GCC's `STB_GNU_UNIQUE` binding, and
  the dynamic loader keeps ONE copy of a unique symbol for every library that
  defines it, drumlogue units included.  Every family unit's preset-name table
  was once `preset_name()::names`, so all of them showed the first-loaded
  unit's Program names (BrcKernel read "Marmba", "TblrBel").  Tables and
  buffers live at namespace scope with `static` (each unit's `kPresetNames`,
  `kModelNames`, ...) or in a `static` function (`knob_text`).
  `arm_size.sh` fails a unit that has a unique symbol, and
  [`multi_load.sh`](../tools/brachetti_equiv/multi_load.sh) loads Brachetti
  and all twelve family units into one process and checks every display string against the unit
  loaded alone.
- **Each unit calls only its own code.**  The twelve family units share C++
  names (`BrachettiSynth`, `brc::RingOver<BrachettiSynth>`,
  `brc::ModalSynth<BrachettiSynth, VoiceState>`), and a call to one that
  is not inlined went through the dynamic linker by name — `NoteOn`,
  `processBlock`, `setParameter`, `getParameterValue` among them.  With
  global symbol binding (`RTLD_GLOBAL`), every unit then ran the first-loaded
  unit's function of that name: on the host BrcKick showed BrcBar's
  instruments, and BrcBar loaded after BrcKick crashed.  The drumlogue seems
  to load units with local binding (several family units have played side by
  side), but each unit's `config.mk` links with `-Wl,-Bsymbolic`, which binds
  the unit's own calls at link time whatever the loader does.  `arm_size.sh`
  fails a unit that leaves a call of its own to the dynamic linker, and
  `multi_load.sh` loads the thirteen units both ways.
- **Include guards, not namespaces, keep the library single.**  Brachetti
  includes every header here at global scope and then each family's
  `synth_engine.h` inside `namespace fam_<family>`; the `#pragma once` of a
  library header is what stops a family's own `#include` of it from
  declaring it again inside that namespace.  Keep `#pragma once` on every
  header, and add a new header to Brachetti's `families.h` list.
- **No constructors.**  Plain structs with default member initialisers, no
  virtual functions, no heap: each unit's global synth object stays
  constant-initialised and loads from the ELF instead of being built at run
  time.  Check `arm_size.sh` after adding members or tables.
- **Only what is shared, and only as it is.**  A change of voicing belongs to
  the unit it is for.  When one family needs a variant of a shared piece, the
  variant stays in that unit (the snare's wires, the plate's shimmer, the
  kick's thump, the cymbal and kernel voices).

## Quirks kept on purpose

The refactor changed no output, so the original's behaviour stays where it is
arguably a bug.  Each is noted at its place in the code:

- Plate: Cowbell's and BellTree's shimmer never decays (its decay is 1.0); the
  voice ends when the rest of it does.
- Plate: a voice still fading out when the preset changes to Tick keeps its
  previous `use_hat` flag until it is struck again.
- Modal units: re-selecting the current preset while a voice rings reloads
  that voice's per-voice tables (`load_voicing_into`) under it, as the
  original does.  The two places where the original then writes state the
  family units no longer have are the documented
  [known differences](../tools/brachetti_equiv/README.md#known-differences).

## Helpers that moved here from the units

Each was a generic piece of a unit's code (or the same step written in
several places); it now has one definition here, with the same arithmetic,
and the units call it:

| Helper | Was in |
|---|---|
| `one_pole_lp`, `one_pole_hp` | cymbal (drivers, DC blockers, level follower), kernel (noise wedge), plate (shimmer), and inside the library (exciter bands, `Transient`) |
| `one_pole_coeff_fast` | cymbal (`pole_coeff`) |
| `Resonator2` | snare (`SnareWires::Band`) |
| `lcg_unit`, `PinkFilter` | cymbal (`frand`, `pink`) |
| `xorshift32` | kernel (noise wedge) and `FastNoise` |
| `tanh_knee`, `brickwall`, `write_stereo` | kernel (`TanhKnee`, `clip`, `write_stereo`) and `MasterStage` |
| `soft_saturate_bus` | cymbal (`soft_saturate`) |
| `off_anchor`, `off_unity` | cymbal (`moved`), kick, tom, `modal_bank.h` (`moved`) |
| `or_default` | snare (`or_default`), plate (Tick's hat Q) |
| `HostKnob`, `is_host_knob`, `seed_host_knobs` | every unit's `loads_with_preset` and `seed_performance_params` |
| `set_all_exciters` | noise and `ModalSynth` (`set_exciters`) |
| `name_at` | every unit's `preset_name`, `model_name`, `noise_filter_name` |
| `format_percent` | cymbal and kernel (Partls' display) |
| `knob_text` | the display buffers every `getParameterStrValue` kept as static locals (shared between units — see the rules) |
| `knob::noise_freq`, `knob::gain_drive` | kernel (`noise_freq`, its reference drive) and `MasterControls` |

## What was removed, and where it still lives

- **Each unit's `dsp_core.h`** became its `voice.h` plus this library.
- **Each unit's own copies** of `float_math.h`, `filter.h`, `envelope.h` and
  `noise.h`: one copy here.  `float_math.h` later moved one level further, to
  `../common`, where every drumlogue unit (the effects too) includes the
  same file.
- **`project.mk`** in every unit: the build script reads it only for the
  platforms with a `manifest.json`; drumlogue projects are found by their
  `Makefile` and `config.mk` (as the SDK's `dummy-synth`).
- **`ChannelPressure` / `Aftertouch` stubs**: no unit callback calls them.
- **Cymbal:** `cym_one_pole_low`, which nothing called after the driver
  filters moved to control rate (its two halves are `pole_coeff` and
  `one_pole`), and the strike's phase-mod amount, which was always 1.0.
- **Kernel:** `ModalDrumKernel::Init`, which nothing called, and
  `Deactivate` / `LiveVoices` / `ModeCount` / `LiveModes`, the introspection
  the original's `kernel_cpu_probe.cpp` reads.  They are still in
  [`../brachetti/modal_drum_kernel.h`](https://github.com/fedemone/logue-sdk/blob/original_brachetti/platform/drumlogue/brachetti/modal_drum_kernel.h);
  take them from there if a CPU probe is built for the kernel unit.
- **The Koto's Karplus-Strong waveguide** was never part of a family unit; it
  lives on in the original (see the family README).
