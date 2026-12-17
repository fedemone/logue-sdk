#!/usr/bin/env bash
# arm_size.sh <unit-dir> [<unit-dir> ...]
#
# Cross-compiles a drumlogue synth unit for the Cortex-A7 the way the SDK
# Makefile does (same -march/-mfpu/-O flags) and prints the section sizes.
# This is the in-session version of the check in brachetti/CLAUDE.md
# ("Host Build / Test Commands"); it exists so every Brachetti family unit can
# be measured with one command.  Needs: apt-get install g++-arm-linux-gnueabihf
#
# It also fails (exit 1, after printing every unit) on a call or address of
# the unit's own that the dynamic linker would resolve by name (config.mk's
# -Wl,-Bsymbolic: the family units share C++ names), and on any STB_GNU_UNIQUE
# symbol: GCC gives that binding to static locals of inline functions and
# templates, and the dynamic loader keeps ONE copy per symbol name across
# every loaded library — drumlogue units included, so a unit's table or buffer
# silently becomes another unit's (the family units' Program names once did).
#
# gcc 13 rejects the Makefile's -finline-limit=9999999999 (> INT_MAX);
# 2000000000 behaves the same.  This is not the vendor gcc 6.5, so .text moves
# a little between toolchains; .rodata/.data/.bss are exact.
#
# ARM_SIZE_FLAGS adds compiler flags (ARM_SIZE_FLAGS=-DBRC_NO_USER_FILES: the
# unit without the player's files, to see what they cost).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
common="$(cd "$here/../../common" && pwd)"
ARCH="-march=armv7-a -mtune=cortex-a7 -marm -mfloat-abi=hard -mfpu=neon-vfpv4"
OPT="-Os -pipe -ffast-math -ffp-contract=off -fsigned-char -fno-stack-protector -fstrict-aliasing \
     -falign-functions=16 -fno-math-errno -fomit-frame-pointer"
CXXO="-std=gnu++14 -fno-threadsafe-statics -fno-exceptions -fno-rtti \
      -finline-limit=2000000000 --param max-inline-insns-single=2000000000"
OPT="$OPT ${ARM_SIZE_FLAGS:-}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
rc=0
for unit in "$@"; do
    dir="$(cd "$unit" && pwd)"
    name="$(basename "$dir")"
    arm-linux-gnueabihf-g++ -c $ARCH $OPT $CXXO -DRENDER_STAGE=4 -fPIC \
        -ffunction-sections -fdata-sections -w -I"$dir" -I"$common" \
        "$dir/unit.cc" -o "$tmp/unit.o"
    # Every C file of the unit: header.c, and Brachetti's family_headers.c.
    cobjs=()
    for c in "$dir"/*.c; do
        o="$tmp/$(basename "$c" .c).o"
        arm-linux-gnueabihf-gcc -c $ARCH $OPT -std=c11 -DRENDER_STAGE=4 -fPIC \
            -ffunction-sections -fdata-sections -w -I"$dir" -I"$common" "$c" -o "$o"
        cobjs+=("$o")
    done
    arm-linux-gnueabihf-g++ $ARCH $OPT -shared -Wl,--gc-sections -Wl,-Bsymbolic \
        "$tmp/unit.o" "${cobjs[@]}" -lm -o "$tmp/$name.elf"
    rm -f "${cobjs[@]}"
    printf '%-20s' "$name"
    arm-linux-gnueabihf-size -A "$tmp/$name.elf" |
        awk '$1==".text"||$1==".rodata"||$1==".data"||$1==".data.rel.ro"||$1==".bss"{printf " %s=%s", $1, $2} END{print ""}'
    unique="$(arm-linux-gnueabihf-readelf -sW --dyn-syms "$tmp/$name.elf" | awk '$5=="UNIQUE"{print $8}' |
              arm-linux-gnueabihf-c++filt | sort -u)"
    if [ -n "$unique" ]; then
        echo "  ! GNU-unique symbols (one copy shared by every loaded unit):"
        echo "$unique" | sed 's/^/      /'
        rc=1
    fi
    # A call or address the dynamic linker resolves by name, to something the
    # unit defines itself: another loaded unit with the same name could take
    # it (config.mk's -Bsymbolic prevents it).
    defined="$(arm-linux-gnueabihf-nm -D --defined-only "$tmp/$name.elf" | awk '{print $3}' | sort -u)"
    byname="$(arm-linux-gnueabihf-readelf -rW "$tmp/$name.elf" |
              awk '$3=="R_ARM_JUMP_SLOT"||$3=="R_ARM_GLOB_DAT"||$3=="R_ARM_ABS32"{print $5}' | sed 's/@.*//' | sort -u |
              comm -12 - <(echo "$defined") | arm-linux-gnueabihf-c++filt)"
    if [ -n "$byname" ]; then
        echo "  ! its own symbols bound by name at load (another unit could take them):"
        echo "$byname" | sed 's/^/      /'
        rc=1
    fi
done
exit $rc
