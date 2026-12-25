#!/bin/zsh
# Tests the Wi-Fi Sensing maths on a computer, then draws every view.
# Fonts come from the TFT_eSPI library the firmware build uses.
set -e
cd "${0:A:h}"
out="${1:-$(mktemp -d)}"
c++ -std=c++17 -O2 -Wall -o "$out/test_core" test_core.cpp
"$out/test_core"
tft="../../.build-libraries/TFT_eSPI"
if [[ -d "$tft" ]]; then
  c++ -std=c++17 -O2 -Wall -Wno-unused -I "$tft" -o "$out/render" render.cpp
  "$out/render" "$out/views.ppm"
  echo "Views: $out/views.ppm"
fi
