# Braquetti — plan

Braquetti is Brachetti with a parallel sequencer built in: **two lanes** of
16 steps, each lane playing one Brachetti instrument family, each step one
instrument (Program) of that family, with its own dynamics and its own
occurrence (when and how it plays).  The sequencer follows the drumlogue's
own sequencer through the Multi-engine part's gates.

This file holds what the hardware showed (SeqProbe, two runs; Braquetti,
two), the design that follows from it, what is done and what is missing.
[README.md](README.md) is the user guide of the build as it is: three
lanes, until the redesign below is built.

## Where it stands

| Area | Done | Missing |
|---|---|---|
| Sequencer | 16 steps per lane read as knob turns; the guard against program loads; the clock (one gate per step, the accent on step 1 marks the bar, Stop restarts); one family per lane; a Policy that refuses a step (`!!!`); clearing | Two lanes; the View knob (instrument, dynamics, occurrence views); bar counting; step and lane occurrences; Fill; the start pause (the unit's preset) |
| Sound | Brachetti's 12 families and 114 instruments, struck exactly as Brachetti strikes them (host test, sample for sample); one voice per lane; per-step accent at velocity 127 | Dynamics levels (Ghost … Punch+), punch through each family's own Punch knob; flam and ratchets (hits inside a step) |
| CPU | Every instrument's cost measured; a budget across lanes; the step limits; one strike per audio block; the Limit knob; a CPU meter timed on the drumlogue; a NaN guard | Stable on the drumlogue: three lanes stopped the audio (findings 14–15).  The limits for ornaments; calibration from a hardware run with the meter |
| Display | Every text within 8 characters; the overview (four bitmaps, hidden, `-DBRQ_OVERVIEW`) | The overview for two lanes, if it comes back |
| Patterns | — | Pattern files (`braquetti_pattern_X.json`): browse, load, save, clear by loading the empty one; whether files can be touched while the drumlogue runs (a probe); song mode |
| Hardware | Loads, plays in time, knobs work (findings 11, 16) | A run that stays up; the calibration run |

## What the drumlogue does (SeqProbe)

| # | Measured | Consequence |
|---|---|---|
| 1 | The panel never redraws by itself.  A knob's text or bitmap is redrawn when a knob on that page turns, and when the page is entered (Clock, Blink, Grid playhead; polling rate 1 Hz, 0 knobs polled) | No blinking cursor, no live playhead.  Every display shows the state at its last redraw |
| 2 | The panel shows about 8 characters per value | Every display text fits in 8 characters |
| 3 | The panel reads the unit's values (`unit_get_param_value`) when a program loads and after a preset loads (Owned 70 at start, 90 after preset ProbeB), not when a page is entered (Owned stayed 70 while the unit held 30).  It counts a turn from its own number (71) | A knob's stored number is not the step's content.  Step knobs are read as turns (+1 / -1) applied to what the step holds: confirmed by the lane prototype (one name per click; `---` → `AcSnre` after a lane change) |
| 4 | A program load sets all 24 knobs at once | The restore guard (a burst of sets is not an edit) is needed |
| 5 | Gates come with velocity 64; an accented trig comes with 127 (run 2: `v64-127`).  The drumlogue's sequencer has accents, not per-step velocity | An accent on step 1 marks the bar: the clock re-aligns there |
| 6 | Counting gates mod 16 drifted: Gate showed step 15 on the first bar, one less each bar.  It is not resets: run 2 had 154 gates, 5 resets, 0 gates between the last two (resets come in pairs, on stop) | Cause unknown; the accent re-alignment (5) makes the count right at every bar anyway |
| 7 | Stop sends `unit_reset` (in pairs), Play `unit_resume` (Event `Rst>Res`); reset runs on the audio thread, gates, knobs and texts on other threads.  The audio thread runs under scheduling class 6, SCHED_DEADLINE (`pol6 0`) | Edits and gates reach the audio thread through lock-free hand-offs |
| 8 | Notes played live did not reach the unit (Event showed only `Rst>Res`) | No step keys as buttons: knobs are the only input |
| 9 | `unit_init` runs when the unit is first used: 18 s after power-on in run 1 (it was in the power-on program), 74 s in run 2 (selected later; file test skipped as `late`).  At boot a file in `Programs/` can be read and written, and it survives a power cycle (4 ms) | Files can be read only when Braquetti is in the program loaded at power-on.  Nothing can be saved while the drumlogue runs |
| 10 | The lane view works: page 4 shows four steps of the lane chosen on page 5, each knob shows and edits its own step | The step pages below |

## What Braquetti did on the drumlogue (first run)

| # | Seen | Consequence |
|---|---|---|
| 11 | It loads and runs, and the knobs work.  At 120 BPM: lane A Kernel, Timpani on steps 1–4, Taiko on 7; lane B Noise, Clap on 3 and 4, HHat-C on 6 and 7, Shaker on 9, ShkBack on 12; lane C Lippa, Snare on 2, 4, 10, 11, 13, 15, 16.  It played fine | The design holds; four Timpani in a row, next to the other lanes, ran |
| 12 | The overview (one 16×16 bitmap for all 48 steps) was too small to use | Four bitmaps, steps 1–4 … 13–16, a 3×3 square per step |
| 13 | Moving lane B onto Lippa, lane C's family, stopped the audio at once (silence, not clicks) | One family per lane (below) |

What 13 was is not established.  The CPU model saw no overload: the
pattern averaged ~1,421 instructions per frame before the move and ~1,466
after, and its heaviest block was ~4,856 before and ~4,951 after
(`test/cpu_blocks.sh`, before the strikes were staggered).  The host build
under the address and undefined-behaviour sanitizers found no fault and no
NaN.  Either the device ran out of time where the model does not show it,
or one engine pair playing two lanes' programs went wrong there.  Either
way, one family per lane removes it.

What the model showed when it was asked why:

- **A strike's first block is the costliest.**  A Timpani's is ~3,250
  instructions per frame, then ~1,650 for the blocks after it.  The
  pattern's heaviest blocks were steps where the Timpani struck with other
  lanes in the same block (steps 2–4).  Since then the lanes of a step
  strike one per block (1.3 ms apart), and the limits play the Timpani
  alone.  The pattern as they now play it peaks at ~4,340, on step 1, where
  older voices are still fading for the Timpani, and ~3,400 on steps 2–4.
  A run of Timpani does not grow the peak: every strike costs the same, the
  first to the eighth (Timpani alone on steps 1–8).
- **Measuring every instrument found two faults**, both fixed:
  - the Rainstk never sounded.  Its sound starts 9 ms after the strike,
    Brachetti's ring-over marks a copy silent after an all-zero block, and
    Braquetti rendered only families marked sounding;
  - the budget counted every voice at its family's heaviest instrument
    (the Cymbal family at the Gong's cost), so Kick2, AcSnre and HHat-O on
    one step faded the kick 2.7 ms after its strike.  It now counts each
    instrument's own cost, and the step limits keep a step within the
    budget.

## What Braquetti did on the drumlogue (second run)

The build with the step limits (one family per lane, the Timpani alone and
at most four in a row, a step within the budget), at 120 BPM.

| # | Seen | Consequence |
|---|---|---|
| 14 | Kernel: Timpani on steps 1–4, Taiko on 5–8.  Cymbal: Cymbal on 5, Gong on 9, Ride on 12, 13, 16.  Pizzico: Harp on 9 and 11, Oud on 12 and 16, Fretls on 14 and 15.  Some clicks after the four Timpani; it ran a minute or two, then silence | The limits did not keep it running |
| 15 | Bar: Marmba on 1–4, TblrBel on 7.  Cordiera: Tabor on 5, Daf on 7, TomBuzz on 8, Marranz on 9, Tabor on 10 and 11, MbiraBz on 12.  Snare: a snare on 15 of the 16 steps, changing instrument on most (AcSnre, BrshSnr, MrchSnr, CajBass, RimShot, CajSlap).  The audio stopped after a few seconds | Not explained by the CPU model (below) |
| 16 | Lane A's Family knob showed `!!!` on Snare and Noise before anything was placed | As designed: lanes B and C start on them (one family per lane) |

**The CPU model does not explain 14 and 15.**  Measured as the build
played them (`cpu_cycles.sh`, `cpu_blocks.sh`), against the first run's
pattern (11), which ran:

| Pattern | Average, cycles per frame | Mean, instructions per frame | Heaviest block | On the drumlogue |
|---|---|---|---|---|
| 11 (Kernel, Noise, Lippa) | ~1,421 | ~1,337 | ~4,856 | ran |
| 14 (Kernel, Cymbal, Pizzico) | ~1,743 | ~1,728 | ~4,956 | clicks, silence after 1–2 min |
| 15 (Bar, Cordiera, Snare) | ~1,453 | ~1,443 | ~3,030 | silence after seconds |

15 is lighter than 11 on both counts, yet failed fastest.  Nor did anything
else show: both patterns ran three minutes on the host (the real build's
`-ffast-math` included) and two under qemu-arm as the ARM build, with no
NaN, no infinity, no subnormal output and no render time growing.  What
the model cannot see: the drumlogue's caches (three families' code and
data per block, where Brachetti renders one), what else ran on the
drumlogue during the test, and calls from two threads at once.  What 14
and 15 share and 11 lacks: a delay-line family (Pizzico, Cordiera) changing
instrument on most of its steps, so both of its ring-over copies stay busy;
11's Lippa played one instrument.

What this build does about it:

- **One voice per lane** (every family's Poly at 1): a lane's new hit
  fades its previous one, and an instrument change keeps the old copy
  ringing only for its 10 ms fade.  On the model, 15's average falls by
  about a quarter, 14's and 11's by about a tenth.
- **A Limit knob** (page 6, 50–100 % of the budget), which re-checks every
  step when it moves, and **a CPU meter** (page 6): the time Braquetti
  takes per audio block, measured on the drumlogue, its heaviest block,
  late blocks, each lane's share.  The next run measures instead of
  guessing (README.md, "The next hardware test").
- **A NaN guard**: a family whose output is not finite is silenced for
  that block and reset, and counted on page 6, so a NaN can never reach
  the drumlogue's mix and effects.
- **The gate release no longer goes through the hit queue**, which has one
  producer: SeqProbe did not tell whether gate-on and gate-off come on the
  same thread.  It is an atomic mask, applied once the gate's strikes are
  done.

If the meter shows the CPU is the cause, the budget and the costs get
calibrated to it; if the limit is low, two lanes (the user's fallback).

## Design (two lanes)

### Why two lanes

Brachetti keeps the whole unit within one instrument's voices (its Poly,
2): on the drumlogue the audio stops at about twice one heavy instrument
(Brachetti's session brief: the original unit hit it twice, the first
ring-over build once).  Three lanes asked for three instruments at once,
and two of the three patterns tried stopped the audio (findings 14, 15).
**Two lanes with one voice each are Brachetti's own envelope**: two voices
at most, plus a 10 ms fade when a lane strikes again.  The CPU meter and
the Limit stay until a hardware run confirms it.

### Knob pages

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| 1–4 | Step 1, 5, 9, 13 | Step 2, 6, 10, 14 | Step 3, 7, 11, 15 | Step 4, 8, 12, 16 |
| 5 (the lane in view) | View | Family | Level | LaneOcc |
| 6 (the pattern) | Pattern | Action | Fill | free (Open decisions, 3) |
| 6 in a meter build (`-DBRQ_METER`, for calibration) | CPU | Lanes | Limit | Clear |

**The eight other knobs.**  The drumlogue gives a unit 24 knobs and the
steps take 16.  The other eight: View, Family, Level, LaneOcc, Pattern,
Action, Fill, and one free.  The start pause is the unit's preset (above),
so it takes none.  Decay and Tone per lane would need two: one is free.
A knob's name is fixed in header.c, so a knob cannot change meaning with
the View (Family would still be labelled Family).  Page 5 holds the lane in
view, page 6 what holds for both lanes; the order is easy to change.

- **View** (absolute, as Lane was) chooses what pages 1–4 show and edit,
  and which lane Family, Level and LaneOcc belong to:

  | View | Each step knob shows and edits |
  |---|---|
  | `Lane A`, `Lane B` | the step's instrument, or `---`: as today |
  | `Accent A`, `Accent B` | the step's dynamics (below) |
  | `Occur A`, `Occur B` | when and how the step plays (below) |

  In every view, a step without an instrument shows `---` (and edits
  nothing), a refused one `!!!`.  The views of a lane edit the same 16
  steps: an instrument chosen in `Lane A` keeps its dynamics and occurrence
  in `Accent A` and `Occur A`.
- **Family**, **Level** and **LaneOcc** are those of the lane in view (A
  or B).
- **Fill** (absolute): which bars are fill bars, for the `Fill`
  occurrences: `Off`, `Every 2`, `Every 4` (default), `Every 8`, `Every16`
  (the last bar of each), or `On` (every bar while it is set: turn it to
  `On` to play the fills now, back to leave them; buttons do not reach a
  unit, finding 8, so this is the fill button).
- **Pattern** and **Action**: pattern files (Keeping a pattern, below).
- **Page 6 in a meter build**, while the CPU is calibrated: `CPU` (the last second's
  average / the heaviest block since Stop, late blocks: `34/87 L0`),
  `Lanes` (each lane's share, NaN guard count: `A12 B9 N0`), `Limit`
  (50–100 % of the budget, re-checks every step), `Clear` (the lane in
  view: two clicks right within 2 s, `ClrLn A?` then `Cleared`; all: two
  clicks left, `ClrAll?` then `AllClear`; one click only arms it, and a
  program load never clears).

### The start pause (the unit's preset)

Braquetti's presets (the drumlogue's preset menu for the unit) are its
start pause, and nothing else: no knob is spent on it.

| Preset | After Play, Braquetti starts |
|---|---|
| `Pause 0` | at once (the default) |
| `Pause 1` … `Pause 4` | after 1 … 4 bars of 16 gates, silent until then |

Both lanes wait together, so what sounds together is unchanged (the limits
need nothing new).  The bars counted for the occurrences start when
Braquetti starts: its bar 1 is the first bar it plays.  A program keeps its
preset, so a program can hold "Braquetti enters at bar 3".

### A lane's occurrence

Each lane has an occurrence of its own (the `LaneOcc` knob, for the lane
in view): which of its bars it plays at all.

| Text | The lane plays |
|---|---|
| `Always` | every bar (the default) |
| `1 of 2`, `2nd of 2` | bars 1, 3, 5 … / bars 2, 4, 6 … |
| `2 of 3` | the first two bars of every three |
| `1 of 4`, `2 of 4`, `3 of 4` | the first one, two, three bars of every four |
| `4th of 4` | the fourth bar of every four |
| `Fill`, `No fill` | fill bars only / every bar but fill bars |
| `From 2`, `From 5`, `From 9` | from bar 2, 5, 9 on: one lane entering after 1, 4 or 8 bars, for a build-up |

A step plays when its lane plays that bar **and** the step's own
occurrence is true.  Flam and ratchets are the steps' only.

### Dynamics (the Accent views)

Each step plays at one of seven levels.  A turn right is louder.

| Text | Velocity | Punch | |
|---|---|---|---|
| `Ghost` | 24 | shipped | a ghost note |
| `Soft` | 44 | shipped | |
| `Normal` | 64 | shipped | the default: the drumlogue's normal trig |
| `Accent` | 96 | shipped | |
| `Full` | 127 | shipped | the level Brachetti voices every instrument at |
| `Punch` | 127 | +50 | a harder transient |
| `Punch+` | 127 | +100 | the hardest |

Velocity drives each physical model's excitation (louder and brighter, as
on Brachetti).  Punch is each family's own Punch knob (all twelve have one;
the transient shaper of `brachetti_common/voice_layers.h`), which a voice
reads at its strike: Braquetti sets it just before that hit, and the next
Program set (every strike sets Program) restores the shipped value.  So it
shapes that hit only, never a sound already ringing.

