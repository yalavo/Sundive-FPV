#!/bin/zsh
set -euo pipefail
if (( $# != 2 )); then
    print -ru2 -- "Usage: zsh pack.zsh LAYER_DIRECTORY NEW_OUTPUT.lzfse"
    exit 2
fi
if [[ -e "$2" || -L "$2" ]]; then
    print -ru2 -- "Destination exists: $2"
    exit 2
fi
work=$(mktemp -d /private/tmp/sundive-pack.XXXXXXXX)
trap 'rm -f "$work/pack"; rmdir "$work"' EXIT
clang++ -O2 -std=c++17 -fobjc-arc -framework CoreGraphics -framework Foundation \
    -framework ImageIO "${0:A:h}/texturepack.mm" -o "$work/pack"
"$work/pack" "$1" "$2"
