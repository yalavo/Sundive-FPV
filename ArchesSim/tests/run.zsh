#!/bin/zsh
set -euo pipefail
cd "${0:A:h:h}"

usage='Usage: zsh tests/run.zsh [--gpu]
Default runs physics, collision, game, standalone audio and transmitter tests.
The HID check enumerates attached USB controllers and runs without a radio.
--gpu also tests the system offline audio mixer and benchmarks a live Metal device.'
if (( $# > 1 )); then
    print -u2 -r -- "$usage"
    exit 2
fi
case "${1:-}" in
    '') gpu=0 ;;
    --gpu) gpu=1 ;;
    -h|--help) print -r -- "$usage"; exit 0 ;;
    *) print -u2 -r -- "$usage"; exit 2 ;;
esac

build=$(mktemp -d /private/tmp/arches-sim-tests.XXXXXXXX)
trap 'rm -f "$build"/{physics,radio_physics,collision,game,audio,mapping,radio,sticks,gpu}; rmdir "$build"' EXIT
compiler=("${CXX:-clang++}" -std=c++17 -O3)

for suite in physics radio_physics collision game; do
    print -r -- "== $suite =="
    "${compiler[@]}" "tests/$suite.cpp" -o "$build/$suite"
    "$build/$suite"
done

print -r -- '== standalone audio =='
"${compiler[@]}" -fobjc-arc tests/audio.mm -o "$build/audio" \
    -framework AVFoundation -framework Foundation
"$build/audio"

hid=(-framework IOKit -framework CoreFoundation)
for suite in mapping radio; do
    print -r -- "== $suite =="
    "${compiler[@]}" -fobjc-arc "tests/$suite.mm" -o "$build/$suite" "${hid[@]}"
    "$build/$suite"
done

print -r -- '== transmitter integration =='
"${compiler[@]}" -fobjc-arc tests/sticks.mm -o "$build/sticks" "${hid[@]}" \
    -framework AppKit -framework Foundation -framework Metal -framework QuartzCore \
    -framework ImageIO -framework CoreGraphics
"$build/sticks"

if (( gpu )); then
    print -r -- '== offline audio mixer =='
    "$build/audio" --engine
    print -r -- '== Metal benchmark =='
    "${compiler[@]}" -fobjc-arc tests/gpu.mm -o "$build/gpu" \
        -framework Foundation -framework Metal -framework QuartzCore \
        -framework ImageIO -framework CoreGraphics
    "$build/gpu"
fi
print -r -- 'All requested tests passed.'