### Occurrence (the Occur views)

When the step plays, and how: one value per step, turn right for the next.
Bars count from Play: bar 1 is the first bar after Stop.

| Text | Plays | |
|---|---|---|
| `Always` | every bar | the default |
| `Flam` | every bar, with a soft grace note 20 ms before the step | |
| `Ratch2` | every bar, two hits evenly in the step | |
| `Ratch3` | every bar, three hits evenly in the step | |
| `1 of 2` | bars 1, 3, 5 … | |
| `2nd of 2` | bars 2, 4, 6 … | the answer to `1 of 2` |
| `2 of 3` | the first two bars of every three | |
| `1 of 4` | the first bar of every four | |
| `2 of 4` | the first two bars of every four | |
| `3 of 4` | the first three bars of every four | rests on the fourth |
| `4th of 4` | the fourth bar of every four | a turnaround |
| `Fill` | fill bars only (the Fill knob) | extra hits for the fill |
| `No fill` | every bar but fill bars | makes room for the fill |
| `FillFlam` | every bar, flammed in fill bars | |
| `FillRt2` | every bar, two hits in fill bars | |
| `FillRt3` | every bar, three hits in fill bars | a roll into the next phrase |
| `First` | the first bar after Play only | an intro crash |

Occurrence replaces the probability layer: the same density, but the
pattern repeats exactly (`3 of 4` is 75 % that always rests on bar 4).

