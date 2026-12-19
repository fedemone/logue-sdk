# Brachetti World – Session Brief

`brachetti_world` (`BrcWorld` on the drumlogue) is the ninth Brachetti family
unit, built after the split for the instruments no other family engine can
make: Cuica, Berimbu, BerimHi, BalafnC, BalafnG, Riq, Pandeir, Shekere and
Rainstk.  README.md lists the presets, the layers and what the knobs do.

## Before changing anything

- **There is no original to compare with.**  `run_equiv.sh` does not apply.
  Before a refactor, render every preset (`preset_probe render 0 8 110 3 dir`,
  built against this directory) and compare after: a refactor must leave the
  files byte-identical.
- **The presets are voiced after the Pelle e Legno samples** by
  `../../tools/brachetti_equiv/match_samples.py match_specs.py world`.  To
  revoice one: change its spec, search with `--state`, then `--rewrite`
  replaces its rows.  Then `preset_probe calib` and update `kOutTrim`.
- **Layers are table-driven.**  A layer is on when its level in `kVoicing`
  is above 0; the field order of `Voicing` must match `VOICING_FIELDS["world"]`
  in `match_samples.py`.
- **Shared code.**  The engine is `../../brachetti_common/modal_synth.h`; a
  change in the library reaches all twelve units (run `run_equiv.sh` on the
  eight split units, and the render comparison above here and on BrcLippa).  Each file's
  `From brachetti_common` block lists the helpers it uses
  (`../../tools/brachetti_equiv/lib_uses.py --write` / `--check`).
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
  turns all of this off but the touch (`kTouchBefore`: this unit always had
  it), so they still compare with the original; check a change to it against
  the last commit instead (build `equiv_driver.cpp` both ways, play one script
  through both).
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
  with `static` (`kPresetNames`, `kModeWeight`, `s_wire_lines`), never static
  locals of inline functions (STB_GNU_UNIQUE).  `arm_size.sh` and
  `multi_load.sh` check it.  Keep `ULIBS += -Wl,-Bsymbolic` in `config.mk`:
  the family units share C++ names, and without it a unit's own calls went to
  the dynamic linker by name (with global binding, BrcKick ran BrcBar's code);
  `arm_size.sh` fails a unit that leaves one to it, and `multi_load.sh` also
  loads them with global binding.
- **Memory.**  The wires' delay lines (16 KB) live in `.bss`
  (`s_wire_lines`), not in the synth object.  No user-defined constructors.
- **Knobs: common, then dedicated.** Pages 1-2 (slots 0-7) are the common
  knobs (`../../brachetti_common/common_knobs.h`), the same on all twelve units;
  pages 3-6 are the modal engine's standard set (`brc::ModalLayout`, which
  `header.c` must match slot for slot), except VlMllRes' slot, which is
  `Rattle`, and Rel's, which is `Punch` (`fixed_knob` gives Rel each preset's
  shipped value, `kShippedRel`): `role_at` returns `brc::kFamilyKnob` there,
  VlMllRes plays at 0 (the default `fixed_knob`) and the slot loads with the
  preset.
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
- **The layers' knobs are anchored too.**  `layer_knobs()` turns seven knobs
  into factors once per strike (length, bend, body, material, density,
  presence, rattle), each `knob_exp2(slope × (knob − anchor))`, so exactly 1
  at the shipped value (Rattle's additive part, `rattle_add`, is 0 there):
  the strike functions multiply by them and a preset renders byte-identically
  until a knob moves.  A new layer setting that a knob should reach goes
  through one of these factors.  README.md "Knobs" tabulates them.
- **The pitched layers follow the played note** (`tune`, exactly 1 at the
  root): the cuica, the wire, the mirliton, the jingles' band and the beads'
  resonances.  A refactor check must therefore strike the root (as
  `preset_probe render` does) or compare off-root notes against the same
  code.
- **The human touch is always on**: `m_touch` (one `brc::HumanTouch` per
  engine, never reset; now `ModalSynth`'s, as every family has it) varies each
  strike's velocity (±6 %), level (±0.6 dB, `out_gain` on the voice's output)
  and hit position (±0.05, `brc::nudge_hit_pos` on the struck bank); ranges
  `brc::kTouch*` in `../../brachetti_common/constants.h` (this unit's, which
  the library took over).  `kTouchBefore` keeps it on under
  `-DBRC_PLAY_AS_BEFORE`, as the original had it.
  So two renders of a preset match only from the same history: a before /
  after comparison must render both from a fresh unit (as `preset_probe
  render` does), and `brachetti_check.sh` compares Brachetti with this unit
  under the same calls (IDENTICAL).  `HumanTouch` starts at state 0 and seeds
  itself, which keeps the synth object in `.bss` (`.data` 4).
- **Per-sample code stays inline** (`force_inline` on the layers'
  `process()`).

## Measure, do not assume

- ARM sizes: `../../tools/brachetti_equiv/arm_size.sh .`
  (shipped: .text 34184 · .rodata 4516 · .data.rel.ro 116 · .data 40 · .bss 49184).
- CPU: `../../tools/brachetti_equiv/arm_cpu.sh .` (needs
  qemu-user; not yet measured).

Not yet run on hardware.
