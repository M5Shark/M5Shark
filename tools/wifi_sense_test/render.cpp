// Draws every Wi-Fi Sensing view from simulated signals into one picture.
#include <cstdio>
#include <memory>
#include "canvas.h"
#include "../tft_espi_c5/green_filter.h"
#include "../../m5shark/SharkSenseView.h"
#include "sim.h"
using namespace sense;

int main(int argc, char** argv) {
  const Palette pal[2] = {{0x07E8, 0x0626, 0x03A2, 0x77EE, 0x4EC9, 0x0504, 0x02A1, 0x0121, 0x6FE6, 0x8FE0},
                          {0x07E0, 0x05E0, 0x0300, 0xAFF5, 0x07E0, 0x06E0, 0x0240, 0x0120, 0xFFE0, 0xF800}};
  const int COLS = 5, ROWS = 3, GAP = 8;
  Canvas sheet(COLS * (VW + GAP) + GAP, ROWS * (VH + GAP) + GAP);
  sheet.fillRect(0, 0, sheet.W, sheet.H, 0x4208);
  int n = 0, over = 0;
  auto e = std::make_unique<Engine>(); e->reset();
  Sim s(*e, 7);
  const Link l = {36, -48, 20};
  auto shot = [&](int p, auto draw) {
    Canvas g(VW, VH); Views<Canvas> v{g, pal[p], *e}; draw(v);
    const int ox = GAP + (n % COLS) * (VW + GAP), oy = GAP + (n / COLS) * (VH + GAP); n++;
    for (int y = 0; y < VH; y++) for (int x = 0; x < VW; x++) sheet.drawPixel(ox + x, oy + y, g.px[y * VW + x]);
    over += g.overflow;
  };
  s.run(EMPTY, 16);
  s.run(WALKING, 8);
  shot(0, [&](auto& v) { v.body(l, .7f, 1.1f, 1, 0, B_MESH, s.t); });
  shot(0, [&](auto& v) { v.waves(l, .6f, false, s.t); });
  shot(0, [&](auto& v) { v.heat(l, .6f, false, s.t); });
  shot(0, [&](auto& v) { v.bars(l, .6f, false, s.t); });
  shot(1, [&](auto& v) { v.waves(l, 3.6f, false, s.t); });
  shot(0, [&](auto& v) { v.waves(l, 0, true, s.t); });
  shot(0, [&](auto& v) { v.heat(l, 0, true, s.t); });
  shot(0, [&](auto& v) { v.bars(l, 0, true, s.t); });
  s.run(SITTING, 45);
  shot(0, [&](auto& v) { v.breathing(l, .7f, .6f, false, s.t); });
  shot(0, [&](auto& v) { v.breathing(l, .7f, 0, true, s.t); });
  shot(0, [&](auto& v) { v.body(l, .3f, 0, 0, .06f, B_MESH, s.t); });
  shot(1, [&](auto& v) { v.bars(l, 2.2f, false, s.t); });
  shot(0, [&](auto& v) { v.waves(l, .6f, false, s.t); });
  s.run(FIDGET, 5);
  shot(0, [&](auto& v) { v.breathing(l, 0, .6f, false, s.t); });
  e->recalibrate(s.t); s.run(EMPTY, 6);
  shot(0, [&](auto& v) { v.waves(l, .6f, false, s.t); });
  FILE* f = fopen(argc > 1 ? argv[1] : "views.ppm", "wb");
  fprintf(f, "P6 %d %d 255\n", sheet.W, sheet.H);
  for (uint16_t c : sheet.px) { if (c != 0x4208) c = tftGreen(c); fputc((c >> 11) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
  fclose(f);
  return over;
}
