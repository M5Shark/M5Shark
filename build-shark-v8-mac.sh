#!/bin/zsh
# macOS port of build-shark-v8.ps1 — same FQBN, shark_8mb partition layout,
# and -Oz/no-LTO flag set; Windows Application-Control workarounds dropped.
set -u
projectRoot="${0:A:h}"
arduinoCli="$projectRoot/.tools/arduino-cli/arduino-cli"
configFile="$projectRoot/.tools/arduino-cli-mac.yaml"
libraryRoot="$projectRoot/.build-libraries"
outputRoot="$projectRoot/build/shark-v8-sd"
maxOtaBytes=$((0x370000))  # OTA slot under m5shark/partitions.csv

[[ -x "$arduinoCli" ]] || { echo "arduino-cli missing from .tools/arduino-cli"; exit 1 }
[[ -f "$configFile" ]]  || { echo "isolated core config missing"; exit 1 }

# The esp32c5 coexistence headers NimBLE's nimble_port.c needs, pinned
# explicitly (mirrors the -I pins in build-shark-v8.ps1).
libsRoot="$HOME/.arduino334/packages/esp32/tools/esp32-arduino-libs"
coexBase=$(ls -d "$libsRoot"/*/esp32c5/include/esp_coex/include 2>/dev/null | head -1)
[[ -n "$coexBase" ]] || { echo "esp32c5 esp_coex headers not found under $libsRoot"; exit 1 }
extraInc="-I$coexBase -I$coexBase/private"

# Stock TFT_eSPI has no ESP32-C5 support: without this patch the build
# boots but the screen stays white (or hangs at "display init").
python3 "$projectRoot/tools/tft_espi_c5/patch_tft_espi_c5.py" "$libraryRoot/TFT_eSPI" \
  || { echo "TFT_eSPI ESP32-C5 patch failed"; exit 1; }

mkdir -p "$outputRoot"

compileArgs=(
  compile
  --config-file "$configFile"
  --clean
  --fqbn 'esp32:esp32:esp32c5:FlashSize=8M,PartitionScheme=default_8MB,PSRAM=enabled'
  --warnings none
  --build-property 'build.partitions=shark_8mb'
  --build-property 'upload.maximum_size=3604480'
  --build-property "compiler.c.extra_flags=-Oz -fno-lto -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-strict-aliasing $extraInc"
  --build-property "compiler.cpp.extra_flags=-Oz -fno-lto -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-strict-aliasing $extraInc"
  --build-property 'compiler.S.extra_flags=-Oz -fno-lto'
  --build-property 'compiler.c.elf.extra_flags=-Wl,-zmuldefs'
  --libraries "$libraryRoot"
  --output-dir "$outputRoot"
  "$projectRoot/m5shark"
)

applicationImage="$outputRoot/m5shark.ino.bin"
rm -f "$applicationImage"

"$arduinoCli" "${compileArgs[@]}" || { echo "SHARK v8 build failed"; exit 1 }

[[ -f "$applicationImage" ]] || { echo "build reported success but produced no image"; exit 1; }
applicationBytes=$(stat -f%z "$applicationImage")
if (( applicationBytes > maxOtaBytes )); then
  echo "SHARK v8 image is $applicationBytes bytes, exceeding the 8 MB dual-OTA slot ($maxOtaBytes bytes)."
  exit 1
fi

echo "SD OTA image verified: $applicationBytes / $maxOtaBytes bytes."
