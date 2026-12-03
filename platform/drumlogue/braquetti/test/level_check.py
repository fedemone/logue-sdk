#!/usr/bin/env python3
"""level_check.py -- does a change of level between two hits click?

    test/level_check.py [family ...]          (kick tom kernel snare bar ...; default all twelve)
    test/level_check.py --pairs "Punch 3>Vel 64,Vel 127>Vel 16" kick

Braquetti plays each family at Poly 1, so a lane's next hit strikes the
voice that may still ring, and a step's level sets that hit's velocity and,
on the family's own knobs, its Punch and Decay (seq_core.h's level table;
unit.cc's strike()).  A Punch or Decay that differs from the ringing hit's
reshapes that ring too, the moment the new hit lands.  For every instrument
of each family and every pair of levels below, this strikes the two hits on
one voice at gaps of 30-600 ms through the family unit's own engine
(tools/brachetti_equiv/strike_roll.cpp), and reads the second hit's attack
above 6 kHz as restrike_check.py does: against the same second hit on a
silent voice plus the first hit's ring alone.  A click is far above the sum.

Many instruments already click when their one voice is struck again at all
(restrike_check.py: the Tom's DjmBass 21.8 at 30 ms), and a loud ring under
a soft hit reads high whatever shapes it.  So each pair is struck twice:
with the levels' velocities alone, and with their Punch and Decay too.  What
the levels' knobs add is the difference.  Prints the worst of both per
family and pair; exits 1 where the knobs make an instrument at one gap
worse than the velocities alone by more than the margin, above the limit.

The level table is read from seq_core.h (kLevelVel, kLevelPunch,
kLevelDecay) and the families whose Decay a level leaves alone from unit.cc
(kLevelDecaySkip), so this checks what the unit ships.
"""
import math
import os
import re
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
UNIT = os.path.dirname(HERE)
DRUM = os.path.dirname(UNIT)
sys.path.insert(0, os.path.join(DRUM, "tools", "brachetti_equiv"))
import restrike_check as rc  # noqa: E402  (build, attack, GAPS, FIRST_MS)

FAMILIES = ["kick", "tom", "kernel", "snare", "bar", "plate", "cymbal", "noise", "world", "lippa", "pizzico",
            "cordiera"]
DECAY_MAX = 20            # seq_core.h kDecayMax: a Decay step is 1/40 of the knob's range
LIMIT = 1.3               # restrike_check.py's
MARGIN = 1.41             # 3 dB: what the knobs may add to a restrike's top end over the velocities alone
DEFAULT_PAIRS = ["Vel 127>Vel 127", "Vel 16>Vel 16", "Vel 127>Vel 64", "Vel 64>Vel 127", "Vel 127>Vel 16",
                 "Vel 16>Vel 127", "Vel 96>Vel 48", "Punch 3>Vel 64", "Vel 64>Punch 3", "Punch 3>Punch 3",
                 "Punch 3>Vel 16", "Punch 1>Vel 112"]


def level_table():
    src = open(os.path.join(UNIT, "seq_core.h")).read()
    def array(name):
        m = re.search(name + r"\[kLevels\]\s*=\s*\{([^}]*)\}", src)
        return [int(x) for x in m.group(1).split(",")] if m else None
    names = re.findall(r'"([^"]+)"', re.search(r"kLevelNames\[kLevels\]\s*=\s*\{([^}]*)\}", src, re.S).group(1))
    vel, punch = array("kLevelVel"), array("kLevelPunch")
    decay = array("kLevelDecay") or [0] * len(names)
    return {n: (vel[i], punch[i], decay[i]) for i, n in enumerate(names)}


def decay_families():
    """The families a level's Decay reaches: all but unit.cc's kLevelDecaySkip."""
    src = open(os.path.join(UNIT, "unit.cc")).read()
    m = re.search(r"kLevelDecaySkip\[\]\s*=\s*\{([^}]*)\}", src)
    skip = {n.lower() for n in re.findall(r'"([^"]+)"', m.group(1))} if m else set()
    return set(FAMILIES) - skip


def knobs(family):
    """header.c's knobs in order: name -> (index, min, max)."""
    txt = open(os.path.join(DRUM, "brachetti_split", "brachetti_" + family, "header.c")).read()
    out = {}
    for i, m in enumerate(re.finditer(r"\{\s*(-?\d+)\s*,\s*(-?\d+)\s*,[^{}]*\{\s*\"([^\"]*)\"\s*\}\s*\}", txt)):
        out[m.group(3)] = (i, int(m.group(1)), int(m.group(2)))
    return out


def hit(k, vel, punch=None, decay=None):
    """One ROLL_HITS entry: the velocity, then the Punch and Decay knobs (None: shipped)."""
    parts = [str(vel)]
    if punch is not None and "Punch" in k:
        i, lo, hi = k["Punch"]
        parts.append("%d=%d@%d:%d" % (i, punch, lo, hi))
    dk = k.get("Dkay") or k.get("Rel")
    if decay is not None and dk:
        i, lo, hi = dk
        parts.append("%d=%d@%d:%d" % (i, math.trunc(decay * (hi - lo) / (2 * DECAY_MAX)), lo, hi))
    return "/".join(parts)


