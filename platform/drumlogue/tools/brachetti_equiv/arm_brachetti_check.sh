#!/usr/bin/env bash
# arm_brachetti_check.sh [limit-dB]  — brachetti_check on the Cortex-A7.
#
# The host check (brachetti_check.sh) never compiles the NEON paths.  This
# cross-builds Brachetti and the twelve family units with the SDK Makefile's
# flags (-Os -ffast-math, NEON-VFPv4) and runs the same check under qemu-arm.
# Under -ffast-math the compiler may still reorder float operations
# differently in a different translation unit, so the samples are compared
# render by render: the difference must be BRACHETTI_TOL dB below the signal
# (default -90) and the worst render is printed;
# the knob read-backs and display strings must still match exactly.
# -ffp-contract=off is part of the units' flags (their config.mk): with GCC's
# default contraction the families' a*b+c fuse differently inside Brachetti
# and the renders differ at -30..-50 dB from the first sample.
# qemu is slow: each dedicated knob is tried at its two ends only
# (BRACHETTI_KNOB_POINTS=2; set it to 5 for the host run's full sweep).
# Needs: apt-get install g++-arm-linux-gnueabihf qemu-user
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drum="$(cd "$here/../.." && pwd)"
tol="${1:--90}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
ARCH="-march=armv7-a -mtune=cortex-a7 -marm -mfloat-abi=hard -mfpu=neon-vfpv4"
OPT="-DBRC_NO_USER_FILES -Os -pipe -ffast-math -ffp-contract=off -fsigned-char -fno-stack-protector -fstrict-aliasing \
     -falign-functions=16 -fno-math-errno -fomit-frame-pointer -fPIC -w -I$drum/common"
CXXO="-std=gnu++14 -fno-threadsafe-statics -fno-exceptions -fno-rtti \
      -finline-limit=2000000000 --param max-inline-insns-single=2000000000"
CC=arm-linux-gnueabihf-gcc
CXX=arm-linux-gnueabihf-g++

$CXX $ARCH -O2 -std=gnu++14 -w -I"$drum/common" "$here/brachetti_check.cpp" -o "$work/brachetti_check" -ldl
# As brachetti_check.sh: as they ship (offset knobs) and with
# -DBRC_ABSOLUTE_KNOBS; BRACHETTI_KNOBS=offset or =absolute runs one of them.
# The offset run also takes the absolute family units (a moved offset slot's
# text past a narrower family knob's span, brachetti_check.cpp).
build() {   # build <mode> <flags>: the thirteen units into $work/<mode>
    local w="$work/$1" MODE=$2 b="$drum/brachetti"
    mkdir -p "$w"
    $CC $ARCH $OPT $MODE -std=c11 -c "$b/header.c" -o "$w/b.h.o"
    $CC $ARCH $OPT $MODE -std=c11 -c "$b/family_headers.c" -o "$w/b.fh.o"
    $CXX $ARCH $OPT $MODE $CXXO -I"$b" -c "$b/unit.cc" -o "$w/b.u.o"
    $CXX $ARCH -shared "$w/b.u.o" "$w/b.h.o" "$w/b.fh.o" -lm -o "$w/brachetti.so"
    for u in kick tom kernel snare bar plate cymbal noise world lippa pizzico cordiera; do
        local dir="$drum/brachetti_split/brachetti_$u"
        $CC $ARCH $OPT $MODE -std=c11 -c "$dir/header.c" -o "$w/$u.h.o"
        $CC $ARCH $OPT $MODE -std=c11 -I"$dir" -c "$dir/header_real.c" -o "$w/$u.hr.o"
        $CXX $ARCH $OPT $MODE $CXXO -I"$dir" -c "$dir/unit.cc" -o "$w/$u.u.o"
        $CXX $ARCH -shared "$w/$u.u.o" "$w/$u.h.o" "$w/$u.hr.o" -lm -o "$w/brachetti_$u.so"
    done
}
families() { for u in kick tom kernel snare bar plate cymbal noise world lippa pizzico cordiera; do echo "$work/$1/brachetti_$u.so"; done; }
build absolute "-DBRC_ABSOLUTE_KNOBS"
rc=0
for mode in ${BRACHETTI_KNOBS:-absolute offset}; do
    refs=()
    if [ "$mode" = offset ]; then build offset ""; refs=($(families absolute)); fi
    BRACHETTI_KNOB_POINTS="${BRACHETTI_KNOB_POINTS:-2}" BRACHETTI_TOL="$tol" \
        qemu-arm -L /usr/arm-linux-gnueabihf "$work/brachetti_check" "$work/$mode/brachetti.so" $(families $mode) "${refs[@]}" || rc=1
done
exit $rc
