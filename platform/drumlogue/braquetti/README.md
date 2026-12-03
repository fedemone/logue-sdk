# Braquetti — a two-lane step sequencer playing Brachetti

> **Disclaimer:** Braquetti is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../README.md#disclaimer) for full terms.

Braquetti is a drumlogue synth unit for the Multi-engine part.  It plays two
lanes of up to 16 steps, in time with the drumlogue's own sequencer.  Each
lane plays one [Brachetti](../brachetti/README.md) family (Kick, Tom, Snare,
Noise…).  Each step holds one of that family's instruments, its level
(velocity, and punch at the top) and its occurrence: every bar, some bars
(`3 of 4`, `Fill4`…), as a flam or as a ratchet.  All twelve families and
their 114 instruments are there, playing exactly as in Brachetti.

**Hardware status.**  An earlier, three-lane build loaded on a drumlogue,
played in time and its knobs worked.  In a second test, two of its patterns
stopped the audio ([PLAN.md](PLAN.md), findings 14–15).  This build has two
lanes and one voice per lane: Brachetti's own envelope of two voices.  It
also has a CPU meter on page 6, to check that on the drumlogue, and the
test's patterns built in as presets
([the next hardware test](#the-next-hardware-test)).  It has not run on a
drumlogue yet.

| | |
|---|---|
| Unit name on the drumlogue | `Braquetti` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x42725174` ('BrQt') |
| Presets | 17: `Pause 0` … `Pause 4` (the start pause), four test patterns, eight pattern files |
| Knobs | 24 (pages 1–6) |
| ARM size (SDK Makefile) | .text 168,028 · .rodata 69,168 · .data.rel.ro 2,796 · .data 46,688 · .bss 365,024: Brachetti's, plus 14.2 KB of code and 18.7 KB of data (8 KB of it the file buffer, 5.5 KB the test patterns' text) |

## Setting it up

1. Build it and copy it to the drumlogue (below), restart, and select
   **Braquetti** on the Multi-engine part.
2. Put a trig on **all 16 steps** of the Multi part: each trig is one step of
   Braquetti, so the Multi part's trigs are its clock.
3. Put an **accent on step 1** of the Multi part.  It marks the bar for
   Braquetti, so its count stays right whatever happens to a trig.  It does
   not make step 1 louder: levels are set per step in Braquetti.
4. Press Play.  Stop resets: the next Play starts on step 1.

## The knobs

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| 1 | Step 1 | Step 2 | Step 3 | Step 4 |
| 2 | Step 5 | Step 6 | Step 7 | Step 8 |
| 3 | Step 9 | Step 10 | Step 11 | Step 12 |
| 4 | Step 13 | Step 14 | Step 15 | Step 16 |
| 5 | View | Family | Slots | Fill |
| 6 | Decay | Tone/Lvl | CPU | Limit |

### View: what the step knobs edit

**View** chooses which lane pages 1–4 show and edit, and what they show of
it.  Family, Slots, Decay and Tone/Lvl follow the lane in view.

| View | Each step knob shows and edits |
|---|---|
| `Lane A`, `Lane B` | the step's instrument |
| `Vlane A`, `Vlane B` | the step's level |
| `Occ A`, `Occ B` | the step's occurrence |

The three views of a lane edit the same 16 steps.  An instrument chosen in
`Lane A` keeps its level and occurrence in `Vlane A` and `Occ A`.  In every
view a step without an instrument shows `---` (its level and occurrence
cannot be set), a refused step `!!!` (below), and a step past the lane's
Slots `X`.

**Instruments** (`Lane` views): each click moves one instrument, right from
`---` to the family's first and on, left back down to `---`.

**Levels** (`Vlane` views): turn right for louder.  A new step plays at
`Vel 64`, the drumlogue's normal trig.

| Level | Velocity | Punch |
|---|---|---|
| `Vel 16`, `Vel 32`, `Vel 48` | 16, 32, 48 | as shipped: ghost and soft notes |
| `Vel 64` | 64 | as shipped |
| `Vel 80`, `Vel 96`, `Vel 112` | 80, 96, 112 | as shipped |
| `Vel 127` | 127: the level Brachetti voices every instrument at | as shipped |
| `Punch 1`, `Punch 2`, `Punch 3` | 127 | the family's Punch knob +33, +66, +100 for that hit |

Velocity is a physical model's excitation: a higher one is louder and
brighter, as an accent is on Brachetti.  Punch sharpens the transient
(every family has a Punch knob); it changes only that hit, never a sound
already ringing.

**Occurrences** (`Occ` views): when the step plays, and how.  A new step
plays `Always`.

| Occurrence | The step plays |
|---|---|
| `Always` | every pass |
| `Flam` | every pass, after a soft grace note 20 ms before it |
| `Ratch2`, `Ratch3` | every pass, as two or three hits spread evenly over the step |
| `1 of 2`, `2 of 3`, `1 of 4`, `2 of 4`, `3 of 4`, `7 of 8`, `15 of 16` | the first N passes of every M: `3 of 4` plays three passes and rests on the fourth |
| `Fill2`, `Fill4`, `Fill8`, `Fill16` | the last pass of every 2, 4, 8, 16 |
| `FillON` | while the Fill switch is on |

A **pass** is one round of the lane's Slots: on a 16-step lane, one bar.
`N of M` and `FillM` answer each other: a groove step at `3 of 4` and a fill
step at `Fill4` give three bars of groove, then the fill on the fourth,
never both.  A flam's grace note comes before the beat, so the main hit stays
on the grid (the first step after Play has none).  Ratchets follow the
step's real length, measured between the Multi part's trigs (16ths, 8ths,
triplets and swing alike).

### The other knobs

- **Family** (the lane in view): Kick, Tom, Kernel, Snare, Bar, Plate,
  Cymbal, Noise, World, Lippa, Pizzico, Cordiera
  ([Brachetti's table](../brachetti/README.md#the-presets-one-per-family)
  lists their instruments).  Out of the box lane A is Kick, lane B Snare.
  **Each family plays on one lane only**: the family the other lane plays
  shows `!!!`.  A family change keeps the steps: a step that is on stays on,
  on the same instrument number if the new family has it, otherwise on the
  family's last.
- **Slots** (the lane in view): how many of its 16 steps the lane plays, 1
  to 16.  Two lanes of different lengths make a polyrhythm: lane A on 16,
  lane B on 12, and lane B comes back to its step 1 every 12 trigs.  The
  steps past Slots show `X`, keep what they hold, and come back when Slots
  grows.
- **Fill**: `Off` or `On`, for both lanes: the steps on `FillON` play while
  it is `On`.  Turn it on to play the fills, off to leave them: it is the
  fill button (the drumlogue's buttons do not reach a unit).
- **Decay** (the lane in view): longer or shorter than each instrument's
  own, in 20 steps either way (`Dcy +5`).  It moves the family's own
  decay knob, `Dkay` (Noise: `Rel`), from each instrument's shipped value.
- **Tone/Lvl** (the lane in view): in the `Lane` and `Occ` views, the lane's
  Tone, Brachetti's tilt (`Tone+0.5`; −1.0 to +3.0).  In the `Vlane` views,
  the lane's level (`Lvl 80%`), which balances the two lanes.  The one knob
  edits whichever the view shows, and both are kept.
- **CPU** and **Limit**: the CPU meter (below).  They give way to the
  pattern files (Pattern and Action) once those come.

Decay, Tone and Punch act from the lane's next hit.

### The presets: the start pause, test patterns, pattern files

Braquetti has 17 presets, in the drumlogue's preset menu for the unit:

| Preset | Shows | Loading it |
|---|---|---|
| 0–4 | `Pause 0` … `Pause 4` | sets the start pause: after Play, Braquetti stays silent for 0–4 bars (of 16 trigs), then both lanes start.  The lanes stay as they are |
| 5–8 | `T-BarCrd`, `T-Timpni`, `T-Ratch3`, `T-Poly` | loads a built-in test pattern ([the next hardware test](#the-next-hardware-test)) |
| 9–16 | the name in `braquetti_pattern_0.json` … `_7.json` | loads that [pattern file](#pattern-files).  `Empty 4`: there is no file 4, and loading it clears the steps of both lanes.  `Bad4 ins`: Braquetti could not read file 4 (the [reason](#when-a-file-shows-bad)), and loading it changes nothing |

A pattern preset replaces both lanes (families, Slots, Decay, Tone, level,
every step) and the Fill switch, and leaves the start pause alone.  A Pause
preset changes only the pause.  So: load a pattern, then a pause.  A step
the limits refuse loads as `!!!`, exactly as if you had chosen it with the
knob ([below](#when-the-panel-shows-)).

A drumlogue program keeps the preset loaded last and loads it again with
the program: a program can hold a pattern file, or a start pause.

Turning knobs after loading a pattern edits the lanes as usual; the preset
itself does not change (nothing is saved yet).

### How the knobs behave

- **A knob always shows the lane's content, never the knob's own number**,
  and a turn moves on from what it shows.  The drumlogue keeps its own
  number for every knob, but Braquetti counts only the clicks.  (View, Fill
  and Limit are the exceptions: their number is what they show.)  So one
  knob can edit lane A's value, then lane B's, without jumping.
- **The screen does not redraw by itself.**  After changing View, change
  page to see the steps as they now are.
- **Loading a program does not edit the lanes**: the drumlogue sets every
  knob at once, and Braquetti recognises that as a load, not as turns.

## When the panel shows `!!!`

`!!!` means Braquetti refused what you just chose, to keep the drumlogue's
audio running.  These are restrictions you will hit; they are deliberate.

- **On Family: one family per lane.**  The family the other lane plays
  shows `!!!`; the lane keeps the family it had.  Turn on to a free one.
  (In a hardware test, two lanes on one family stopped the audio at once.)
- **On a step**, for what sounds at the same moment on the two lanes:
  1. **A Timpani plays alone.**  The other lane plays nothing where a
     Timpani (Kernel's `Timpni`) plays, and a Timpani is refused where the
     other lane plays.  The Taiko is not limited.
  2. **At most four Timpani in a row** on a lane (its Slots loop round:
     with 16 Slots, steps 15, 16, 1, 2, 3 are five in a row).
  3. **The two instruments must fit the CPU budget together.**  Every pair
     does, except the Gong with Riq or Pandeir.
  4. **No flam or ratchet on a Timpani** (in the `Occ` views).
- **With two lane lengths**, "the same moment" means every step the other
  lane can meet: with 16 and 12 Slots, lane B's step 5 meets lane A's steps
  1, 5, 9 and 13, round after round.

What breaks a rule is always what you chose last.  A refused instrument
plays nothing; a refused occurrence plays as `Always`.  A refused step stays
refused until you turn its knob, even when what blocked it is gone (turn it
one click away and back).  Changing a lane's family checks its steps again,
from step 1; changing Slots or the Limit checks every step again.

## The sound

- **Every instrument plays as in Brachetti**, at its shipped settings, but
  for one voice per lane and what the lane's Decay, Tone and the step's
  Punch change.  Braquetti strikes Brachetti's own engines, built in, and
  its host test checks a hit sample for sample against Brachetti's engine
  (at Vel 64 and 127, with Punch, at the lane's level).
- **One voice per lane.**  A lane's new hit fades its previous one (in about
  10 ms), as Brachetti does with its Poly at 1: each lane is like a drum
  machine's track.  A long tail (a gong, a timpani, a ride) rings until the
  lane's next hit.  A ratchet's hits cut each other the same way.
- **The lanes of one step strike 1.3 ms apart**, lane A first: one strike
  per audio block, because a strike's first block costs far more than the
  next ones.
- **A CPU budget across the lanes.**  Every voice counts at its
  instrument's measured cost; before a strike that would go over the
  budget, the other lane's older voice fades.  A hit of the same step is
  never faded: the step rules keep a step within the budget.
- **A safety net**: if an engine ever produced a NaN or an infinity, its
  output for that block is silenced and the engine starts afresh, so it
  cannot reach the drumlogue's mix.  CPU shows `NaN` and a count if it ever
  happens.  The host and ARM tests have never seen one.
- **Stop silences everything at once**; the gate's length shapes the noise
  release as it does on Brachetti (a ratchet's release follows its last
  hit).
- MIDI notes and pitch bend are not used: the lanes play the trigs.

## Pattern files

A pattern file holds one pattern: both lanes, every step, the Fill switch.
Braquetti reads up to eight of them, `braquetti_pattern_0.json` …
`braquetti_pattern_7.json`, as presets 9–16.

- **Where**: in `Programs/Braquetti/` on the drumlogue (make the folder over
  USB); a file not there is looked for in `Programs/`.
- **When**: when Braquetti loads, at power-on or when you choose it for the
  Multi part.  After copying or editing files, restart the drumlogue.
- **How to make one**: with a text editor.  The repository's
  [`patterns/`](patterns) folder has the four test patterns as files (the
  same text as the `T-` presets): copy one and change it.

`patterns/braquetti_pattern_3.json`, the `Poly` test:

```json
{
  "format": "braquetti-pattern", "version": 1,
  "number": 3,
  "name": "Poly",
  "fill": "Off",
  "lanes": [
    { "family": "Kick", "slots": 16, "volume": 80, "decay": 0, "tone": 0,
      "inst":  ["Kick2", "---", "---", "---", "Kick2", "---", "---", "---",
                "Kick2", "---", "Kick2", "---", "Kick2", "---", "---", "Kick2"],
      "level": ["Vel 127", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 64", "Vel 64",
                "Vel 64", "Vel 64", "Vel 80", "Vel 64", "Vel 96", "Vel 64", "Vel 64", "Vel 48"],
      "occur": ["Always", "Always", "Always", "Always", "Always", "Always", "Always", "Always",
                "3 of 4", "Always", "Fill4", "Always", "Flam", "Always", "Always", "Ratch2"] },
    { "family": "Noise", "slots": 12, "volume": 80, "decay": 0, "tone": 0,
      "inst":  ["HHat-C", "HHat-C", "HHat-C", "Clap", "HHat-C", "HHat-C", "Shaker", "HHat-C",
                "HHat-C", "HHat-C", "HHat-C", "Clap", "---", "---", "---", "---"],
      "level": ["Vel 96", "Vel 48", "Vel 80", "Vel 112", "Vel 48", "Vel 80", "Vel 64", "Vel 48",
                "Vel 96", "Vel 48", "Vel 80", "Vel 96", "Vel 64", "Vel 64", "Vel 64", "Vel 64"],
      "occur": ["Always", "Always", "Always", "Fill4", "Always", "Always", "FillON", "Always",
                "Always", "Always", "Always", "3 of 4", "Always", "Always", "Always", "Always"] }
  ]
}
```

| Key | What | If left out |
|---|---|---|
| `format`, `version` | `"braquetti-pattern"`, `1` | these |
| `number` | the X of the file's name | X |
| `name` | what the preset shows (8 characters fit) | the number |
| `fill` | the Fill switch: `"Off"` or `"On"` | `"Off"` |
| `lanes` | exactly two, lane A then lane B, on two different families | required |
| `family` | a family, as the Family knob shows it (`Kick`, `Tom`, `Kernel`, `Snare`, `Bar`, `Plate`, `Cymbal`, `Noise`, `World`, `Lippa`, `Pizzico`, `Cordiera`) | required |
| `slots` | 1–16 | 16 |
| `volume` | the lane's level, 0–100 (`Lvl` in the Vlane views) | 80 |
| `decay` | −20 … 20 (`Dcy`) | 0 |
| `tone` | −10 … 30, in tenths (`Tone+0.5` is 5) | 0 |
| `inst` | the 16 steps' instruments, as the step knobs show them; `"---"` is off | all off |
| `level` | the 16 steps' levels: `"Vel 16"` … `"Vel 127"`, `"Punch 1"` … `"Punch 3"` | `"Vel 64"` |
| `occur` | the 16 steps' occurrences: `"Always"`, `"Flam"` … `"FillON"` (the table above) | `"Always"` |

Names match without regard to case.  A list shorter than 16 leaves the rest
at the default.  Steps past the lane's Slots are kept, as on the panel.
Other keys are ignored, so a `"comment": "..."` is fine.

### When a file shows `Bad`

The preset shows `Bad`, the file's number and why, and loading it changes
nothing.  Fix the file on a computer and restart.

| Shows | The file |
|---|---|
| `Bad3 jsn` | is not JSON, or not shaped as above (a missing comma, quote or bracket) |
| `Bad3 fmt` | has another `format` or `version` |
| `Bad3 lan` | does not have exactly two lanes |
| `Bad3 fam` | names a family that does not exist, or none |
| `Bad3 ins` | names an instrument the lane's family does not have |
| `Bad3 lvl` | names a level that is not one |
| `Bad3 occ` | names an occurrence that is not one |
| `Bad3 val` | has `slots`, `volume`, `decay`, `tone` or `fill` out of range, or more than 16 steps |
| `Bad3 dup` | has both lanes on one family |
| `Bad3 num` | has a `number` that is not the 3 of its name |
| `Bad3 big` | is over 8 KB |
| `Bad3 rd` | is there but could not be read |

## What it does not do yet

- **Saving patterns.**  Pattern files are read (presets 9–16), not
  written yet.  The Pattern and Action knobs (page 6: browse by name, load,
  save) come once [FileProbe](../file_probe/README.md) has shown whether a
  unit can write files while the drumlogue runs ([PLAN.md](PLAN.md),
  "Keeping a pattern").  Until then, edits made with the knobs are lost at
  power-off; write a pattern you want to keep as a file.
- **No song mode.**  It depends on keeping patterns.

## The CPU meter (page 6)

Braquetti times every audio block it renders with the drumlogue's clock.
The panel reads a knob's text only when a knob of its page turns or the page
is entered, so **turn CPU to read the meter again** (it edits nothing).

| Knob | Shows | |
|---|---|---|
| CPU | the time Braquetti took over the last second / its heaviest single block since Stop, in per cent of an audio block's time (1.33 ms) | `34/87%` |
| Limit | the CPU budget the lanes may use, 50–100 % (100 % = 1,800 on the model's scale), and `L`: audio blocks that started more than half a block late since Stop, a sign the drumlogue fell behind | `100% L0` |

CPU shows `stalled` if the audio thread stops calling Braquetti, `noclk`
without the clock, `NaN n` after the safety net acted.  With the sequencer
stopped, the drumlogue seems not to call a unit's audio at all (FileProbe's
tone was silent then), so `stalled` while stopped is normal: read the meter
while playing.  Stop zeroes the
heaviest block and `L`.  Lowering the Limit checks every step again: steps
are refused until the pattern fits, and come back when it is raised.

## The next hardware test

Two lanes, one voice each, should keep within what Brachetti runs.  This
test checks it, calibrates the budget, and checks the pattern files.  The
patterns come as presets: no step to set by hand.

**Copy** (over USB, in one go):

| File (from this repository) | To, on the drumlogue |
|---|---|
| `braquetti.drmlgunit` (the build's product) | `Units/Synths/` |
| `file_probe.drmlgunit` ([FileProbe](../file_probe/README.md)) | `Units/Synths/` |
| `patterns/braquetti_pattern_0.json` … `_3.json` | `Programs/Braquetti/` (make the folder) |

Then restart the drumlogue.

**First, FileProbe**: its runs ([its README](../file_probe/README.md#the-test)).
They decide how Braquetti's Load and Save will work.  Its Result counts the
folder's entries: in `Prg/Braq` the four pattern files count too.

**Then Braquetti**: select it on the Multi part with the sequencer stopped,
and set the Multi part up ([above](#setting-it-up): a trig on all 16
steps, an accent on step 1).  The preset menu should show `T-BarCrd` …
`T-Poly`, then `BarCrd`, `Timpni`, `Ratch3`, `Poly` (the files) and
`Empty 4` … `Empty 7`.  If presets 9–12 show `Empty 0` … `Empty 3`,
Braquetti did not find the files: note it, check the folder's name, and run
the rest on the `T-` presets.

Use the same pattern on the drumlogue's own parts for every run, and run
each with them muted, then playing.

| Run | Load | Braquetti plays | Note |
|---|---|---|---|
| 1 | nothing: press Play with both lanes still empty | nothing | CPU idle |
| 2 | `T-BarCrd` | lane A Bar (Marmba 1–4, TblrBel 7), lane B Cordiera (Tabor 5, Daf 7, TomBuzz 8, Marranz 9, Tabor 10, 11, MbiraBz 12) | the second test's pattern 2, which stopped fastest with three lanes |
| 3 | `T-Timpni` | lane A Kernel (Timpni 1–4, Taiko 5–8), lane B Cymbal (Cymbal 5, Gong 9, Ride 12, 13, 16) | the second test's pattern 1: the Timpani |
| 4 | `T-Ratch3` | Kick2 and AcSnre, `Ratch3` on every step | the densest strikes: six a step |
| 5 | `T-Poly` | lane A Kick on 16 steps, lane B Noise on 12 (below) | the new features; switch Fill (page 5) on and off |
| 6 | `BarCrd`, `Timpni`, `Ratch3`, `Poly` | the same as runs 2–5, read from the files | each sounds and shows exactly as its `T-` preset |
| 7 | `Empty 4` | nothing | the steps of both lanes clear; the families stay |
| 8 | `T-Poly`, then `Pause 2`, then Play | two bars of silence, then the pattern | the start pause after a pattern |
| 9 | save a program with Braquetti and `Poly`; make it the power-on program; restart | `Poly` at power-on | the files read at boot too; the program brings its pattern back |

What `T-Poly` should do: lane A, the kick: step 1 loud (Vel 127); 5; 9 in
three bars of four (`3 of 4`); 11 only every fourth bar (`Fill4`); 13 with a
flam (a soft grace just before); 16 a ratchet of two.  Lane B, the hats,
loops every 12 trigs, so it drifts against the kick and meets it again
every three bars: closed hats at three levels, a clap on its step 4 every
fourth pass (`Fill4`), a clap on its step 12 three passes in four, a shaker
on its step 7 only while Fill is `On`.

Per run, note CPU (`average/peak`: turn the CPU knob to read it again),
Limit's `L`, any click, and whether and when the audio stopped.  If it
stops, read CPU and Limit straight away.

**Files to check afterwards.**  Braquetti writes nothing.  FileProbe writes
`Programs/braquetti_probe.json`, `Programs/Braquetti/braquetti_probe.json`
and, when it is in the power-on program,
`Programs/Braquetti/braquetti_probe_boot.json`.  Look at them over USB
(FileProbe's run 8), send what they hold if anything looks odd, then delete
them; keep the pattern files.

## CPU (the model)

All figures here are estimates.  The CPU was measured under qemu-arm with
the SDK's build flags: a model for comparing cases, not the device's clock.
Two scripts count instructions:

- `test/cpu_cycles.sh` gives the average cost per frame, weighted as
  [`unit_cycles.sh`](../tools/brachetti_equiv/README.md) weights it.
- `test/cpu_blocks.sh` gives the heaviest 64-frame blocks, which matter
  because the drumlogue must finish every block in time.

On this model, BrcKernel's Timpani struck twice (~2,080 on average) runs on
the drumlogue, and Brachetti's first ring-over build (~3,400) stopped its
audio.  The second hardware test showed the model does not tell the whole
story: a three-lane pattern lighter than one that ran stopped the audio.
The meter will tell what the model cannot.

**What each instrument costs** (`kCost` in `limits.h`, re-measured with
`test/instrument_costs.sh` on this build).  Each instrument struck once,
alone: the instructions per frame of its first 32 ms, less the unit's own
37.  A voice costs about that while it sounds:

| Instruments | Cost |
|---|---|
| Timpni (Kernel) | **1,610**: the only heavy one |
| Gong (Cymbal) | **1,010** |
| Riq, Pandeir (World) | **830** |
| Cymbal's others (Cymbal, Ride, RidBel, HHat-O, Splash) | 620–670 |
| Taiko, toms, kicks, snares, plates, Lippa, Cordiera, Shekere | 370–600 |
| Bar, Pizzico, World's others | 330–430 |
| Noise (Clap, hats, shakers) | 250–320 |

**The budget** (`kCpuBudget`) is 1,800 at Limit 100 %, for the live voices
together.

**Patterns on this build** (two lanes, one voice each; the average in
cycles per frame with `cpu_cycles.sh`, the heaviest block in instructions
per frame with `cpu_blocks.sh`):

| Pattern | Average | Heaviest block |
|---|---|---|
| Kick2 / AcSnre, every step, 240 BPM | ~1,088 | ~1,448 |
| Kick2 / AcSnre, both `Ratch3` on every step (six strikes a step), 120 BPM | ~1,105 | ~1,448 |
| Riq / Cymbal, every step, 240 BPM | ~1,505 | ~1,756 |
| Gong / Taiko, every step, 240 BPM | ~1,611 | ~2,460 |
| The second test's pattern 2 on two lanes (Bar, Cordiera), 120 BPM | ~813 (three lanes: ~1,453) | ~1,847 (three lanes: ~3,030) |
| The second test's pattern 1 on two lanes (Kernel, Cymbal), 120 BPM | ~1,636 (three lanes: ~1,743) | ~4,607 (three lanes: ~4,956) |

With one voice per lane, ratchets cost little: a ratchet's hits replace
each other.  The Timpani stays the heaviest by far: its strike is every
block above ~2,500, and a pattern built on it (pattern 1) still averages
close to what the three-lane build did before it stopped.  On the
drumlogue, read the meter on that one first.

## Build

```
build drumlogue/braquetti
```

(see [the drumlogue README](../README.md) for the Docker build environment).
The product is `braquetti.drmlgunit`; copy it to the drumlogue's
`Units/Synths` folder (the [SeqProbe README](../seq_probe/README.md#build-and-install)
has the steps, and what to check if a unit does not show up).  With
`-DBRQ_OVERVIEW` added to `UDEFS` in `config.mk`, page 6 shows the overview
instead (four pictures of both lanes, four steps each), in place of Decay,
Tone/Lvl, CPU and Limit.

## Files

| File | What it holds |
|---|---|
| `unit.cc` | The drumlogue callbacks: gates to hits (ratchets, the flam's grace, the step's length), hits to Brachetti's engines on the audio thread (one strike per block; Program, Tone, Decay, Punch), one voice per lane, the mix, the CPU budget, the NaN guard, the limiter, the CPU meter, the presets |
| `header.c` | The knobs and presets |
| `pattern_file.h` | Pattern files: the reader (by names, with the reason for a refusal) and the writer |
| `test_patterns.h` | The four built-in test patterns, as text: generated, the same as `patterns/` |
| `patterns/` | The test patterns as files, `braquetti_pattern_0.json` … `_3.json`, for the drumlogue's `Programs/Braquetti` |
| `seq_core.h` | The sequencer: two lanes, their steps (instrument, level, occurrence), Slots and passes, the views, one family per lane, refused steps, the overview, the guard against program loads, the clock and the start pause |
| `limits.h` | What each instrument costs, the budget and the Limit, the step rules |
| `catalog.h` | The families and instruments, read from Brachetti's family table (which brings Brachetti's engines in) |
| `family_headers.c` | Brachetti's `family_headers.c`, which the table points to |
| `config.mk`, `Makefile` | The build, as Brachetti's (`-DBRQ_OVERVIEW`: the overview on page 6) |
| `overview.png` | What the overview drew in the three-lane build |
| `PLAN.md` | The hardware findings, the design, what is done and what is missing |
| `test/run_tests.sh` | The host tests (below) |
| `test/make_test_patterns.cc` | The test patterns, by names: writes `patterns/` and `test_patterns.h` (run it on this folder after changing one; the tests check they match) |
| `test/lane_setup.h`, `test/cpu_bench.cpp` | Braquetti set up and playing a pattern through its knobs, for the scripts below |
| `test/cpu_cycles.sh`, `test/cpu_blocks.sh` | The CPU model: the average, the heaviest blocks |
| `test/instrument_costs.sh` | Every instrument's cost: `limits.h`'s table (re-run it when Brachetti's instruments or `unit.cc`'s strike change) |
| `test/soak.cc`, `test/soak.sh` | A pattern for minutes of audio, host or ARM: NaN, subnormals, render time, voices |

## Tests

```
test/run_tests.sh          # host, address and undefined-behaviour sanitizers
ARM=1 test/run_tests.sh    # ARM build (the SDK's flags), under qemu-arm
```

- `core_test`: the sequencer on a small catalog of its own:
  - instruments, clamped at the family's ends; turns counted from either
    number the panel may hold; a jump that resyncs;
  - the views: levels, occurrences in their order, Tone and the lane's
    level on one knob, Decay;
  - Slots: `X` steps, kept and back; a polyrhythm (lane B's step every 12
    trigs);
  - one family per lane; a family change keeping the steps;
  - a program load editing nothing, and a turn that started one undone;
  - the clock: the bar's accent re-aligning a lost trig; every occurrence
    over 16 bars (`3 of 4`, `Fill8` …); `FillON` with the Fill switch;
    ratchets' hits; the flam's grace sent by the step before, at half the
    velocity; the start pause;
  - a Policy refusing an instrument or an occurrence;
  - pattern files: one read by names in any case, with defaults and
    unknown keys; loaded, with what the Policy refuses shown `!!!`; the
    lanes written back, read again, written again to the same text; every
    reason a file is refused (21 broken files), a file cut anywhere, and
    `load_pattern` refusing a pattern it cannot hold;
  - `limits.h`'s rules (Timpani alone, four in a row, the budget at a
    Limit, no ornament on a Timpani, steps that meet across two Slots), and
    that they hold on the whole pattern after 600 random edits;
  - the overview; the queue; gates and knobs on two threads.
- `make_test_patterns`: the test patterns written again must be
  `patterns/` and `test_patterns.h`, byte for byte.
- `catalog_test`: the catalog against Brachetti's engines: 12 families, 114
  instruments, every name within 8 characters, Tom's 32nd instrument; a
  cost in `limits.h` for every instrument, the Timpani the only heavy one,
  and every pair of instruments tried against the budget (only the Gong
  with Riq or Pandeir over it).
- `unit_test`: the whole unit through its drumlogue callbacks:
  - the panel and the presets, every text within 8 characters;
  - a hit sample for sample against Brachetti's engine with the same history
    (Poly 1, as the unit): at Vel 64 on the bar's accent, Vel 127, Punch 3,
    and at 50 % level (on ARM, with `-ffast-math`, within −90 dB per
    render: two source files may round a float differently);
  - Decay and Tone on the family's own knobs, an offset that never builds
    up; the Punch back to its shipped value on the next hit;
  - the Rainstk, whose sound starts 9 ms after its strike;
  - one voice per lane; silence right after a reset; one family per lane;
    both lanes on one step, neither faded;
  - the step measured between trigs; `Ratch3`'s hits a third of a step
    apart; the flam's grace 20 ms before the next trig, then the step;
  - the start pause (preset 2: the first hit 32 trigs in);
  - the pattern presets: the four tests load with nothing refused; `T-Poly`
    as the panel shows it, and its first trig; `T-Ratch3`'s six hits in a
    step; the files from a folder (its `Braquetti` subfolder first), each
    `patterns/` file the same text as its `T-` preset and loading the same;
    a bad instrument, a wrong number, a file too big, broken JSON, a
    missing file; a bad file changing nothing, a Pause keeping the lanes,
    `Empty` clearing them;
  - the CPU load within its budget after every strike, both lanes on every
    step, at Limit 100 % and 50 % (where a step is refused and comes back);
    the Timpani under the rules;
  - gates, knobs and audio on three threads at once, and no render needing
    the NaN guard.