### Hits inside a step

- **The step's length** is measured: the time between the last two gates
  (the Multi part may run 16ths, 8ths, triplets, with swing).  Before two
  gates have come, it is the tempo's 16th (`unit_set_tempo` reaches the
  unit: SeqProbe showed `120.0bpm`).
- **Ratchets**: the gate strikes the first hit; the others are scheduled a
  half or a third of the step later.  A hit carries its delay in frames
  through the hit queue, and the audio thread strikes it when it is due
  (still one strike per block).  Each repeat plays at the step's dynamics.
  A repeat after the gate's release gets its own release, so a noise's
  gated tail is as short as the first hit's.
- **Flam**: the grace note comes before the beat, so it is scheduled one
  step ahead: at a gate, if the next step flams (its occurrence true for
  the bar it falls in), a grace is due 20 ms before the next gate, at half
  the step's velocity.  The main hit stays on the grid.  The first step
  after Play has no grace (nothing came before it); a Stop drops a pending
  grace.
- One voice per lane: each hit fades the lane's previous one in ~10 ms,
  as a drum machine track does.

### Limits with two lanes

`!!!` as before, on what was chosen last:
1. One family per lane.
2. A Timpani plays alone on its step; at most four Timpani in a row.
3. A step's two instruments fit the budget together: every pair fits but
   Gong with Riq or Pandeir (1,850 against 1,800).

