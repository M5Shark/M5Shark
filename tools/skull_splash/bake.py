#!/usr/bin/env python3
"""Enlarges the original start-up skull (skull_frames in SharkUI.cpp) for the
Watch Dogs splash.

  bake.py glcdfont.c SharkUI.cpp SharkGlitchSkullArt.h

Only the front pose and the jaw-drop pose are used. Like the original, a pose
is stored as brightness per character cell; the device picks the characters.
"""
import re, sys
COLS, ROWS, W, H = 40, 34, 29, 24               # grid; size of the skull in it
TOP = 3

src = re.sub(r"//.*|/\*.*?\*/", "", open(sys.argv[1], encoding="latin-1").read())
body = src[src.index("{", src.index("font[]")) + 1:]
raw = [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", body)]
FONT = [raw[c * 5:c * 5 + 5] for c in range(32, 127)]

ui = open(sys.argv[2]).read()
ui = ui[ui.index("skull_frames[4]"):ui.index("float skullCharWeight")]
lines = re.findall(r'R"\((.*?)\)"', ui)
assert len(lines) == 68
WEIGHT = {" ": 0, ".": .1, ",": .15, ":": .2, "-": .25, "`": .3, "'": .3, "^": .35, "~": .4, "_": .4, "\\": .45, "*": .5}
for chars, w in (("io", .6), ("Iu", .7), ("jL", .75), ("?7ksJ", .8), ("pyb", .85), ("dZ", .9), ("S", .95), ("$%", 1)):
    WEIGHT.update({c: w for c in chars})
X0, X1 = 12, 36                                  # columns the front pose uses

def enlarge(frame):
    d = [[WEIGHT.get(c, .5) for c in row.ljust(43)] for row in frame]
    def at(x, y): return d[y][x] if 0 <= y < 17 and 0 <= x < 43 else 0
    out = [[0] * COLS for _ in range(ROWS)]
    for r in range(H):
        for c in range(W):
            x = X0 + (c + .5) * (X1 - X0) / W - .5; y = (r + .5) * 17 / H - .5
            ix, iy = int(x // 1), int(y // 1)
            soft = lambda f: min(1, max(0, (f - .5) * 2.5 + .5))    # keep edges crisp
            fx, fy = soft(x - ix), soft(y - iy)
            v = (at(ix, iy) * (1 - fx) + at(ix + 1, iy) * fx) * (1 - fy) + (at(ix, iy + 1) * (1 - fx) + at(ix + 1, iy + 1) * fx) * fy
            if at(round(x), round(y)) < .05: v = 0                      # and the eyes black
            out[TOP + r][(COLS - W) // 2 + c] = round(v * 255) if v >= .05 else 0
    return out

with open(sys.argv[3], "w") as f:
    f.write("#pragma once\n// Made by tools/skull_splash/bake.py from skull_frames in SharkUI.cpp. Do not edit.\n#include <Arduino.h>\n")
    f.write("#define GSKULL_COLS %d\n#define GSKULL_ROWS %d\n#define GSKULL_CW 6\n#define GSKULL_TOP %d\n#define GSKULL_H %d\n" % (COLS, ROWS, TOP, H))
    f.write("// The display library's 5x7 font, characters 32 to 126, one byte per column.\nconst uint8_t GSKULL_FONT[95][5] PROGMEM = {\n")
    f.write("".join("{%s},%s" % (",".join(map(str, g)), "\n" if i % 8 == 7 else "") for i, g in enumerate(FONT)) + "};\n")
    f.write("// Brightness of each cell: front pose, jaw-drop pose.\nconst uint8_t GSKULL[2][GSKULL_ROWS * GSKULL_COLS] PROGMEM = {\n")
    for k in (0, 3):
        f.write("{" + "\n".join(",".join(map(str, row)) + "," for row in enlarge(lines[k * 17:k * 17 + 17])) + "},\n")
    f.write("};\n")
