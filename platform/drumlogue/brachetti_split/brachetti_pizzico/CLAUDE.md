# Brachetti Pizzico – Session Brief

`brachetti_pizzico` (`BrcPizzico` on the drumlogue) is the twelfth Brachetti
family unit: five plucked strings (Harp, Oud, Fretls, Guitar, BassPiz) from
BrcLippa's Karplus-Strong loop drum, copied verbatim.  They were voiced in
BrcLippa as drums after recordings of drums, rang as strings, were kept as
strings at the exact pitch of their roots, and moved here byte for byte.
README.md has where they come from, the knobs and the credits;
`../brachetti_lippa/README.md` has the loop itself ("The loop drum",
"Tuning").

## Before changing anything

- **There is no original to compare with.**  `run_equiv.sh` does not apply.
  Before a refactor, render every preset (`preset_probe render 0 4 110 3 dir`,
  built against this directory) and compare after: a refactor must leave the
  files byte-identical.
- **The loop is BrcLippa's, verbatim** (`namespace loop` in `voice.h`,
  `strike_loop` in `synth_engine.h`).  A fix to it in one unit belongs in the
  other: diff the two.  BrcLippa's brief has the loop's rules, and they hold
  here: the tuning is exact by construction (any filter added to the loop
  adds its phase delay to `strike_loop`'s sum, or the strings go out of
  tune); the loop gain is capped at `kMaxLoopGain` and every filter in it has
  a gain of at most 1; the all-pass gain is clamped to ±0.95; a restrike
  keeps the ring (`loop::Drum::Motion`, `k_slew`), a fresh strike's path stays
  the old one.
- **The exciter runs on every voice**, even at `exciter_gain` 0: the loop's
  excitation noise comes from its generator (`v.exciter.noise_gen`).
  BrcLippa skips it only on mymembrane~ voices, which have none here.
- **The strings stay in tune.**  Their specs (`match_specs.py`
  `SPECS["pizzico"]`) are `string_spec`s: `lp_hz` is the root's
  equal-tempered frequency and is not free.  The score is against the drum
  each began as, so a search pulls a string back towards it: to improve a
  string, voice it by ear or against a string's recording, with a new spec;
  then `preset_probe calib` and update `kOutTrim`.
- **The field order of `Voicing`** must match `VOICING_FIELDS["pizzico"]` in
  `match_samples.py` (BrcLippa's fields without mymembrane~'s).
- **Knobs: common, then dedicated.**  Pages 1-2 are the common knobs, the
  same on all twelve units; pages 3-6 the modal engine's standard set, except
  six slots that are the unit's own, as BrcLippa's: `Bend` (VlMllRes),
  `BendTm` (Partls), `Buzz` (Model; BrcLippa's `Snares`), `Punch` (Rel),
  `Blend` (NzRes), `BuzzTon` (NzFltr; BrcLippa's `SnrTone`).  Every family
  knob ships 0 (static_asserts); `fixed_knob` gives the displaced knobs their
  values.  `TubRad` is relabelled `ApDelay`.  The knobs are anchored:
  `layer_knobs()` is exactly the identity at each preset's shipped values.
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
- **Shared code.**  The engine is `../../brachetti_common/modal_synth.h`; a
  change in the library reaches all twelve units.  Each file's `From
  brachetti_common` block lists the helpers it uses
  (`../../tools/brachetti_equiv/lib_uses.py --write` / `--check`).
- **Nothing shared between units** (`kPresetNames`, `s_loop_lines`,
  `s_ap_lines` at namespace scope, `static`), **no user-defined
  constructors**, **per-sample code `force_inline`**.  Keep `ULIBS +=
  -Wl,-Bsymbolic` in `config.mk`: the family units share C++ names, and
  without it a unit's own calls went to the dynamic linker by name (with
  global binding, BrcKick ran BrcBar's code); `arm_size.sh` fails a unit that
  leaves one to it, and `multi_load.sh` also loads them with global binding.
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
  2.0 ceiling), so the limiter does not cut the ring at every stroke. Check a
  change to it against the last commit (build `equiv_driver.cpp` both ways,
  play one script through both); `-DBRC_PLAY_AS_BEFORE` turns it all off.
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

## Measure, do not assume

- ARM sizes: `../../tools/brachetti_equiv/arm_size.sh .`
  (shipped: .text 32504 · .rodata 2516 · .data.rel.ro 100 · .data 40 · .bss 110240).
- CPU: `../../tools/brachetti_equiv/arm_cpu.sh .`
  (shipped: 809.7 ARM instructions per rendered frame);
  `arm_cycles.sh ../../brachetti_split/brachetti_pizzico Guitar 4` (~1280 estimated A7 cycles
  per frame, four voices).
- Knobs: `../../tools/brachetti_equiv/knob_liveness.py pizzico`.
- Restrikes: `../../tools/brachetti_equiv/restrike_check.py pizzico`.

Not yet run on hardware.
