#!/usr/bin/env bash
# arm_cpu.sh [--profile] [--latency] [--keep DIR] [scenario...]
#
# Render cost of OmniPress on the Cortex-A7 instruction set, per scenario of
# cpu_bench.cpp (all of them by default).  Cross-builds the bench with the SDK
# Makefile's flags for this unit (config.mk's OPTIM = -O3, -ffast-math, LTO,
# NEON-VFPv4), runs each scenario under qemu-arm with one instruction per
# translation block, and counts every instruction executed by the render; a
# second run without the render calls is subtracted, so start-up, input
# generation and parameter setting cancel out.
#
# Two numbers per scenario, both per 64-frame render (the drumlogue's block;
# the budget is 1.33 ms):
#   instr   ARM instructions executed.
#   ~A7     a weighted estimate of Cortex-A7 cycles: the A7's NEON unit is
#           64 bits wide, so an instruction on Q registers issues in two
#           cycles; VDIV/VSQRT.F32 count 14 (.F64 28), SDIV/UDIV 6, the
#           rest 1.  A model with no pipeline, latency or cache: compare
#           builds with each other, not with the device's clock.
#
# --latency adds a third number, "lat": the same render run through
# a7_latency.py, an in-order Cortex-A7 scoreboard that waits for operands --
# what ~A7 cannot see, a chain of dependent instructions costing a latency
# each.  Also a model (no caches, no branch prediction, estimated latencies):
# compare builds.  It traces each scenario twice more and takes a few minutes.
#
# --profile adds, per scenario, the share of ~A7 cycles by the innermost
# source function (from the DWARF line table: everything is inlined into
# Process(), so symbols alone would say nothing).
# --keep DIR leaves the binary and each scenario's rendered output
# (DIR/<scenario>.raw, float32 stereo) for null_test.py.
#
# Needs: apt-get install g++-arm-linux-gnueabihf qemu-user
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
unit="$(cd "$here/.." && pwd)"
common="$(cd "$unit/../common" && pwd)"
profile=0; keep=""; latency=0
while [ $# -gt 0 ]; do
    case "$1" in
        --profile) profile=1; shift ;;
        --latency) latency=1; shift ;;
        --keep) keep="$2"; shift 2 ;;
        *) break ;;
    esac
done
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
[ -n "$keep" ] && mkdir -p "$keep"

# The SDK Makefile's flags for a non-debug build of this unit (its inline
# limits are 9999999999, which GCC 13 rejects; 2000000000 is as good as no limit).
ARCH="-march=armv7-a -mtune=cortex-a7 -marm -mfloat-abi=hard -mfpu=neon-vfpv4"
OPT="-O3 -flto -pipe -ffast-math -fsigned-char -fno-stack-protector -fstrict-aliasing \
     -falign-functions=16 -fno-math-errno -fomit-frame-pointer -finline-limit=2000000000 \
     --param max-inline-insns-single=2000000000 -fno-threadsafe-statics \
     -mvectorize-with-neon-quad -ftree-vectorize -funsafe-math-optimizations"
arm-linux-gnueabihf-g++ -static -g -std=gnu++14 $ARCH $OPT -w -DARM_NEON_OPTIMIZATION \
    -I"$unit" -I"$common" "$here/cpu_bench.cpp" -o "$work/bench"
[ -n "$keep" ] && cp "$work/bench" "$keep/bench"

arm-linux-gnueabihf-objdump -d --no-show-raw-insn "$work/bench" |
    awk -F'\t' '/^ *[0-9a-f]+:\t/ { a = $1; sub(/:.*/, "", a); gsub(/ /, "", a); print a "\t" $2 "\t" $3 }' > "$work/map"

trace() {   # per-PC execution counts
    qemu-arm -one-insn-per-tb -d exec,nochain -D /dev/stdout "$work/bench" "$@" |
        awk '/^Trace/ { split($0, f, "["); split(f[2], g, "/"); n[g[2]]++ } END { for (k in n) print k, n[k] }'
}

pcs() {     # the executed PCs in order, through the A7 scoreboard: "instr cycles"
    qemu-arm -one-insn-per-tb -d exec,nochain -D /dev/stdout "$work/bench" "$@" |
        awk '/^Trace/ { split($0, f, "["); split(f[2], g, "/"); print g[2] }' |
        python3 "$here/a7_latency.py" "$work/map"
}

