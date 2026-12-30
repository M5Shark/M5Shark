// Draws the Police Detector screen in several situations into one picture.
#include "../wifi_sense_test/canvas.h"
#include "../tft_espi_c5/green_filter.h"
#include "../../m5shark/SharkPoliceView.h"
using namespace police;

int main(int, char** argv) {
  const Palette pal[2] = {{0x07E8, 0x03A2, 0x77EE, 0x4EC9, 0x0504, 0x02A1, 0x0121, 0x6FE6, 0x8FE0},
                          {0x07E0, 0x0300, 0x77EE, 0x07E0, 0x06E0, 0x0240, 0x0120, 0x6FE6, 0x8FE0}};
  const int G = 8; Canvas sheet(4 * (VW + G) + G, 2 * (VH + G) + G); sheet.fillRect(0, 0, sheet.W, sheet.H, 0x4208);
  int n = 0, over = 0;
  Status s = {true, false, true, true, true, 11, 0, F_READY, 12, {nullptr, 0, false}, false, nullptr};
  const Cam c50 = {0, 0, 50, false}, own = {0, 0, 0, true};
  auto shot = [&](int p, const Tracker& t, const Status& st, uint32_t now) {
    Canvas g(VW, VH); View<Canvas>{g, pal[p]}.draw(t, st, now); over += g.overflow;
    const int ox = G + n % 4 * (VW + G), oy = G + n / 4 * (VH + G); n++;
    for (int y = 0; y < VH; y++) for (int x = 0; x < VW; x++) sheet.drawPixel(ox + x, oy + y, g.px[y * VW + x]);
  };
  Tracker t; uint8_t m[6] = {};
  Status a = s; a.gps = false; a.fix = false; a.file = F_NONE; a.cams = 0; shot(0, t, a, 0);
  s.near = {&c50, 2340, true}; s.kmh = 48; shot(0, t, s, 0);
  t.add(&SIGS[14], m, true, -71, 0); shot(0, t, s, 250);
  for (int i = 0; i < 5; i++) { m[5] = i; t.add(&SIGS[i == 1 ? 7 : i == 2 ? 11 : 0], m, false, -52 - i * 6, 0); }
  t.expire(0); s.near = {&c50, 280, true}; s.kmh = 63; shot(0, t, s, 250); shot(0, t, s, 0);
  shot(1, t, s, 250);
  s.near = {&own, 160, true}; s.kmh = 40; s.note = "spot saved"; t.clear(); shot(1, t, s, 0);
  s.near = {nullptr, 0, false}; s.file = F_NONE; s.cams = 0; s.wifi = true; s.ble = false; s.kmh = 130; s.note = nullptr; s.test = true; shot(0, t, s, 0);
  FILE* f = fopen(argv[1], "wb"); fprintf(f, "P6 %d %d 255\n", sheet.W, sheet.H);
  for (uint16_t c : sheet.px) { if (c != 0x4208) c = tftGreen(c); fputc((c >> 11) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
  fclose(f); return over;
}
