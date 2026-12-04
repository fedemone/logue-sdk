# FileProbe — can a unit write files while the drumlogue runs?

> **Disclaimer:** FileProbe is an unofficial, independently developed test unit, not affiliated with or supported by KORG. Provided "as is" with no guarantee of correct operation; the developer(s) and distributor(s) accept no liability for any damage, defect, or problem resulting from its use. See the [repository disclaimer](../../../README.md#disclaimer) for full terms.

FileProbe is a synth unit that makes no music: a quiet tone, and a file test
from a knob.  It answers one question for
[Braquetti](../braquetti/PLAN.md)'s pattern files: **can a unit read and
write a file while the drumlogue runs**, with the sequencer stopped, and
while it plays?

[SeqProbe](../seq_probe/README.md) showed that files can be read and written
at boot, in `Programs`.  Braquetti's Load and Save are meant for later, from
a knob.  The rule so far has been that the drumlogue allows file handling
only before the sequencer and the synths start.  FileProbe tries it anyway,
carefully:
- the file work runs on the knob's thread, the way Braquetti's would, never
  on the audio thread;
- a file is written the way a song save would be (a temporary file, flushed
  to storage, renamed over the real one), so an interrupted write never
  leaves half a file;
- it touches two files only: `braquetti_probe.json` and, at boot,
  `Braquetti/braquetti_probe_boot.json`, in `Programs`.

> **Status: finished.**  FileProbe 1.1 ran on the drumlogue and answered
> its question: a unit can write and read files while the drumlogue runs,
> stopped and playing, without disturbing the audio, but only straight in
> `Programs` ([Results](#results-fileprobe-11-on-the-drumlogue)).  The
> answers are findings 17–21 in
> [Braquetti's PLAN.md](../braquetti/PLAN.md#what-fileprobe-showed), and
> Braquetti's pattern files are built on them.  It is not needed for any
> test now: delete it from `Units/Synths/` and its `braquetti_probe.json`
> from `Programs/`.  It stays here as a reference and a starting point for
> a new probe.

(The first try, with FileProbe 1.0: with the sequencer stopped, the tone
was not heard and Write and Read did not seem to work.  1.1 added `no
audio` and page 3, to say what happens, and stopped missing a fast turn of
Action.  Stopped, its audio did run and its clicks did arrive, and its tone
is heard with the sequencer stopped: Tone `Off` silences it.)

## The knobs

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| 1 | Folder | Action | Result | Audio |
| 2 | Seq | Time | Boot | Tone |
| 3 | Knobs | Events | | |

- **Folder**: where the test writes and reads.  `Programs` (the folder you
  see over USB) or `Prg/Braq`, `Programs/Braquetti` (made if missing), where
  Braquetti would like its pattern files.
- **Action**: turn left to `Write!` and it writes; turn right to `Read!`
  and it reads.  `Write?` and `Read?` on the way do nothing; arriving at
  `Write!` or `Read!` acts, one click at a time or in one fast turn.  To
  repeat, turn back to `--` and on again.
- **Result**: what the last action did.

  | Shows | |
  |---|---|
  | `W ok #3` | written, read back the same (the third write since the unit loaded) |
  | `R#3 f2` | read: the file holds write #3; the folder holds 2 entries |
  | `R no f1` | read: no probe file there yet; the folder holds 1 entry |
  | `W mk e13`, `W op e30`, `R ls e2` … | failed: the step (mk make the folder, op open, wr write, sy flush, rn rename, rd read back, ls list) and the error number |
  | `W rd dif` | written, but it read back different |
- **Audio**: the longest gap between two audio blocks while the file work
  ran (and 0.2 s after), then the longest in a normal second before it, in
  ms: `1.4/1.4` is fine; `25.0/1.4` means the file work stalled the audio
  for 25 ms (the tone drops out).  `no audio`: the drumlogue has not called
  the unit's audio in the last 0.2 s (expected with the sequencer stopped).
  Turning this knob edits nothing: **turn it one click after every action**
  to make the panel show the new Result and Audio.
- **Seq**: `playing` or `stopped`, as the unit sees the sequencer (Play,
  Stop, gates).  Braquetti will use the same to say "stop the sequencer
  first".
- **Time**: how long the last action took.
- **Boot**: the test at boot, in `Programs/Braquetti`, if FileProbe was in
  the program loaded at power-on: `B ok 12ms`, an error as in Result, or
  `late` (the unit was selected after boot, so it did not try).
- **Tone**: a quiet 440 Hz tone (`On`), so a dropout is heard; `Off`.
- **Knobs** (page 3): the Action's clicks the unit received, and the last
  one: `n3 1>0` is three clicks, the last from `Write?` to `Write!`.  `n0`:
  none arrived.  `n3 brst`: the last one came together with another knob,
  so it was taken for a program load and ignored.
- **Events** (page 3): the last five things that happened, oldest first,
  one letter each (the panel cuts more capital letters short):

  | Letter | |
  |---|---|
  | `P` | Play |
  | `S` | Stop (the drumlogue sends two) |
  | `U` | the drumlogue suspended the unit |
  | `G` | trigs (a run of them is one `G`) |
  | `A` | the audio started (after at least 0.2 s without) |
  | `K` | an Action click arrived |
  | `W`, `R` | the write, the read ran |
  | `B` | an Action click ignored as a program load |

  `SSKKW`: stopped, two clicks arrived and the write ran while stopped.
  `PAGKW`: the clicks arrived only after Play, once the audio ran.
  No `K`: the clicks never arrived.

## Build and install

```
build drumlogue/file_probe
```

Copy `file_probe.drmlgunit` to `Units/Synths/` on the drumlogue (as for
[SeqProbe](../seq_probe/README.md#build-and-install)), restart, and select
**FileProbe** on the Multi-engine part.  For the Boot answer, save a program
with FileProbe in it, make it the program loaded at power-on, and restart
once more.

## The test

The Multi part with a trig on every step (any pattern), the drumlogue's
other parts as you usually play, Tone `On`.

**One action, step by step:**
1. Page 1: turn Action to `Write!` (left) or `Read!` (right).
2. Turn **Audio** one click, so the panel redraws page 1 (it redraws only
   when a knob of the page turns).
3. Note Result and Audio; on page 2, Time and Seq.
4. If Result did not change: on page 3, note Knobs and Events.
5. To act again: Action back to `--`, then on again.

| # | Sequencer | Folder | Do | Note |
|---|---|---|---|---|
| 1 | stopped | `Programs` | Write, then Read | Result, Time, page 3.  No tone and `no audio` are expected: nothing plays, so there is no audio to disturb.  The question is only whether the file work runs |
| 2 | stopped | `Prg/Braq` | Write, then Read | the same |
| 3 | stopped, then Play | `Prg/Braq` | only if runs 1–2 did nothing: Write while stopped, then press Play and turn Audio | did the write happen at Play? (Result, Events) |
| 4 | playing | `Programs` | Write, then Read | Result, Audio, Time, any dropout of the tone, any glitch of the drumlogue's own sounds |
| 5 | playing | `Prg/Braq` | Write, then Read | the same |
| 6 | playing | `Prg/Braq` | Write ten times, a second or two apart | the worst Audio and Time |
| 7 | — | — | Power off and on, select FileProbe, Read in both folders (playing, if stopped did nothing) | Result: the number of the last write (it survived) |
| 8 | — | — | Over USB: look in `Programs` and `Programs/Braquetti` | the files are there; the drumlogue's program list shows nothing odd |

Also note Boot (page 2).

## Results (FileProbe 1.1 on the drumlogue)

Pattern files had been copied over USB into `Programs/Braquetti` before
the run.  The tone was on for run 1, off after.

| Run | Sequencer | Folder | Did | Result | Audio | Time | Knobs, Events |
|---|---|---|---|---|---|---|---|
| 1 | stopped | `Programs` | Read | `R#2 f81` (an earlier write; 81 entries) | 1.4/1.5 | 6.8 ms | `n4 3>4`, `BSPAK…` |
| 2 | stopped | `Prg/Braq` | Write | `W ok #1` | 1.5/1.5 | 13.5 ms | `n8 1>0`, `KKRKK…` |
| 3 | playing | `Prg/Braq` | Write | `W ok #2` | 1.6/1.6 | 18.7 ms | `n15 1>0`, `GKGKG…` |
| 4 | playing | `Programs` | Write, Read | `R#3 f81` | 1.5/1.6 | | `n24 3>4`; no dropout |
| 5 | playing | `Prg/Braq` | Write, Read | `R#4 f2` | 1.6/1.6 | 5.5 ms | `n33 3>4`; no dropout |
| 6 | playing | `Prg/Braq` | Write ten times | `W ok #14` | 1.6/1.6 | 20.2 ms | `n98 1>2`; no dropout |
| 7 | after power off and on | both | Read | `Programs`: `R#3 f81`; `Prg/Braq`: `R#2 f1` | | | `n13 4>3`, `RKKKK…` |
| 8 | over USB | | looked | `Programs/Braquetti` is gone; `Programs` holds `braquetti_probe.json` (and SeqProbe's `seqprobe-save.txt`) | | | |

What it shows:
- **Files work while the drumlogue runs**, stopped and playing: every write
  read back the same, every read found its file, in 5–20 ms.
- **The audio is not disturbed**: the longest gap between audio blocks
  during the file work, 1.4–1.6 ms, is the same as in a normal second (a
  block is 1.33 ms), and no dropout was heard.
- **Stopped, the unit runs**: its audio blocks came (Audio showed gaps,
  not `no audio`) and its clicks arrived (run 2 wrote while stopped).  When
  the unit loads, the drumlogue sets every knob (`B`: Action ignored as part
  of that), then sends Stop and Play (`S`, `P`), then starts the audio
  (`A`), before anything plays.  The tone is heard with the sequencer
  stopped (Tone had to go `Off` to silence it).  FileProbe 1.0's silence
  while stopped was its own click handling, fixed in 1.1.
- **`Programs` works**: the file there kept write #3 through a power cycle,
  and shows over USB.
- **A subfolder does not**: the unit wrote and read `Programs/Braquetti`
  within the session, but the four pattern files copied into it over USB
  were not there for the unit (`f2`: only FileProbe's two files), after a
  power cycle it held an older write (#2, one entry) instead of #14, and
  over USB the folder was gone.  What USB shows and what the unit sees are
  not kept in step below `Programs`.
- **The panel cuts eight capital letters to five and `..`** (`BSPAK..`):
  Events now shows the newest five.

So: Braquetti loads and saves at any time, sequencer stopped or playing,
with no `Stop seq`, and its pattern files go straight into `Programs`.

## What the answers decide

- **Stopped, the clicks never arrive, or arrive only at Play** (page 3):
  the drumlogue does not call the unit while it is stopped.  Braquetti's
  Load and Save then work only while the sequencer plays, and its Action
  knob shows `Play seq` while it is stopped.
- **Writes and reads work stopped and playing, Audio stays near its
  normal**: Braquetti loads and saves pattern files at any time.
- **They work stopped, but playing stalls the audio or fails**: Braquetti
  loads and saves only with the sequencer stopped, and its Action knob
  shows `Stop seq` (stop the sequencer first) while it plays.
- **They fail stopped and playing** (an error in Result): files only at boot.
  Braquetti then reads its pattern files at power-on (when it is in the
  power-on program) and cannot save them.
- **`Prg/Braq` fails where `Programs` works**: the pattern files go
  straight into `Programs`.

After the test, delete the unit and the probe files (`braquetti_probe.json`
in both folders, `braquetti_probe_boot.json`, and the `Braquetti` folder if
it is empty).

## Tests (host)

```
test/run_tests.sh          # host, address and undefined-behaviour sanitizers
ARM=1 test/run_tests.sh    # ARM build, under qemu-arm
```

`probe_test` drives the unit through its callbacks in a temporary folder:
the boot test, a write and a read in each folder, the file's size and
contents, a fast turn and fast clicks that write, a program load that does
not, a missing folder (the error number shows), Seq following Play, Stop
and gates, `no audio` and the audio starting again, the clicks and events
on page 3, every text within 8 characters, the tone switched off.
