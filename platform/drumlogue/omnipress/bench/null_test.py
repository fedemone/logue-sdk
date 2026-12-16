#!/usr/bin/env python3
"""null_test.py REF_DIR NEW_DIR [scenario...]

Null test between two sets of cpu_bench renders (arm_cpu.sh --keep DIR):
each DIR/<scenario>.raw is float32 stereo.  Per scenario, prints

  null    the difference's RMS relative to the reference's, in dB
          (-inf: bit-identical; below about -90 dB is rounding noise)
  peak    the largest single-sample difference, in dB relative to full scale
  level   the change in RMS level, in dB

Standard library only.
"""
import math
import os
import struct
import sys


def load(path):
    with open(path, "rb") as f:
        data = f.read()
    return struct.unpack("<%df" % (len(data) // 4), data)


def db(x):
    return 20.0 * math.log10(x) if x > 0.0 else float("-inf")


def main(argv):
    if len(argv) < 3:
        sys.stderr.write(__doc__)
        return 2
    ref_dir, new_dir = argv[1], argv[2]
    names = argv[3:] or sorted(n[:-4] for n in os.listdir(ref_dir) if n.endswith(".raw"))
    print("%-14s %9s %9s %9s" % ("scenario", "null dB", "peak dBFS", "level dB"))
    for name in names:
        a = load(os.path.join(ref_dir, name + ".raw"))
        b = load(os.path.join(new_dir, name + ".raw"))
        if len(a) != len(b):
            print("%-14s length differs (%d vs %d samples)" % (name, len(a), len(b)))
            continue
        ss = sum(x * x for x in a)
        sb = sum(y * y for y in b)
        sd = sum((x - y) * (x - y) for x, y in zip(a, b))
        peak = max(abs(x - y) for x, y in zip(a, b))
        null = db(math.sqrt(sd / ss)) if ss > 0.0 else float("nan")
        level = db(math.sqrt(sb / ss)) if ss > 0.0 and sb > 0.0 else float("nan")
        print("%-14s %9.1f %9.1f %9.3f" % (name, null, db(peak), level))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
