// Draws the same frames whole and in bands with the real TFT_eSPI library and
// compares every pixel. Run with the address sanitizer to catch buffer overruns.
#include <memory>
#include <vector>
#include <TFT_eSPI.h>
static int SW, SH; static std::vector<uint16_t> shown; static size_t buffer_bytes;
struct Capture : TFT_eSprite {            // the real sprite, but its picture lands in `shown`
  using TFT_eSprite::TFT_eSprite;
  void* createSprite(int16_t w, int16_t h) { buffer_bytes = (size_t)w * h * 2; bh = h; bw = w; return TFT_eSprite::createSprite(w, h); }
  void pushSprite(int32_t x, int32_t y) { put(x, y, bw, bh); }
  bool pushSprite(int32_t x, int32_t y, int32_t, int32_t, int32_t w, int32_t h) { put(x, y, w, h); return true; }
  void put(int x, int y, int w, int h) {
    const uint16_t* p = (const uint16_t*)getPointer();
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
      if (y + j >= SH || x + i >= SW) { printf("FAILED: drew outside the picture\n"); exit(1); }
      shown[(y + j) * SW + x + i] = p[j * bw + i];
    }
  }
  int bw = 0, bh = 0;
};
#define TFT_eSprite Capture
#include "../../m5shark/SharkBands.h"
#include "../../m5shark/SharkPoliceView.h"
#include "../../m5shark/SharkSenseView.h"
#include "../wifi_sense_test/sim.h"

static int frames = 0, bad = 0, blank = 0;
static TFT_eSPI tft;
template <class D> void compare(const char* name, D draw) {
  std::vector<uint16_t> whole;
  for (uint8_t n : {1, 2, 3, 4, 6, 8}) {
    SharkBands b(&tft);
    if (!b.begin(SW, SH, n, 0) || b.bands != n) { printf("FAILED: %d bands did not start\n", n); exit(1); }
    shown.assign(SW * SH, 0xDEAD);
    b.frame(0, 0, [&]() { draw(b.spr); });
    if (n == 1) { whole = shown; blank += std::all_of(whole.begin(), whole.end(), [](uint16_t c) { return !c; }); continue; }
    int diff = 0, row = -1; for (int i = 0; i < SW * SH; i++) if (whole[i] != shown[i]) { if (!diff++) row = i / SW; }
    frames++; if (diff) { bad++; printf("DIFFERENT: %s, %d bands, %d pixels, first at row %d\n", name, n, diff, row); }
  }
}

int main() {
  {
    using namespace police; SW = VW; SH = VH;
    const Palette pal = {0x07E0, 0x0300, 0x77EE, 0x07E0, 0x06E0, 0x0240, 0x0120, 0x6FE6, 0x8FE0};
    Status s = {true, false, true, true, true, 11, 0, F_READY, 12, {nullptr, 0, false}, false, nullptr};
    const Cam cam = {0, 0, 50, false}; Tracker t; uint8_t m[6] = {};
    auto go = [&](const char* n, uint32_t now) { compare(n, [&](Capture& g) { View<Capture>{g, pal}.draw(t, s, now); }); };
    go("police quiet", 0);
    s.near = {&cam, 280, true}; s.kmh = 63; go("police camera", 250);
    for (int i = 0; i < 5; i++) { m[5] = i; t.add(&SIGS[i == 1 ? 7 : i == 2 ? 11 : 0], m, false, -52 - i * 6, 0); }
    t.expire(0); go("police devices", 0); go("police devices", 250);
    s.note = "spot saved"; s.gps = false; go("police note", 0);
  }
  {
    using namespace sense; SW = VW; SH = VH;
    const Palette pal = {0x07E0, 0x05E0, 0x0300, 0xAFF5, 0x07E0, 0x06E0, 0x0240, 0x0120, 0xFFE0, 0xF800};
    auto e = std::make_unique<Engine>(); e->reset(); Sim sim(*e, 7); const Link l = {36, -48, 20};
    auto go = [&](const char* n, auto d) { compare(n, [&](Capture& g) { Views<Capture> v{g, pal, *e}; d(v); }); };
    auto all = [&]() {
      for (int style : {(int)B_MESH, B_MESH + 1, B_MESH + 2}) go("body", [&](auto& v) { v.body(l, .7f, 1.1f, 1, 0, (BodyStyle)style, sim.t); });
      for (bool flat : {false, true}) {
        go("breathing", [&](auto& v) { v.breathing(l, .7f, .6f, flat, sim.t); });
        go("waves", [&](auto& v) { v.waves(l, .6f, flat, sim.t); });
        go("heat", [&](auto& v) { v.heat(l, .6f, flat, sim.t); });
        go("bars", [&](auto& v) { v.bars(l, .6f, flat, sim.t); });
      }
    };
    all(); sim.run(EMPTY, 16); sim.run(WALKING, 8); all(); sim.run(SITTING, 45); all();
  }
  // Low memory must pick more bands, and refuse when even the smallest does not fit.
  auto pick = [&](size_t free, uint8_t least, size_t reserve) { fake_free = free; SharkBands b(&tft); const bool ok = b.begin(240, 234, least, reserve); if (ok && buffer_bytes + reserve > free) { printf("FAILED: took the reserve\n"); bad++; } return ok ? (int)b.bands : 0; };
  const int a = pick(200000, 1, 30000), b = pick(117000, 1, 30000), c = pick(60000, 3, 14000), d = pick(20000, 3, 14000);
  if (a != 1 || b != 2 || c != 3 || d != 0) { printf("FAILED: band choice %d %d %d %d\n", a, b, c, d); bad++; }
  printf("%d banded frames compared, %d different, %d empty\n", frames, bad, blank);
  if (bad || blank) return 1;
  puts("ALL PASSED");
}
