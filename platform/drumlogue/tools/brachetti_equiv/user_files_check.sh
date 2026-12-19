#!/usr/bin/env bash
# user_files_check.sh — the player's files (File, Action, Program's files on
# a family unit, Brachetti's file presets: brachetti_common/user_files.h) on
# all thirteen Brachetti units, as they ship (offset knobs), but with
# -DBRC_SHOW_REAL_VALUES: an offset knob shows its real value's own text, not
# its move, so the check compares the values a save and a load give by their
# texts (offset_knobs_check.sh checks the moves' texts).  Builds each as a
# host shared library whose files go to an empty folder of its own
# (BRC_USER_DIR), runs user_files_check.cpp on it (what it checks is at the
# top of that file), then reads every file a save wrote as JSON (python3).
# Exit 0 = all pass.
#
#   ./user_files_check.sh            (about 5 s a unit: the burst guard's waits)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drum="$(cd "$here/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
g++ -std=gnu++14 -O2 -w "$here/user_files_check.cpp" -o "$work/check" -ldl

rc=0
for u in brachetti kick tom kernel snare bar plate cymbal noise world lippa pizzico cordiera; do
    if [ "$u" = brachetti ]; then dir="$drum/brachetti"; else dir="$drum/brachetti_split/brachetti_$u"; fi
    files="$work/files_$u"
    mkdir -p "$files"
    D="-DBRC_USER_DIR=\"$files\""
    objs=()
    for c in "$dir"/*.c; do   # header.c, header_real.c, Brachetti's family_headers.c
        o="$work/$u.$(basename "$c" .c).o"
        gcc -std=c11 -O2 -fPIC -w -I"$drum/common" "$D" -DBRC_SHOW_REAL_VALUES -c "$c" -o "$o"
        objs+=("$o")
    done
    g++ -std=gnu++14 -O2 -fPIC -Wall -Wno-unused-parameter -Wno-format-truncation -I"$dir" -I"$drum/common" "$D" -DBRC_SHOW_REAL_VALUES -c "$dir/unit.cc" -o "$work/$u.u.o"
    g++ -shared "$work/$u.u.o" "${objs[@]}" -o "$work/$u.so"
    "$work/check" "$work/$u.so" "$files" || rc=1
    for j in "$files"/*_1.json "$files"/*_3.json; do
        python3 -c 'import json, sys; json.load(open(sys.argv[1]))' "$j" || { echo "FAIL $u: $j is not JSON"; rc=1; }
    done
    if ls "$files"/*.tmp >/dev/null 2>&1; then echo "FAIL $u: a temporary file was left"; rc=1; fi
done
exit $rc
