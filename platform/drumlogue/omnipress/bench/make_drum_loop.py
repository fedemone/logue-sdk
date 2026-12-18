#!/usr/bin/env python3
"""
make_drum_loop.py OUT.wav [BARS]

A stereo drum bus for listening tests and for render_wav: 120 bpm, four bars
by default (8 s), 48 kHz float32.  A drum-machine kit is synthesised -- kick
with a pitch sweep, snare (two tones and noise), clap, closed and open hats --
and recorded hand percussion from ../../pelle_legno/Samples (conga, cajon
slap, shaker, claves) is laid over it, panned, so the bus has both the hard
transients of a machine and the decays of acoustic hits.  The pattern changes
in the last bar (a fill and an open hat) so compressor release and gating are
heard against something other than a steady loop.

The seed is fixed: the same file comes out every time.
"""
import struct
import sys
from pathlib import Path

import numpy as np

SR = 48000
BPM = 120.0
STEP = int(SR * 60.0 / BPM / 4)          # a sixteenth
HERE = Path(__file__).resolve().parent
SAMPLES = HERE.parent.parent / "pelle_legno" / "Samples"
rng = np.random.default_rng(20261216)


def read_wav_f32(path):
    """Mono or stereo WAV (PCM16/24/32 or float32) as float32 [n, ch]."""
    d = path.read_bytes()
    i, fmt = 12, None
    while i < len(d):
        cid, sz = d[i:i + 4], struct.unpack("<I", d[i + 4:i + 8])[0]
        if cid == b"fmt ":
            fmt, ch, _sr, _br, _ba, bits = struct.unpack("<HHIIHH", d[i + 8:i + 24])
        elif cid == b"data":
            raw = d[i + 8:i + 8 + sz]
            if fmt == 3:
                x = np.frombuffer(raw, "<f4")
            elif bits == 16:
                x = np.frombuffer(raw, "<i2") / 32768.0
            elif bits == 24:
                b = np.frombuffer(raw, np.uint8).reshape(-1, 3)
                v = (b[:, 0].astype(np.int32) | (b[:, 1].astype(np.int32) << 8)
                     | (b[:, 2].astype(np.int32) << 16))
                x = np.where(v >= 1 << 23, v - (1 << 24), v) / 8388608.0
            else:
                x = np.frombuffer(raw, "<i4") / 2147483648.0
            return x.astype(np.float32).reshape(-1, ch)
        i += 8 + sz + (sz & 1)
    raise ValueError(f"no data chunk in {path}")


def write_wav_f32(path, x):
    x = np.ascontiguousarray(x, dtype="<f4")
    n, ch = x.shape
    data = x.tobytes()
    hdr = b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVE"
    hdr += b"fmt " + struct.pack("<IHHIIHH", 16, 3, ch, SR, SR * ch * 4, ch * 4, 32)
    hdr += b"data" + struct.pack("<I", len(data))
    Path(path).write_bytes(hdr + data)


def env(n, decay_s):
    return np.exp(-np.arange(n) / (decay_s * SR)).astype(np.float32)


def kick(n=int(0.5 * SR)):
    t = np.arange(n) / SR
    f = 48.0 + 160.0 * np.exp(-t * 35.0)
    ph = 2 * np.pi * np.cumsum(f) / SR
    body = np.sin(ph) * env(n, 0.28)
    click = rng.standard_normal(n) * env(n, 0.002) * 0.3
    return 0.9 * (body + click)


def snare(n=int(0.35 * SR)):
    t = np.arange(n) / SR
    tone = (np.sin(2 * np.pi * 185 * t) + 0.6 * np.sin(2 * np.pi * 330 * t)) * env(n, 0.06)
    nz = rng.standard_normal(n)
    nz = nz - np.concatenate(([0.0], nz[:-1])) * 0.85      # tilt the noise up
    return 0.38 * tone + 0.22 * nz * env(n, 0.11)


def clap(n=int(0.3 * SR)):
    nz = rng.standard_normal(n)
    nz = nz - np.concatenate(([0.0], nz[:-1])) * 0.5
    e = np.zeros(n, np.float32)
    for k, off in enumerate((0, 0.011, 0.022)):
        s = int(off * SR)
        e[s:] += env(n - s, 0.006 if k < 2 else 0.09)
    return 0.25 * nz * e


def hat(open_=False):
    n = int((0.45 if open_ else 0.06) * SR)
    nz = rng.standard_normal(n)
    hp = nz - np.concatenate(([0.0], nz[:-1]))
    hp = hp - np.concatenate(([0.0], hp[:-1])) * 0.3
    return 0.1 * hp * env(n, 0.16 if open_ else 0.018)


def sample(name, gain):
    x = read_wav_f32(SAMPLES / name)[:, 0]
    return gain * x


def place(bus, x, start, pan):
    """Equal-power pan, -1 left .. +1 right."""
    a = (pan + 1.0) * np.pi / 4.0
    end = min(len(bus), start + len(x))
    bus[start:end, 0] += np.cos(a) * x[:end - start]
    bus[start:end, 1] += np.sin(a) * x[:end - start]


def main():
    out = sys.argv[1]
    bars = int(sys.argv[2]) if len(sys.argv) > 2 else 4
    steps = 16 * bars
    bus = np.zeros((steps * STEP + SR, 2), np.float32)
    kk, sn, cl = kick(), snare(), clap()
    conga = sample("004_CongaOpen.wav", 0.5)
    slap = sample("024_CajonSlap.wav", 0.45)
    shaker = sample("033_ShakerFwd.wav", 0.35)
    claves = sample("043_Claves.wav", 0.3)
    for s in range(steps):
        bar, k = divmod(s, 16)
        last = bar == bars - 1
        t0 = s * STEP
        if k in (0, 4, 8, 12) or (k == 10 and bar % 2 == 1):
            place(bus, kk, t0, 0.0)
        if k in (4, 12):
            place(bus, sn, t0, 0.05)
            place(bus, cl, t0 + int(0.004 * SR), -0.1)
        if last and k in (13, 14, 15):
            place(bus, sn * (0.5 + 0.15 * (k - 13)), t0, 0.1 * (k - 14))
        acc = 1.0 if k % 4 == 2 else 0.55
        if last and k == 14:
            place(bus, hat(open_=True), t0, 0.35)
        elif k % 2 == 0 or k in (7, 15):
            place(bus, hat() * acc, t0, 0.35)
        if k in (3, 6, 11) or (last and k == 9):
            place(bus, conga * (0.8 if k == 6 else 1.0), t0, -0.5)
        if k in (7, 14) and not last:
            place(bus, slap, t0, 0.45)
        if k % 2 == 1:
            place(bus, shaker * (0.7 + 0.3 * (k % 4 == 3)), t0, 0.6)
        if k in (2, 10) and bar % 2 == 0:
            place(bus, claves, t0, -0.7)
    bus = bus[:steps * STEP + int(0.6 * SR)]
    peak = np.max(np.abs(bus))
    bus *= 10 ** (-2.0 / 20.0) / peak            # peaks at -2 dBFS
    write_wav_f32(out, bus)
    rms = 20 * np.log10(np.sqrt(np.mean(bus ** 2)))
    print(f"{out}: {len(bus) / SR:.2f} s, peak -2.0 dBFS, RMS {rms:.1f} dBFS")


if __name__ == "__main__":
    main()
