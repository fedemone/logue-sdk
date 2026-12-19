# Brachetti Kernel – Session Brief

`brachetti_kernel` (`BrcKernel` on the drumlogue) is one of the eight per-
family units split out of the 40-preset original `brachetti` unit (now on the `original_brachetti` branch).  It holds Timpani
and Taiko on the dense coupled-resonator drum kernel, five presets added
after the split (Odaiko and GrCassa on the same tables, FlrTom, Tenor and
DkTenor on tables measured from tom recordings), and nothing else.
README.md lists the presets and what every knob does.

## Before changing anything

- **The original is the reference.**  At the shipped knob values every preset
  here renders bit-identically to the same preset in the original (`BRACHETTI_ORIG`: README of tools/brachetti_equiv).  Check it
  after any refactor (a refactor must keep it IDENTICAL):

      cd ../../tools/brachetti_equiv && ./run_equiv.sh ../../brachetti_split/brachetti_kernel

  Once you change the voicing on purpose it will start to differ — that is
  expected, and the listing then names exactly the presets and knobs that
  moved.  Say so in the commit.
- **Shared code.**  This folder holds the family (`presets.h`,
  `modal_drum_kernel.h`, `synth_engine.h`); what the family units share is in
  `../../brachetti_common`, whose README has the rules and an index of every
  helper: look there before writing one.  Each file's `From brachetti_common`
  block lists the helpers it uses (`../../tools/brachetti_equiv/lib_uses.py
  --write` keeps it true, `--check` verifies it).  A change in the library
  reaches all eight units: run `run_equiv.sh` on each.  A fix that also applies
  to the original must be made there separately.
- **REFERENCE ANCHORS.**  LoadPreset captures each knob's shipped value into
  `m_anchor` through the same `knob::` function the mapping reads; every knob
  mapping is a function of the DELTA from it, built so the delta 0 gives
  exactly the shipped sound (`knob_exp2(0)` is exactly 1.0; `fastpow2f(0)`,
  which it uses off the anchor, is 1.00002).  A new mapping must be anchored the same way, or the presets move.
  A knob retuned by ear on hardware ships its new value and keeps its anchor
  where the preset was voiced (`kRetuned` in `presets.h`, `brc::RetunedKnob`;
  the anchors are captured through `voiced_at`), so the preset plays what
  that knob position played: Odaiko's and GrCassa's `Dkay` (1600 → 1030, 1700 → 1200) and Tenor's `TubRad` (7.0 → 10.0).
- **Knobs: common, then dedicated.** Pages 1-2 (slots 0-7) are the common
  knobs (`../../brachetti_common/common_knobs.h`: `brc::CommonKnobs` handles
  them), the same on all twelve units; the pages after them are this family's.
  `ParamIndex` (`presets.h`) must match `header.c` slot for slot (a
  static_assert checks the count; the order is on you), header defaults (a
  `BRC_INSTRUMENT_KNOB` row's own `init`) must equal preset 0's row, and
  `kHostKnobs` (`presets.h`) must match the defaults of the knobs LoadPreset
  skips (Pitch, Tone, Cutoff, Resnc and VlMllRes — static_asserts pin their
  table columns). Slots 2-3 are `File` and `Action` (below), slot 19 is
  `Punch` and slot 22 is `Depth`. A knob relabelled in `header.c` is listed in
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
  VlMllRes, File, Action) stay plain rows; `offset_knobs_check.sh` fails a
  unit where the two sets differ, and compares its sound with the absolute
  build (`-DBRC_ABSOLUTE_KNOBS`, which the sound tools use).  A new knob a
  preset loads is a `BRC_INSTRUMENT_KNOB`.
