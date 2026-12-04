# Braquetti — a two-lane step sequencer playing Brachetti

> **Disclaimer:** Braquetti is an unofficial, independently developed unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../README.md#disclaimer) for full terms.

Braquetti is a drumlogue synth unit for the Multi-engine part.  It plays two
lanes of up to 16 steps, in time with the drumlogue's own sequencer.  Each
lane plays one [Brachetti](../brachetti/README.md) family (Kick, Tom, Snare,
Noise…).  Each step holds one of that family's instruments, its level
(velocity, and punch at the top) and its occurrence: every bar, some bars
(`3 of 4`, `Fill4`…), as a flam or as a ratchet.  All twelve families and
their 114 instruments are there, playing exactly as in Brachetti.

**Hardware status.**  The two-lane build ran on a drumlogue (the third
hardware test, [PLAN.md](PLAN.md) findings 22–27): its presets and pattern
files work, and three of its four test patterns played.  The fourth,
`T-Timpni`, stopped the audio after 20–40 s.  Its heaviest audio blocks were
two to three times any other pattern's: Braquetti reloaded the Timpani with
every strike, and the Kernel rebuilt all its modes each time.  This build
reloads an instrument only when it changes (`T-Timpni`'s heaviest block on
the [CPU model](#cpu-the-model): 4,607 → 3,306), and its CPU meter now
tells Braquetti's own time from time spent elsewhere.  It has not run on a
drumlogue yet ([the next hardware test](#the-next-hardware-test)).

| | |
|---|---|
| Unit name on the drumlogue | `Braquetti` |
| dev_id / unit_id | `0x46654465` ('FeDe') / `0x42725174` ('BrQt') |
| Presets | 17: `Pause 0` … `Pause 4` (the start pause), four test patterns, eight pattern files |
| Knobs | 24 (pages 1–6) |
| ARM size (SDK Makefile) | .text 172,900 · .rodata 69,144 · .data.rel.ro 2,764 · .data 48,928 · .bss 366,640: Brachetti's, plus 15.7 KB of code and 18.4 KB of data (8 KB of it the file buffer, 5.5 KB the test patterns' text) |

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

**Levels** (`Vlane` views): how hard the step is struck; turn right for
harder.  A new step plays at `Vel 64`, the drumlogue's normal trig.

| Level | Velocity | Punch | Decay |
|---|---|---|---|
| `Vel 16` | 16: a ghost note | as shipped | 4 steps shorter |
| `Vel 32` | 32 | as shipped | 3 shorter |
| `Vel 48` | 48 | as shipped | 1 shorter |
| `Vel 64` | 64 | as shipped | as the lane's |
| `Vel 80` | 80 | +5 | as the lane's |
| `Vel 96`, `Vel 112` | 96, 112 | +10, +15 | 1 longer |
| `Vel 127` | 127: the level Brachetti voices every instrument at | +20 | 2 longer |
| `Punch 1`, `Punch 2`, `Punch 3` | 127 | +40, +70, +100 | 2 longer |

A harder hit is not only louder, it sounds different, and three things
make it so:

- **Velocity** is the physical model's excitation, and every family's
  engine already voices it: a harder hit is louder and brighter.  It means a
  stiffer mallet on the modal families (Bar, Plate, World…), more thump and
  snap on the Kick, more slap on the Tom, more crack on the Snare, a
  tighter, brighter, longer buzz on the Cordiera, a sharper impulse and
  knock on the Kernel, a longer and brighter ring on the Cymbal, a brighter
  noise on Noise, and a brighter strike or pluck, its pitch starting
  higher, on Lippa and Pizzico.
- **Punch**, the family's transient knob, added to the instrument's own:
  from `Vel 80` up, the attack stands further out of the body.
- **Decay**, in the steps of the lane's Decay knob and added to them: a soft
  hit rings shorter, a hard one longer.  Not on the Kernel, where a decay
  change rebuilds the timpani's modes over the next blocks on the costliest
  instrument there is, nor on the Cymbal, whose velocity already lengthens
  its ring.

A level changes only that hit.  A hit after a louder or a softer one on the
same voice cuts the ringing sound over without a click (Punch glides it in
under the new attack's own edge).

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
  decay knob, `Dkay` (Noise: `Rel`), from each instrument's shipped value;
  a step's level adds its own steps (`Vel 16` four shorter … `Vel 127` two
  longer: [the levels](#view-what-the-step-knobs-edit)).
- **Tone/Lvl** (the lane in view): in the `Lane` and `Occ` views, the lane's
  Tone, Brachetti's tilt (`Tone+0.5`; −1.0 to +3.0).  In the `Vlane` views,
  the lane's level (`Lvl 80%`), which balances the two lanes.  The one knob
  edits whichever the view shows, and both are kept.
- **CPU** and **Limit**: the CPU meter and the CPU budget
  ([below](#the-cpu-meter-page-6)).  They give way to the pattern files
  (Pattern and Action) once those come.

Decay, Tone and Punch act from the lane's next hit.

### The presets: the start pause, test patterns, pattern files

Braquetti has 17 presets, in the drumlogue's preset menu for the unit:

| Preset | Shows | Loading it |
|---|---|---|
| 0–4 | `Pause 0` … `Pause 4` | sets the start pause: after Play, Braquetti stays silent for 0–4 bars (of 16 trigs), then both lanes start.  The lanes stay as they are |
| 5–8 | `T-BarCrd`, `T-Timpni`, `T-Ratch3`, `T-Poly` | loads a built-in [test pattern](#the-test-patterns) |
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

### The test patterns

Built in as presets 5–8, for the hardware tests.  The repository's
`patterns/` holds them as files 0–3 too (`BarCrd`, `Timpni`, `Ratch3`,
`Poly`: the same patterns, read from `Programs/`), and as files 4–7 four
patterns that take `T-Timpni` apart.  All at the drumlogue's tempo, a
step a trig:

| Preset or file | Lane A | Lane B | What for |
|---|---|---|---|
| `T-BarCrd` (5), file 0 | Bar: Marmba 1–4, TblrBel 7 | Cordiera: Tabor 5, Daf 7, TomBuzz 8, Marranz 9, Tabor 10, 11, MbiraBz 12 | the second hardware test's pattern 2, which stopped fastest with three lanes |
| `T-Timpni` (6), file 1 | Kernel: Timpni 1–4, Taiko 5–8 | Cymbal: Cymbal 5, Gong 9, Ride 12, 13, 16 | the second test's pattern 1, on the Timpani: the heaviest instrument |
| `T-Ratch3` (7), file 2 | Kick2, `Ratch3` on every step | AcSnre, `Ratch3` on every step | the densest strikes: six a step |
| `T-Poly` (8), file 3 | Kick on 16 steps | Noise on 12 (below) | the levels and occurrences; switch Fill (page 5) on and off |
| `KrnOnly`, file 4 | as `T-Timpni` | nothing | `T-Timpni`'s lane A alone: the Timpani, and a change to the Taiko and back every bar |
| `CymOnly`, file 5 | nothing | as `T-Timpni` | its lane B alone |
| `TimpOnly`, file 6 | Timpni 1–4 | nothing | the four Timpani alone: no change of instrument |
| `TimpCym`, file 7 | Timpni 1–4 | as `T-Timpni` | `T-Timpni` without the Taiko |

What `T-Poly` should do: lane A, the kick: step 1 loud (Vel 127); 5; 9 in
three bars of four (`3 of 4`); 11 only every fourth bar (`Fill4`); 13 with a
flam (a soft grace just before); 16 a ratchet of two.  Lane B, the hats,
loops every 12 trigs, so it drifts against the kick and meets it again
every three bars: closed hats at three levels, a clap on its step 4 every
fourth pass (`Fill4`), a clap on its step 12 three passes in four, a shaker
on its step 7 only while Fill is `On`.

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
  for one voice per lane and what the lane's Decay and Tone and the step's
  level (its Punch and Decay) change.  Braquetti strikes Brachetti's own
  engines, built in, and its host test checks a hit sample for sample
  against Brachetti's engine (at Vel 16, 64 and 127 and Punch 3, with the
  level's Punch and Decay on the engine's knobs, at the lane's level).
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
  cannot reach the drumlogue's mix.  The CPU knob's `N` counts it if it
  ever happens.  The host and ARM tests have never seen one.
- **Stop silences everything at once**; the gate's length shapes the noise
  release as it does on Brachetti (a ratchet's release follows its last
  hit).
- MIDI notes and pitch bend are not used: the lanes play the trigs.

## Pattern files

A pattern file holds one pattern: both lanes, every step, the Fill switch.
Braquetti reads up to eight of them, `braquetti_pattern_0.json` …
`braquetti_pattern_7.json`, as presets 9–16.

- **Where**: straight in `Programs/` on the drumlogue, next to its
  programs.  Not in a subfolder: the drumlogue does not keep a subfolder of
  `Programs` in step with what USB shows (a folder made over USB was not
  there for the unit, and was gone at the next look:
  [FileProbe's results](../file_probe/README.md#results-fileprobe-11-on-the-drumlogue)).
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
  written yet.  [FileProbe](../file_probe/README.md) showed a unit can
  write and read files at any time, stopped or playing, without disturbing
  the audio, so the Pattern and Action knobs (page 6: browse by name, load,
  save) are next ([PLAN.md](PLAN.md), "Keeping a pattern").  Until then,
  edits made with the knobs are lost at power-off; write a pattern you
  want to keep as a file.
- **No song mode.**  It depends on keeping patterns.

## The CPU meter (page 6)

Braquetti times every audio block it renders, on the drumlogue itself.
The **CPU** knob shows one reading at a time: **each click shows the
next**, and they go round (it edits nothing).  The panel reads a knob's
text only when a knob of its page turns or the page is entered: to read
the same one again, leave page 6 and come back.  The first three are per
cent of an audio block's time (64 frames, 1.33 ms): the last second's mean
/ the heaviest single block since Stop.

| Reading | Shows | Example |
|---|---|---|
| `w` | the wall time Braquetti's render took, from entering it to leaving it | `w25/194` |
| `u` | the audio thread's own CPU time in Braquetti's render: the wall time less any time the thread was preempted or held back.  `w` far above `u` means the time went elsewhere, not into Braquetti | `u22/60` |
| `a` | the audio thread's CPU time per turn of its loop, from one of Braquetti's blocks to the next: Braquetti's render and whatever else the drumlogue runs on that thread in between (its parts, its effects).  Near 100 the thread cannot keep up | `a40/85` |
| `L`, `N` | audio blocks that started more than half a block late, since Stop / renders the safety net silenced (a NaN), since the unit loaded | `L41 N0` |
| runtime/period | how the drumlogue schedules its audio thread: the CPU time the kernel grants it in every period (SCHED_DEADLINE), and the period, in µs.  `pol 1 50`: another policy and its priority; `pol err`: the drumlogue would not say | `1000/1333` |

`w` shows `stalled` if the audio thread stops calling Braquetti (`noclk`
without the clock).  The others keep their last values, so after a stall
they still show what led to it.  (The drumlogue calls a unit's audio with
the sequencer stopped too, as FileProbe showed, so `stalled` is never
normal.)  Stop zeroes the heaviest blocks and `L`.

**Limit** shows the CPU budget the lanes may use, 50–100 % (100 % = 1,800
on the model's scale).  Lowering it checks every step again: steps are
refused until the pattern fits, and come back when it is raised.

## The next hardware test

The fourth run, on this build.  The third showed that the presets and the
pattern files work, and that `T-Timpni` stops the audio after 20–40 s
([PLAN.md](PLAN.md), findings 22–27).  This build takes out the reloads
that made `T-Timpni`'s heaviest blocks two to three times any other
pattern's (now under twice: [CPU (the model)](#cpu-the-model)), and its
[CPU meter](#the-cpu-meter-page-6) tells Braquetti's own time from
time the drumlogue spent elsewhere.  The test checks that `T-Timpni` now
plays, and reads the meter.

**Copy** (over USB, in one go):

| File (from this repository) | To, on the drumlogue |
|---|---|
| `braquetti.drmlgunit` (this build's product) | `Units/Synths/`, over the old one |
| `patterns/braquetti_pattern_4.json` … `_7.json` (new; files 0–3 are already there) | `Programs/`, straight in |

While there, delete what the probes left: `braquetti_probe.json` and
`seqprobe-save.txt` in `Programs/`, and `file_probe.drmlgunit` in
`Units/Synths/` (FileProbe is finished).  Then restart the drumlogue.

**Check the presets** (Braquetti on the Multi part, sequencer stopped):
9–12 show `BarCrd`, `Timpni`, `Ratch3`, `Poly`, and 13–16 `KrnOnly`,
`CymOnly`, `TimpOnly`, `TimpCym`.  Presets 9–12 play exactly what 5–8 play:
the same four patterns, once built in, once read from the files ([the test
patterns](#the-test-patterns)).

**Set up**: the Multi part as before ([above](#setting-it-up): a trig on
all 16 steps, an accent on step 1).  Mute the drumlogue's other parts
(every part but Multi), for every run but the last.  Do not mute the Multi
part: muted, it sends Braquetti no gates and Braquetti plays nothing.

**Each run**:

1. With the sequencer stopped, load the preset.
2. Press Play.  (Stop zeroes the meter's heaviest blocks and `L`: each run
   starts from Stop.)
3. Let it play one minute (`T-Timpni`: two), listening for clicks.
4. On page 6, turn the CPU knob five clicks, one at a time, and note each
   reading: `w…`, `u…`, `a…`, `L… N…` and the scheduling (`1000/1333`, or
   `pol …`).  They go round, so start anywhere.
5. If the audio stops: note after how long, then read the five straight
   away (`w` shows `stalled`, the others keep the values that led to it),
   then restart the drumlogue.

| Run | Load | Checks |
|---|---|---|
| 1 | nothing (right after the restart, both lanes empty) | the meter with Braquetti idle |
| 2 | `T-Timpni` (6), two minutes | the one that stopped.  The clicks at steps 2–4, a Timpani struck while it rings, should be gone too |
| 3 | only if run 2 stopped: `KrnOnly`, `CymOnly`, `TimpOnly`, `TimpCym` (13–16), one minute each, restarting after any that stops | which part of `T-Timpni` stops it |
| 4 | `T-BarCrd` (5) | the meter on a pattern that ran |
| 5 | `T-Ratch3` (7) | the meter on the densest strikes |
| 6 | `T-Timpni` (6), or `T-BarCrd` if run 2 stopped; the drumlogue's other parts unmuted, playing a busy pattern; two minutes | Braquetti beside the drumlogue's own sounds: `a` |
| 7 | `T-Poly` (8), half a minute; then in `Vlane A` step 5 (Kick2, `Vel 64`) to `Vel 16`, then to `Punch 3`, half a minute each | the levels, which now set Punch and Decay too: step 1 (`Vel 127`) brighter, a little longer, its attack standing out of the body; step 5 at `Vel 16` softer, darker and shorter, at `Punch 3` harder than step 1.  No click where a hit lands on a louder or softer one still ringing: step 13's flam (a `Vel 48` grace, then `Vel 96`), step 16's `Vel 48` ratchet after step 13 |

If there is time, two the third run did not note: load `T-Poly`, then
`Pause 2`, then press Play: two bars of silence, then the pattern.  Then
save a program with Braquetti and `Poly` (preset 12), make it the power-on
program and restart: `Poly` plays at power-on (the files are read at boot
too, and the program brings its pattern back).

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

**A level's Punch** (from `Vel 80` up) costs its voice 31–36 more while it
sounds (Kick2, Marmba, Riq, measured as the instruments are), and the unit
counts it with the voice at `kPunchCost`, 40.  The instruments' costs hold
none: every one ships its Punch at 0, and they are measured at `Vel 64`.
The step limits count the instruments only, so two hits with Punch can come
to 80 over a lowered Limit (at 100 % no pair the limits allow comes near
it).

**Patterns on this build** (two lanes, one voice each; the average in
cycles per frame with `cpu_cycles.sh`, the heaviest block in instructions
per frame with `cpu_blocks.sh`):

| Pattern | Average | Heaviest block |
|---|---|---|
| Kick2 / AcSnre, every step, 240 BPM | ~1,096 | ~1,450 |
| Kick2 / AcSnre, both `Ratch3` on every step (six strikes a step), 120 BPM | ~1,105 | ~1,448 |
| Riq / Cymbal, every step, 240 BPM | ~1,507 | ~1,743 |
| Gong / Taiko, every step, 240 BPM | ~1,596 | ~1,933 (the build of the third test: ~2,460) |
| `T-BarCrd`: the second test's pattern 2 on two lanes (Bar, Cordiera), 120 BPM | ~813 (three lanes: ~1,453) | ~1,847 (three lanes: ~3,030) |
| `T-Timpni`: the second test's pattern 1 on two lanes (Kernel, Cymbal), 120 BPM | ~1,567 (three lanes: ~1,743) | ~3,306 (the build of the third test: ~4,607; three lanes: ~4,956) |

With one voice per lane, ratchets cost little: a ratchet's hits replace
each other.  The Timpani stays the heaviest by far.  In the build of the
third test, each of `T-Timpni`'s Kernel strikes (steps 1–5) was a block
above 3,100: Braquetti sent the Program with every strike, and the Kernel took that as a new
instrument, rebuilding all 280 modes and silencing both kettles; where the
lane changed between Taiko and Timpani, the hand-over rebuilt them again
over the next six blocks.  This build sends the Program only when the
instrument changes, and the Kernel rebuilds nothing for the instrument it
already holds ([PLAN.md](PLAN.md), finding 25).  What is left in
`T-Timpni`'s heaviest block (step 1) is the strike: the kettle's full bank
restored, both Kernel copies ringing, and lane B's Ride of the bar before
fading out under the budget.  On the drumlogue, read the meter on that
pattern first.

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
| `test_patterns.h` | The four built-in test patterns, as text: generated, the same as files 0–3 in `patterns/` |
| `patterns/` | The [test patterns](#the-test-patterns) as files for the drumlogue's `Programs` folder: `braquetti_pattern_0.json` … `_3.json` the four built in, `_4` … `_7` `T-Timpni` taken apart |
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
| `test/level_check.py` | The levels on a ringing voice: does a change of level click? (below) |

## Tests

```
test/run_tests.sh          # host, address and undefined-behaviour sanitizers
ARM=1 test/run_tests.sh    # ARM build (the SDK's flags), under qemu-arm
test/level_check.py        # does a change of level click? (about 80 s)
```

`level_check.py` strikes every instrument twice on one voice, as a lane
does, at pairs of levels (`Vel 127>Vel 16`, `Punch 3>Vel 64` …) and gaps of
30–600 ms, through each family unit's own engine
([`strike_roll.cpp`](../tools/brachetti_equiv/strike_roll.cpp)), and reads
the second hit's attack above 6 kHz against the same hit on a silent voice
plus the first hit's ring.  Many instruments already click when struck
again at all ([`restrike_check.py`](../tools/brachetti_equiv/restrike_check.py)),
so each pair is struck with the levels' velocities alone too: it fails
where the levels' Punch and Decay make a restrike more than 3 dB worse
than that.  It reads the level table from `seq_core.h` and `unit.cc`, so
it checks what the unit ships.  Run it after changing the level table or
the shared Punch (`brc::Punch`).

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
    (Poly 1, as the unit): at Vel 64 on the bar's accent; at Vel 127,
    Punch 3 and Vel 16, the engine given the level's Punch and Decay; and at
    50 % level (on ARM, with `-ffast-math`, within −90 dB per render: two
    source files may round a float differently);
  - a level's Punch counted with its voice in the CPU load; its Decay left
    alone on the Kernel and the Cymbal, its Punch not;
  - Decay and Tone on the family's own knobs, an offset that never builds
    up; the Punch and the Decay back to their shipped values on the next
    hit;
  - the Rainstk, whose sound starts 9 ms after its strike;
  - one voice per lane; silence right after a reset; one family per lane;
    both lanes on one step, neither faded;
  - the step measured between trigs; `Ratch3`'s hits a third of a step
    apart; the flam's grace 20 ms before the next trig, then the step;
  - the start pause (preset 2: the first hit 32 trigs in);
  - the pattern presets: the four tests load with nothing refused; `T-Poly`
    as the panel shows it, and its first trig; `T-Ratch3`'s six hits in a
    step; the files from a folder (not from a subfolder of it), each
    `patterns/` file the same text as its `T-` preset and loading the same;
    a bad instrument, a wrong number, a file too big, broken JSON, a
    missing file; a bad file changing nothing, a Pause keeping the lanes,
    `Empty` clearing them;
  - the CPU load within its budget after every strike, both lanes on every
    step, at Limit 100 % and 50 % (where a step is refused and comes back);
    the Timpani under the rules;
  - gates, knobs and audio on three threads at once, and no render needing
    the NaN guard.
