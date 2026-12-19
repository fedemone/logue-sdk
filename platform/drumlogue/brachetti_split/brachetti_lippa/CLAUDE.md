# Brachetti Lippa – Session Brief

`brachetti_lippa` (`BrcLippa` on the drumlogue) is the tenth Brachetti family
unit, built after the split: drums from a delay loop — a Karplus-Strong loop
with a Schroeder all-pass inside it, after Miguel Moreno's "Realistic drums
with karplus-strong synthesis" (2022) and his Pd instrument mymembrane~
(pd-mkmr, BSD-3-Clause: README.md keeps its notice).  Presets 0-2 (Snare,
SnrHvy, Bendir) play the loop drum, voiced after recordings of drums; 3-7
(MmSnare, MmKick, MmSnr2, MmTom, MmFloor) play a port of mymembrane~ itself
with Moreno's own settings.  Five presets voiced here as drums rang as
strings: they are `../brachetti_pizzico`'s (BrcPizzico), which carries a
verbatim copy of the loop drum.  README.md has the design, its sources and
credits, the presets and what the knobs do.

## Before changing anything

- **There is no original to compare with.**  `run_equiv.sh` does not apply.
  Before a refactor, render every preset (`preset_probe render 0 7 110 3 dir`,
  built against this directory) and compare after: a refactor must leave the
  files byte-identical.
- **The presets are voiced after recordings** by
  `../../tools/brachetti_equiv/match_samples.py match_specs.py lippa`: Snare and
  SnrHvy after the original brachetti's reference recordings (its `samples/`,
  on the `original_brachetti` branch: set `BRACHETTI_ORIG` as for
  `run_equiv.sh`), Bendir after a Pelle e Legno sample.  To revoice one: change its spec, search with `--state`, then `--rewrite`
  replaces its rows.  Then `preset_probe calib` and update `kOutTrim`.  The
  specs compare each band's decay after 300 ms (`late`): without it the search
  opens the loss filter and the highs ring on like a string's; and on the
  presets with snares their kurtosis (`sparsity`), without which `sn_crackle`
  is invisible.
- **The loop drum has a twin.**  BrcPizzico's `voice.h` `namespace loop` and
  its `strike_loop` are verbatim copies of these: a fix to the loop here
  belongs there too (diff the two).
- **The field order of `Voicing`** must match `VOICING_FIELDS["lippa"]` in
  `match_samples.py`.  The loop drum is on when `lp_level` is above 0,
  mymembrane~ when `mm_level` is (one or the other).
