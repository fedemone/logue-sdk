#!/usr/bin/env python3
"""kernel_table.py -- measure a drum recording into a BrcKernel mode table.

BrcKernel (brachetti_split/brachetti_kernel) plays a drum as a bank of
two-pole resonators struck by a short burst, plus a recorded "knock"
transient (modal_drum_kernel.h).  This tool measures, from one recording of
one strike, everything that bank needs:

  * the strike's PITCH GLIDE: a struck head is stretched, so every mode starts
    sharp and settles.  The partial that settles at --f0 is followed BACKWARD
    from its settled pitch (so it cannot jump to a neighbour), and
    m(t) = 1 + g e^(-t/tau) is chosen where the de-glided spectrum is
    sharpest, nearest the tracked curve.  The recording is then de-glided
    (resampled so the modes hold still) for everything below.
  * the MEASURED MODES: each clear spectral peak up to --peak-max, with its
    frequency, its level at the strike and its decay rate, from its own
    magnitude track.  Phase-free: a least-squares fit of decaying sinusoids
    needs their phases, and a tom's gliding, beating partials defeat it.
  * the FILL: in each third-octave band from --fill-lo up, the energy the
    measured peaks leave unexplained, as --fill-per-band jittered modes at the
    band's own decay rate (the method of Timpani's "dense membrane fill").
  * the KNOCK: the first 70 ms of the recording with the modes' own energy
    removed by spectral subtraction (what the resonators do not supply: the
    stick), exponentially tapered and normalised.
  * the GAINS that keep the recording's balance between the two: exc_gain
    puts the struck modes at their measured level, knock_gain the knock.

    python3 kernel_table.py measure Tom2-004-CloseRoom.wav --f0 121.6 \\
        --name LowTom --json lowtom.json
    python3 kernel_table.py emit lowtom.json LowTom hightom.json HighTom \\
        > modal_drum_data_toms.h
    python3 kernel_table.py compare Tom2-004-CloseRoom.wav render.wav

`compare` prints the band envelopes of a recording and a render side by side
(both peak-normalised): how a table is checked against its source.  Needs
numpy and scipy.  See README.md here.
"""
import argparse
import json
import sys

import numpy as np
import scipy.io.wavfile as wavfile
import scipy.signal as sg

SR = 48000                    # the drumlogue's rate; recordings are resampled to it
A4_HZ, A4_MIDI = 440.0, 69.0  # MIDI note numbers: 12 per octave from A4
TINY = 1e-12                  # keeps a division or a log of an amplitude off zero
POWER_FLOOR = 1e-20           # keeps a log of a power off zero
FLOOR_PERCENTILE = 5          # a track's noise floor: its quietest 5 %
BAND_ORDER = 4                # band-pass filters: Butterworth order ...
BAND_TOP = 0.45 * SR          # ... and their highest edge, clear of Nyquist

# ── The strike ──────────────────────────────────────────────────────────────
ONSET_FRACTION = 0.05         # the strike starts where |x| first reaches this share of the peak
KNOCK_SEC = 0.070             # the knock transient's length (3360 samples, as the kernel's tables)
KNOCK_FADE = 48               # samples of linear fade closing the knock
KNOCK_TAPER_SEC = 0.025       # its exponential taper (Timpani's 25 ms)
BURST_SAMPLES = 5             # the kernel's strike burst at velocity 1 (VlMllStf at its default)

# ── The glide ───────────────────────────────────────────────────────────────
GLIDE_TRACK_SEC = 0.9         # follow the settling partial over this span
GLIDE_FRAME = 4096            # frame of the glide track (85 ms)
GLIDE_HOP = 240               # 5 ms
GLIDE_STEP_TOL = 0.05         # the partial moves at most 5 % between frames
GLIDE_RELIABLE_SEC = 0.10     # the track is trusted from here (one frame past the strike)
GLIDE_TAU_RANGE = (0.04, 0.15)  # tau searched (a slower warp only compresses the spectrum)
GLIDE_TAU_STEPS = 12
GLIDE_G_STEP = 0.05
GLIDE_G_MAX = 1.0
GLIDE_RIDGE = 0.98            # candidates within 2 % of the sharpest de-glide
GLIDE_FFT = 1 << 17           # zero-padded spectra of the glide (0.37 Hz bins)
GLIDE_SETTLED_SHARE = 0.25    # the settled pitch: the median of the track's last quarter ...
GLIDE_SETTLED_MIN = 3         # ... and at least this many frames
SHARP_WINDOW = (0.01, 0.45)   # the de-glided spectrum scored for sharpness over this window ...
SHARP_BAND = (80.0, 1500.0)   # ... and this band