- **Punch** is the shared transient shaper (`brc::Punch`, `voice_layers.h`):
  triggered at the end of NoteOn, applied right after `follow_and_gate` (the
  kernel: on the unit's output, in `master()`).  At 0 it is skipped entirely,
  so every preset renders byte-identically; keep it that way.
- **Human touch, accent and ratchets** (`brc::StrikeFeel`, `brc::RollClock`,
  `MasterStage::accent`: brachetti_common README).  Every strike varies a
  little, as a player's would (the human touch, no knob: ±6 % velocity,
  ±0.6 dB, ±0.05 hit position; `-DBRC_NO_TOUCH` builds it out for the check
  tools).  A ratchet's later strokes vary more (±15 % velocity, ±1.5 dB;
  this family takes no hit position), come from two hands (the odd ones
  0.92 as hard) and land 0-3 ms late (`brc::RingOver`
  holds them back; not under `-DBRC_NO_TOUCH`).  A velocity past 0.8 (MIDI 102 and up)
  is an accent: up to +6 dB, and a Tone up to 6 brighter that fades over 0.5 s
  (`m_accent_tone`: Tone is the unit's here).  The touch and the accent scale
  the strike (`Trigger(…, level)`).  No attack drive (the kernel's own
  `tanh_knee` already drives a hard hit) and no roll glue (a restroke joins
  the kettle's ring in `ModalDrumKernel`, as before).  `ArmStrike` stays out
  of line: inlined, `-ffast-math` ordered its products with the level
  differently here and in Brachetti, and a restruck kettle grew the last-bit
  difference past `arm_brachetti_check.sh`'s −90 dB.  `run_equiv.sh` and
  `arm_equiv.sh` build with `-DBRC_PLAY_AS_BEFORE`, which turns all of this
  off, so they still compare with the original; check a change to it against
  the last commit instead (build `equiv_driver.cpp` both ways, play one script
  through both).
- **Ringing on.**  `unit.cc` runs the engine as `brc::RingOver` (two copies,
  `../../brachetti_common/ring_over.h`): a Program change while a sound rings
  lets it ring out.  The engine itself is unchanged, so `run_equiv.sh` (which
  drives it directly) still compares it with the original; the ring-over is
  checked by `brachetti_check.sh`.  A buffer outside the class (a delay line)
  needs one bank per copy (`SetBank`, as in BrcLippa).
  The two copies share the kernel's aggregate bound — one full bank — the
  old copy's full kettle damped to its skeleton by the new instrument's
  strike (`ModalDrumKernel::FullBanks` / `DampOldestFull`, the same fill
  damping as `HandOverBank`); `ring_budget_check.sh` must pass.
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
  `expf` / `exp2f`: the `faster*` approximations in `float_math.h` are badly
  wrong for small arguments and shift low mode frequencies.  The one
  exception is the cosine of the mode tuning (`DeriveVoiceRange`,
  `RetuneModes`): `cos_0_pi` / `cos_sin_0_pi` (four lanes at a time), which
  `float_math_test.cpp` shows as close to cos as `cosf` is.  It differs from
  the `cosf` build at −74 dB (−55 dB in the worst render: GrCassa's long
  tail, the phase drift of two equally rounded high modes).  Under
  `BRC_PLAY_AS_BEFORE` the exact `cosf` / `sinf` loops are kept, so
  `run_equiv.sh` and `arm_equiv.sh` still compare bit for bit.
- **NEON.**  The bank rings four samples per pass (`RingBlock` →
  `RingBank4`, two groups of four modes interleaved), bit-identical to the
  one-sample `RingBank` it replaced on the host and on ARM: `AddInOrder`
  pins the order of each sum, which `-ffast-math` would otherwise regroup.
  Keep that pin on any sum you add there.  The retune loops only to
  `live_hi` (retired modes are zeroed and only come back at a strike, which
  re-derives them).
- **Memory layout.**  No user-defined constructors: the global synth object
  must stay constant-initialised (it then loads from the ELF instead of being
  built at run time).  Check `arm_size.sh` after adding members or tables.
- No voice engine: Timpani and Taiko run on `ModalDrumKernel`
  (`modal_drum_kernel.h`, tables in `modal_drum_data.h`) with its own master
  stage.  NoteOff, GateOff, AllNoteOff and PitchBend do nothing — the kettles
  ring out under their measured decays; Reset / Suspend silence them.
- **The added presets (2-6)**, Odaiko, GrCassa, FlrTom, Tenor and DkTenor, have no
  counterpart in the original: `run_equiv.sh` names them and compares the
  other two.  Each has a recipe of its own in `presets.h`; check a change to
  them against themselves (build `equiv_driver.cpp` against the last commit
  and against your tree, play one script through both, compare).
  Odaiko and GrCassa play the measured tables of the other two.
  GrCassa's recipe takes only Timpani's first 100 modes, for the CPU: with
  all 280 a GrCassa ↔ Timpani Program change measured ~3,690 cycles per
  frame on `unit_cycles.sh` before the NEON bank (README).  It now costs
  ~1,275 (GrCassa → Timpani, the heaviest case; DkTenor → Timpani, with
  the shell's air, ~1,270); keep any new preset under
  ~2,900 there, against every other preset in both directions.
- **FlrTom's and Tenor's tables** (`modal_drum_data_toms.h`) are GENERATED by
  `../../tools/kernel_tables/kernel_table.py`: change the tool or its
  settings and regenerate (its README), never the table by hand.  Their
  modes carry a measured polarity (negative `amp`), so anything reading a
  mode's level takes `fabsf(amp)`.  The strike glide is per recipe
  (`glide_amount`, `glide_decay`): the other four keep 0.10 and 45/s.
  DkTenor plays FlrTom's table.  Both ring only its first 36 modes, and
  Tenor only its table's first 26, and let the noise wedge play the band
  above (the higher modes rang as steady tones: FlrTom's "synth" ring,
  Tenor's metallic one); `glide_damp`, `amp_tilt` and `material_hz` are
  recipe fields whose 0 / 0 / 700 leave the other presets exactly as they
  were.  FlrTom's and Tenor's wedges and `glide_damp` were fitted against
  their recordings band by band (README): refit if you change either.
- **The shell's air** (`recipe->cavity`: `kLowTomCavity`, FlrTom and
  DkTenor).  Two table modes (`lo`, `hi`) leave the bank (their `amp` is 0)
  and ring as the batter and resonant heads coupled through the air
  (`ModalDrumKernel::Heads`, semi-implicit Euler per sample, in per-sample
  units); mode `ax` stays in the bank as the air column, retuned by the
  depth (`DeriveAirMode`) and kept out of the strike glide (`GlideRetune`
  saves and restores it); in a shell shorter than the fit the column's
  loss grows with its frequency (constant Q, so a short shell's column does
  not ring on alone, metallic, over the drum), and at the fit's depth or
  deeper it keeps the table's.  `CavityTune` solves the batter's scale in closed
  form so the lower coupled mode lands on the played pitch.  A recipe
  without a cavity takes `RenderKettle<false>`, which compiles to what it
  was: keep `RingBlock` out of line (inlined, it cost the other presets
  ~25 cycles per frame) and `NoiseWedge` / `Bloom` / `Knock` inlined.
  `Depth` (`knob::shell_depth`, stored ×10) is anchored like every knob:
  the shipped 167 gives `depth` exactly 1.  Its constants were fitted to
  the floor-tom recording (README *The shell's air*): refit them, and
  FlrTom's glide, together.  Giving Tenor, GrCassa, Taiko and Odaiko the
  air too is planned for a later release, not started: README *For a later
  release* lists the steps (each needs its own fit, renders and a hardware
  listen, since the air changes the shipped sound).
- Only one kettle runs a full bank at a time (the aggregate cost bound in
  `modal_drum_kernel.h`): two full banks measured ~110 µs/block, about twice
  what is known to run on the drumlogue.

## Measure, do not assume

- ARM sizes: `../../tools/brachetti_equiv/arm_size.sh .`
  (shipped: .text 27980 · .rodata 61444 · .data.rel.ro 704 · .data 40 · .bss 37216;
  FlrTom's and Tenor's knocks are 27 KB of it).
- NEON paths on ARM (qemu): `../../tools/brachetti_equiv/arm_equiv.sh . --fuzz 20 --knob-points 1`
- Dead knobs: build `../../tools/brachetti_equiv/equiv_driver.cpp` against this
  unit and run `dead_params.py` on it.

Not yet run on hardware.
