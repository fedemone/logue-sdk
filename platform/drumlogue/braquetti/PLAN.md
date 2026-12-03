# Braquetti — plan

Braquetti is Brachetti with a parallel sequencer built in: **two lanes** of
16 steps, each lane playing one Brachetti instrument family, each step one
instrument (Program) of that family, with its own dynamics and its own
occurrence (when and how it plays).  The sequencer follows the drumlogue's
own sequencer through the Multi-engine part's gates.

This file holds what the hardware showed (SeqProbe, two runs; Braquetti,
three; FileProbe, two), the design that follows from it, what is done and what is missing.
[README.md](README.md) is the user guide of the two-lane build, which ran
on a drumlogue once (findings 22–27).

## Where it stands

| Area | Done (built, host- and ARM-tested) | Missing |
|---|---|---|
| Sequencer | Two lanes of 16 steps read as knob turns; View (Lane, Vlane, Occ of lanes A and B); Slots and passes (polyrhythms); levels; occurrences (flam, ratchets, N of M, Fill2-16, FillON) and the Fill switch; the start pause (the presets); one family per lane; refused steps and occurrences (`!!!`); the guard against program loads; the clock | — |
| Sound | Brachetti's 12 families and 114 instruments, struck exactly as Brachetti strikes them (host test, sample for sample); one voice per lane; velocity and Punch per step; Decay and Tone per lane; ratchets and the flam's grace timed from the step measured between trigs | Listening on the drumlogue |
| CPU | Every instrument's cost measured; a budget across the lanes; the step rules (Timpani alone, four in a row, the pair within the budget, no ornament on a Timpani, across two Slots); one strike per block; the Program only when the instrument changes, and the Kernel neither configured again nor rebuilt on a hand-back (finding 25); the Limit; a CPU meter timed on the drumlogue, wall and CPU time, the audio thread's scheduling; a NaN guard | T-Timpni running on the drumlogue (README.md, "The next hardware test") |
| Display | Every text within 8 characters; the overview (four bitmaps of both lanes, `-DBRQ_OVERVIEW`) | — |
| Patterns | FileProbe on the drumlogue: files can be written and read at any time, stopped or playing, without disturbing the audio, straight in `Programs` (findings 17–21); pattern files read when the unit loads, as presets 9–16 (`pattern_file.h`: the format, a reader with reasons, a writer); four built-in test patterns as presets 5–8, the same text as files 0–3 in `patterns/`; files 4–7 take `T-Timpni` apart | The Pattern and Action knobs (browse by name, load, save); song mode |
| Hardware | The three-lane build loads, plays in time, its knobs work (findings 11, 16).  The two-lane build: presets and pattern files work; three of the four test patterns run; T-Timpni stopped the audio (findings 22–27) | The fourth run: T-Timpni with this build's fixes, read on the new meter |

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

## What Braquetti did on the drumlogue (third run)

The two-lane build, at 120 BPM, the four test patterns as presets and as
files (README.md had the run sheet).  The readings, as the user noted them,
are in the table under the findings.