# ── Peaks ───────────────────────────────────────────────────────────────────
# (start s, end s, FFT size, lowest Hz, highest Hz): late and long for the low
# modes, early and short for the high ones, which are gone in 100 ms.
PEAK_WINDOWS = [(0.15, 1.2, 1 << 18, 0.0, 700.0),
                (0.02, 0.35, 1 << 17, 300.0, 1600.0),
                (0.004, 0.12, 1 << 16, 900.0, 8000.0)]
PEAK_PROMINENCE_DB = 6.0
PEAK_ABOVE_MEDIAN_DB = 10.0
PEAK_MIN_SPACING_HZ = 3.0
PEAK_MIN_SPACING_REL = 0.012  # two peaks closer than 1.2 % are one
TRACK_HOP = 120               # 2.5 ms
TRACK_FIT_DB = 40.0           # fit a mode's decay over its first 40 dB ...
TRACK_FLOOR_MARGIN_DB = 6.0   # ... or down to 6 dB above its floor
MIN_TRACK_FRAMES = 4
MIN_RATE = 0.5                # 1/s: a slower "mode" (T60 > 14 s) is room rumble or a failed fit
PEAK_MIN_REL = 0.4            # no measured peak below 0.4 x the main partial (rumble)
PEAK_MIN_SAMPLES = 256        # a peak window shorter than this (a short recording) is skipped
# A mode's magnitude track: the frame below each frequency (Hz, samples), long
# to resolve the close low modes, short to catch the fast high ones.
TRACK_FRAMES = [(250.0, 8192), (600.0, 4096), (1500.0, 2048)]
TRACK_FRAME_TOP = 1024
EDC_FIT_DB = (1.0, 25.0)      # a mode's decay: the slope of its backward-integrated energy over this span

# ── Fill ────────────────────────────────────────────────────────────────────
THIRD_OCTAVE = 2.0 ** (1.0 / 3.0)
FILL_FIT_START_SEC = 0.020    # a band's decay is fitted after the knock ...
FILL_FIT_DB = 30.0            # ... over 30 dB ...
FILL_SMOOTH_SEC = 0.005       # ... of its 5 ms power envelope
FILL_GUARD_REL = 0.01         # a fill mode keeps 1 % away from a measured peak
FILL_SEED = 1                 # the jitter is reproducible
FILL_TRIES = 8                # draws per fill mode to land clear of the measured peaks

# ── Band calibration ────────────────────────────────────────────────────────
CAL_BAND_LO = 50.0            # third-octave bands from here ...
CAL_BAND_HI = 9000.0          # ... to here
CAL_LEVEL_WINDOW = (0.020, 0.060)  # a band's level is matched just after the knock ...
CAL_TAIL_DB = 40.0            # ... and again where the recording's band has fallen this far below it
                              # (at 30 dB LowTom's 318-400 Hz rang 8-12 dB long at 200-800 ms)
CAL_TAIL_HALF_SEC = 0.025     # (each point the mean of a window this wide each side)
CAL_MAX_SEC = 1.2
CAL_ITERATIONS = 6
CAL_ROUNDS = 2                # polarity, then calibration, twice: a sign flip moves a close cluster's level
CAL_HOP = 240                 # envelopes every 5 ms
CAL_STEP_DB = 12.0            # one iteration moves a band's level by at most this
MIN_MODE_LEVEL = 1e-3         # a mode calibrated below -60 dB of the loudest is dropped (a resonator for nothing)

# ── Polarity ────────────────────────────────────────────────────────────────
SIGN_FIT_SEC = 0.030          # each mode's sign follows the recording's first 30 ms
SIGN_PASSES = 3

# ── Spectral subtraction (the knock) ────────────────────────────────────────
STFT_FRAME = 256
STFT_HOP = 64