The rules assume the occurrences let both lanes play: two steps that never
meet (`1 of 2` against `2nd of 2`) are still held to them.
4. **New**: no flam or ratchet on the Timpani (`Flam`, `Ratch2`, `Ratch3`
   and the `Fill…` ornaments show `!!!` there).  A Timpani strike is the
   heaviest block the unit renders (finding 11's analysis); three in one
   step is a strike block every 40 ms.

The budget, the Limit, one voice per lane, one strike per block and the
NaN guard stay as they are.

### Engines

Brachetti on main is one unit holding the twelve families (its presets) and
their 114 instruments (`Program`).  Braquetti uses Brachetti's family table
(`brachetti::kFamilies`): one engine pool, every instrument bit for bit as
in Brachetti.  The whole unit once per lane is not possible (its engines
and table are file-scope statics, one per process).

- **One family per lane** (finding 13): two lanes on one family shared its
  engine pair, and that stopped the audio.
- **A strike** sets the family's `Program`, then the step's Punch where its
  dynamics say so, then gates it at the step's velocity, exactly as
  Brachetti's Program knob and gate do.  The family's Poly is 1 (one voice
  per lane).  The gate's own accent only marks the bar.  Every engine call
  happens on the audio thread, from the hit queue, one strike per block.
- **Render**: every family struck and still sounding or holding a live
  voice renders into a scratch buffer and is summed; a family whose output
  is not finite is silenced and reset; one limiter on the sum; a lane's
  level scales its family.
- **CPU** (`limits.h`): every instrument's cost measured (one strike alone,
  its first 32 ms: `test/instrument_costs.sh`); older voices fade before a
  strike that would go over the budget (1,800 × Limit); a hit of the same
  step is never faded, as the step limits keep a step within it.

