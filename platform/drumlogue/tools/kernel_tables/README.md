# kernel_tables — drum recordings into BrcKernel mode tables

[`kernel_table.py`](kernel_table.py) measures one recording of one drum
stroke into the tables [BrcKernel](../../brachetti_split/brachetti_kernel/README.md)
plays: a bank of two-pole resonators (frequency, level and decay rate per
mode), the recorded "knock" the resonators do not supply, and the gains that
balance the two.  It made `modal_drum_data_toms.h`, behind the `FlrTom`,
`Tenor` and `DkTenor` presets.  Timpani's and Taiko's tables (`modal_drum_data.h`) came from
an earlier pipeline that is not in this repository.

Needs Python 3 with numpy and scipy.

## Regenerating `modal_drum_data_toms.h`

The two recordings are in the original unit's reference samples, on the
`original_brachetti` branch:

```bash
git worktree add /tmp/brachetti_orig origin/original_brachetti
```

```bash
R=/tmp/brachetti_orig/platform/drumlogue/brachetti/samples
python3 kernel_table.py measure $R/Tom2-004-CloseRoom.wav --f0 121.6 --name LowTom --json lowtom.json
python3 kernel_table.py measure $R/Tom1-001-CloseRoom.wav --f0 230 --name HighTom --json hightom.json
python3 kernel_table.py emit lowtom.json LowTom hightom.json HighTom > ../../brachetti_split/brachetti_kernel/modal_drum_data_toms.h
```

Each `measure` takes about 10 s and prints what it found:

| Table | Source | Glide | Settles at | Modes | exc_gain · knock_gain |
|---|---|---|---|---|---|
| `LowTom` | Tom2-004-CloseRoom.wav | 0.650, τ 82 ms | 121.6 Hz (MIDI 46.73) | 34 measured + 50 fill | 0.08689 · 0.60386 |
| `HighTom` | Tom1-001-CloseRoom.wav | 0.100, τ 118 ms | 233.1 Hz (MIDI 58.00) | 26 measured + 55 fill | 0.04453 · 0.72624 |

`--f0` is the pitch the main partial **settles** at (read it off a late
spectrum); the tool follows that partial back to the strike to measure the
glide.  The run is deterministic: the same recording gives the same table.

## What it measures

1. **The glide.**  A struck head is stretched, so every mode starts sharp and
   settles: m(t) = 1 + g·e^(−t/τ).  The main partial is followed backward from
   its settled pitch (so the track cannot jump to a neighbouring partial), and
   g and τ are chosen where the de-glided spectrum is sharpest, closest to that
   track.  τ is searched over 40–150 ms only: a slower warp only compresses
   the spectrum.  The recording is then de-glided (resampled so its modes hold
   still) for all the steps below.  The kernel plays the glide back as
   `glide_amount` · velocity and `glide_decay` = 1/τ (`ModalDrumRecipe`).
2. **The measured modes.**  The clear spectral peaks up to `--peak-max`
   (1.5 kHz), picked in three windows (late and long for the low modes, early
   and short for the high ones).  Each mode's level and decay come from its
   own magnitude track through a Schroeder backward integral, without phases:
   a tom's gliding, beating partials defeat a least-squares fit of decaying
   sinusoids.  Peaks below 0.4 × f0 (room rumble) and decays slower than
   0.5/s are dropped.
3. **The fill.**  In each third-octave band from 500 Hz to 8 kHz, the energy
   the measured peaks leave unexplained, as 5 jittered modes at the band's own
   decay rate (the method of Timpani's dense membrane fill).
4. **Polarity and calibration.**  Each mode's sign is fitted, loudest first,
   to the recording's first 30 ms: with every mode positive, the first
   milliseconds add up into a low thump the recording does not have.  Then
   every third-octave band is put on the recording's level 20–60 ms after the
   strike, and on the recording's decay at the point where that band has
   fallen 40 dB.  Both steps run twice, since a sign flip moves a close
   cluster's level.  Modes left below −60 dB are dropped.
5. **The knock.**  The recording's first 70 ms with the modes' energy removed
   by spectral subtraction (what the resonators do not supply: the stick),
   tapered exponentially over 25 ms and normalised to a peak of 1.  The
   resulting gains: `exc_gain` puts the modes at their measured level,
   `knock_gain` the knock.

All of these settings are named constants at the top of `kernel_table.py`.

## Checking a table

Render the table through the kernel at the recording's own pitch (ratio 1,
velocity 1, no bloom, no noise wedge) and compare band by band:

```bash
python3 kernel_table.py compare $R/Tom2-004-CloseRoom.wav render.wav
```

The tables above, checked this way per third-octave band and window: the
median gap from the recording is 2.5 dB (LowTom) and 2.8 dB (HighTom).  Three
gaps are known:
* LowTom's 100–160 Hz is too loud in the first 100 ms: that tom's resonant
  head rings without the batter head's glide, and the kernel glides every mode
  alike.
* HighTom's 63–160 Hz content (sympathetic resonance and room, ~14 dB under
  the main band) is not modelled.
* Above 8 kHz the recordings' late noise floor is not modelled.

## Using a table in a preset

A preset's recipe in `presets.h` takes the table's root note, glide and
gains.  The gains are then scaled together until a velocity-127 strike at the
preset's root peaks at ~0.95, like the other presets; `out_gain` is 0.961 as
for Timpani.  The family's checks are in its `CLAUDE.md`.

A recipe need not play the whole table.  The fill, and measured modes high up
where a tom's spectrum is really a noise-like wash, ring as steady separate
tones that sound synthetic: FlrTom and DkTenor play only `LowTom`'s first 36
modes (to 610 Hz), and Tenor only `HighTom`'s first 26 (to 642 Hz; two close
modes above, at 1,015 and 1,043 Hz, rang on as a metallic beat), and let the
kernel's noise wedge play the band above.  The
recipe's other fields shape what the table gives: `glide_damp` (an extra
decay while the strike still stretches the head), `amp_tilt` (the modes
tilted down per octave: DkTenor's darker drum) and `material_hz` (where
`Mterl` starts acting: below a short table's top mode).  FlrTom's and
Tenor's wedges and `glide_damp` were fitted against their recordings, band
by band (BrcKernel's README).
