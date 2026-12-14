#!/bin/zsh
# Run from the project on an Apple Silicon Mac. The shipping app is unchanged.
set -euo pipefail
cd "${0:A:h:h}"
dir="$(mktemp -d /private/tmp/sundive-show.XXXXXXXX)"
print -r -- "Recording directory: $dir"
zsh Show/build.zsh "$dir"
sim="$dir/赤岩逐日录制.app/Contents/MacOS/Sundive"
clang++ -std=c++17 -O3 -fobjc-arc -Wno-deprecated-declarations \
  -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo \
  -framework CoreGraphics -framework ImageIO ../Arches/encode.mm -o "$dir/encode"
"$sim" --show-mix "$dir/mix.wav"
"$sim" --show-video "$dir" | "$dir/encode" 1920 1080 60 "$dir/mix.wav" "$dir/film.mp4" -
"$dir/encode" --check "$dir/film.mp4"
print -r -- "$dir/film.mp4"
