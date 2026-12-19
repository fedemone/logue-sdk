#!/usr/bin/env bash
# offset_text_check.sh — what an offset knob shows
# (brachetti_common/offset_text.h): its move in clicks.  The cases in that
# header, then every offset knob of the thirteen Brachetti units as they
# ship, at every instrument and every offset (what it checks is at the top
# of offset_text_check.cpp).  Exit 0 = every case as written, and every text
# the move itself ("0", "+3", "(+7)" past the knob's end, "--- +3"), within
# the panel's kKnobTextFit characters.
#
#   ./offset_text_check.sh
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drum="$(cd "$here/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
g++ -std=gnu++14 -O2 -Wall -Wno-format-truncation -I"$drum/common" "$here/offset_text_check.cpp" -o "$work/offset_text_check" -ldl
"$work/offset_text_check"
CXXF="-std=gnu++14 -O2 -fPIC -w -I$drum/common -DBRC_NO_USER_FILES"
CF="-std=c11 -O2 -fPIC -w -I$drum/common -DBRC_NO_USER_FILES"
libs=()
b="$drum/brachetti"
gcc $CF -c "$b/header.c" -o "$work/b.h.o"
gcc $CF -c "$b/family_headers.c" -o "$work/b.fh.o"
g++ $CXXF -I"$b" -c "$b/unit.cc" -o "$work/b.u.o"
g++ -shared "$work/b.u.o" "$work/b.h.o" "$work/b.fh.o" -o "$work/brachetti.so" &
for u in kick tom kernel snare bar plate cymbal noise world lippa pizzico cordiera; do
    dir="$drum/brachetti_split/brachetti_$u"
    (
        gcc $CF -c "$dir/header.c" -o "$work/$u.h.o"
        gcc $CF -I"$dir" -c "$dir/header_real.c" -o "$work/$u.hr.o"
        g++ $CXXF -I"$dir" -c "$dir/unit.cc" -o "$work/$u.u.o"
        g++ -shared "$work/$u.u.o" "$work/$u.h.o" "$work/$u.hr.o" -o "$work/brachetti_$u.so"
    ) &
    libs+=("$work/brachetti_$u.so")
done
wait
"$work/offset_text_check" "${libs[@]}" "$work/brachetti.so"
