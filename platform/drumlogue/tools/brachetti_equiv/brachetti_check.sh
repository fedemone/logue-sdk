#!/usr/bin/env bash
# brachetti_check.sh — Brachetti (all twelve families in one unit) against
# the twelve family units of brachetti_split: builds all thirteen as host
# shared libraries and runs brachetti_check.cpp on them (what it checks is at
# the top of that file).  Exit 0 = every family plays bit-identically through
# Brachetti, and every knob reads back as the family's own.
#
#   ./brachetti_check.sh
#
# Host build without -ffast-math, so any difference at all is a real one.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drum="$(cd "$here/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
# Without the player's files (user_files_check.sh checks them): both units
# compare their knobs as before.  Two builds: as they ship (offset knobs),
# and with -DBRC_ABSOLUTE_KNOBS (each knob its own row, as before the offset
# knobs).  BRACHETTI_KNOBS=offset or =absolute runs one of them.
g++ -std=gnu++14 -O2 -w -I"$drum/common" "$here/brachetti_check.cpp" -o "$work/brachetti_check" -ldl
rc=0
for mode in ${BRACHETTI_KNOBS:-absolute offset}; do
    flags="-DBRC_NO_USER_FILES"
    [ "$mode" = absolute ] && flags="$flags -DBRC_ABSOLUTE_KNOBS"
    CXXF="-std=gnu++14 -O2 -fPIC -w -I$drum/common $flags"
    CF="-std=c11 -O2 -fPIC -w -I$drum/common $flags"
    w="$work/$mode"
    mkdir -p "$w"

    b="$drum/brachetti"
    gcc $CF -c "$b/header.c" -o "$w/b.h.o"
    gcc $CF -c "$b/family_headers.c" -o "$w/b.fh.o"
    g++ $CXXF -I"$b" -c "$b/unit.cc" -o "$w/b.u.o"
    g++ -shared "$w/b.u.o" "$w/b.h.o" "$w/b.fh.o" -o "$w/brachetti.so"

    libs=()
    for u in kick tom kernel snare bar plate cymbal noise world lippa pizzico cordiera; do
        dir="$drum/brachetti_split/brachetti_$u"
        gcc $CF -c "$dir/header.c" -o "$w/$u.h.o"
        gcc $CF -I"$dir" -c "$dir/header_real.c" -o "$w/$u.hr.o"
        g++ $CXXF -I"$dir" -c "$dir/unit.cc" -o "$w/$u.u.o"
        g++ -shared "$w/$u.u.o" "$w/$u.h.o" "$w/$u.hr.o" -o "$w/brachetti_$u.so"
        libs+=("$w/brachetti_$u.so")
    done
    "$work/brachetti_check" "$w/brachetti.so" "${libs[@]}" || rc=1
done
exit $rc
