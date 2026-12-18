#!/usr/bin/env python3
"""
a7_latency.py MAP  < PCs

An in-order Cortex-A7 scoreboard over an executed instruction stream: one PC
per line, in execution order (qemu-arm -one-insn-per-tb -d exec,nochain, as
arm_cpu.sh --latency runs it), and MAP the objdump listing arm_cpu.sh writes
(address <tab> mnemonic <tab> operands).  Prints "instructions cycles".

arm_cpu.sh's ~A7 column counts issue slots and nothing else: a chain of ten
dependent multiplies costs it ten slots, the same as ten independent ones.
On the A7, which issues in order and waits for operands, the chain costs ten
latencies.  This model waits too:

  * every instruction issues in program order, no earlier than the previous
    one, once its source registers are ready;
  * NEON/VFP instructions share one 64-bit pipe -- a Q-register operation
    holds it two cycles, a D or S one cycle, a load or store one cycle per two
    D registers, VDIV/VSQRT its full latency -- and integer instructions their
    own, so one of each can go in the same cycle;
  * a result is ready its latency after issue (one more for the second half
    of a Q register).

Latencies are the published Cortex-A7 figures where they exist and close
estimates where they do not (NEON float add/mul 4, multiply-accumulate 8,
VRECPS/VRSQRTS 8, conversions 4, bitwise/permute/integer 3, loads 3, VDIV and
VSQRT 18, core<->NEON moves 4 to 5, integer 1 to 3).  Registers are tracked as
D registers (S registers as the D they live in, Q as their two halves) and
core registers; flags, branch prediction and caches are not modelled.  The
absolute numbers are a model's: compare builds with each other.
"""
import re
import sys

NEON_INT = ("vand", "vorr", "veor", "vbic", "vorn", "vbsl", "vbit", "vbif",
            "vmov", "vmvn", "vdup", "vext", "vtrn", "vzip", "vuzp", "vrev",
            "vswp", "vshl", "vshr", "vsra", "vshrn", "vqshrn", "vsli", "vsri",
            "vneg", "vabs", "vtst", "vmovl", "vmovn", "vqmovn", "vtbl", "vtbx")
FLOAT_ACC = ("vmla", "vmls", "vfma", "vfms", "vnmla", "vnmls")
READS_DST = FLOAT_ACC + ("vbsl", "vbit", "vbif", "vsra", "vsli", "vsri",
                         "vtrn", "vzip", "vuzp", "vswp", "vrecps", "vrsqrts")
WRITES_ALL = ("vtrn", "vzip", "vuzp", "vswp")
REG = re.compile(r"\b([qdsr]\d+|sp|lr|ip|fp|sl|pc)\b")
ALIAS = {"sl": "r10", "fp": "r11", "ip": "r12", "sp": "r13", "lr": "r14", "pc": "r15"}