- **mymembrane~ is a port, checked against Pd** (`mm::Membrane`, README.md
  "mymembrane~ in BrcLippa").  Its arithmetic follows Pd's objects; after a
  change run `../../tools/brachetti_equiv/mymembrane_check.py <pd-mkmr>/instruments`
  (Pd renders the patch with its help and demo settings; the five Mm presets
  must correlate ≥ 0.93 over the first 200 ms, with the same t40 and
  periodicity).  The trial of the (now BrcPizzico's) string presets on it is
  `match_specs.py`'s `lippa_mm` at commit 8faf63a; `mm_spec` is kept for a
  drum voiced on it, which goes in `SPECS["lippa"]`.
- **mymembrane~'s restrike and its CPU** (README.md, "Restrikes and CPU on
  mymembrane~").  On a restrike the attack boost shrinks with the old ring's
  level (`Membrane::resume`, `kRingNoBoost`): a full boost on a loud ring
  clicked.  `restrike_check.py lippa` must pass after any change to the
  strike or the restrike.  The voice is the heaviest in the unit: keep
  divisions and the snares' path out of the per-sample code where they can
  be computed at the strike (`dl_rest`/`da_rest`), a snare level
  under `kMmSnaresMin` is not run, and the exciter is skipped on mymembrane~
  voices (`render_voice`'s `exciter_on`: it never sounds there and its noise
  is the loop drum's, not mymembrane~'s).  Measure with `arm_cycles.sh`.
- **The tuning is exact by construction.**  `strike_loop` sets the delay so
  the loop's phase at the note is one period: the delay line plus the phase
  delays of the all-pass, the loss filter and the DC blocker (README.md,
  "Tuning").  Any filter added to the loop must add its phase delay there,
  or the presets go out of tune.  Measure the first resonance after a change
  (README.md, "Verification").
- **Stability.**  The loop gain is capped at `kMaxLoopGain` (0.9995) and every
  filter in the loop has a gain of at most 1, so no knob can make it grow;
  the all-pass gain is clamped to ±0.95.  Keep both true.
- **Shared code.**  The engine is `../../brachetti_common/modal_synth.h`; a
  change in the library reaches all twelve units (run `run_equiv.sh` on the
  eight split units, and the render comparison on BrcWorld and here).  Each
  file's `From brachetti_common` block lists the helpers it uses
  (`../../tools/brachetti_equiv/lib_uses.py --write` / `--check`).
- **A restrike keeps the ring.**  A slot struck while its loop rings keeps
  its delay lines and filter states (`loop::Drum::Motion`, taken before the
  strike's reset and given back after `strike_loop`), and the glide slews
  from the old ring's factor (`k_slew`).  A fresh strike must stay as it is:
  `k_slew` is 0 there and the per-sample path is the old one.
- **Punch** is the shared transient shaper (`brc::Punch`, `voice_layers.h`):
  triggered at the end of NoteOn, applied right after `follow_and_gate`.  At 0
  it is skipped entirely, so every preset renders byte-identically; keep it
  that way.
- **Human touch, accent and ratchets** (`brc::StrikeFeel`, `brc::RollClock`,
  `MasterStage::accent`: brachetti_common README).  Every strike varies a
  little, as a player's would (the human touch, no knob: ±6 % velocity,
  ±0.6 dB, ±0.05 hit position; `-DBRC_NO_TOUCH` builds it out for the check
  tools).  A ratchet's later strokes vary more (±15 % velocity, ±1.5 dB,
  ±0.10 hit position), come from two hands (the odd ones 0.05 off the
  first hand's spot, 0.92 as hard) and land 0-3 ms late (`brc::RingOver`
  holds them back; not under `-DBRC_NO_TOUCH`).  A velocity past 0.8 (MIDI 102 and up)
  is an accent: up to +6 dB, Tone up to 6 brighter for that voice's ring, and
  the master's soft clip drives the attack for 10 ms where the limiter alone
  would duck the body.  Each stroke takes the next of the two voices
  (`strike_voice(note, false, 0)`), and joins that voice's ring only when it
  rings the same note (a fast ratchet, or the round-robin wrapping onto it), carried and handed over as
  on the one-drum families (kick, tom, snare). The hand-over copy loses its
  delay line (`hand_over_lines`); the struck voice keeps it. A stroke on the
  same note within 100 ms is a ratchet's: it glues (the same soft clip, at a
  2.0 ceiling), so the limiter does not cut the ring at every stroke.
  `run_equiv.sh` and `arm_equiv.sh` build with `-DBRC_PLAY_AS_BEFORE`, which
  turns all of this off, so they still compare with the original; check a
  change to it against the last commit instead (build `equiv_driver.cpp` both
  ways, play one script through both).
- **Ringing on.**  `unit.cc` runs the engine as `brc::RingOver` (two copies,
  `../../brachetti_common/ring_over.h`): a Program change while a sound rings
  lets it ring out.  The engine itself is unchanged, so `run_equiv.sh` (which
  drives it directly) still compares it with the original; the ring-over is
  checked by `brachetti_check.sh`.  A buffer outside the class (a delay line)
  needs one bank per copy (`SetBank`, as in BrcLippa).
  The two copies share one instrument's voice budget (the CPU: two
  instruments' voices stopped the drumlogue's audio): the engine provides
  `LiveVoices()`, `VoiceBudget()` and `FadeOldestVoice()`; `ring_budget_check.sh`
  must pass.
- **Also played by [`brachetti`](../../brachetti/README.md)**, which compiles this
  family's `synth_engine.h` inside a namespace (`fam_<family>`) as one of its
  twelve presets.  So: no bare `::` before a family name, and a new
  `#include` from outside this folder must also go in `../../brachetti/families.h`.
  After a change here run `../../tools/brachetti_equiv/brachetti_check.sh` too
  (it must stay IDENTICAL: Brachetti plays this family bit for bit as this unit).
- **Nothing shared between units.**  Tables and buffers at namespace scope
  with `static` (`kPresetNames`, `s_loop_lines`, `s_ap_lines`), never static
  locals of inline functions (STB_GNU_UNIQUE).  `arm_size.sh` and
  `multi_load.sh` check it.  Keep `ULIBS += -Wl,-Bsymbolic` in `config.mk`:
  the family units share C++ names, and without it a unit's own calls went to
  the dynamic linker by name (with global binding, BrcKick ran BrcBar's code);
  `arm_size.sh` fails a unit that leaves one to it, and `multi_load.sh` also
  loads them with global binding.
- **Memory.**  The loops' delay lines (4 × (2048 + 1024) floats, 48 KB) live
  in `.bss`, not in the synth object.  No user-defined constructors.
- **Knobs: common, then dedicated.**  Pages 1-2 (slots 0-7) are the common
  knobs (`../../brachetti_common/common_knobs.h`), the same on all twelve units;
  pages 3-6 are the modal engine's standard set (`brc::ModalLayout`, which
  `header.c` must match slot for slot), except six slots that are BrcLippa's
  own: `Bend` (VlMllRes), `BendTm` (Partls), `Snares` (Model), `Punch` (Rel),
  `Blend` (NzRes), `SnrTone` (NzFltr).  `role_at` returns `brc::kFamilyKnob`
  there; `fixed_knob` gives the displaced knobs their values (Rel each
  preset's `kShippedRel`, Partls 2, Model Drumhd, NzRes 300, NzFltr LP,
  VlMllRes 0).  Every family knob ships 0 (static_asserts) and loads with the
  preset.  `TubRad` is relabelled `ApDelay`.
