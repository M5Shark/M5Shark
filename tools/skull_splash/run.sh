#!/bin/zsh
# Redraws the ASCII skull and makes a preview video of the start-up animation.
# The font comes from the TFT_eSPI library the firmware build uses.
set -e
cd "${0:A:h}"; out="${1:-$(mktemp -d)}"; mkdir -p "$out/stub"; touch "$out/stub/Arduino.h"
python3 bake.py ../../.build-libraries/TFT_eSPI/Fonts/glcdfont.c ../../m5shark/SharkUI.cpp ../../m5shark/SharkGlitchSkullArt.h
c++ -std=c++17 -O2 -Wall -fsanitize=address,undefined -I "$out/stub" -o "$out/preview" preview.cpp
for i in 0 1 2; do
  ( "$out/preview" "$out/splash$i.rgb" $i
    ffmpeg -v error -y -f rawvideo -pix_fmt rgb565le -s 240x320 -r 25 -i "$out/splash$i.rgb" -vf "scale=960:1280:flags=neighbor" -c:v libx264 -crf 16 -pix_fmt yuv420p "$out/splash$i.mp4" ) &
done; wait
cat "$out"/splash[012].rgb | ffmpeg -v error -y -f rawvideo -pix_fmt rgb565le -s 240x320 -r 25 -i - -vf "scale=960:1280:flags=neighbor" -c:v libx264 -crf 16 -pix_fmt yuv420p "$out/splash.mp4"
echo "Previews: $out/splash.mp4 (all three), splash0.mp4, splash1.mp4, splash2.mp4"
