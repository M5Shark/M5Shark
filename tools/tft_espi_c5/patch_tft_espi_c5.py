#!/usr/bin/env python3
"""Make TFT_eSPI 2.5.x drive the M5SHARK v8 screen on an ESP32-C5.

Stock TFT_eSPI has no ESP32-C5 support. The C5 has the same single GPSPI2
peripheral as the C3, including the SPI_UPDATE latch that must be pulsed
before every SPI_USR transfer, so the C5 must take the C3 code path
everywhere. Patching only part of it gives a white screen (settings never
latched) or a hang at "[BOOT] 02 display init".

Safe to run repeatedly: each edit is skipped when already applied, and the
script fails loudly if an expected anchor is missing.

Usage: patch_tft_espi_c5.py <path to TFT_eSPI library folder>
"""
import pathlib
import re
import shutil
import sys

C5 = "defined(CONFIG_IDF_TARGET_ESP32C5)"
HERE = pathlib.Path(__file__).resolve().parent


def edit(path, rules):
    text = path.read_text()
    new = text
    for _name, pattern, repl in rules:
        new = re.sub(pattern, repl, new, flags=re.M)
    if new != text:
        path.write_text(new)
        print(f"patched {path.name}")
    return new


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    lib = pathlib.Path(sys.argv[1])
    h, cpp = lib / "TFT_eSPI.h", lib / "TFT_eSPI.cpp"
    c3h, c3c = lib / "Processors/TFT_eSPI_ESP32_C3.h", lib / "Processors/TFT_eSPI_ESP32_C3.c"
    for f in (h, cpp, c3h, c3c):
        if not f.is_file():
            sys.exit(f"missing {f}")

    # Route the C5 to the C3 driver (header and implementation must match).
    route = ("route C5 to C3 driver",
             r"^(\s*#elif defined\(CONFIG_IDF_TARGET_ESP32C3\))$",
             r"\1 || " + C5)
    edit(h, [route])
    edit(cpp, [route])

    edit(c3h, [
        ("C5 GPIO struct include",
         r'^(#include "driver/spi_master.h")\n(?!#if defined\(CONFIG_IDF_TARGET_ESP32C5\))',
         r'\1\n#if defined(CONFIG_IDF_TARGET_ESP32C5)\n  #include "soc/gpio_struct.h"\n#endif\n'),
        ("do not fake CONFIG_IDF_TARGET_ESP32 on C5",
         r"^(#if !defined\(CONFIG_IDF_TARGET_ESP32C3\) && !defined\(CONFIG_IDF_TARGET_ESP32S2\) && !defined\(CONFIG_IDF_TARGET_ESP32\))$",
         r"\1 && !" + C5),
        ("C3 register fixes on C5",
         r"^(\s*#if CONFIG_IDF_TARGET_ESP32C3)$",
         r"\1 || " + C5),
        ("SPI_UPDATE write macros on C5",
         r"^(\s*#if !defined\(CONFIG_IDF_TARGET_ESP32C3\))$",
         r"\1 && !" + C5),
    ])
    edit(c3c, [
        ("SPI_UPDATE in C3 driver code on C5",
         r"^(\s*#if CONFIG_IDF_TARGET_ESP32C3)$",
         r"\1 || " + C5),
    ])

    # Green-only filter: colours are changed where they leave for the panel.
    # The mirror keeps a copy of the same pixels for the phone app.
    for name in ("green_filter.h", "screen_mirror.h"):
        if not (lib / name).is_file() or (lib / name).read_bytes() != (HERE / name).read_bytes():
            shutil.copyfile(HERE / name, lib / name)
            print("installed " + name)
    edit(h, [("filter header",
              r'(?<!#include "green_filter.h"\n)(?<!#include "screen_mirror.h"\n)^(class TFT_eSPI : public Print)',
              r'#include "green_filter.h"\n\1'),
             ("mirror header", r'^(#include "green_filter.h")\n(?!#include "screen_mirror.h")',
              r'\1\n#include "screen_mirror.h"\n')])
    edit(cpp, [
        ("filter switch", r'^(#include "TFT_eSPI.h")\n(?!bool tft_green_only)',
         r'\1\nbool tft_green_only = false;\n'),
        ("single pixels", r"\b(tft_Write_16N?)\((color|bg|textcolor|textbgcolor)\)", r"\1(tftTint(\2))"),
        ("mirror switch", r"^(bool tft_green_only = false;)\n(?!ScreenMirror)", r"\1\nScreenMirror tftMirror;\n"),
        ("mirror single pixels", r"(?<!put\(tftTint\(color\)\); )(?<!put\(tftTint\(bg\)\); )(?<!put\(tftTint\(textcolor\)\); )(?<!put\(tftTint\(textbgcolor\)\); )"
         r"\b(tft_Write_16N?)\(tftTint\((\w+)\)\)", r"tftMirror.put(tftTint(\2)); \1(tftTint(\2))"),
        ("mirror window", r"^(void TFT_eSPI::setWindow\(int32_t x0, int32_t y0, int32_t x1, int32_t y1\)\n\{)\n(?!  tftMirror)",
         r"\1\n  tftMirror.window(x0, y0, x1, y1);\n"),
        ("mirror one dot", r"^(void TFT_eSPI::drawPixel\(int32_t x, int32_t y, uint32_t color\)\n\{(?:.*\n){1,8}?  if \(\(x < _vpX\).*return;)\n(?!  tftMirror)",
         r"\1\n  tftMirror.window(x, y, x, y);\n"),
        ("mirror turns", r"(  addr_col = 0xFFFF;\n\n  // Reset the viewport to the whole screen\n  resetViewport\(\);)\n(?!  tftMirror)",
         r"\1\n  tftMirror.turn(_width, _height);\n"),
    ])
    edit(c3c, [
        ("solid blocks", r"^(void TFT_eSPI::pushBlock\(uint16_t color, uint32_t len\)\s*\{)\n(?!  color = tftTint)",
         r"\1\n  color = tftTint(color);\n"),
        ("pictures and sprites", r"^(void TFT_eSPI::pushPixels\(const void\* data_in, uint32_t len\)\s*\{)\n(?!  static bool raw)",
         r"""\1
  static bool raw = false;                   // true while sending recoloured pixels
  if (tft_green_only && !raw) {              // recolour a copy, 64 pixels at a time
    const uint16_t* from = (const uint16_t*)data_in;
    uint32_t words[34];                      // the sender may read a little past the end
    uint16_t* to = (uint16_t*)words;
    raw = true;
    while (len) {
      const uint32_t n = len > 64 ? 64 : len;
      for (uint32_t i = 0; i < n; i++) {
        uint16_t c = from[i];
        if (!_swapBytes) c = c << 8 | c >> 8;
        c = tftGreen(c);
        to[i] = _swapBytes ? c : (uint16_t)(c << 8 | c >> 8);
      }
      pushPixels(to, n);
      from += n; len -= n;
    }
    raw = false;
    return;
  }
"""),
        ("mirror blocks", r"^(  color = tftTint\(color\);)\n(?!  tftMirror)", r"\1\n  tftMirror.fill(color, len);\n"),
        ("mirror pictures", r"^(    raw = false;\n    return;\n  \})\n(?!  tftMirror)", r"\1\n  tftMirror.copy(data_in, len, _swapBytes);\n"),
    ])

    # Board pin map (validated by build-shark-v8.ps1 on Windows).
    setup = lib / "User_Setup.h"
    src = HERE / "User_Setup.h"
    if not setup.is_file() or setup.read_bytes() != src.read_bytes():
        shutil.copyfile(src, setup)
        print("installed User_Setup.h")

    # Verify the end state, whatever the starting point was.
    checks = [
        (h, r"#elif defined\(CONFIG_IDF_TARGET_ESP32C3\) \|\| " + re.escape(C5)),
        (cpp, r"#elif defined\(CONFIG_IDF_TARGET_ESP32C3\) \|\| " + re.escape(C5)),
        (c3h, r'#include "soc/gpio_struct.h"'),
        (h, r'#include "green_filter.h"\n#include "screen_mirror.h"\nclass TFT_eSPI'),
        (cpp, r"^bool tft_green_only = false;$"),
        (cpp, r"tft_Write_16N\(tftTint\(color\)\)"),
        (c3c, r"color = tftTint\(color\);"),
        (c3c, r"c = tftGreen\(c\);"),
        (cpp, r"^ScreenMirror tftMirror;$"),
        (cpp, r"^  tftMirror\.window\(x0, y0, x1, y1\);$"),
        (cpp, r"^  tftMirror\.window\(x, y, x, y\);$"),
        (cpp, r"^  tftMirror\.turn\(_width, _height\);$"),
        (cpp, r"tftMirror\.put\(tftTint\(color\)\); tft_Write_16N"),
        (c3c, r"^  tftMirror\.fill\(color, len\);$"),
        (c3c, r"^  tftMirror\.copy\(data_in, len, _swapBytes\);$"),
    ]
    for f, pat in checks:
        if not re.search(pat, f.read_text(), re.M):
            sys.exit(f"{f.name}: C5 patch check failed ({pat})")
    for f in (c3h, c3c):
        t = f.read_text()
        if re.search(r"^\s*#if CONFIG_IDF_TARGET_ESP32C3$", t, re.M) or \
           re.search(r"^\s*#if !defined\(CONFIG_IDF_TARGET_ESP32C3\)$", t, re.M):
            sys.exit(f"{f.name}: a C3-only branch still excludes the C5")
    print("TFT_eSPI ESP32-C5 patch OK")


if __name__ == "__main__":
    main()
