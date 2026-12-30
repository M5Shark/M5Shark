#!/usr/bin/env python3
"""Compares the firmware's pictures with the original's, pixel by pixel."""
import sys
from array import array
from concurrent.futures import ProcessPoolExecutor
import caveira as c
INK = [r >> 3 << 11 | g >> 2 << 5 | b >> 3 for r, g, b in c.ALL_INKS]; LEFT, UP, W, H = 17, 15, 240, 320
def original(n):
    p = c.animate(n); return array("H", [INK[v] for y in range(UP, UP + H) for v in p[y * c.W + LEFT:y * c.W + LEFT + W]]).tobytes()
def main():
    with ProcessPoolExecutor(6) as x: want = list(x.map(original, range(360), chunksize=10))
    lit = sum(sum(1 for v in array("H", w) if v) for w in want); worst = 0
    for name in sys.argv[1:]:
        got = open(name, "rb").read(); assert len(got) == 360 * W * H * 2; off = []
        for n, w in enumerate(want):
            g = got[n * W * H * 2:(n + 1) * W * H * 2]; off.append(0 if g == w else sum(a != b for a, b in zip(array("H", g), array("H", w))))
        share = 100 * sum(off) / lit; worst = max(worst, share)
        print(f"{name.split('/')[-1]}: {sum(o == 0 for o in off)} of 360 pictures identical, {sum(off)} of {lit} lit pixels differ ({share:.3f} %), most in picture {off.index(max(off))}: {max(off)}")
    return worst > 1
if __name__ == "__main__": sys.exit(main())
