#!/usr/bin/env bash
# offset_knobs_check.sh — the offset knobs on the twelve family units
# (offset_knobs_check.cpp says what is checked): each unit as it ships
# against the same source built with -DBRC_ABSOLUTE_KNOBS, and with
# -DBRC_SHOW_REAL_VALUES (its texts the real values, not the moves).  All
# without the player's files (user_files_check.sh checks those).  Exit 0 =
# IDENTICAL.
#
#   ./offset_knobs_check.sh [unit ...]           (default: all twelve)
#   OFFSET_BASE=<drumlogue dir> ./offset_knobs_check.sh
#        also builds each unit from another checkout from before the offset
#        knobs (e.g. a git worktree of the previous commit), which the
#        absolute build must match bit for bit
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drum="$(cd "$here/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
g++ -std=gnu++14 -O2 -w -I"$drum/common" "$here/offset_knobs_check.cpp" -o "$work/check" -ldl

build() {  # <unit-dir> <common-dir> <out.so> [flags]
    local dir=$1 common=$2 out=$3; shift 3
    local objs=()
    for c in "$dir"/*.c; do   # header.c, header_real.c
        gcc -std=c11 -O2 -fPIC -w -I"$common" -DBRC_NO_USER_FILES "$@" -c "$c" -o "$out.$(basename "$c" .c).o"
        objs+=("$out.$(basename "$c" .c).o")
    done
    g++ -std=gnu++14 -O2 -fPIC -w -I"$dir" -I"$common" -DBRC_NO_USER_FILES "$@" -c "$dir/unit.cc" -o "$out.u.o"
    g++ -shared -Wl,-Bsymbolic "$out.u.o" "${objs[@]}" -o "$out"
}

units=("$@")
[ ${#units[@]} -gt 0 ] || units=(kick tom kernel snare bar plate cymbal noise world lippa pizzico cordiera)
rc=0
for u in "${units[@]}"; do
    dir="$drum/brachetti_split/brachetti_$u"
    build "$dir" "$drum/common" "$work/$u.off.so" &
    build "$dir" "$drum/common" "$work/$u.val.so" -DBRC_SHOW_REAL_VALUES &
    build "$dir" "$drum/common" "$work/$u.abs.so" -DBRC_ABSOLUTE_KNOBS &
    args=("$work/$u.off.so" "$work/$u.val.so" "$work/$u.abs.so")
    if [ -n "${OFFSET_BASE:-}" ]; then
        build "$OFFSET_BASE/brachetti_split/brachetti_$u" "$OFFSET_BASE/common" "$work/$u.base.so" &
        args+=("$work/$u.base.so")
    fi
    wait
    "$work/check" "${args[@]}" || rc=1
done
exit $rc
