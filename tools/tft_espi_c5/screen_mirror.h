#pragma once
// Installed into TFT_eSPI by patch_tft_espi_c5.py. Keeps a copy of everything
// that is sent to the panel, so the phone app can show the real screen. The
// panel itself can't be read back quickly. Free of Arduino, for the tests.
#include <stdint.h>
#include <string.h>
#define TFT_SCREEN_MIRROR 1

struct ScreenMirror {
  static constexpr int PIXELS = 240 * 320, LONGEST = 320;
  uint16_t* px = nullptr;                    // PIXELS colours, null: nothing is kept
  int w = 240, h = 320;
  uint8_t rows[LONGEST];                     // 1: something was drawn in this row
  int x0 = 0, x1 = 0, y0 = 0, y1 = 0, x = 0, y = 0;

  void begin(uint16_t* memory) { px = memory; memset(rows, 1, sizeof(rows)); }
  // The screen was turned: tools draw everything again after that.
  void turn(int nw, int nh) {
    if (nw == w && nh == h) return;
    if (nw * nh > PIXELS || nw > LONGEST || nh > LONGEST) return;
    w = nw; h = nh; x0 = x1 = y0 = y1 = x = y = 0;
    if (px) memset(px, 0, PIXELS * 2);
    memset(rows, 1, sizeof(rows));
  }
  void window(int ax, int ay, int bx, int by) { x = x0 = ax; y = y0 = ay; x1 = bx; y1 = by; }
  void put(uint16_t c) { run(1, [&](uint16_t* to, uint32_t) { *to = c; }); }
  void fill(uint16_t c, uint32_t n) { run(n, [&](uint16_t* to, uint32_t k) { while (k--) *to++ = c; }); }
  void copy(const void* from, uint32_t n, bool plain) {
    const uint16_t* f = (const uint16_t*)from;
    run(n, [&](uint16_t* to, uint32_t k) {
      if (plain) while (k--) *to++ = *f++;
      else while (k--) { const uint16_t c = *f++; *to++ = (uint16_t)(c << 8 | c >> 8); }
    });
  }

 private:
  // Walks through the window like the panel does, one stretch of a row at a time.
  template <class Draw> void run(uint32_t n, Draw draw) {
    if (!px || x0 < 0 || y0 < 0 || x1 >= w || y1 >= h || x1 < x0 || y1 < y0) return;
    while (n) {
      const uint32_t room = x1 - x + 1, k = n < room ? n : room;
      draw(px + y * w + x, k);
      rows[y] = 1; n -= k; x += k;
      if (x > x1) { x = x0; if (++y > y1) y = y0; }
    }
  }
};
extern ScreenMirror tftMirror;
