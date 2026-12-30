#pragma once
// Sends the real screen to the phone app: only the part that changed since the
// last answer, as small numbers into a list of colours, compressed. Free of
// Arduino so tools/screen_test and the app's own tests can run it.
//
// Answer: [number][more] [screen w][screen h] [x][y][w][h]   16 bits each, little endian
//         then raw deflate of  [colours - 1] colours (16 bits each) one byte per pixel
// w = 0: nothing changed. The phone repeats the last number it has; any other
// number means it lost something, and everything is sent again.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace sharkscreen {

constexpr size_t HEAD   = 14;
constexpr int    PIECE  = 240 * 96;          // pixels in one answer, so the device never stops for long
constexpr size_t ANSWER = 6000;
constexpr size_t PACKED = 1 + 512 + PIECE;   // before compression

template <class Mirror> struct Sender {
  uint16_t* sent = nullptr;                  // what the phone shows
  uint8_t* work = nullptr;                   // PACKED bytes
  uint8_t stale[320];                        // 1: not known what the phone shows there
  int w = 0, h = 0, from = 0;
  uint8_t num = 0;

  // zip(in, size, out, room) returns the size, or 0 when it does not fit.
  template <class Zip> size_t make(Mirror& m, int have, uint8_t* out, size_t room, Zip zip) {
    if (have != num || !num || m.w != w || m.h != h) {
      w = m.w; h = m.h; from = 0; memset(stale, 1, sizeof(stale)); memset(m.rows, 1, sizeof(m.rows));
    }
    int top = -1, rows = 0, left = w, right = -1, gap = 0;
    for (int i = 0, y = from; i < h; i++, y++) {
      if (y == h) { if (top >= 0) break; y = 0; }
      const int limit = PIECE / w;
      if (top >= 0 && (y - top >= limit || gap > 12)) break;
      if (m.rows[y] && !stale[y] && !memcmp(m.px + y * w, sent + y * w, w * 2)) m.rows[y] = 0;
      if (!m.rows[y]) { gap++; continue; }
      if (top < 0) top = y;
      gap = 0; rows = y - top + 1;
      if (stale[y]) { left = 0; right = w - 1; continue; }
      const uint16_t *a = m.px + y * w, *b = sent + y * w;
      int l = 0, r = w - 1;
      while (a[l] == b[l]) l++;
      while (a[r] == b[r]) r--;
      if (l < left) left = l;
      if (r > right) right = r;
    }
    size_t n = 0;
    while (top >= 0) {                       // half as much when it does not fit
      const size_t k = pack(m, left, top, right - left + 1, rows);
      n = zip(work, k, out + HEAD, room - HEAD);
      if (n || rows == 1) break;
      rows = (rows + 1) / 2;
    }
    if (n) {
      for (int y = top; y < top + rows; y++) {
        memcpy(sent + y * w + left, m.px + y * w + left, (right - left + 1) * 2);
        m.rows[y] = stale[y] = 0;
      }
      from = (top + rows) % h;
      if (!++num) num = 1;
    }
    bool more = false;
    for (int y = 0; y < h && !more; y++) more = m.rows[y];
    const int v[6] = {w, h, n ? left : 0, n ? top : 0, n ? right - left + 1 : 0, n ? rows : 0};
    out[0] = num; out[1] = more;
    for (int i = 0; i < 6; i++) { out[2 + i * 2] = v[i]; out[3 + i * 2] = v[i] >> 8; }
    return HEAD + n;
  }

 private:
  // Up to 256 colours. A photo has more: then the finest shades are left out.
  size_t pack(const Mirror& m, int x, int y, int pw, int ph) {
    static const uint16_t keep[] = {0xFFFF, 0xF7DE, 0xE79C, 0xC618};
    for (int pass = 0;; pass++) {
      uint16_t list[256]; int16_t slot[512]; int count = 0;
      memset(slot, -1, sizeof(slot));
      uint8_t* to = work + 1 + 512;
      uint32_t last = 0x10000; uint8_t at = 0; bool full = false;
      for (int j = 0; j < ph && !full; j++) {
        const uint16_t* f = m.px + (y + j) * w + x;
        for (int i = 0; i < pw; i++) {
          const uint16_t c = f[i] & keep[pass];
          if (c != last) {
            uint32_t s = (c * 40503u >> 7) & 511;
            while (slot[s] >= 0 && list[slot[s]] != c) s = (s + 1) & 511;
            if (slot[s] < 0) {
              if (count == 256) { full = true; break; }
              list[count] = c; slot[s] = count++;
            }
            at = slot[s]; last = c;
          }
          *to++ = at;
        }
      }
      if (full && pass < 3) continue;        // the last pass has 128 colours at most
      work[0] = count - 1;
      for (int i = 0; i < count; i++) { work[1 + i * 2] = list[i]; work[2 + i * 2] = list[i] >> 8; }
      memmove(work + 1 + count * 2, work + 1 + 512, pw * ph);
      return 1 + count * 2 + pw * ph;
    }
  }
};

// A finger from the phone. It lifts by itself, so a lost message never leaves it down.
struct Finger {
  int x = 0, y = 0;
  bool down = false, seen = false;
  uint32_t until = 0, hold = 0;
  void press(int nx, int ny, uint32_t ms, uint32_t now) {
    x = nx; y = ny;
    if (!ms) { if (down && !seen) hold = 60; else down = false; return; }      // lifted: still one short tap if nobody looked yet
    hold = ms > 1500 ? 1500 : ms;
    if (!down) { down = true; seen = false; until = now + 2000; }              // given up when nobody looks
    else if (seen) until = now + hold;
  }
  bool touching(uint32_t now) {
    if (!down) return false;
    if ((int32_t)(now - until) >= 0) { down = false; return false; }
    if (!seen) { seen = true; until = now + hold; }
    return true;
  }
};

}
