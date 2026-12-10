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
    ]
    for f, pat in checks:
        if not re.search(pat, f.read_text()):
            sys.exit(f"{f.name}: C5 patch check failed ({pat})")
    for f in (c3h, c3c):
        t = f.read_text()
        if re.search(r"^\s*#if CONFIG_IDF_TARGET_ESP32C3$", t, re.M) or \
           re.search(r"^\s*#if !defined\(CONFIG_IDF_TARGET_ESP32C3\)$", t, re.M):
            sys.exit(f"{f.name}: a C3-only branch still excludes the C5")
    print("TFT_eSPI ESP32-C5 patch OK")


if __name__ == "__main__":
    main()
