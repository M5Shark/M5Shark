// Draws the start-up animation with the firmware's own code, as raw RGB565 video.
// Also checks that only printable ASCII and only green is ever shown.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#include "../../m5shark/SharkGlitchSkull.h"
int main(int argc, char** argv) {
  uint16_t INK[gskull::INKS]; gskull::greens(INK);
  int bad = 0;
  for (uint16_t k : INK) { const int r = (k >> 11) * 2, gr = k >> 5 & 63, b = (k & 31) * 2; if (k && (gr * 10 < r * 18 || gr * 10 < b * 18)) { printf("not green: %04X\n", k); bad++; } }
  const int scene = atoi(argv[2]);
  const gskull::Text tx = {"M5SHARK", "Watch Dogs", "ctOS", "R158", "M5SHARK V8", "ACCESS GRANTED"};
  static gskull::Grid g, old; static uint16_t row[240 * 8];
  FILE* o = fopen(argv[1], "wb"); int n = 0, sent = 0;
  for (uint32_t t = 0; t < gskull::DURATION + 1000; t += 40, n++) {
    gskull::render(g, t < gskull::DURATION ? t : gskull::DURATION, tx, scene);
    for (int r = 0; r < gskull::ROWS; r++) {
      for (int c = 0; c < gskull::COLS; c++) if (g.c[r][c] < 32 || g.c[r][c] > 126 || g.ink[r][c] >= gskull::INKS || (g.c[r][c] != ' ' && !g.ink[r][c])) bad++;
      sent += memcmp(g.c[r], old.c[r], sizeof g.c[r]) || memcmp(g.ink[r], old.ink[r], sizeof g.ink[r]);
      gskull::drawRow(g, r, INK, row); fwrite(row, 2, 240 * 8, o);
    }
    old = g;
    if (argc > 3 && t == 3400) { for (auto& r : g.c) printf("%.40s\n", r); }
  }
  printf("scene %d: %d frames, %.1f of 40 rows redrawn per frame, %d bad characters or colours\n", scene, n, sent / (double)n, bad); fclose(o); return bad != 0;
}