### Clock

- The Multi part carries a trig on every step, step 1 accented; each gate is
  one step, an accented gate (velocity above 64) is step 1.
  `unit_reset` (sent on stop) restarts at step 1 and bar 1.
- **Bars**: a bar ends when step 16 wraps to step 1 (or at the accent).
  The bar number drives the start pause, the occurrences and Fill.

### Keeping a pattern: pattern files

**The files.**  `braquetti_pattern_X.json`, X = 0, 1, 2 …, in the folder
`Programs/` of the drumlogue's storage (as seen over USB; on the device
`/var/lib/drumlogued/userfs/Programs`): the one folder files have been
read and written in on the drumlogue (SeqProbe, finding 9; borg keeps its
logs there).  One file, one pattern, both lanes, readable and editable in a
text editor:

```json
{
  "format": "braquetti-pattern", "version": 1,
  "number": 3,
  "name": "Busy",
  "fill": "Every 4",
  "lanes": [
    { "family": "Kick", "level": 80, "occur": "Always",
      "inst":   ["Kick2", "---", "---", "---", "Kick2", "---", "---", "---",
                 "Kick2", "---", "---", "---", "Kick2", "---", "---", "808Sub"],
      "accent": ["Full", "Normal", "Normal", "Normal", "Normal", "Normal", "Normal", "Normal",
                 "Accent", "Normal", "Normal", "Normal", "Normal", "Normal", "Normal", "Ghost"],
      "occur":  ["Always", "Always", "Always", "Always", "Always", "Always", "Always", "Always",
                 "Always", "Always", "Always", "Always", "Always", "Always", "Always", "3 of 4"] },
    { "family": "Snare", "level": 80, "occur": "Always", "inst": [ … ], "accent": [ … ], "occur": [ … ] }
  ]
}
```

