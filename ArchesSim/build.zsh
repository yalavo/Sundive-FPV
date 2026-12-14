#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
export COPYFILE_DISABLE=1
out="${1:-$PWD/../赤岩逐日 FPV.app}"
if [[ -e "$out" || -L "$out" ]]; then
 print -ru2 -- "Destination exists. Choose an unused .app path: $out"
 exit 2
fi
stage=$(mktemp -d /private/tmp/sundive-build.XXXXXXXX)
trap 'rm -rf -- "$stage"' EXIT
bundle="$stage/赤岩逐日 FPV.app"
mkdir -p "$bundle/Contents/"{MacOS,Resources}
plutil -lint Info.plist
cp -X Info.plist "$bundle/Contents/"
cp -X Assets/{Arches.icns,Sunrise.jpg,Sandstone.lzfse,film.metal,sky.metal} "$bundle/Contents/Resources/"
clang++ -std=c++17 -fobjc-arc -fblocks -O3 -arch arm64 -mmacosx-version-min=13.0  -framework Foundation -framework AppKit -framework QuartzCore -framework Metal -framework MetalKit  -framework ImageIO -framework CoreGraphics -framework AVFoundation -framework GameController -framework IOKit -framework CoreFoundation  main.mm -o "$bundle/Contents/MacOS/Sundive"
codesign --force --sign - "$bundle"
codesign --verify --deep --strict "$bundle"
ditto --norsrc --noextattr "$bundle" "$out"
codesign --verify --deep --strict "$out"
print -r -- "$out"
