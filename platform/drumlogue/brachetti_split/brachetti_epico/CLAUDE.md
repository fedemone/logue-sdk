# Brachetti Epico – Session Brief

`brachetti_epico` (`BrcEpico` on the drumlogue, unit_id 'BrEp') is a
Brachetti family unit added after the split: cinematic ensemble drums, one
strike a whole section (up to six players on detuned drums, landing a few
ms apart, each with a contact stick, over a diving sub and a little air).
Five presets: Taikos, Odaikos, WarToms, Impact, Thunder.  README.md lists
them and what every knob does.

**A prototype**: not yet one of the families `../../brachetti` plays.  It
joins Brachetti after a hardware test; then follow `../../brachetti/CLAUDE.md`
("A new family unit goes in five places") and add `epico` to
`brachetti_check.sh` / `arm_brachetti_check.sh`.  Its knobs are placed for
that: every own knob is in a slot that is a strings slot in Brachetti
(Partls, Model, Rel, NzRes, NzFltr), and none goes negative but Punch,
which sits where every family's Punch-like knob already does (Rel).
`Players` is 1-6 (Brachetti's Partls slot is 0..200: the translation
spreads it), Spread / Detune / Sub 0-100.  `Poly` is 1-3 here and Brachetti's
common slot is 1-4: the engine clamps it (`setParameter`), so that works,
but Brachetti's check compares read-backs — expect Poly 4 to read back 3.

## Before changing anything

- **No original.**  There is nothing to be bit-identical to: check a change
  against renders made before it (`preset_probe render`), and re-run
  `preset_probe calib` after a voicing change (update `kOutTrim`).
- **Shared code.**  This folder holds the family (`presets.h`, `voice.h`,
  `synth_engine.h`); the library is `../../brachetti_common`, whose README has
  the rules and the helper index.  Each file's `From brachetti_common` block
  is kept by `../../tools/brachetti_equiv/lib_uses.py --write` (`--check`
  verifies); keep system includes ABOVE the block, or `--write` repeats the
  library includes after them.  Epico uses the library's `Contact`,
  `HumanTouch` and `nudge_hit_pos`; a change to those reaches BrcKick (Boom)
  and BrcWorld too.
- **The strike is a contact, not noise.**  Every player's stick is a
  `brc::Contact` (force pulse → thud, knock, grain while touching); the
  exciter's mallet is NOT added (its tick was the "artificial" click), only
  its noise burst (the air).  Keep the air dark and short (`kShippedRel`
  18-19, NzFltFrq 1-2 kHz): a long white burst was the "noisy" part.  The
  room belongs to the drumlogue's reverb, not to this unit.
- **The human touch** is always on: `m_touch` (one `brc::HumanTouch` per
  engine, never reset — per-voice generators seeded alike repeated their
  offsets on consecutive strikes).  Ranges in `presets.h` (`kTouch*`,
  `kPlayerHit`, `time_jitter`, `vel_jitter`).  Keep `time_jitter` small: the
  players' landing times decide whether their near-identical fundamentals
  add or cancel; ±30 % made strikes differ by 6 dB, ±2-5 % keeps it ~2 dB.
  Measure with eight isolated strikes (README) after changing any of them.
- **REFERENCE ANCHORS.**  Every knob mapping is a function of the delta from
  the preset's shipped value, exactly the shipped sound at delta 0 (Sub's
  curve pivots on the row's value, so every preset ships Sub > 0 — a
  static_assert pins it; Players' level on the row's player count).
- **The CPU.**  A voice is up to six drums: ~550 cycles.  `Poly` stops at 3
  (header and `setParameter`): the worst ring-over is then ~2,050 against
  ~2,560 at Poly 4.  Keep every case near the known-good Timpani ×2 (~2,080)
  and well under the ~3,366 that once stopped the drumlogue's audio.  So:
  the players' modes ring in ONE bank (`EnsembleBank`, 4 lanes per player,
  stepped 4 at a time); every drum has exactly four modes (static_assert);
  `kMaxPlayers` stays 6 unless measured.  `EnsembleBank::process` and
  `Contact::process` run per sample: keep them `force_inline`.
- **Players land in the render loop**: `land_players` runs when `t ==
  next_at`; a player's lanes are at rest (k = y = env = 0) until then, and a
  voice with players pending is kept alive through the squelch.
- **Knobs: common, then dedicated.**  `brc::ModalLayout` must match
  `header.c` slot for slot; header defaults equal preset 0's row (Cutoff and
  NzFltFrq in the panel's 0.1 kHz steps); `role_at` names the five own
  knobs' slots; `fixed_knob` gives the displaced standard knobs their
  per-preset values (`kShippedPartls`, `kShippedModel`, `kShippedRel`,
  `kShippedNzRes`, `kShippedNzFltr`).  `kShippedRel` is the air's release
  after the sequencer's instant gate-off: the curve is steep (18 ≈ 20 ms,
  19 ≈ 40 ms, 20 ≈ 0.4 s).
- **Ringing on**, **nothing shared between units**, **no constructors**,
  **exact math for coefficients**: as on every family unit (see
  `../brachetti_tom/CLAUDE.md`).  `arm_size.sh` fails a unit with a unique
  symbol; `multi_load.sh` includes Epico.

## Measure, do not assume

- ARM sizes: `../../tools/brachetti_equiv/arm_size.sh .`
  (shipped: .text 19468 · .rodata 1528 · .data.rel.ro 100 · .data 13280 · .bss 292).
- CPU: `../../tools/brachetti_equiv/unit_cycles.sh . -1 <program> 3` and with a
  ring-over (`4800 <program2>`).
- Knobs: `../../tools/brachetti_equiv/knob_liveness.py epico` (it reads from
  150 Hz up: Sub and Detune need their own measure, README).

Not yet run on hardware.
