#pragma once
// How each theme draws an icon. The art is one bit (SharkIcons.h); a theme adds
// its own second and third tone, so the same icon looks like its theme:
//   0 Watch Dogs  a glitched slice and a faint double
//   1 Matrix      green code dripping off every shape
//   2 Cyber 2077  yellow with a cyan and a red edge
//   3 Spider      red with a blue shadow
// Plain C++: the same file draws the test pictures and the phone app's icons.
#include <stdint.h>

namespace sharkicon {
constexpr int SIZE = 22;
enum Tone : uint8_t { NONE = 0, MAIN, SOFT, EDGE_A, EDGE_B };

inline bool ink(const uint8_t* bits, int x, int y) {
  return x >= 0 && y >= 0 && x < SIZE && y < SIZE && !(bits[y * 3 + x / 8] >> (x & 7) & 1);
}
// Watch Dogs: these rows are torn sideways.
inline int torn(int y) { return y == 6 || y == 7 ? 1 : y == 19 ? -1 : 0; }

inline Tone tone(const uint8_t* bits, int theme, int x, int y) {
  switch (theme) {
    case 0: {
      const int t = torn(y);
      if (ink(bits, x - t, y)) return t ? SOFT : MAIN;
      if ((y % 7 == 2 || t) && ink(bits, x - 2, y)) return EDGE_A;
      return NONE;
    }
    case 1: {
      if (ink(bits, x, y)) return y > 14 && (x * 5 + y * 3) % 4 == 0 ? SOFT : MAIN;
      for (int k = y + 1; k < SIZE; k++) if (ink(bits, x, k)) return NONE;   // hollow shapes stay clean
      const int run = (x * 7 + 3) % 5;                       // length of the drip in this column
      for (int k = 1; k <= run; k++) if (ink(bits, x, y - k)) return (y + x) % 2 ? EDGE_A : NONE;
      return NONE;
    }
    case 2:
      if (ink(bits, x, y)) return MAIN;
      if (ink(bits, x + 1, y)) return EDGE_A;
      if (ink(bits, x - 1, y)) return EDGE_B;
      return NONE;
    default:
      if (ink(bits, x, y)) return ink(bits, x, y - 1) || ink(bits, x - 1, y) ? MAIN : SOFT;
      if (ink(bits, x - 1, y - 1)) return EDGE_A;
      return NONE;
  }
}
}  // namespace sharkicon
