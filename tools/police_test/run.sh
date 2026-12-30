#!/bin/zsh
# Tests the Police Detector on a computer, then draws its screen.
#   run.sh [output folder] [cameras.csv]
set -e
cd "${0:A:h}"
out="${1:-$(mktemp -d)}"
c++ -std=c++17 -g -O1 -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -o "$out/test_police" test_core.cpp
"$out/test_police" ${2:+"$2"}
tft="../../.build-libraries/TFT_eSPI"
if [[ -d "$tft" ]]; then
  c++ -std=c++17 -O1 -Wall -Wno-unused -I "$tft" -o "$out/render_police" render.cpp
  "$out/render_police" "$out/police.ppm"
  echo "Screens: $out/police.ppm"
fi
