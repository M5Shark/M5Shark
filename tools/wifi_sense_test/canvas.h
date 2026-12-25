#pragma once
// Just enough of TFT_eSPI's sprite to draw the real views into a picture,
// using the library's own fonts 1 and 2.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#include "Fonts/glcdfont.c"
#include "Fonts/Font16.c"

struct Canvas {
  int W, H; std::vector<uint16_t> px; int datum = 0, size = 1; uint16_t fg = 0xFFFF, bg = 0;
  Canvas(int w, int h) : W(w), H(h), px(w * h) {}
  void drawPixel(int x, int y, uint16_t c) { if (x >= 0 && y >= 0 && x < W && y < H) px[y * W + x] = c; }
  void fillRect(int x, int y, int w, int h, uint16_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) drawPixel(x + i, y + j, c); }
  void drawFastHLine(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
  void drawFastVLine(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
  void drawRect(int x, int y, int w, int h, uint16_t c) { drawFastHLine(x, y, w, c); drawFastHLine(x, y + h - 1, w, c); drawFastVLine(x, y, h, c); drawFastVLine(x + w - 1, y, h, c); }
  void drawRoundRect(int x, int y, int w, int h, int r, uint16_t c) { drawFastHLine(x + r, y, w - 2 * r, c); drawFastHLine(x + r, y + h - 1, w - 2 * r, c); drawFastVLine(x, y + r, h - 2 * r, c); drawFastVLine(x + w - 1, y + r, h - 2 * r, c); }
  void fillRoundRect(int x, int y, int w, int h, int, uint16_t c) { fillRect(x + 1, y, w - 2, h, c); drawFastVLine(x, y + 1, h - 2, c); drawFastVLine(x + w - 1, y + 1, h - 2, c); }
  void drawLine(int x0, int y0, int x1, int y1, uint16_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) { drawPixel(x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
  }
  void fillCircle(int x, int y, int r, uint16_t c) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r / 2) drawPixel(x + i, y + j, c); }
  void drawCircle(int x, int y, int r, uint16_t c) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) { int d = i * i + j * j; if (d <= r * r + r / 2 && d > (r - 1) * (r - 1) + r / 2) drawPixel(x + i, y + j, c); } }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    const int lo = std::min({y0, y1, y2}), hi = std::max({y0, y1, y2});
    for (int y = lo; y <= hi; y++) {
      int a = 1 << 20, b = -(1 << 20);
      auto edge = [&](int xa, int ya, int xb, int yb) {
        if (ya == yb) { if (y == ya) { a = std::min({a, xa, xb}); b = std::max({b, xa, xb}); } return; }
        if (y < std::min(ya, yb) || y > std::max(ya, yb)) return;
        const int x = xa + (xb - xa) * (y - ya) / (yb - ya); a = std::min(a, x); b = std::max(b, x);
      };
      edge(x0, y0, x1, y1); edge(x1, y1, x2, y2); edge(x2, y2, x0, y0);
      if (b >= a) fillRect(a, y, b - a + 1, 1, c);
    }
  }
  void setTextDatum(int d) { datum = d; }
  void setTextSize(int s) { size = s; }
  void setTextColor(uint16_t f, uint16_t b) { fg = f; bg = b; }
  int textWidth(const char* s, int f) { int w = 0; for (; *s; s++) w += f == 1 ? 6 : widtbl_f16[*s - 32]; return w * size; }
  void drawString(const char* s, int x, int y, int f) {
    const int w = textWidth(s, f), h = (f == 1 ? 8 : 16) * size;
    if (datum == 4) { x -= w / 2; y -= h / 2; } else if (datum == 2) x -= w;
    if (x < 0 || x + w > W) { fprintf(stderr, "TEXT TOO WIDE: '%s' x=%d w=%d\n", s, x, w); overflow++; }
    fillRect(x, y, w, h, bg);
    for (; *s; s++) {
      if (f == 1) { for (int i = 0; i < 5; i++) for (int j = 0; j < 8; j++) if (font[*s * 5 + i] >> j & 1) fillRect(x + i * size, y + j * size, size, size, fg); x += 6 * size; }
      else { const int cw = widtbl_f16[*s - 32], by = (cw + 6) / 8; const uint8_t* p = (const uint8_t*)chrtbl_f16[*s - 32];
        for (int j = 0; j < 16; j++) for (int i = 0; i < cw && i < by * 8; i++) if (p[j * by + i / 8] >> (7 - i % 8) & 1) fillRect(x + i * size, y + j * size, size, size, fg); x += cw * size; }
    }
  }
  int overflow = 0;
};
