#!/bin/zsh
# Optional offline renderer. Invoke from anywhere with zsh tests/demo.zsh.
set -euo pipefail
cd "${0:A:h:h}"
out="${1:-$PWD/试飞演示.mp4}"
if [[ -e "$out" || -L "$out" ]]; then
    print -ru2 -- "Output already exists: $out"
    exit 2
fi
work=$(mktemp -d /private/tmp/sundive-capture.XXXXXXXX)
trap 'rm -f "$work"/{demo,encoder,mix.wav,clip.mp4}; rmdir "$work"' EXIT
compiler=(clang++ -std=c++17 -fobjc-arc -O3 -mmacosx-version-min=13.0
          -framework Foundation -framework AVFoundation -framework CoreGraphics -framework ImageIO)
"${compiler[@]}" tests/demo.mm -framework AppKit -framework QuartzCore -framework Metal -o "$work/demo"
"${compiler[@]}" -Wno-deprecated-declarations ../Arches/encode.mm -framework CoreMedia -framework CoreVideo -o "$work/encoder"
"$work/demo" --audio "$work/mix.wav"
"$work/demo" --video | "$work/encoder" 1920 1080 60 "$work/mix.wav" "$work/clip.mp4" -
"$work/encoder" --check "$work/clip.mp4"
(( $(stat -f %z "$work/clip.mp4") < 120000000 ))
cp -Xn "$work/clip.mp4" "$out"
cmp "$work/clip.mp4" "$out"
print -r -- "$out"
