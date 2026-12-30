#!/usr/bin/env python3
"""Turns the drawings of caveira.py (the original, unchanged) into tables for the device.
  bake.py ../../m5shark/SharkCinderArt.h"""
import math, sys
import caveira as c

DEPTHS = [0, -.5, .2, 1, .17]
cells = c.FORMS[0]                                      # with horns; without them it is the green skull
assert [x for x in cells if x[4] != 3] == c.FORMS[1]
q16 = lambda v: round(v * 65536)
out = ["#pragma once", "// Made by tools/cinder/bake.py from caveira.py. Do not edit.", "#include <Arduino.h>",
       "// Every digit of the skull: place in 1/65536 cells, a number for its jitter,", "// ink + 16 x digit, part + 4 x depth.",
       "struct CinderCell { int32_t x, y; uint16_t seed; uint8_t ink, kind; };",
       f"#define CINDER_CELLS {len(cells)}", "const CinderCell CINDER_CELL[CINDER_CELLS] PROGMEM = {"]
row = ["{%d,%d,%d,%d,%d}" % (q16(x), q16(y), c.fixed(round(x * 15), round(y * 19)), l | d << 4, part | DEPTHS.index(depth) << 2) for x, y, l, d, part, depth in cells]
out += [",".join(row[i:i + 8]) + "," for i in range(0, len(row), 8)] + ["};"]
out.append("// Front, side and back for the turn: ink + 16 x digit, column -28 to 28.\nconst uint8_t CINDER_VIEW[3][38][57] PROGMEM = {")
for view in (c.FRONT, c.PROFILE, c.REAR):
    out.append("{")
    for line in view:
        r = [0] * 57
        for x, y, l, d in line: r[round(x) + 28] = l | d << 4
        out.append("{" + ",".join(map(str, r)) + "},")
    out.append("},")
out.append("};\n// How far the front's digits stand from their cell, in 1/16384.\nconst int16_t CINDER_SHIFT[38][57][2] PROGMEM = {")
for y0, line in enumerate(c.FRONT):
    r = [(0, 0)] * 57
    for x, y, l, d in line: r[round(x) + 28] = (round((x - round(x)) * 16384), round((y - y0) * 16384))
    out.append("{" + ",".join("{%d,%d}" % v for v in r) + "},")
out.append("};")
for view in (c.PROFILE, c.REAR): assert all(x == round(x) and y == n for n, line in enumerate(view) for x, y, _, _ in line)
out.append("const uint16_t CINDER_INK[32] PROGMEM = {" + ",".join("0x%04X" % (r >> 3 << 11 | g >> 2 << 5 | b >> 3) for r, g, b in c.ALL_INKS) + "};")
horn = ["{%d,%d,{%s}}" % (j, i, ",".join(str(int(p[k], 16) if k < len(p) else 0) for k in range(8))) for j, i, p in c.HORN]
out.append("struct CinderHorn { uint8_t y, x, ink[8]; };\nconst CinderHorn CINDER_HORN[%d] PROGMEM = {%s};" % (len(horn), ",".join(horn)))
out.append("const int32_t CINDER_SINE[1025] PROGMEM = {" + ",".join(str(round(math.sin(i * math.tau / 1024) * 65536)) for i in range(1025)) + "};")
open(sys.argv[1], "w").write("\n".join(out) + "\n")
print(len(cells), "digits")
