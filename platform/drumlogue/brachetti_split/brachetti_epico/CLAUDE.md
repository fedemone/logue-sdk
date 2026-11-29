# Brachetti Epico – Session Brief

`brachetti_epico` (`BrcEpico` on the drumlogue, unit_id 'BrEp') is a
Brachetti family unit added after the split: cinematic ensemble drums, one
strike a whole section (up to six players on detuned drums, landing a few
ms apart, over a diving sub and the air).  Five presets: Taikos, Odaikos,
WarToms, Impact, Thunder.  README.md lists them and what every knob does.

**A prototype**: not yet one of the families `../../brachetti` plays.  It
joins Brachetti after a hardware test; then follow `../../brachetti/CLAUDE.md`
("A new family unit goes in five places") and add `epico` to
`brachetti_check.sh` / `arm_brachetti_check.sh`.  Its knobs are placed for
that: every own knob is in a slot that is a strings slot in Brachetti
(Partls, Model, Rel, NzRes, NzFltr), and none goes negative but Punch,
which sits where every family's Punch-like knob already does (Rel).
`Players` is 1-6 (Brachetti's Partls slot is 0..200: the translation
spreads it), Spread / Detune / Sub 0-100.

## Before changing anything

- **No original.**  There is nothing to be bit-identical to: check a change
  against renders made before it (`preset_probe render`), and re-run
  `preset_probe calib` after a voicing change (update `kOutTrim`).
- **Shared code.**  This folder holds the family (`presets.h`, `voice.h`,
  `synth_engine.h`); the library is `../../brachetti_common`, whose README has
  the rules and the helper index.  Each file's `From brachetti_common` block
  is kept by `../../tools/brachetti_equiv/lib_uses.py --write` (`--check`
  verifies).  Epico changed nothing in the library; a change there must
  pass every unit's checks.
- **REFERENCE ANCHORS.**  Every knob mapping is a function of the delta from
  the preset's shipped value, exactly the shipped sound at delta 0 (Sub's
  curve pivots on the row's value, so every preset ships Sub > 0 — a
  static_assert pins it; Players' level on the row's player count).
- **The CPU.**  A voice is up to six drums.  Measured with `unit_cycles.sh`:
  ~550 per voice, Poly 4 ~2,200, the worst ring-over ~2,560 (README).  Keep
  every case under the shipped Taiko → Timpani change (~2,840) and well
  under the ~3,366 that once stopped the drumlogue's audio.  So: the players'
  modes ring in ONE bank (`EnsembleBank`, 4 lanes per player, stepped 4 at a
  time; per-player `brc::ModalBank`s cost ~1,000 a voice); every drum has
  exactly four modes (static_assert); `kMaxPlayers` stays 6 unless measured.
  `EnsembleBank::process` runs per sample: keep it `force_inline`.
- **Players land in the render loop**: `land_players` runs when `t ==
  next_at`; a player's lanes are at rest (k = y = env = 0) until then, and a
  voice with players pending is kept alive through the squelch.  The voice's
  xorshift32 (`jitter()`) is reset in `on_unit_reset`, so renders repeat
  exactly — the checks depend on that.
- **Knobs: common, then dedicated.**  `brc::ModalLayout` must match
  `header.c` slot for slot; header defaults equal preset 0's row (Cutoff and
  NzFltFrq in the panel's 0.1 kHz steps); `role_at` names the five own
  knobs' slots; `fixed_knob` gives the displaced standard knobs their
  per-preset values (`kShippedPartls`, `kShippedModel`, `kShippedRel`,
  `kShippedNzRes`, `kShippedNzFltr`).  `kShippedRel` (18-20) is the air's
  release after the sequencer's instant gate-off: the curve is steep (18 ≈
  20 ms, 19 ≈ 40 ms, 20 ≈ 0.4 s), and below 18 NzMix goes dead.
- **Ringing on**, **nothing shared between units**, **no constructors**,
  **exact math for coefficients**: as on every family unit (see
  `../brachetti_tom/CLAUDE.md`).  `arm_size.sh` fails a unit with a unique
  symbol; `multi_load.sh` includes Epico.

## Measure, do not assume

- ARM sizes: `../../tools/brachetti_equiv/arm_size.sh .`
  (shipped: .text 18244 · .rodata 1468 · .data.rel.ro 100 · .data 11104 · .bss 292).
- CPU: `../../tools/brachetti_equiv/unit_cycles.sh . -1 <program> 4` and with a
  ring-over (`4800 <program2>`).
- Knobs: `../../tools/brachetti_equiv/knob_liveness.py epico` (it reads from
  150 Hz up: Sub and Detune need their own measure, README).

Not yet run on hardware.