| # | Seen | Consequence |
|---|---|---|
| 22 | The 17 presets show.  `T-BarCrd` … `T-Poly` (5–8) and the files `BarCrd` … `Poly` (9–12) play the same patterns; `Empty 4` … `Empty 7` clear the steps | Pattern files work on the drumlogue, from `Programs`, read at the unit's load.  (Runs 6–12 were noted as "not matching the test list": they did match it, the same patterns as runs 2–5; the run sheet now says so plainly) |
| 23 | The CPU meter's mean: 1 % with nothing playing (stopped or running), `T-Poly` 9 %, `T-Ratch3` 15–16 %, `T-BarCrd` 16 %, `T-Timpni` 23–25 %.  Its heaviest block since Stop: 22 % with nothing playing, 172–236 % with every pattern, the ones that ran included; blocks late: 41–91 with every pattern | The means follow the CPU model: 100 % of a block is about 5,000–7,000 of its instructions per frame.  The heaviest blocks do not: a block over twice its period came with patterns that played without a click, and 22 % with nothing to render.  So the wall time held more than Braquetti's work (the thread preempted or held back, pages loaded at a first strike); the meter now times the audio thread's own CPU time too (README.md, "The CPU meter") |
| 24 | `T-Timpni`, and the same pattern from its file: occasional clicks, then after 20–40 s silence, the meter `stalled` (the audio thread no longer called the unit).  Once (run 07) the whole drumlogue hung: the power button did nothing, it had to be unplugged.  The other three patterns ran | What Brachetti's CPU overloads did on the drumlogue: clicks, then a dead audio interface.  The audio thread fell behind for too long |
| 25 | **Why `T-Timpni`** (the model, `cpu_blocks.sh`): its heaviest blocks were 4,607 instructions per frame (step 1) and 3,621 (steps 2–4), against at most ~1,850 in the other patterns.  Braquetti sent the Program with every strike, and the Kernel's `LoadPreset` of the preset it already played configured the kernel again: all 280 modes rebuilt, both kettles silenced, the struck kettle retuned (about 1,760 of the 3,621).  On step 1, Taiko to Timpani, the ring-over hands the Timpani back to the copy that played it last bar, which configured it again too | Braquetti sends the Program only when the instrument changes (steps 2–4: 3,621 → 1,838).  The Kernel no longer configures itself again for the preset it holds, nor rebuilds its modes when the ring-over hands it back (the copy took the Taiko's knobs, then the Timpani's own: a change undone, which rebuilt all 280 modes over the next six blocks, ~250 each).  `T-Timpni`'s heaviest block: 4,607 → 3,306 (step 1), and four blocks a bar above 2,500 instead of seven; its mean barely moves (1,620 → 1,609: the mean was never the problem).  What is left at step 1 is the strike itself: the kettle's dense fill restored (~400), both Kernel copies ringing, and lane B's Ride of the bar before, faded within 10 ms by the budget (~560 a block meanwhile).  If the fourth run still stops, the next lever is Braquetti's: fade the other lane one step before a Timpani strike, or a Timpani rule that leaves it the step and the one after |
| 26 | The Kernel's restrike clicks (`restrike_check.py kernel`): a kettle struck while it rings, as steps 1–4 do, read 5.8 times a clean restrike's attack (Timpani, 150 ms apart; Taiko 2.2 at 30–60 ms).  Its attack bloom scaled the whole bank, so the ring under the strike dropped to the bloom's floor within a sample.  Sending the Program again (25) changed nothing there: the reload cut the ring just as hard | No bloom on a kettle that still rings (BrcKernel, "Presets"): at most 1.0 at every gap.  A click heard in the next run is then the audio falling behind, not the instrument |
| 27 | Limit's text `100% L41` showed whole when its digits were narrow, as `100% L..` otherwise.  FileProbe's tone is heard with the sequencer stopped (finding 19 again: the audio runs stopped) | Limit shows the Limit alone; the late blocks moved to the CPU knob, whose readings stay within 8 characters, mostly digits |

