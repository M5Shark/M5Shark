#pragma once
// Installed into TFT_eSPI by patch_tft_espi_c5.py. While tft_green_only is set,
// every pixel sent to the screen becomes a shade of green: menus, icons and
// pictures alike, whatever colour the code asked for. Brightness order is kept,
// so on/off and warning colours still look different from each other.
#include <stdint.h>
#define TFT_GREEN_FILTER 1
extern bool tft_green_only;

inline uint16_t tftGreen(uint16_t c) {
  const int r = (c >> 11) * 2, g = c >> 5 & 63, b = (c & 31) * 2;       // 0..63 each
  const int top = r > b ? r : b;
  if (g * 10 >= top * 18) return c;                                      // black or green already
  const int most = top > g ? top : g, least = r < g ? (r < b ? r : b) : (g < b ? g : b);
  const int v = (most + (5 * r + 9 * g + 2 * b) / 16) / 2, w = least * 14 / 63;
  return (uint16_t)(w << 11 | v << 5 | w);
}
inline uint16_t tftTint(uint16_t c) { return tft_green_only ? tftGreen(c) : c; }
