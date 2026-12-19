# Brachetti Kick – Session Brief

`brachetti_kick` (`BrcKick` on the drumlogue) is one of the eight per-family
units split out of the 40-preset original `brachetti` unit (now on the `original_brachetti` branch).  It holds the boom-
oscillator kick drums: Kick2 (a kettledrum-bodied kick), 808Sub (a
TR-808-style pitch-diving sub) and Kick (an acoustic bass drum), Boom (a
cinematic sub drop, added after the split), and nothing else.  README.md lists the presets and what every knob does.

## Before changing anything

- **The original is the reference.**  At the shipped knob values every preset
  here renders bit-identically to the same preset in the original (`BRACHETTI_ORIG`: README of tools/brachetti_equiv).  Check it
  after any refactor (a refactor must keep it IDENTICAL):

      cd ../../tools/brachetti_equiv && ./run_equiv.sh ../../brachetti_split/brachetti_kick

  Once you change the voicing on purpose it will start to differ — that is
  expected, and the listing then names exactly the presets and knobs that
  moved.  Say so in the commit.
- **Shared code.**  This folder holds the family (`presets.h`, `voice.h`,
  `synth_engine.h`); what the family units share is in `../../brachetti_common`,
  whose README has the rules and an index of every helper: look there before
  writing one.  Each file's `From brachetti_common` block lists the helpers it
  uses (`../../tools/brachetti_equiv/lib_uses.py --write` keeps it true,
  `--check` verifies it).  A change in the library reaches all eight units: run
  `run_equiv.sh` on each.  A fix that also applies to the original must be made
  there separately.
- **REFERENCE ANCHORS.**  LoadPreset captures each knob's shipped value into
  `m_anchor` through the same `knob::` function the mapping reads; every knob
  mapping is a function of the DELTA from it, built so the delta 0 gives
  exactly the shipped sound (`knob_exp2(0)` is exactly 1.0; `fastpow2f(0)`,
  which it uses off the anchor, is 1.00002).  A new mapping must be anchored the same way, or the presets move.
  A knob retuned by ear on hardware ships its new value and keeps its anchor
  where the preset was voiced (`kRetuned` in `presets.h`, `brc::RetunedKnob`;
  the anchors are captured through `voiced_at`), so the preset plays what
  that knob position played: 808Sub's and Kick's `Dkay` (1950 → 1800 and 1000), so `run_equiv.sh` now names those two.