The readings (CPU: mean / heaviest block since Stop, in per cent of a
block; Limit's `L`: blocks late since Stop).  "Muted": the Multi part
(Braquetti's) muted, the drumlogue's other parts still playing; so the
muted readings (1–2 %) are Braquetti with no gates, playing nothing:

| Run | Loaded | CPU muted | CPU unmuted | `L` | Heard |
|---|---|---|---|---|---|
| 01 | nothing (presets 0–4) | 1/22 % | 1/22 % (stopped 1/8 %) | | |
| 02 | `T-BarCrd` (5) | 2/194 % | 16/194 % | `..` | fine |
| 03 | `T-Timpni` (6) | 1/194 % | 25/194 % | `..` | clicks, silence after 20 s, `stalled` |
| 04 | `T-Ratch3` (7) | 1/236 % | 15/236 % | 41, then `..` | fine |
| 05 | `T-Poly` (8) | 1/236 % | 9/236 % | 51 | fine |
| 06 | `BarCrd` (9) | 1/236 % | 15/236 % | `..` | as 02 |
| 07 | `Timpni` (10) | | 25/236 % | 91 | as 03, then the whole drumlogue hung |
| 08 | `Timpni` (10), after a power cycle | 1/172 % | 23/172 % | `..` | clicks, silence after 40 s, `stalled` |
| 09 | `Ratch3` (11) | 1/181 % | 16/181 % | `..` | as 04 |
| 10 | `Poly` (12) | 1/181 % | 9/181 % | `..` | as 05 |
| | presets 13–16 | | | | `Empty 4` … `Empty 7`: nothing |

## What FileProbe showed

Its run sheet and every reading are in
[its README](../file_probe/README.md#results-fileprobe-11-on-the-drumlogue).

| # | Seen | Consequence |
|---|---|---|
| 17 | FileProbe 1.0, first try: with the sequencer stopped, its tone was not heard, and Write and Read did not seem to work | 1.0 acted only on the single click `Write?` → `Write!`, and took two quick sets of the Action for a program load: a fast turn did nothing.  1.1 acts on arriving at `Write!` however fast, and shows what reaches the unit (`no audio`; page 3: the clicks, the events).  Braquetti's Action knob acts the same way: arriving at `Saved` or `Loaded` |
| 18 | FileProbe 1.1: writes (a temporary file, flushed, renamed) and reads work stopped and playing, in 5–20 ms; the longest gap between audio blocks during the file work stays 1.4–1.6 ms, as in a normal second; no dropout heard, ten writes in a row included | Braquetti loads and saves at any time, from the knob thread.  No `Stop seq` |
| 19 | Stopped, the unit's audio runs (Audio measured gaps, never `no audio`) and its knobs arrive (a write ran while stopped).  When the unit loads, the drumlogue sets every knob, sends a reset and a resume, then starts the audio (Events `BSPA`) | The CPU meter works stopped too.  A program load at boot reaches the unit as the burst the restore guard expects |
| 20 | `Programs` is shared with USB and kept: a file there kept its contents through a power cycle and shows over USB.  `Programs/Braquetti` is not: files copied into it over USB were not there for the unit, the unit's own writes there were not all kept through a power cycle (write #2 instead of #14), and over USB the folder was gone | Pattern files go straight into `Programs`.  Braquetti reads only there |
| 21 | The panel cuts a text of eight capital letters to five and `..` (`BSPAK..`); eight narrower characters (`W ok #14`) show whole | Texts of capitals stay within five; Braquetti's texts are mostly lower case (watch for `..` in the next test) |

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
| 5 | View | Family | Slots | Fill |
| 6 | Decay | Tone/Lvl | Pattern | Action |
| 6 until the pattern files (now) | Decay | Tone/Lvl | CPU | Limit |

**The eight other knobs.**  The drumlogue gives a unit 24 knobs and the
steps take 16.  The other eight: View, Family, Slots, Fill, Decay,
Tone/Lvl, Pattern, Action.  The level and the fills moved into the steps
(the Vlane and Occ views), which freed the two sound knobs; the start pause
is the unit's preset.  No knob was left for the lanes' balance, so the Tone
knob carries it: in the Vlane views it is the lane's level (`Lvl 80%`),
elsewhere its Tone.  That works because those knobs are read as turns: one
knob edits whichever value the view shows, without a jump, and keeps both.
A knob's name is fixed in header.c, so the knob is labelled `Tone/Lvl`.
Until the pattern files come, Pattern and Action are the CPU meter and the
Limit (the next hardware test needs them).

- **View** (absolute) chooses what pages 1–4 show and edit, and the lane
  that Family, Slots, Decay and Tone/Lvl belong to:

  | View | Each step knob shows and edits |
  |---|---|
  | `Lane A`, `Lane B` | the step's instrument, from the lane's family, or `---` |
  | `Vlane A`, `Vlane B` | the step's level (below) |
  | `Occ A`, `Occ B` | the step's occurrence (below) |

  In every view, a step without an instrument shows `---` (and edits
  nothing), a refused one `!!!`, and a step past the lane's Slots `X`.
  The three views of a lane edit the same 16 steps: an instrument chosen in
  `Lane A` keeps its level and occurrence in `Vlane A` and `Occ A`.
- **Family**: the lane's family (one family per lane).
- **Slots**: how many of its 16 steps the lane plays, 1–16 (16 to start).
  The lane loops over its first Slots steps, so two lanes of different
  lengths make a polyrhythm (16 against 12: lane B comes back to its step 1
  every 12 gates).  The steps past Slots show `X`, keep what they hold,
  and come back when Slots grows.
- **Fill** (absolute, both lanes): `Off`, `On`: the steps on `FillON` play
  while it is on.  The fill button, as a knob.
- **Decay** and **Tone/Lvl**: sound for the whole lane.  Decay offsets the
  family's own `Dkay` knob (Noise: `Rel`) from each instrument's shipped
  value, ±20 steps of 1/40 of its range: Braquetti notes the shipped value
  when the instrument changes, so repeated hits never stack the offset.
  Tone is the family's common Tone knob (−1.0 to +3.0); in the Vlane views
  the knob is the lane's level instead.  Both act from the next strike.
- **Pattern** and **Action**: pattern files (Keeping a pattern, below).
- **Page 6 in a meter build**, while the CPU is calibrated: `CPU` (the
  last second's average / the heaviest block since Stop, late blocks:
  `34/87 L0`), `Lanes` (each lane's share, NaN guard count: `A12 B9 N0`),
  `Limit` (50–100 % of the budget, re-checks every step), `Clear`.

### The start pause (the unit's preset)

Braquetti's presets 0–4 (the drumlogue's preset menu for the unit) are its
start pause: no knob is spent on it.  (Presets 5–16 are patterns: below,
"Patterns as presets".)

| Preset | After Play, Braquetti starts |
|---|---|
| `Pause 0` | at once (the default) |
| `Pause 1` … `Pause 4` | after 1 … 4 bars of 16 gates, silent until then |

Both lanes wait together, so what sounds together is unchanged (the limits
need nothing new).  Braquetti's bars start when it starts.  A program
keeps its preset, so a program can hold "Braquetti enters at bar 3".

### Bars and passes

The drumlogue's bar is 16 gates; the accent on the Multi part's step 1
keeps the count right.  A lane of 16 Slots plays one pass per bar; a
shorter lane plays its passes back to back (12 Slots: a pass every 12
gates).  **A step's occurrence counts the passes of its own lane**: on a
lane of 16, passes and bars are the same; on a lane of 12, `1 of 2` plays
every other 12-step pass.  Stop restarts both lanes at step 1, pass 1.

### Level (the Vlane views)

How hard each step is struck.  A turn right is harder.

| Text | Velocity | Punch | Decay steps | |
|---|---|---|---|---|
| `Vel 16`, `Vel 32`, `Vel 48` | 16, 32, 48 | shipped | −4, −3, −1 | ghost and soft notes |
| `Vel 64` | 64 | shipped | 0 | the default: the drumlogue's normal trig |
| `Vel 80`, `Vel 96`, `Vel 112` | 80, 96, 112 | +5, +10, +15 | 0, +1, +1 | |
| `Vel 127` | 127 | +20 | +2 | the level Brachetti voices every instrument at |
| `Punch 1`, `Punch 2`, `Punch 3` | 127 | +40, +70, +100 | +2 | a harder transient |

A harder strike is not only louder (asked after the third run: should a
level not change punch and decay too?).  Three things make it different:

- **Velocity** drives each physical model's excitation, and every family
  already voices it beyond loudness: a stiffer mallet on the modal
  families, more thump and snap on the Kick, more slap on the Tom, more
  crack on the Snare, a tighter, longer buzz on the Cordiera, a sharper
  impulse on the Kernel, a longer, brighter ring on the Cymbal, a brighter
  noise on Noise, a brighter strike starting higher on Lippa and Pizzico.
- **Punch**, each family's own Punch knob (all twelve have one; the
  transient shaper of `brachetti_common/voice_layers.h`), added to the
  instrument's shipped value (0 on every instrument) from `Vel 80` up: the
  attack stands further out of the body.
- **Decay**, in the lane's Decay steps (1/40 of the family's `Dkay` or
  `Rel` range) and added to the lane's: a soft hit rings shorter, a hard one
  longer.  Not on the Kernel (a `Dkay` change rebuilds the Timpani's bank
  of modes over the next blocks, on the costliest instrument: finding 25),
  nor on the Cymbal (its velocity already lengthens and brightens the ring).

Braquetti sets both knobs at every strike, from the instrument's shipped
values, so a level shapes its own hit only.  But each family plays at Poly
1, so a hit re-strikes the voice that still rings, and the Punch is a gain
over the whole voice: a Punch hit's lowered body jumped back to full gain
under the next hit, a click (on most families; worst on BrcLippa's
MmFloor, `Punch 3` then `Vel 16`: ~100 times the top end of a clean
restrike).  `brc::Punch` now glides
the ringing voice to the new hit's curve, under the new attack's own edge
(the shared library's README); `test/level_check.py` checks every
instrument at pairs of levels.  Punch also costs its voice ~30 instructions
per frame while it sounds: the unit counts `kPunchCost` (README.md, "CPU").
The lanes' balance is the lane's level, on the Tone/Lvl knob in the Vlane
views.

### Occurrence (the Occ views)

When the step plays, and how: one value per step, turn right for the next.

| Text | Plays | |
|---|---|---|
| `Always` | every pass | the default |
| `Flam` | every pass, with a soft grace note 20 ms before the step | |
| `Ratch2`, `Ratch3` | every pass, two or three hits evenly in the step | |
| `1 of 2`, `2 of 3`, `1 of 4`, `2 of 4`, `3 of 4` | the first N passes of every M | |
| `7 of 8`, `15 of 16` | the same, resting on the last of 8 or 16 | added: the answers to `Fill8`, `Fill16` |
| `Fill2`, `Fill4`, `Fill8`, `Fill16` | the last pass of every 2, 4, 8, 16 | the fill at the end of a phrase |
| `FillON` | while the Fill switch is on | fills played live |

How the list sums up the discussion, checked:
- **`Always` must be there**: it is every new step's value.
- **Ratchets were in the request before** (2 and 3) and not in the latest
  list; kept.
- **`Fill2` … `Fill16` and `N of M` answer each other**: `3 of 4` rests
  on the fourth pass, which is the one `Fill4` plays; `1 of 2` and `Fill2`
  likewise.  So a groove step at `3 of 4` and a fill step at `Fill4` make
  "three bars of groove, a fill on the fourth" without overlapping.
  `7 of 8` and `15 of 16` are added to answer `Fill8` and `Fill16`.
- **`FillON` needs something to switch it**: the last free knob is the
  Fill switch (Off / On).
- Dropped since the last version: `2nd of 2` and `4th of 4` (they are
  `Fill2` and `Fill4`), `No fill` (the `N of M` answers), the fill
  ornaments, `First`.
- Flam and ratchets are not on the Timpani (`!!!`): the limits below.

Occurrence replaces probability: the same density, but the pattern repeats
exactly (`3 of 4` is 75 % that always rests on the fourth pass).

### Hits inside a step

- **The step's length** is measured: the audio frames rendered between the
  last two gates (the Multi part may run 16ths, 8ths, triplets, with
  swing).  On the drumlogue the audio runs in real time, so that is the time
  to within a block; in a test or a CPU trace it does not depend on how fast
  the host runs.  A Stop forgets the last gate, so the first gate after
  Play measures nothing.  Before two gates have come, the step is the
  tempo's 16th (`unit_set_tempo` reaches the unit: SeqProbe showed
  `120.0bpm`).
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
   show `!!!` there).  A Timpani strike is the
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
- **Bars**: a bar is 16 gates, and the accent re-aligns it.  The bars
  drive the start pause; each lane's passes (Bars and passes, above) drive
  its steps' occurrences.

