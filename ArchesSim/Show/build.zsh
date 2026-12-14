#!/bin/zsh
set -euo pipefail
cd "${0:A:h:h}"
dir="${1:?Usage: zsh Show/build.zsh OUTPUT_DIRECTORY}"
bundle="$dir/赤岩逐日录制.app"
if [[ -e "$bundle" || -L "$bundle" ]]; then
    print -ru2 -- "Destination exists. Choose another directory: $dir"
    exit 2
fi
mkdir -p "$bundle/Contents/"{MacOS,Resources}
cp -X Info.plist "$bundle/Contents/"
cp -X Assets/{Arches.icns,Sunrise.jpg,Sandstone.lzfse,film.metal,sky.metal} "$bundle/Contents/Resources/"
clang++ -std=c++17 -O3 -fobjc-arc -fblocks -DSUNDIVE_SHOW -arch arm64 -mmacosx-version-min=13.0 \
  -framework Foundation -framework AppKit -framework QuartzCore -framework Metal -framework MetalKit \
  -framework ImageIO -framework CoreGraphics -framework AVFoundation -framework GameController \
  -framework IOKit -framework CoreFoundation main.mm -o "$bundle/Contents/MacOS/Sundive"
codesign --force --sign - "$bundle"
codesign --verify --deep --strict "$bundle"
