// Draws the start-up skull with the firmware's own code: raw RGB565 video, once
// with whole numbers as on the device and once with full precision.
#include <cstdint>
#include <cstdio>
#define PROGMEM
#include "../../m5shark/SharkCinder.h"
template <class N> int all(const char* path) {
  static cinder::Work w; static uint16_t row[cinder::SW * cinder::ROWS]; FILE* o = fopen(path, "wb"); int most = 0;
  for (int f = 0; f < cinder::FRAMES; f++) { cinder::render<N>(w, f); if (w.count > most) most = w.count;
    for (int b = 0; b < cinder::BANDS; b++) { cinder::drawBand(w, b, row); fwrite(row, 2, cinder::SW * cinder::ROWS, o); } }
  fclose(o); return most;
}
int main(int, char** v) {
  const int a = all<cinder::Fix>(v[1]), b = all<double>(v[2]);
  printf("%d pictures, at most %d digits, %zu bytes of memory\n", cinder::FRAMES, a > b ? a : b, sizeof(cinder::Work)); return a >= cinder::MARKS;
}
