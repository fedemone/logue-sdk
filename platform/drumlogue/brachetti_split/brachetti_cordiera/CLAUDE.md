# Brachetti Cordiera – Session Brief

`brachetti_cordiera` (`BrcCordiera` on the drumlogue) is the eleventh Brachetti
family unit: instruments whose voice is a wire (*cordiera*: a drum's snare
wire).  Tabor, Daf, MbiraBz, TomBuzz on BrcSnare's engine with the wires driven
by the head; Marranz, Spring, Gopichd on BrcWorld's berimbau wire, made stiff,
tuned through its filters and able to bend.  Its instruments are its own.
README.md has the engines, the knobs, the voicing and the credits.

## Before changing anything

- **No original, no recordings.**  `run_equiv.sh` does not apply.  Before a
  refactor, render every preset (`preset_probe render 0 6 110 3 dir`, built
  against this directory) and compare after: a refactor must leave the files
  byte-identical.
- **The voicing is by design, to measured targets** (README.md, "How the
  instruments were voiced"): the share of the energy above 2 kHz and the
  kurtosis of the 2-8 kHz band for the wires on a head, spectrograms and the
  pitch track for the wire instruments.  When a reference recording exists,
  voice against it with `match_samples.py` (`match_specs.py`'s `unit_rows`
  reads a preset's rows from `presets.h` for a spec) and patch the columns
  it frees; then `preset_probe calib` and update `kOutTrim`.
- **The field order of `Voicing`** must match `VOICING_FIELDS["cordiera"]` in
  `match_samples.py`.  A preset is a wire instrument when `bw_level` > 0.
- **The two engines are BrcSnare's and BrcWorld's**, checked bit-identical to
  them with the additions off, on their presets (commit e7eeca5).  Keep their paths
  separate from the additions: a snare with `head_follow` 0 runs
  `SnareWires::process()`, a wire with `bw_stages` 0 and no bend runs
  BrcWorld's loop.  The wire strike re-applies the NzRes setter and shapes the
  exciter with VlMllRes at 0, as BrcWorld's does.
- **Snare branches come from the table** (`snare_kind`, 0 on every preset
  here).  The wires' low band is `band_a_hz` (0 = the kind's default).
- **Stability.**  The all-passes are stable for any coefficient under 1 (held
  under `kMaxStiff`, 0.97); the half-period guard in `strike_wire` keeps the
  pitch.
- **Shared code.**  The engine is `../../brachetti_common/modal_synth.h`; a
  change in the library reaches all twelve units.  Each file's `From
  brachetti_common` block lists the helpers it uses
  (`../../tools/brachetti_equiv/lib_uses.py --write` / `--check`).
- **Knobs: common, then dedicated.**  BrcSnare's layout and names (`Buzz`,
  `BuzzTon`, `Crack`, `Tight`, `Punch` in Partls' slot, `BuzzLen`), `Crack`
  host-owned; static_asserts pin it and Punch to 0 on every row, and
  `kShippedPartls` holds Partls.  header.c's defaults (a `BRC_INSTRUMENT_KNOB`
  row's own `init`) equal preset 0's row.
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
  Crack, File, Action) stay plain rows; `offset_knobs_check.sh` fails a unit
  where the two sets differ, and compares its sound with the absolute build
  (`-DBRC_ABSOLUTE_KNOBS`, which the sound tools use).  A new knob a preset
  loads is a `BRC_INSTRUMENT_KNOB`.
- **Nothing shared between units** (`kPresetNames`, `s_wire_lines` at
  namespace scope, `static`), **no user-defined constructors**, **per-sample
  code `force_inline`**.  Keep `ULIBS += -Wl,-Bsymbolic` in `config.mk`: the
  family units share C++ names, and without it a unit's own calls went to the
  dynamic linker by name (with global binding, BrcKick ran BrcBar's code);
  `arm_size.sh` fails a unit that leaves one to it, and `multi_load.sh` also
  loads them with global binding.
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
  impulse). Berimbau, a string, takes the next voice instead
  (`strike_voice(note, false, 0)`).  The wire's line is cut off the hand-over
  copy (`hand_over_lines`). A stroke on the same note within 100 ms is a
  ratchet's: it glues (the same soft clip, at a 2.0 ceiling), so the limiter
  does not cut the ring at every stroke. Check a change to it against the last
  commit (build `equiv_driver.cpp` both ways, play one script through both);
  `-DBRC_PLAY_AS_BEFORE` turns it all off.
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
  (shipped: .text 39132 · .rodata 3652 · .data.rel.ro 108 · .data 40 · .bss 78752).
- CPU: `../../tools/brachetti_equiv/arm_cpu.sh .`
  (shipped: 1072.1 ARM instructions per rendered frame).
- Knobs: `../../tools/brachetti_equiv/knob_liveness.py cordiera`.

Not yet run on hardware.
