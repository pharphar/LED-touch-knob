#!/usr/bin/env bash
# Genererer cifferfontene i src/ui/fonts fra Barlow Condensed Bold (SIL OFL 1.1).
# Kun cifre, kolon, minus, plus og U+2212 (typografisk minus). Kræver node/npx.
set -euo pipefail
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
base=https://raw.githubusercontent.com/google/fonts/main/ofl/barlowcondensed
curl -fsSL -o "$work/BarlowCondensed-Bold.ttf" "$base/BarlowCondensed-Bold.ttf"
curl -fsSL -o src/ui/fonts/OFL.txt "$base/OFL.txt"
for size in 110 90 72 48; do
  npx --yes lv_font_conv@1.5.3 --font "$work/BarlowCondensed-Bold.ttf" \
    --range 0x2B,0x2D,0x30-0x3A,0x2212 --size "$size" --bpp 4 --format lvgl \
    --no-compress --lv-include lvgl.h --lv-font-name "num_$size" -o "src/ui/fonts/num_$size.c"
done
echo "OK: src/ui/fonts/num_{110,90,72,48}.c"