scenarios=("$@")
[ ${#scenarios[@]} -eq 0 ] && mapfile -t scenarios < <(qemu-arm "$work/bench" --list)

if [ $latency -eq 1 ]; then printf "%-14s %9s %9s %9s\n" scenario instr "~A7" lat
else printf "%-14s %9s %9s\n" scenario instr "~A7"; fi
for s in "${scenarios[@]}"; do
    out=""; [ -n "$keep" ] && out="$keep/$s.raw"
    trace "$s" render $out > "$work/r.pcs"
    trace "$s" setup > "$work/s.pcs"
    lat=""
    if [ $latency -eq 1 ]; then
        read -r _ cr < <(pcs "$s" render)
        read -r _ cs < <(pcs "$s" setup)
        lat=$(( cr - cs ))
    fi
    python3 - "$work/map" "$work/r.pcs" "$work/s.pcs" "$s" "$profile" "$work/bench" "$lat" <<'PY'
import re, subprocess, sys
from collections import defaultdict
mapf, rf, sf, name, profile, binary, lat = sys.argv[1:8]
BLOCKS = 375            # cpu_bench.cpp: kBlocks
mnem, ops = {}, {}
for line in open(mapf):
    p = line.rstrip("\n").split("\t")
    if len(p) >= 2:
        a = int(p[0], 16); mnem[a] = p[1].split()[0] if p[1].split() else "?"
        ops[a] = p[2] if len(p) > 2 else ""
load = lambda f: {int(a, 16): int(n) for a, n in (l.split() for l in open(f))}
r, s = load(rf), load(sf)
qreg = re.compile(r"\bq\d+\b")
def weight(a):
    m = mnem.get(a, "?"); o = ops.get(a, "")
    if m.startswith(("vdiv.f32", "vsqrt.f32")): return 14
    if m.startswith(("vdiv.f64", "vsqrt.f64")): return 28
    if m.startswith(("sdiv", "udiv")): return 6
    if m.startswith("v"):
        if m.startswith(("vld", "vst")):
            # register lists: two D registers per cycle
            d = 0.0
            for part in re.findall(r"\{([^}]*)\}", o):
                for reg in part.split(","):
                    reg = re.sub(r"\[[^]]*\]", "", reg).strip()
                    if "-" in reg:
                        lo, hi = reg.split("-"); d += int(hi.strip()[1:]) - int(lo.strip()[1:]) + 1
                    elif reg.startswith("d"): d += 1
                    elif reg.startswith("q"): d += 2
                    elif reg.startswith("s"): d += 0.5
            return max(1, int((d + 1) // 2))
        if qreg.search(o): return 2
    return 1
ins = cyc = 0
per = {}
for a, n in r.items():
    n -= s.get(a, 0)
    if n <= 0: continue
    w = weight(a); ins += n; cyc += n * w; per[a] = n * w
print("%-14s %9.0f %9.0f" % (name, ins / BLOCKS, cyc / BLOCKS)
      + (" %9.0f" % (int(lat) / BLOCKS) if lat else ""))
if profile == "1" and per:
    addrs = sorted(per)
    res = subprocess.run(["arm-linux-gnueabihf-addr2line", "-a", "-f", "-i", "-C", "-e", binary],
                         input="\n".join("%x" % a for a in addrs), capture_output=True, text=True).stdout.split("\n")
    # Each address: its inline chain, innermost first, as (function, file:line)
    # pairs.  Charge it to the innermost frame outside arm_neon.h; an
    # intrinsic whose inline frame the compiler dropped stays "(intrinsics)".
    func = {}; cur = None; chain = []
    def close():
        if cur is None: return
        name = "(intrinsics)"
        for fn, loc in chain:
            f = loc.split("/")[-1].split(":")[0]
            if f != "arm_neon.h":
                name = "%s (%s)" % (fn.split("(")[0], f); break
        func[cur] = name
    k = 0
    while k < len(res):
        l = res[k]
        if l.startswith("0x"):
            close(); cur = int(l, 16); chain = []; k += 1; continue
        if k + 1 < len(res) and l:
            chain.append((l, res[k + 1])); k += 2; continue
        k += 1
    close()
    agg = defaultdict(float)
    for a, c in per.items(): agg[func.get(a, "?")] += c
    for k, v in sorted(agg.items(), key=lambda kv: -kv[1])[:18]:
        print("      %5.1f%%  %7.0f  %s" % (100.0 * v / cyc, v / BLOCKS, k))
PY
done