### Keeping a pattern: pattern files

**The files.**  `braquetti_pattern_X.json`, X = 0, 1, 2 …, in the folder
below.  One file, one pattern, both lanes, readable and editable in a text
editor:

```json
{
  "format": "braquetti-pattern", "version": 1,
  "number": 3,
  "name": "3",
  "fill": "Off",
  "lanes": [
    { "family": "Kick", "slots": 16, "volume": 80, "decay": 0, "tone": 0,
      "inst":  ["Kick2", "---", "---", "---", "Kick2", "---", "---", "---",
                "Kick2", "---", "---", "---", "Kick2", "---", "---", "808Sub"],
      "level": ["Vel 127", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 64",
                "Vel 96", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 32"],
      "occur": ["Always", "Always", "Always", "Always", "Always", "Always", "Always", "Always",
                "Always", "Always", "Always", "Always", "Always", "Always", "Always", "3 of 4"] },
    { "family": "Snare", "slots": 12, "volume": 80, "decay": 0, "tone": 0, "inst": [ … ], "level": [ … ], "occur": [ … ] }
  ]
}
```

- Names, not numbers, as the panel shows them: a file stays right if
  Brachetti's instrument numbers ever move, and reads as the panel does.
- `number` must equal X; a file where it does not, or that does not parse,
  is skipped (and named in the documentation's troubleshooting).
- `name` is what the Pattern knob shows: the number when saved, any other
  name the user writes (up to 8 characters show).
- Not in the file: the start pause (the drumlogue's program keeps the
  preset) and the Limit.

**The knobs.**
- **Pattern** browses the patterns by their `name`: a file's name is its
  number unless the user wrote another in it (with a text editor, on a
  computer; the drumlogue has no way to type).  After the last valid file,
  X, comes `X+1*`: the next number, empty.  A missing number in between
  shows as `2*` too.  A name longer than 8 characters is cut.
- **Action** (header range 0–4, centre 2; the drumlogue passes a strings
  knob's value unsigned, so a range of −2–2 would arrive as 65534–65535,
  found on hardware with Brachetti):

  | Value | Shows | |
  |---|---|---|
  | 0 | `Saved` | reached from `Save?`: saves into the pattern shown, overwriting its file or creating it (its name: the number) |
  | 1 | `Save?` | |
  | 2 | `--` | no action (the default) |
  | 3 | `Load?` | |
  | 4 | `Loaded` | reached from `Load?`: loads the pattern shown; an empty one (`X*`) clears both lanes |

  Arriving at `Saved` or `Loaded` acts, one click at a time or in a fast
  turn that skips `Save?` (finding 17); a program load never does.  To act
  again, turn back to `--` and on again.
- **Stopped or playing**: both work (finding 18), so no `Stop seq`.
- No Clear knob: loading an empty pattern clears (the user guide says so).

**The folder**: straight in `Programs/`, next to the drumlogue's programs
(finding 20: a subfolder is not kept in step with USB).

**Patterns as presets (built, until the Pattern knob).**  For the hardware
test, so no pattern is set step by step:
- presets 5–8, `T-BarCrd`, `T-Timpni`, `T-Ratch3`, `T-Poly`: four test
  patterns built in, as pattern-file text (`test_patterns.h`) read by the
  same reader; the same text is in `patterns/braquetti_pattern_0.json` …
  `_3.json` (`test/make_test_patterns.cc` writes both; the tests check
  they match).  Files 4–7 take `T-Timpni` apart for the fourth hardware
  run (README.md, "The test patterns"): files only, not built in;
- presets 9–16: `braquetti_pattern_0.json` … `_7.json`, read in
  `unit_init` from `Programs`, and shown by their `name`.  No file: `Empty X`, which clears the steps of both lanes.  A
  file the reader refuses: `Bad X` and a three-letter reason (README.md,
  "When a file shows Bad"); loading it changes nothing;
- a pattern preset replaces both lanes and the Fill switch; the start
  pause stays.  A program keeps the preset loaded last, so it can bring a
  pattern file back with it.

The files are read whenever `unit_init` runs, at boot or when the unit is
chosen later: eight small files on the knob thread, which finding 18 shows
is safe while the drumlogue runs.  The file format above gained `fill` and
`volume`; a key left out takes its default.

**When files can be touched: FileProbe decided, at any time** (findings
18–20).  The rule before: the drumlogue allows file handling only before
the sequencer and the synths start, and SeqProbe touched files from
`unit_init` at boot only.  [FileProbe](../file_probe/README.md) wrote and
read a file from a knob while the drumlogue ran, sequencer stopped and
playing, in both folders, and measured any stall of the audio.  The
answers it could have given (the first one came):
- writes work stopped and playing, the audio undisturbed: Load and Save at
  any time;
- they work stopped only: Load and Save with the sequencer stopped, `Stop
  seq` while it plays;
- the knobs reach the unit only while it plays (finding 17): Load and Save
  while playing, `Play seq` while stopped;
- they fail even stopped: files at boot only.  Braquetti reads its pattern
  files at power-on (when it is in the power-on program) and Load works
  from that copy; Save cannot work (the store gesture would keep only the
  instruments and families, about 210 of the 448 bits a pattern needs).

### Decided

- Two lanes, one voice each.
- View: `Lane A/B` (instruments), `Vlane A/B` (level per step), `Occ A/B`
  (occurrence per step).
- Levels: `Vel 16` … `Vel 127` in steps of 16, then `Punch 1` … `Punch 3`.
- Occurrences: `Always`, `Flam`, `Ratch2`, `Ratch3`, `N of M` (the first N
  passes of every M), `Fill2` … `Fill16`, `FillON`.  The flam's grace before
  the beat, scheduled one step ahead.
- Slots: 1–16 steps per lane (polyrhythms); the steps past it show `X`.
- The Fill switch on page 5 (the last free knob).
- Decay and Tone per lane; the lanes' balance on the Tone knob in the
  Vlane views (`Tone/Lvl`).
- The start pause: the unit's preset, 0–4 bars.
- Patterns: files `braquetti_pattern_X.json` with a number and a name; the
  Pattern knob shows the name (the number by default); Action loads and
  saves with a confirming click; loading an empty pattern clears; at any
  time, stopped or playing (no `Stop seq`).  Until then, page 6's last two
  knobs are the CPU meter and the Limit.
- The folder: straight in `Programs` (finding 20).

### Open decisions

- **The CPU budget** (`kCpuBudget`, 1,800 at Limit 100 %) stays until the
  fourth run: if `T-Timpni` holds, the meter's CPU time (`u`, `a`) and the
  audio thread's runtime calibrate it; if it still stops, the diagnostic
  files 4–7 tell which part, and the Timpani's rules tighten.

## TODO

- [x] SeqProbe, two runs: the drumlogue's panel, threads, gates, files (findings 1–10).
- [x] Align with Brachetti on main: the catalog is Brachetti's family table (12 families, 114 instruments).
- [x] Sequencer core, host-tested: steps read as turns, the restore guard, the clock, one family per lane, the Policy.
- [x] The unit: the callbacks, hits to the family engines, the mix, the limiter; one strike per block; one voice per lane; the per-instrument budget and the step limits; the Limit, the CPU meter, the NaN guard.
- [x] Hardware, first run (findings 11–13) and second run (findings 14–16).
- [x] FileProbe, built and host-tested: writes and reads a file from a knob while the drumlogue runs.
- [x] FileProbe, first try: no tone while stopped, Write and Read unclear (finding 17); FileProbe 1.1 tells what reaches the unit.
- [x] **Hardware: FileProbe 1.1's test**: files at any time, straight in `Programs` (findings 18–21).
- [x] Pattern files from `Programs` only (finding 20).
- [x] **Two lanes** (this design): View (Lane, Vlane, Occ), levels with punch, occurrences, passes and Slots, the start pause (presets), ratchets and flam, Decay, Tone and the level, the step rules across two Slots, page 6 with the CPU meter and the Limit; tests (host, ARM); the CPU model of ratchets; README.
- [x] **Hardware: the two-lane build**, third run (findings 22–27): presets and pattern files work; `T-Timpni` stopped the audio.
- [x] `T-Timpni`'s heaviest blocks (4,607 → 3,306 on the model): the Program only when it changes; the Kernel's re-select guard, no rebuild on a hand-back, and its restrike click (findings 25–26); the meter's CPU time, the audio thread's scheduling, diagnostic pattern files 4–7.
- [x] **A level shapes the hit, not only its loudness**: Punch from `Vel 80` up and Decay steps (not on the Kernel and the Cymbal); `brc::Punch` glides a ringing voice to the new hit's curve (the Punch levels clicked on a restrike); a voice's Punch counted in the budget (`kPunchCost`); `test/level_check.py`.
- [ ] **Hardware, fourth run** (README.md, "The next hardware test"): `T-Timpni` on this build, read on the new meter.
- [ ] The engines' own clicks when a ringing voice is struck again (Poly 1, so on every repeated hit of a lane), whatever the levels' knobs: `level_check.py`'s velocities alone read the restrike's top end at up to ~150 times a clean one on the Tom (DjmBass, `Vel 127` then `Vel 16` 30 ms apart), ~50 on the Cymbal (Gong) and the Bar (SltDrLo, StelPan), ~44 on the Kick, ~37 on World (BerimHi), ~7 on Cordiera (Spring); at most 3.3 on the other six.  They live in the family engines (each unit plays them so at Poly 1), as the Kernel's did (finding 26): to be heard in the fourth run, then fixed engine by engine.
- [x] Pattern files read when the unit loads, as presets 9–16; four test patterns as presets 5–8 and as files; the format, the reader (reasons for a refusal) and the writer (`pattern_file.h`), host-tested; the format in the user guide.
- [ ] The Pattern (names) and Action knobs: load, save, at any time (findings 18–20).
- [ ] Calibrate the budget on the meter's CPU time (after the fourth run).
- [ ] Song mode, once a pattern can be kept.

## Code so far

| File | What it holds |
|---|---|
| `seq_core.h` | `brq::Sequencer<Catalog, Policy>`: two lanes × 16 steps, each with an instrument, a level and an occurrence; Slots, passes, the Fill switch, the start pause; the knobs (steps, Family, Slots, Decay, Tone/Lvl read as turns; View and Fill absolute; one family per lane; a step or an occurrence the Policy refuses; the four overview bitmaps; 8-character texts); the restore guard; the clock (one gate per step, the accent re-aligns the bar, a reset restarts), which returns the hits with their ratchets and the flam's grace; `HitQueue`, the lock-free hand-off from gates to the audio thread.  No constructor, no heap, no clock of its own |
| `limits.h` | `brq::CpuLimits`, the Policy: each instrument's measured cost (`kCost`) and a Punch's (`kPunchCost`), the budget and the Limit, the four step rules, the steps that meet across two Slots |
| `catalog.h` | The lanes' families and instruments, read from Brachetti's family table (`../brachetti/brachetti_synth.h`); including it brings Brachetti's engines in.  Defaults: lane A Kick, lane B Snare |
| `pattern_file.h` | `brq::PatternFile<Catalog>`: reads `braquetti_pattern_X.json` into a `Pattern` by names (no heap, no exceptions; a refusal with its reason) and writes one |
| `test_patterns.h`, `patterns/` | The four test patterns, as built-in text and as files 0–3, and four diagnostic patterns as files 4–7 (`T-Timpni` taken apart); `test/make_test_patterns.cc` writes them all |
| `unit.cc`, `header.c`, `family_headers.c` | The unit (README.md, "Files") |
| `test/` | `core_test`, `catalog_test`, `unit_test` (`run_tests.sh`, host and ARM); the CPU model (`cpu_bench.cpp`, `lane_setup.h`, `cpu_cycles.sh`, `cpu_blocks.sh`, `instrument_costs.sh`); the soak (`soak.sh`); the levels on a ringing voice (`level_check.py`) |

Next: the fourth hardware run (TODO).