def regs_of(text):
    """Register names in an operand string, expanded to D/core units."""
    out = []
    # register lists with ranges: {d16-d19}
    def expand(m):
        lo, hi = m.group(1), m.group(2)
        return ",".join("%s%d" % (lo[0], k) for k in range(int(lo[1:]), int(hi[1:]) + 1))
    text = re.sub(r"\b([dsqr]\d+)\s*-\s*([dsqr]\d+)\b", expand, text)
    for r in REG.findall(text):
        r = ALIAS.get(r, r)
        if r[0] == "q":
            n = int(r[1:]); out += ["d%d" % (2 * n), "d%d" % (2 * n + 1)]
        elif r[0] == "s":
            out.append("d%d" % (int(r[1:]) // 2))
        else:
            out.append(r)
    return out


def classify(mn, ops):
    """(neon, occupancy, latency, dst regs, src regs) for one instruction."""
    base = mn.split(".")[0]
    is_q = bool(re.search(r"\bq\d+\b", ops))
    # operands: the first is the destination for data processing
    parts = [p.strip() for p in re.split(r",(?![^{]*})", ops)] if ops else []
    if mn.startswith("v"):
        if base.startswith("vld") or base.startswith("vst"):
            lst = re.search(r"\{([^}]*)\}", ops)
            lregs = regs_of(lst.group(1)) if lst else []
            rest = ops[lst.end():] if lst else ops
            addr = regs_of(rest)
            wb = "!" in rest
            occ = max(1, (len(lregs) + 1) // 2)
            if base.startswith("vld"):
                return True, occ, 3, lregs + (addr[:1] if wb else []), addr
            return True, occ, 1, (addr[:1] if wb else []), lregs + addr
        if base in ("vldr", "vstr", "vpush", "vpop", "vldm", "vstm") or base.startswith(("vldm", "vstm")):
            rr = regs_of(ops)
            if base.startswith(("vldr", "vpop", "vldm")):
                d = [r for r in rr if r[0] == "d"]
                return True, max(1, (len(d) + 1) // 2), 3, d, [r for r in rr if r[0] == "r"]
            return True, max(1, (len(rr) + 1) // 2), 1, [], rr
        if base == "vmrs" or base == "vmsr":
            return True, 1, 4, regs_of(parts[0]) if parts else [], regs_of(",".join(parts[1:]))
        dst = regs_of(parts[0]) if parts else []
        src = regs_of(",".join(parts[1:]))
        core_dst = any(r[0] == "r" for r in dst)
        core_src = any(r[0] == "r" for r in src)
        if base in ("vdiv", "vsqrt"):
            lat = 18 if ".f32" in mn else 32
            return True, lat, lat, dst, src
        if base in WRITES_ALL:
            return True, 2 if is_q else 1, 3, dst + src, dst + src
        if base in READS_DST:
            src = src + dst
        if base.startswith(FLOAT_ACC):
            lat = 8
        elif base in ("vrecps", "vrsqrts"):
            lat = 8
        elif base in ("vmov", "vdup") and (core_dst or core_src):
            lat = 5 if core_dst else 4
        elif base.startswith(NEON_INT):
            lat = 3
        elif base.startswith("vcvt") or any(d.startswith("f") for d in mn.split(".")[1:]):
            lat = 4    # float arithmetic, compares, conversions, estimates, pairwise ops
        else:
            lat = 3    # integer arithmetic
        if is_q:
            lat += 1
        return True, 2 if is_q else 1, lat, dst, src
    # core instructions
    rr = [p for p in parts]
    if base in ("b", "bl", "bx", "blx") or (base.startswith("b") and len(base) <= 3 and base not in ("bic", "bfi", "bfc")):
        return False, 1, 1, (["r14"] if base.startswith("bl") else []), regs_of(ops) if base.startswith("bx") else []
    if base.startswith(("push", "stm")):
        return False, max(1, len(regs_of(ops)) // 2), 1, [], regs_of(ops)
    if base.startswith(("pop", "ldm")):
        rl = regs_of(ops)
        return False, max(1, len(rl) // 2), 3, rl, []
    if base.startswith("str"):
        return False, 1, 1, [], regs_of(ops)
    if base.startswith("ldr"):
        d = regs_of(parts[0]) if parts else []
        return False, 1, 3, d, regs_of(",".join(parts[1:]))
    if base.startswith(("cmp", "cmn", "tst", "teq")):
        return False, 1, 1, [], regs_of(ops)
    if base.startswith(("mul", "mla", "mls", "smul", "umul", "smla", "umla")):
        d = regs_of(parts[0]) if parts else []
        return False, 1, 3, d, regs_of(",".join(parts[1:]))
    d = regs_of(parts[0]) if parts else []
    return False, 1, 1, d, regs_of(",".join(parts[1:]))


def main():
    info = {}
    for line in open(sys.argv[1]):
        p = line.rstrip("\n").split("\t")
        if len(p) < 2:
            continue
        mn = p[1].split()[0] if p[1].split() else "?"
        ops = p[2] if len(p) > 2 else (" ".join(p[1].split()[1:]))
        ops = ops.split(";")[0].split("@")[0]
        try:
            neon, occ, lat, dst, src = classify(mn, ops)
        except Exception:
            neon, occ, lat, dst, src = False, 1, 1, [], []
        info[int(p[0], 16)] = (neon, occ, lat, tuple(dst), tuple(src))
    ready = {}
    cycle = 0          # issue cycle of the previous instruction (in order)
    neon_free = 0      # first cycle the NEON/VFP pipe is free
    int_free = 0
    n = 0
    default = (False, 1, 1, (), ())
    for line in sys.stdin:
        a = int(line, 16)
        neon, occ, lat, dst, src = info.get(a, default)
        t = cycle
        for r in src:
            rt = ready.get(r, 0)
            if rt > t:
                t = rt
        if neon:
            if neon_free > t:
                t = neon_free
            neon_free = t + occ
        else:
            if int_free > t:
                t = int_free
            int_free = t + occ
        done = t + lat
        for r in dst:
            ready[r] = done
        cycle = t
        n += 1
    end = max([cycle + 1, neon_free, int_free] + list(ready.values()) if ready else [cycle + 1])
    print(n, end)


if __name__ == "__main__":
    main()