def run_family(args):
    family, pairs, table, with_decay = args
    work = tempfile.mkdtemp(prefix="level_" + family + "_")
    exe, names = rc.build(family, work)
    k = knobs(family)
    t0 = rc.FIRST_MS / 1000.0
    worst = {}       # pair -> {"full": (ratio, inst, gap), "base": ..., "bad": [(inst, gap, full, base)]}

    def ratios(p, a, b):
        """restrike / (alone + ring) by gap; a, b: (velocity, punch, decay) of the two hits."""
        hits = hit(k, *a) + ";" + hit(k, *b)
        # The ring as the second hit plays it: Punch is a gain over the whole
        # voice, so the second hit's curve, which starts at 1, raises a ring
        # the first hit's Punch had lowered (brc::Punch: it glides there).
        # That rise is Punch's job; the click is what this measures.
        lifted = hit(k, a[0], 0 if a[1] is not None else None, a[2]) + ";" + hit(k, *b)
        # The second hit on a silent voice: the voice's second strike (the
        # same noise), 2.5 s after a Vel 16 hit, whose ring is gone by then
        # (restrike_check.py strikes the first hit at the second's level, and
        # a Vel 127 Gong still rings at 2.5 s).  Not Vel 1: the Kernel's
        # kettle then counts as silent, and a strike there blooms (a softer
        # attack than any restrike: brachetti_kernel README).
        os.environ["ROLL_HITS"] = "16;" + hit(k, *b)
        alone = rc.attack(exe, p, 2500, 2, 1, t0 + 2.5, work)
        out = []
        for g in rc.GAPS:
            t = t0 + g / 1000.0
            os.environ["ROLL_HITS"] = lifted
            ring = rc.attack(exe, p, g, 1, 1, t, work)
            os.environ["ROLL_HITS"] = hits
            same = rc.attack(exe, p, g, 2, 1, t, work)
            out.append(same / max(alone + ring, 1e-9))
        return out

    for p in range(len(names)):
        for pair in pairs:
            w = worst.setdefault(pair, {"full": (0.0, "", 0), "base": (0.0, "", 0), "bad": []})
            (va, pa, da), (vb, pb, db) = (table[x] for x in pair.split(">"))
            dec = (lambda d: d) if with_decay else (lambda d: None)
            full = ratios(p, (va, pa, dec(da)), (vb, pb, dec(db)))
            # What the change of level adds is measured against the same two
            # velocities with no Punch, and either hit's Decay held on both:
            # an engine whose own restrike changes with its Dkay (BrcKick's
            # Kick clicks at 150 ms at a shorter one; BrcLippa's Snare struck
            # 600 ms after a shorter ring) does that at any lane Decay, level
            # or not.
            vel = ratios(p, (va, None, None), (vb, None, None))
            held_b = ratios(p, (va, 0, db), (vb, 0, db)) if with_decay and db != 0 else vel
            held_a = ratios(p, (va, 0, da), (vb, 0, da)) if with_decay and da not in (0, db) else vel
            for g, rf, rv, rb, ra in zip(rc.GAPS, full, vel, held_b, held_a):
                base = max(rv, rb, ra)
                if rf > w["full"][0]: w["full"] = (rf, names[p], g)
                if base > w["base"][0]: w["base"] = (base, names[p], g)
                if rf > LIMIT and rf > base * MARGIN: w["bad"].append((names[p], g, rf, base))
    return family, worst


def main():
    argv = sys.argv[1:]
    pairs = DEFAULT_PAIRS
    if argv[:1] == ["--pairs"]:
        pairs = [x.strip() for x in argv[1].split(",")]
        argv = argv[2:]
    families = argv or FAMILIES
    table = level_table()
    for pair in pairs:
        for lv in pair.split(">"):
            if lv not in table:
                sys.exit("unknown level %r (levels: %s)" % (lv, ", ".join(table)))
    with_decay = decay_families()
    print("levels (velocity, punch, decay steps):",
          ", ".join("%s %d/%+d/%+d" % (n, *v) for n, v in table.items()))
    print("a level's Decay reaches: %s" % ", ".join(f for f in FAMILIES if f in with_decay))
    bad = False
    with ProcessPoolExecutor(max_workers=os.cpu_count() or 2) as ex:
        results = dict(ex.map(run_family, [(f, pairs, table, f in with_decay) for f in families]))
    print("\nworst restrike / (strike on a silent voice + ring), above 6 kHz, over every instrument and gap:")
    print("the levels with their Punch and Decay / the velocities alone, or with either hit's Decay on both")
    print("%-10s" % "" + "".join("%17s" % p for p in pairs))
    for f in families:
        w = results[f]
        print("%-10s" % f + "".join("%17s" % ("%.2f / %.2f" % (w[p]["full"][0], w[p]["base"][0])) for p in pairs))
        for p in pairs:
            for inst, g, rf, rb in w[p]["bad"]:
                print("    %s %s, %s at %d ms: %.2f, without the change %.2f" % (f, p, inst, g, rf, rb))
                bad = True
    print("\n" + ("FAIL" if bad else "ok") +
          " (the knobs may not take a hit above %.2f and %.2fx the velocities alone)" % (LIMIT, MARGIN))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