- **Knobs: common, then dedicated.** Pages 1-2 (slots 0-7) are the common
  knobs (`../../brachetti_common/common_knobs.h`), the same on all twelve
  units; pages 3-6 are this family's. `brc::ModalLayout`
  (`../../brachetti_common/modal_synth.h`) must match `header.c` slot for slot
  (a static_assert checks the count; the order is on you), header defaults (a
  `BRC_INSTRUMENT_KNOB` row's own `init`) must equal preset 0's row, and the
  knobs the host owns (the common Pitch, Tone, Cutoff, Resnc, and VelThmp (the
  VlMllRes role)) are never loaded: static_asserts in `presets.h` pin their
  table columns. Partls' slot is `DiveTm` and Model's is `Punch` (`role_at`
  returns `brc::kFamilyKnob` there; `fixed_knob` gives Partls and Model each
  preset's shipped value, `kShippedPartls` / `kShippedModel`). A knob
  relabelled in `header.c` keeps its role and is listed in
  `../../tools/brachetti_equiv/aliases.txt`, so `run_equiv.sh` still compares
  it with the original; a knob with a new job is left out of the comparison
  and named.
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
  VelThmp, File, Action) stay plain rows; `offset_knobs_check.sh` fails a unit
  where the two sets differ, and compares its sound with the absolute build
  (`-DBRC_ABSOLUTE_KNOBS`, which the sound tools use).  A new knob a preset
  loads is a `BRC_INSTRUMENT_KNOB`.
- **Punch** is the shared transient shaper (`brc::Punch`, `voice_layers.h`):
  triggered at the end of NoteOn, applied right after `follow_and_gate`.  At 0
  it is skipped entirely, so every preset renders byte-identically; keep it
  that way.
  Up, the kick's Punch is a harder beater (`constants.h`, `kKickPunch*`): it
  adds the thump (`dial_thump`), keeps the onset ramp as voiced (a shorter
  ramp let the raw click through: a stick, not a beater) and tightens the
  boom only after a 25 ms hit.  Down is as before.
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
  would duck the body.  A stroke on the note still ringing joins its ring at
  any age (`strike_voice(note, true, …)`): each mode keeps 0.7 of what rang,
  summed by energy with the new strike, and the old voice hands over in a free
  slot, fading as the new stroke's onset ramps in (no dip, no raw mallet
  impulse). A stroke on the same note within 100 ms is a ratchet's: it glues
  (the same soft clip, at a 2.0 ceiling), so the limiter does not cut the ring
  at every stroke. `run_equiv.sh` and `arm_equiv.sh` build with
  `-DBRC_PLAY_AS_BEFORE`, which turns all of this off, so they still compare
  with the original; check a change to it against the last commit instead
  (build `equiv_driver.cpp` both ways, play one script through both).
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
- **Nothing shared between units.**  The drumlogue loads several units into
  one process, and a static local of an inline function or template (a table,
  a buffer) becomes an STB_GNU_UNIQUE symbol the loader shares among all of
  them: the family units once all showed the first-loaded unit's Program
  names.  Keep tables at namespace scope with `static` (as `kPresetNames` in
  `presets.h`) and build display strings in `brc::knob_text`.  `arm_size.sh`
  fails a unit with a unique symbol; `multi_load.sh` checks the units loaded
  together.  Keep `ULIBS += -Wl,-Bsymbolic` in `config.mk`: the family units
  share C++ names, and without it a unit's own calls went to the dynamic
  linker by name (with global binding, BrcKick ran BrcBar's code);
  `arm_size.sh` fails a unit that leaves one to it, and `multi_load.sh` also
  loads them with global binding.
- **Exact math for coefficients.**  Tuning and decay coefficients use exact
  `expf` / `cosf` / `exp2f`: the `faster*` approximations in `float_math.h`
  are badly wrong for small arguments and shift low mode frequencies.
- **Memory layout.**  No user-defined constructors: the global synth object
  must stay constant-initialised (it then loads from the ELF instead of being
  built at run time).  Check `arm_size.sh` after adding members or tables.
- **Known difference:** re-selecting Kick while it rings (README).
- **Boom (preset 3)** has no counterpart in the original: `run_equiv.sh` names
  it and compares the other three.  It shares 808Sub's code path through
  `dives_808()`; a change there reaches both, and 808Sub is approved on
  hardware — check it with `run_equiv.sh` after any such change.  Boom's own
  floor is its branch in `sweep_boom`.  Its strike is a `brc::Contact` (a
  felt beater) with the exciter's mallet muted: the `Voicing` fields after
  `boom_attack_inc` (`mallet_gain`, `contact_*`) — the original three ship
  `mallet_gain` 1 and `contact_ms` 0, which skip both paths; keep them so.
  After a voicing change re-run `preset_probe calib` and update `kOutTrim`.
- Kick2's velocity → balance trade is scoped to Kick2 on purpose: 808Sub and
  Kick are approved on hardware as they stand.

## Measure, do not assume

- ARM sizes: `../../tools/brachetti_equiv/arm_size.sh .`
  (shipped: .text 32000 · .rodata 2260 · .data.rel.ro 96 · .data 6288 · .bss 5696).
- NEON paths on ARM (qemu): `../../tools/brachetti_equiv/arm_equiv.sh . --fuzz 20 --knob-points 1`
- Dead knobs: build `../../tools/brachetti_equiv/equiv_driver.cpp` against this
  unit and run `dead_params.py` on it.

Not yet run on hardware.
