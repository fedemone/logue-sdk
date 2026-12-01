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

## The knobs

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| 1 | Folder | Action | Result | Audio |
| 2 | Seq | Time | Boot | Tone |

- **Folder**: where the test writes and reads.  `Programs` (the folder you
  see over USB) or `Prg/Braq`, `Programs/Braquetti` (made if missing), where
  Braquetti would like its pattern files.
- **Action**, as Braquetti's will be: turn left to `Write?`, then one more
  click to `Write!` and it writes; turn right to `Read?`, then one more
  click to `Read!` and it reads.  `Write?` or `Read?` alone does nothing;
  only that one click acts.  To repeat, turn back to `Write?` (or `Read?`)
  and on again.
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
  for 25 ms (the tone drops out).  Turn the knob to read it again a moment
  after an action.
- **Seq**: `playing` or `stopped`, as the unit sees the sequencer (Play,
  Stop, gates).  Braquetti will use the same to say "stop the sequencer
  first".
- **Time**: how long the last action took.
- **Boot**: the test at boot, in `Programs/Braquetti`, if FileProbe was in
  the program loaded at power-on: `B ok 12ms`, an error as in Result, or
  `late` (the unit was selected after boot, so it did not try).
- **Tone**: a quiet 440 Hz tone (`On`), so a dropout is heard; `Off`.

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

The Multi part with trigs on its steps (any pattern), the drumlogue's other
parts as you usually play, Tone `On`.  Listen to the tone during each
action.

| # | Sequencer | Folder | Do | Note |
|---|---|---|---|---|
| 1 | stopped | `Programs` | Write, then Read | Result, Audio, Time, any dropout |
| 2 | stopped | `Prg/Braq` | Write, then Read | the same |
| 3 | playing | `Programs` | Write, then Read | the same, and whether the drumlogue's own sounds glitch |
| 4 | playing | `Prg/Braq` | Write, then Read | the same |
| 5 | playing | `Prg/Braq` | Write ten times, a second or two apart | the worst Audio and Time |
| 6 | — | — | Power off and on, select FileProbe, Read in both folders | Result: the number of the last write (it survived) |
| 7 | — | — | Over USB: look in `Programs` and `Programs/Braquetti` | the files are there; the drumlogue's program list shows nothing odd |

Also note Seq in tests 1–4 (`stopped` / `playing`) and Boot.

## What the answers decide

- **Writes and reads work stopped and playing, Audio stays near its
  normal**: Braquetti loads and saves pattern files at any time.
- **They work stopped, but playing stalls the audio or fails**: Braquetti
  loads and saves only with the sequencer stopped, and its Action knob
  shows `Stop seq` (stop the sequencer first) while it plays.
- **They fail even stopped** (an error in Result): files only at boot.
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
contents, a jump and a program load that do nothing, a missing folder (the
error number shows), Seq following Play, Stop and gates, every text within
8 characters, the tone switched off.
