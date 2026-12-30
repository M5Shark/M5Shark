#!/bin/zsh
# Proves that drawing in bands gives the same picture as drawing it whole.
set -e
cd "${0:A:h}"
out="${1:-$(mktemp -d)}"; tft="../../.build-libraries/TFT_eSPI"
[[ -d "$tft" ]] || { echo "Build the firmware once first (it downloads TFT_eSPI)"; exit 1; }
# The library keeps pointers in 32 bits; a copy with 64-bit ones runs on a computer.
lib="$out/tft_espi_64"; mkdir -p "$lib"; cp -R "$tft/" "$lib/"
sed -i.bak 's/uint32_t flash_address/uintptr_t flash_address/' "$lib/TFT_eSPI.cpp" "$lib/Extensions/Sprite.cpp"
c++ -std=c++17 -g -O1 -w -fsanitize=address -I stub -I "$lib" -o "$out/test_bands" test_bands.cpp "$lib/TFT_eSPI.cpp"
"$out/test_bands"
