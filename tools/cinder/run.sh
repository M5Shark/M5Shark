#!/bin/zsh
# Draws the start-up skull as the device does, compares it with the original and makes a video.
set -e
cd "${0:A:h}"; out="${1:-$(mktemp -d)}"; mkdir -p "$out/stub"; touch "$out/stub/Arduino.h"; export PYTHONDONTWRITEBYTECODE=1
python3 bake.py ../../m5shark/SharkCinderArt.h
c++ -std=c++17 -O2 -Wall -fsanitize=address,undefined -fno-sanitize-recover -I "$out/stub" -o "$out/preview" preview.cpp
"$out/preview" "$out/fix.rgb" "$out/full.rgb"
python3 compare.py "$out/fix.rgb" "$out/full.rgb"
ffmpeg -v error -y -f rawvideo -pix_fmt rgb565le -s 240x320 -r 20 -i "$out/fix.rgb" -vf "scale=960:1280:flags=neighbor" -c:v libx264 -crf 16 -pix_fmt yuv420p "$out/cinder.mp4"
echo "Preview: $out/cinder.mp4"