- **The player's files.** Slots 2-3 are `File` and `Action`, and `unit.cc`
  hands them to `brc::UserFiles` (`../../brachetti_common/user_files.h`; its
  README section *The player's files*), so the engine never sees them and
  every preset row ships 0 there. Save writes every named knob's real value
  (an offset knob's base plus its offset), by name, into `<unit>_<n>.json` in
  the drumlogue's Programs folder.  Loading is on `Program`: past the
  instruments (`header.c`: `BRC_NUM_PROGRAMS + BRC_USER_FILES` positions,
  `BRC_NUM_PROGRAMS` equal to `presets.h`'s count) its last eight positions
  are the files; turned onto a good one, it plays the file's instrument with
  the file's values as the offset knobs' base (`RingOver::LoadKnobs`), the
  panel's offsets on top.  A knob you add is saved and loaded with no change
  here; a knob you rename is skipped in older files (its instrument's value
  stays).  The unit has no presets (`num_presets` 0): the offset knobs, not a
  preset load, keep the panel right.  `user_files_check.sh` must pass; the
  sound tools build with `-DBRC_NO_USER_FILES` (both slots blank, `Program`
  the instruments alone).
- **Offset knobs** (`../../brachetti_common/panel_knobs.h`, `ring_over.h`; the
  library README's *Offset knobs*).  Every knob a Program change sets is a
  `BRC_INSTRUMENT_KNOB(...)` row in `header.c`, written with the knob's own
  range: the panel gets an offset row (0 .. 2·span, its middle the
  instrument's value, its text the move alone, in clicks, "0" at the
  instrument's value: `offset_text.h`), and `header_real.c` compiles
  `header.c` again into `brc_real_header`, the knob's own rows, which
  `unit.cc` hands to `RingOver::SetHeader`.  The engine sees real values only.
  The knobs a Program change leaves (Program, Pitch, Tone, Cutoff, Resnc,
  File, Action) stay plain rows; `offset_knobs_check.sh` fails a unit where
  the two sets differ, and compares its sound with the absolute build
  (`-DBRC_ABSOLUTE_KNOBS`, which the sound tools use).  A new knob a preset
  loads is a `BRC_INSTRUMENT_KNOB`.
- **The loop's knobs are anchored.**  `layer_knobs()` turns the knobs into
  factors (or offsets) once per strike, each exactly 1 (0) at the preset's
  shipped value, so a preset renders byte-identically until a knob moves.  A
  new loop setting that a knob should reach goes through one of them.
  README.md "Knobs" tabulates them.  A knob retuned by ear on hardware ships
  its new value and keeps its anchor where the preset was voiced (`kRetuned`
  in `presets.h`, `brc::RetunedKnob`; the anchors are captured through
  `voiced_at`), so the preset plays what that knob position played: Bendir's
  `Dkay` (1600 → 1410).
- **Per-sample code stays inline** (`force_inline` on `Drum::process` and
  `excite`).

## Measure, do not assume

- ARM sizes: `../../tools/brachetti_equiv/arm_size.sh .`
  (shipped: .text 36628 · .rodata 3396 · .data.rel.ro 112 · .data 40 · .bss 112160).
- CPU: `../../tools/brachetti_equiv/arm_cpu.sh .`
  (shipped: 945.2 ARM instructions per rendered frame);
  `arm_cycles.sh ../../brachetti_split/brachetti_lippa MmFloor 4` (~1510 estimated A7 cycles
  per frame, four voices; ~2240 before the CPU cuts).
- Knobs: `../../tools/brachetti_equiv/knob_liveness.py lippa`.
- Restrikes: `../../tools/brachetti_equiv/restrike_check.py lippa`.

On hardware once: MmFloor clicked when struck again quickly (the restrike
boost; fixed, README.md "Restrikes and CPU on mymembrane~").  Not re-checked
there since the fix.