- Names, not numbers, as the panel shows them: a file stays right if
  Brachetti's instrument numbers ever move, and reads as the panel does.
- `number` must equal X; a file where it does not, or that does not parse,
  is skipped (and named in the documentation's troubleshooting).
- `name` is the user's (empty by default).  Whether the Pattern knob shows
  it instead of the number is open (Open decisions, 4).
- Not in the file: the start pause (the drumlogue's program keeps the
  preset) and the Limit.

**The knobs.**
- **Pattern** browses the numbers from 0 to X+1, X being the last valid
  file: `3` for an existing file, `4*` for the next number, empty (the `*`).
  A missing number in between shows `2*` too.
- **Action** (header range 0–4, centre 2; the drumlogue passes a strings
  knob's value unsigned, so a range of −2–2 would arrive as 65534–65535,
  found on hardware with Brachetti):

  | Value | Shows | |
  |---|---|---|
  | 0 | `Saved` | reached from `Save?`: saves the pattern shown, overwriting its file or creating it |
  | 1 | `Save?` | |
  | 2 | `--` | no action (the default) |
  | 3 | `Load?` | |
  | 4 | `Loaded` | reached from `Load?`: loads the pattern shown; an empty one clears both lanes |

  Only the one-click step `Save?` → `Saved` or `Load?` → `Loaded` acts; a
  jump does not, and a program load never does.  To act again, turn back
  to `Save?` or `Load?` and on again.
- No Clear knob: loading an empty number clears (the user guide says so).

**The catch: when files can be touched.**  The drumlogue allows file
handling only before the sequencer and the synths start (the rule SeqProbe
was built on: it touched files from `unit_init` at boot only, and never
tried later).  Under that rule:
- at boot, with Braquetti in the power-on program, every pattern file can
  be read into memory, and Load works all session from that copy;
- Save cannot write a file while the drumlogue runs, and what is only in
  memory is lost at power-off.

So Save, as designed, needs files written while the drumlogue runs.  That
was never tried; a probe settles it before Save is built:
**SeqProbe's write test (temporary file, flush, rename, read back) run
from a knob while the drumlogue runs**, sequencer stopped then playing,
listening for any glitch.  The file work would run on the knob's thread,
never the audio thread.  If it fails, Save falls back to the store
gesture (the knobs' numbers kept with the drumlogue's program: about 260
bits, enough for both lanes' families and instruments, not their
dynamics and occurrences), or to boot only.

### Decided

- `N of M`: the first N bars of every M.
- Fill: the last bar of every 2, 4, 8 or 16, or `On` (fills now).
- Flam: the grace note before the beat, scheduled one step ahead.
- The start pause: the unit's preset, 0–4 bars.
- Patterns: files with a number and a name; Pattern and Action knobs;
  loading an empty number clears.

### Open decisions

1. **Files while the drumlogue runs**: the rule says no.  Probe it
   (above), or keep files to boot (Load only; Save through the store
   gesture or not at all)?
2. **"Slot"**: the page 6 description names a Slot knob and a Pattern
   knob.  Is the Slot the pattern number (one knob), or something else
   (then no knob is free)?
3. **The free knob**: one sound knob (Decay), or two (Decay, Tone) if
   another knob goes.
4. **Pattern knob**: the number, or the file's name when it has one.
5. **The folder**: `Programs/` (proven), or a subfolder of it (tidier, not
   yet tried).

## TODO

- [x] SeqProbe, two runs: the drumlogue's panel, threads, gates, files (findings 1–10).
- [x] Align with Brachetti on main: the catalog is Brachetti's family table (12 families, 114 instruments).
- [x] Sequencer core, host-tested: steps read as turns, the restore guard, the clock, one family per lane, the Policy.
- [x] The unit: the callbacks, hits to the family engines, the mix, the limiter; one strike per block; one voice per lane; the per-instrument budget and the step limits; the Limit, the CPU meter, the NaN guard.
- [x] Hardware, first run (findings 11–13) and second run (findings 14–16).
- [ ] **Two lanes** (this design): View, dynamics with punch, step and lane occurrences, Fill, bars, the start pause (presets), ratchets and flam, the limits for ornaments, page 6 (and its meter build); tests (host, ARM, CPU model of ratchets); README.
- [ ] Probe: writing a file while the drumlogue runs (Open decisions, 1).
- [ ] Pattern files: read at boot; Pattern and Action; load; save (if the probe allows); the JSON format documented.
- [ ] Hardware, third run, on the two-lane build with the meter: calibrate the budget (README.md will have the run sheet).
- [ ] Song mode, once a pattern can be kept.

## Code so far

| File | What it holds |
|---|---|
| `seq_core.h` | `brq::Sequencer<Catalog, Policy>`: three lanes × 16 steps, each with an instrument, a probability and an accent; the knobs (steps, Family, Level read as turns; Lane and Layer absolute; one family per lane, a step the Policy refuses, clearing, the four overview bitmaps, 8-character texts); the restore guard (a burst of sets, or sets right after a preset load, edits nothing and undoes the turn it started with); the clock (one gate per step, an accent or the first gate after a reset is step 1); `HitQueue`, the lock-free hand-off from gates to the audio thread.  No constructor, no heap, no clock of its own |
| `limits.h` | `brq::CpuLimits`, the Policy: each instrument's measured cost (`kCost`), the budget and the Limit, the three step limits |
| `catalog.h` | The lanes' families and instruments, read from Brachetti's family table (`../brachetti/brachetti_synth.h`); including it brings Brachetti's engines in (the pool above; link `../brachetti/family_headers.c`).  The core reads only `kFamilies`, `kMaxPrograms`, `family_name`, `programs`, `program_name`, `default_family`.  Defaults: lane A Kick, B Snare, C Noise |
| `test/catalog_test.cc` | The catalog with Brachetti's engines compiled in: the 12 families and their counts (114), every name within 8 characters, the core driving Tom to its 32nd instrument and a family change on the real table |
| `unit.cc`, `header.c`, `family_headers.c` | The unit (README.md, "Files") |
| `test/unit_test.cc` | The whole unit through its callbacks, against Brachetti's engines (README.md, "Tests") |
| `test/cpu_bench.cpp`, `test/cpu_cycles.sh`, `test/cpu_blocks.sh`, `test/instrument_costs.sh` | The CPU estimate: the average, the heaviest blocks, each instrument's cost |
| `test/core_test.cc`, `test/run_tests.sh` | Host test, on a small catalog of its own (no engines): defaults, step turns and their ends, turns counted from the panel's number and from the unit's answer, resync, lane switch, family change keeping positions, level, a program load, a burst that starts with a turn (family change undone), the clock (wrap, accent, reset), the overview, the queue, one family per lane, a Policy refusing a step, `limits.h`'s three rules (and that they hold after 400 random edits), and gates on one thread while knobs edit on another.  `./run_tests.sh` runs all three tests (ASan/UBSan); `ARM=1 ./run_tests.sh` the ARM builds under qemu-arm |

This is the three-lane build.  The two-lane redesign changes `seq_core.h`
(two lanes, views, dynamics, occurrences, bars, Fill), `unit.cc` (hits
inside a step, punch, page 6), `limits.h` (ornaments), `header.c` and the
tests.

Next: the two-lane build (TODO), then the third hardware run.