def load(path):
    """A recording as mono float at SR, peak 1."""
    sr, x = wavfile.read(path)
    x = x.astype(np.float64)
    if x.ndim > 1:
        x = x.mean(axis=1)
    if sr != SR:
        from math import gcd
        g = gcd(SR, sr)
        x = sg.resample_poly(x, SR // g, sr // g)
    return x / (np.max(np.abs(x)) + TINY)


def onset_of(x):
    """The strike: back from the first sample reaching ONSET_FRACTION to the zero crossing before it."""
    i = int(np.argmax(np.abs(x) >= ONSET_FRACTION))
    while i > 0 and np.sign(x[i - 1]) == np.sign(x[i]):
        i -= 1
    return i


# ── The glide ───────────────────────────────────────────────────────────────
def warp_times(t, g, tau):
    """Physical time -> the phase time of a mode gliding by 1 + g e^(-t/tau)."""
    return t + g * tau * (1.0 - np.exp(-t / tau))


def deglide(x, g, tau):
    """Resample so the glide vanishes: y(u) = x(t(u))."""
    if g <= 0.0:
        return x
    t = np.arange(len(x)) / SR
    u = warp_times(t, g, tau)
    return np.interp(np.arange(0.0, u[-1], 1.0 / SR), u, x)


def track_back(x, f_settled):
    starts = list(range(0, int(GLIDE_TRACK_SEC * SR) - GLIDE_FRAME, GLIDE_HOP))[::-1]
    n_fft = GLIDE_FFT
    fr = np.fft.rfftfreq(n_fft, 1.0 / SR)
    w = np.hanning(GLIDE_FRAME)
    f = f_settled
    ts, fs = [], []
    for a in starts:
        X = np.abs(np.fft.rfft(x[a:a + GLIDE_FRAME] * w, n_fft))
        m = (fr > f * (1 - GLIDE_STEP_TOL)) & (fr < f * (1 + GLIDE_STEP_TOL))
        f = fr[m][np.argmax(X[m])]
        ts.append((a + GLIDE_FRAME / 2) / SR)
        fs.append(f)
    return np.array(ts[::-1]), np.array(fs[::-1])


def sharpness(y):
    a, b = int(SHARP_WINDOW[0] * SR), min(len(y), int(SHARP_WINDOW[1] * SR))
    n_fft = GLIDE_FFT
    P = np.abs(np.fft.rfft(y[a:b] * np.hanning(b - a), n_fft)) ** 2
    f = np.fft.rfftfreq(n_fft, 1.0 / SR)
    P = P[(f > SHARP_BAND[0]) & (f < SHARP_BAND[1])]
    return float((P ** 2).sum() / P.sum() ** 2 * len(P))


def measure_glide(x, f_settled):
    ts, fs = track_back(x, f_settled)
    f_end = float(np.median(fs[-max(GLIDE_SETTLED_MIN, int(len(fs) * GLIDE_SETTLED_SHARE)):]))
    cand = []
    for tau in np.geomspace(GLIDE_TAU_RANGE[0], GLIDE_TAU_RANGE[1], GLIDE_TAU_STEPS):
        for g in np.arange(GLIDE_G_STEP, GLIDE_G_MAX + 0.5 * GLIDE_G_STEP, GLIDE_G_STEP):
            cand.append((sharpness(deglide(x, g, tau)), g, tau))
    top = max(c[0] for c in cand)
    near = [c for c in cand if c[0] >= GLIDE_RIDGE * top]
    k = ts >= GLIDE_RELIABLE_SEC
    r = fs[k] / f_end - 1.0
    best = min(near, key=lambda c: float(np.sum((r - c[1] * np.exp(-ts[k] / c[2])) ** 2)))
    if sharpness(x) >= best[0]:          # no glide sharpens it: a kettle, not a tom
        return f_end, 0.0, GLIDE_TAU_RANGE[0]
    return f_end, float(best[1]), float(best[2])


# ── Peaks ───────────────────────────────────────────────────────────────────
def pick_peaks(y, f_max):
    found = []
    for (t0, t1, n_fft, lo, hi) in PEAK_WINDOWS:
        a, b = int(t0 * SR), min(len(y), int(t1 * SR))
        if b - a < PEAK_MIN_SAMPLES:
            continue
        X = np.abs(np.fft.rfft(y[a:b] * np.hanning(b - a), n_fft))
        fr = np.fft.rfftfreq(n_fft, 1.0 / SR)
        Xd = 20 * np.log10(X + TINY)
        m = (fr >= lo) & (fr <= min(hi, f_max))
        if not m.any():
            continue
        floor = np.median(Xd[m])
        pk, _ = sg.find_peaks(Xd, prominence=PEAK_PROMINENCE_DB,
                              distance=max(1, int(PEAK_MIN_SPACING_HZ / (SR / n_fft))))
        for p in pk:
            if m[p] and Xd[p] > floor + PEAK_ABOVE_MEDIAN_DB:
                al, be, ga = Xd[p - 1], Xd[p], Xd[p + 1]
                found.append(fr[p] + 0.5 * (al - ga) / (al - 2 * be + ga) * (SR / n_fft))
    out = []
    for f in sorted(found):
        if not out or f - out[-1] > max(PEAK_MIN_SPACING_HZ, PEAK_MIN_SPACING_REL * f):
            out.append(f)
    return out


def frame_for(f):
    """Long frames resolve the close low modes; short ones catch the fast high ones."""
    for f_below, n in TRACK_FRAMES:
        if f < f_below:
            return n
    return TRACK_FRAME_TOP


def fit_mode(y, f):
    """A mode's level at the strike and decay rate from its single-bin magnitude
    track: the rate from the slope of the track's backward-integrated energy
    (Schroeder), which beating and noise cannot bend; the level so that the
    mode's energy from its loudest frame on is the track's."""
    n = frame_for(f)
    w = np.hanning(n)
    norm = w.sum() / 2.0                 # a sinusoid of amplitude A reads A
    kern = np.exp(-2j * np.pi * f * np.arange(n) / SR)
    ts, mags = [], []
    for a in range(0, len(y) - n, TRACK_HOP):
        mags.append(abs(np.dot(y[a:a + n] * w, kern)) / norm)
        ts.append((a + n / 2) / SR)
    if len(mags) < MIN_TRACK_FRAMES:
        return None
    ts, p = np.array(ts), np.array(mags) ** 2
    floor = np.percentile(p, FLOOR_PERCENTILE)
    i0 = int(np.argmax(p[: max(MIN_TRACK_FRAMES, len(p) // 2)]))
    edc = np.cumsum(np.maximum(p[i0:] - floor, 0.0)[::-1])[::-1]
    if edc[0] <= 0.0:
        return None
    edc_db = 10 * np.log10(edc / edc[0] + POWER_FLOOR)
    k = (edc_db <= -EDC_FIT_DB[0]) & (edc_db >= -EDC_FIT_DB[1])
    if k.sum() < MIN_TRACK_FRAMES:
        return None
    slope = np.polyfit(ts[i0:][k], edc_db[k], 1)[0]
    rate = -slope * np.log(10) / 20.0            # power falls at 2x the amplitude rate
    if rate < MIN_RATE:
        return None
    energy = edc[0] * TRACK_HOP / SR             # the integral of A(t)^2 from t_i0 on
    level = np.sqrt(2.0 * rate * energy) * np.exp(rate * ts[i0])
    return dict(freq=float(f), level=float(level), rate=float(rate))


# ── Fill ────────────────────────────────────────────────────────────────────
def band_decay(y, lo, hi):
    """A band's power at the strike (extrapolated) and its amplitude decay rate."""
    sos = sg.butter(BAND_ORDER, [lo, min(hi, BAND_TOP)], 'band', fs=SR, output='sos')
    p = sg.sosfiltfilt(sos, y) ** 2
    h = int(FILL_SMOOTH_SEC * SR)
    p = np.convolve(p, np.ones(h) / h, 'same')
    db = 10 * np.log10(p + POWER_FLOOR)
    i0 = int(FILL_FIT_START_SEC * SR)
    floor = np.percentile(db, FLOOR_PERCENTILE)
    stop = i0 + 1
    while stop < len(db) and db[stop] > max(db[i0] - FILL_FIT_DB, floor + TRACK_FLOOR_MARGIN_DB):
        stop += 1
    if stop - i0 < h * MIN_TRACK_FRAMES:
        return None
    t = np.arange(i0, stop) / SR
    slope, icpt = np.polyfit(t, db[i0:stop], 1)
    rate = -slope * np.log(10) / 20.0            # power falls at 2x the amplitude rate
    if rate < MIN_RATE:
        return None
    return float(10 ** (icpt / 10.0)), float(rate)


def fill_modes(y, peaks, f_lo, f_hi, per_band):
    rng = np.random.default_rng(FILL_SEED)
    out = []
    lo = f_lo
    while lo * THIRD_OCTAVE <= f_hi:
        hi = lo * THIRD_OCTAVE
        bd = band_decay(y, lo, hi)
        if bd:
            power, rate = bd
            covered = sum(p['level'] ** 2 / 2.0 for p in peaks if lo <= p['freq'] < hi)
            left = power - covered
            if left > 0.0:
                level = np.sqrt(2.0 * left / per_band)
                edges = np.geomspace(lo, hi, per_band + 1)
                for k in range(per_band):
                    for _ in range(FILL_TRIES):  # jittered, clear of the measured peaks
                        f = float(np.exp(rng.uniform(np.log(edges[k]), np.log(edges[k + 1]))))
                        if all(abs(f - p['freq']) > FILL_GUARD_REL * f for p in peaks):
                            break
                    out.append(dict(freq=f, level=float(level), rate=rate, fill=True))
        lo = hi
    return out


# ── The knock ───────────────────────────────────────────────────────────────
def modal_render(modes, n, g, tau, exc_gain):
    """The struck bank as the kernel plays it at velocity 1 (sine phase from the strike)."""
    t = np.arange(n) / SR
    u = warp_times(t, g, tau)
    out = np.zeros(n)
    burst = np.sin(np.pi * np.arange(BURST_SAMPLES) / BURST_SAMPLES) * exc_gain
    for m in modes:
        out += m['amp'] * np.exp(-m['rate'] * t) * np.sin(2 * np.pi * m['freq'] * u)
    return np.convolve(out, burst)[:n]


def band_env(x, lo, hi):
    sos = sg.butter(BAND_ORDER, [lo, min(hi, BAND_TOP)], 'band', fs=SR, output='sos')
    p = sg.sosfiltfilt(sos, x) ** 2
    p = np.convolve(p, np.ones(CAL_HOP) / CAL_HOP, 'same')[::CAL_HOP]
    return 10 * np.log10(p + POWER_FLOOR)


def calibrate(y, modes, exc_gain):
    """Correct each third-octave band's level and decay until the bank, played
    as the kernel plays it, follows the recording's band envelope at two
    points: just after the knock, and where the recording has fallen
    CAL_TAIL_DB (a band need not decay as one exponential: a single fitted
    slope let a plateaued band's weak modes ring for seconds).  In the
    DE-GLIDED recording y, against the bank without its glide: there every
    mode holds its settled frequency from the strike on, so it belongs to one
    band throughout (in the recording a gliding mode starts up to a band or
    two higher)."""
    n = int(min(len(y) / SR, CAL_MAX_SEC) * SR)
    bands = []
    lo = CAL_BAND_LO
    while lo < CAL_BAND_HI:
        bands.append((lo, lo * THIRD_OCTAVE))
        lo *= THIRD_OCTAVE
    target = [band_env(y[:n], lo, hi) for lo, hi in bands]
    w0, w1 = (int(v * SR / CAL_HOP) for v in CAL_LEVEL_WINDOW)
    t_early = 0.5 * (CAL_LEVEL_WINDOW[0] + CAL_LEVEL_WINDOW[1])
    half = int(CAL_TAIL_HALF_SEC * SR / CAL_HOP)
    for _ in range(CAL_ITERATIONS):
        model = modal_render(modes, n, 0.0, 1.0, exc_gain)
        for (lo, hi), P in zip(bands, target):
            idx = [i for i, m in enumerate(modes) if lo <= m['freq'] < hi]
            if not idx:
                continue
            Q = band_env(model, lo, hi)
            p_early = np.mean(P[w0:w1])
            d_db = float(np.clip(p_early - np.mean(Q[w0:w1]), -CAL_STEP_DB, CAL_STEP_DB))
            smooth = np.convolve(P, np.ones(2 * half + 1) / (2 * half + 1), 'same')
            below = np.where(smooth[w1:] < p_early - CAL_TAIL_DB)[0]
            d_rate = 0.0
            if len(below):
                k = w1 + int(below[0])
                if k + half < len(P):
                    t_tail = k * CAL_HOP / SR
                    err = (np.mean(Q[k - half:k + half]) + d_db) - np.mean(P[k - half:k + half])
                    d_rate = err * np.log(10) / 20.0 / (t_tail - t_early)
            for i in idx:
                m = modes[i]
                new_rate = max(MIN_RATE, m['rate'] + d_rate)
                m['amp'] *= 10 ** (d_db / 20.0) * np.exp((new_rate - m['rate']) * t_early)
                m['rate'] = new_rate
    return modes


def fit_signs(x, modes, g, tau, exc_gain):
    """Each mode's polarity: a struck head's modes do not all start the same
    way (a mode's sign is its shape at the strike times its shape where it is
    heard).  All positive, a bank's first milliseconds add into one low
    unipolar thump the recording does not have.  Greedy: the loudest mode
    first, each sign the one that brings the bank's first SIGN_FIT_SEC closer
    to the recording's waveform."""
    n = int(SIGN_FIT_SEC * SR)
    parts = [modal_render([dict(m, amp=abs(m['amp']))], n, g, tau, exc_gain) for m in modes]
    signs = [1.0] * len(modes)
    total = sum(parts)
    order = sorted(range(len(modes)), key=lambda i: -abs(modes[i]['amp']))
    for _ in range(SIGN_PASSES):
        for i in order:
            flipped = total - 2.0 * signs[i] * parts[i]
            if np.sum((x[:n] - flipped) ** 2) < np.sum((x[:n] - total) ** 2):
                signs[i] = -signs[i]
                total = flipped
    for m, s_ in zip(modes, signs):
        m['amp'] = s_ * abs(m['amp'])
    return modes


def knock_from(x, model):
    n = int(KNOCK_SEC * SR)
    _, _, X = sg.stft(x[:n + STFT_FRAME], SR, nperseg=STFT_FRAME, noverlap=STFT_FRAME - STFT_HOP)
    _, _, M = sg.stft(model[:n + STFT_FRAME], SR, nperseg=STFT_FRAME, noverlap=STFT_FRAME - STFT_HOP)
    mag = np.sqrt(np.maximum(np.abs(X) ** 2 - np.abs(M) ** 2, 0.0))
    _, r = sg.istft(mag * np.exp(1j * np.angle(X)), SR, nperseg=STFT_FRAME, noverlap=STFT_FRAME - STFT_HOP)
    r = r[:n]
    r = r * np.exp(-np.arange(n) / SR / KNOCK_TAPER_SEC)
    r[-KNOCK_FADE:] *= np.linspace(1.0, 0.0, KNOCK_FADE)
    peak = float(np.max(np.abs(r)))
    return r / peak, peak


# ── Commands ────────────────────────────────────────────────────────────────
def measure(a):
    x = load(a.wav)
    x = x[onset_of(x):]
    if a.no_glide:
        f_end, g, tau = a.f0, 0.0, GLIDE_TAU_RANGE[0]
    else:
        f_end, g, tau = measure_glide(x, a.f0)
    y = deglide(x, g, tau)
    found = [f for f in pick_peaks(y, a.peak_max) if f >= PEAK_MIN_REL * a.f0]
    peaks = [m for m in (fit_mode(y, f) for f in found) if m]
    fill = fill_modes(y, peaks, a.fill_lo, a.fill_hi, a.fill_per_band) if a.fill_per_band > 0 else []
    modes = sorted(peaks + fill, key=lambda m: m['freq'])
    burst_sum = float(np.sum(np.sin(np.pi * np.arange(BURST_SAMPLES) / BURST_SAMPLES)))
    for m in modes:
        m['amp'] = m['level'] / burst_sum          # exc_gain 1 while calibrating
    for _ in range(CAL_ROUNDS):
        modes = fit_signs(x, modes, g, tau, 1.0)
        modes = calibrate(y, modes, 1.0)
    top = max(abs(m['amp']) for m in modes)
    for m in modes:
        m['amp'] /= top
    dropped = int(sum(abs(m['amp']) < MIN_MODE_LEVEL for m in modes))
    modes = [m for m in modes if abs(m['amp']) >= MIN_MODE_LEVEL]
    exc_gain = top
    n = int(KNOCK_SEC * SR) + STFT_FRAME
    knock, knock_gain = knock_from(x, modal_render(modes, n, g, tau, exc_gain))
    root = A4_MIDI + 12.0 * np.log2(f_end / A4_HZ)
    print(f"{a.name}: glide g {g:.3f} tau {tau * 1000:.0f} ms, settles at {f_end:.1f} Hz = MIDI {root:.2f}; "
          f"{len(peaks)} measured modes + {len(fill)} fill - {dropped} silent = {len(modes)}; "
          f"exc_gain {exc_gain:.5f} knock_gain {knock_gain:.5f}")
    json.dump(dict(source=a.wav.split('/')[-1], name=a.name, glide_amount=g, glide_decay=1.0 / tau,
                   settled_hz=f_end, root_note=root,
                   exc_gain=exc_gain, knock_gain=knock_gain, measured=len(peaks) - dropped, fill=len(fill),
                   modes=[dict(freq=m['freq'], amp=m['amp'], rate=m['rate']) for m in modes],
                   transient=[float(v) for v in knock]),
              open(a.json, 'w'), indent=0)


def emit(a):
    print("#pragma once")
    print("// GENERATED by tools/kernel_tables/kernel_table.py (measure, then emit):")
    print("// do not edit by hand.  Regenerate as that README says.")
    print("#include \"modal_drum_data.h\"\n")
    for js, name in zip(a.pairs[0::2], a.pairs[1::2]):
        d = json.load(open(js))
        ms = d['modes']
        print(f"// {name}: {d['source']} -- {d['measured']} measured modes + {d['fill']} fill; "
              f"settles at {d['settled_hz']:.1f} Hz (MIDI {d['root_note']:.2f}); glide {d['glide_amount']:.3f}, "
              f"{d['glide_decay']:.2f}/s; exc_gain {d['exc_gain']:.5f}, knock_gain {d['knock_gain']:.5f}")
        print(f"static const ModalDrumMode k{name}Modes[{len(ms)}] = {{")
        rows = [f"{{{m['freq']:.6f}f,{m['amp']:.8f}f,{m['rate']:.6f}f}}" for m in ms]
        for i in range(0, len(rows), 4):
            print("    " + ", ".join(rows[i:i + 4]) + ("," if i + 4 < len(rows) else ""))
        print("};")
        tr = d['transient']
        print(f"static const float k{name}Transient48[{len(tr)}] = {{")
        vals = [f"{v:.7e}f" for v in tr]
        for i in range(0, len(vals), 8):
            print("    " + ",".join(vals[i:i + 8]) + ("," if i + 8 < len(vals) else ""))
        print("};\n")


COMPARE_BANDS = [(40, 150), (150, 600), (600, 2000), (2000, 8000)]
COMPARE_WINDOWS_MS = [(0, 10), (10, 30), (30, 60), (60, 100), (100, 200), (200, 400), (400, 800), (800, 1500)]


def compare(a):
    xs = []
    for p in a.wavs:
        x = load(p)
        xs.append(x[onset_of(x):])
    print("dB RMS per window (ms): " + " ".join(f"{lo}-{hi}" for lo, hi in COMPARE_WINDOWS_MS))
    for lo, hi in COMPARE_BANDS:
        sos = sg.butter(BAND_ORDER, [lo, hi], 'band', fs=SR, output='sos')
        for p, x in zip(a.wavs, xs):
            y = sg.sosfiltfilt(sos, x)
            row = [10 * np.log10(np.mean(y[int(s * SR / 1000):int(e * SR / 1000)] ** 2) + POWER_FLOOR)
                   for s, e in COMPARE_WINDOWS_MS]
            print(f"{lo:5d}-{hi:<5d} {p.split('/')[-1][:24]:24s} " + " ".join(f"{v:6.1f}" for v in row))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    m = sub.add_parser('measure')
    m.add_argument('wav')
    m.add_argument('--f0', type=float, required=True, help='the settled pitch of the main partial (Hz)')
    m.add_argument('--name', required=True)
    m.add_argument('--json', required=True)
    m.add_argument('--peak-max', type=float, default=1500.0, help='measured peaks up to here (Hz)')
    m.add_argument('--fill-lo', type=float, default=500.0)
    m.add_argument('--fill-hi', type=float, default=8000.0)
    m.add_argument('--fill-per-band', type=int, default=5)
    m.add_argument('--no-glide', action='store_true')
    e = sub.add_parser('emit')
    e.add_argument('pairs', nargs='+', help='json name [json name ...]')
    c = sub.add_parser('compare')
    c.add_argument('wavs', nargs='+')
    a = ap.parse_args()
    {'measure': measure, 'emit': emit, 'compare': compare}[a.cmd](a)


if __name__ == '__main__':
    sys.exit(main())
