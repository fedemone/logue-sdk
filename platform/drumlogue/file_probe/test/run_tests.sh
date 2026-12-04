#!/usr/bin/env bash
# FileProbe's host test: its file work in a temporary folder.
#   ./run_tests.sh          host g++, address + undefined sanitizers
#   ARM=1 ./run_tests.sh    arm-linux-gnueabihf-g++, the SDK's flags, qemu-arm
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drum="$(cd "$here/../.." && pwd)"
out="$(mktemp -d)"; trap 'rm -rf "$out"' EXIT
warn=(-W -Wall -Wextra -Werror)
if [ -n "${ARM:-}" ]; then
    cxx=arm-linux-gnueabihf-g++; cc=arm-linux-gnueabihf-gcc
    flags=(-march=armv7-a -mtune=cortex-a7 -marm -mfloat-abi=hard -mfpu=neon-vfpv4 -Os -ffast-math)
    run=(qemu-arm -L /usr/arm-linux-gnueabihf)
else
    cxx=g++; cc=gcc
    flags=(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined)
    run=()
fi
defs=(-DFILE_PROBE_HOST_TEST -DPROBE_BOOT_WINDOW_S=2000000000)
"$cc" "${flags[@]}" -std=c11 "${warn[@]}" -I"$drum/common" -c "$here/../header.c" -o "$out/header.o"
"$cxx" "${flags[@]}" -std=gnu++14 "${warn[@]}" -I"$drum/common" "${defs[@]}" -c "$here/../unit.cc" -o "$out/unit.o"
if [ -n "${ARM:-}" ] && arm-linux-gnueabihf-readelf -s -W "$out/unit.o" | grep -q UNIQUE; then
    echo "unit.o has STB_GNU_UNIQUE symbols"; exit 1
fi
"$cxx" "${flags[@]}" -std=gnu++14 "${warn[@]}" -I"$drum/common" "$here/probe_test.cc" "$out/unit.o" "$out/header.o" \
    -lpthread -o "$out/probe_test"
"${run[@]}" "$out/probe_test"
