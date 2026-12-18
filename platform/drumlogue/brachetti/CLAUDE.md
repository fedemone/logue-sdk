# Brachetti (all families) – Session Brief

`brachetti` (`Brachetti` on the drumlogue, unit_id 'BrAl') is the twelve
Brachetti family units of `../brachetti_split` in one unit: its 12 presets
are the families, `Program` picks the instrument in the selected family.
After them come the player's 8 files (`File` and `Action`, slots 2-3, save
into them; `unit.cc` hands those slots and presets to `brc::UserFiles`,
`../brachetti_common/user_files.h`, as families (`UserFilesHost::bases`),
so no family ever sees them, and `kFamilies` maps slots 2-3 to `kNone`; the
preset index is the preset loaded last, a file's too, as the drumlogue's
preset list needs).  A preset or program load is the only time the
drumlogue reads the knob numbers back (found on hardware), but it asks for a
strings knob's text at every draw: so `Gain` and the dedicated slots are
offset slots, as on the family units (`../brachetti_common/panel_knobs.h`),
and after a `Program` turn the next page drawn shows the new instrument's
values.  The families stay presets here, and the files too, since a file
can change the family.
README.md has the presets, the knob tables and the verification.

## Before changing anything

- **No sound lives here.**  The engines are the family units' own code
  (`families.h` includes each family's `synth_engine.h` inside a namespace
  `fam_<family>`); this folder only routes calls and translates knobs.  A
  change to how an instrument sounds is made in its family unit (and its own
  CLAUDE.md applies), never here.
- **The check.**  After any change here, in a family unit, or in
  `../brachetti_common`:

      cd ../tools/brachetti_equiv && ./brachetti_check.sh

  It must stay IDENTICAL, in both of its builds (absolute knobs, then
  offset knobs; `BRACHETTI_KNOBS=offset` runs one): every family, every
  instrument, every knob position it tries renders bit for bit as on the
  family unit, and every knob reads back as the family's own value with its
  display text; a moved offset slot's text is the real value, then the
  slot's own move (`../brachetti_common/offset_text.h`, through each
  family's `RingOver::OffsetText`), checked against the family unit's
  absolute build, past a narrower family knob's span too.
  `arm_brachetti_check.sh` runs it on the ARM build (NEON paths, -90 dB per
  render; the Gong at Tang +100 and Lippa's SnrHvy at Mterl −10 are the
  known `-ffast-math` exceptions, bit-identical without it, see README.md); `multi_load.sh` checks it loaded next to the family units;
  `arm_size.sh ../../brachetti` measures it and fails on a GNU-unique symbol.
- **Family code must compile inside a namespace.**  So in a family unit:
  never qualify a family name with a bare `::` (the class's
  `preset_name` once called `::preset_name`); and any header a family
  includes from outside its folder (system, SDK, `brachetti_common`) must
  also be in `families.h`'s pre-include list, or its names land inside
  `fam_<family>` and the build fails.  Explicit specialisations of library
  templates cannot be written in a family file.
- **The knob layout is fixed by `header.c`.**  The drumlogue reads the 24
  names and ranges once.  `kFamilies[f].slot` (brachetti_synth.h) says which
  family knob sits in each slot; `brachetti_check.cpp` keeps its own copy of
  that table on purpose, so a change must be made in both.  A slot where any
  family's knob is an offset (marked `BRC_KNOB_OFFSET` in its `brc_real_*`
  table) is an offset slot: a strings knob, 0 .. 2·S, S at least every
  family knob's span there, translated around the middles (`family_to_slot`,
  `slot_to_family`; the check verifies the fit; `GetParameterText` hands the
  family the slot's unclamped offset, `Family::offset_text`).  A slot where every family's
  panel row is the same takes that row.  A strings knob never has a negative
  range: the drumlogue passes its value unsigned (16 bits), so −1 arrives
  as 65535 (found on hardware; the check enforces it).  `header.c` keeps the
  absolute rows under `-DBRC_ABSOLUTE_KNOBS` (the sound tools; the
  translation then spreads a narrower knob over its slot, as before).  Cutoff and NzFltFrq
  step 0.1 kHz, as on the family units: each family's RingOver applies
  `brachetti_common/knob_steps.h` from the family's own header (`set_header`,
  which also hands it the family's real table).  Header defaults must equal
  what the first preset (Kick, Kick2) loads — the middle of an offset slot,
  or Kick's own value — and the check verifies it.
- **A new family unit** goes in five places: `families.h` (its namespace),
  `family_headers.c` (its header.c, twice: `brc_hdr_*` and, under
  `BRC_REAL_KNOBS`, `brc_real_*`, declared in `families.h`), `kFamilies`
  (preset name, engine, panel and real tables, slot map; append, so saved
  projects keep their family numbers), `header.c`
  (`num_presets`, and Program's max if it has more than 32 instruments), and
  `brachetti_check.cpp` / `.sh` / `arm_brachetti_check.sh` and README.md.
  Never reorder `kFamilies`: a project stores the preset index.
- **A new instrument in a family** needs nothing here unless it takes the
  family past 32 instruments (Program's range in `header.c`).
- **`-ffp-contract=off`** is in every Brachetti unit's `config.mk`: without
  it the family code fuses multiply-adds differently in this unit and the ARM
  renders differ from the family units at -30..-50 dB.  Keep it in all
  thirteen.
- **Ringing on.**  Every engine is a `brc::RingOver` pair
  (`../brachetti_common/ring_over.h`): a Program change while it rings hands
  the new instrument to the other copy.  A family switch lets the family left
  behind render until it is silent (`Render` plays every family that still
  sounds); a target family still ringing gets a ring-over Program change, not
  `Init`.  Note-offs, all-notes-off and pitch bend go to every family, a
  gate's release to the family that took the gate.  `brachetti_check.sh`
  checks it (the ring-over cases).
- **The CPU budget.**  The drumlogue's audio stops at about twice one heavy
  instrument's cost (the original unit hit it twice, the first ring-over build
  once).  So: (1) per-sample library code is `force_inline` — in this one
  translation unit GCC otherwise calls it per sample, which cost +20 %; a new
  per-sample helper must be marked too, and `unit_cycles.sh` must give the
  same cost here as in the family unit (README.md has the table).  (2) A
  ring-over and a family switch stay within one instrument's voices
  (`RingOver::make_room`, `quiet_other_families`); `ring_budget_check.sh`
  must pass.
- **Threads.**  `LoadPreset` sets the new family up completely before the
  one atomic store that publishes it.  `Init` runs only on a family that is
  neither selected nor sounding, which the audio thread never renders.  Keep
  any new cross-thread state behind that store.
- **Nothing shared between units.**  As in the family units: no static local
  of an inline function or template (it becomes STB_GNU_UNIQUE and the loader
  shares it among every loaded unit); keep tables and buffers at namespace
  scope with `static` (`s_text`, `kFamilies`, the engines).  Keep `ULIBS +=
  -Wl,-Bsymbolic` in `config.mk`: the family units share C++ names, and
  without it a unit's own calls went to the dynamic linker by name (with
  global binding, BrcKick ran BrcBar's code); `arm_size.sh` fails a unit that
  leaves one to it, and `multi_load.sh` also loads them with global binding.
