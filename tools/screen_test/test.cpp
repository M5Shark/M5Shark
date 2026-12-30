// The screen copy and its sender, checked on a computer: whatever is drawn, the phone must end up with the same picture.
#include "../tft_espi_c5/screen_mirror.h"
#include "../../m5shark/SharkScreenCore.h"
#include <zlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
ScreenMirror tftMirror; ScreenMirror& m = tftMirror;
static uint16_t memory[ScreenMirror::PIXELS + 8], sent[ScreenMirror::PIXELS], phone[ScreenMirror::PIXELS];
static uint8_t work[sharkscreen::PACKED];
static sharkscreen::Sender<ScreenMirror> s;
static int bad = 0, have = 0; static size_t most = 0, total = 0;
static void ok(const char* n, bool v) { printf("%s %s\n", v ? "ok  " : "FAIL", n); if (!v) bad++; }
static size_t zip(const uint8_t* in, size_t n, uint8_t* out, size_t room) {
  z_stream z{}; deflateInit2(&z, 1, Z_DEFLATED, -15, 9, Z_DEFAULT_STRATEGY);
  z.next_in = (Bytef*)in; z.avail_in = n; z.next_out = out; z.avail_out = room;
  const int r = deflate(&z, Z_FINISH); const size_t k = z.total_out; deflateEnd(&z); return r == Z_STREAM_END ? k : 0;
}
static bool step(bool lose = false) {                 // one question and answer, false: nothing changed
  std::vector<uint8_t> a(sharkscreen::ANSWER); const size_t n = s.make(m, have, a.data(), a.size(), zip);
  auto u = [&](int i) { return a[2 + i * 2] | a[3 + i * 2] << 8; };
  if (n > most) most = n; total += n;
  if (!u(4)) return a[1];
  if (lose) return true;
  std::vector<uint8_t> b(sharkscreen::PACKED); z_stream z{}; inflateInit2(&z, -15);
  z.next_in = a.data() + 14; z.avail_in = n - 14; z.next_out = b.data(); z.avail_out = b.size();
  if (inflate(&z, Z_FINISH) != Z_STREAM_END) { ok("unpacks", false); exit(1); } inflateEnd(&z);
  const int c = b[0] + 1, w = u(0);
  if (z.total_out != size_t(1 + c * 2 + u(4) * u(5)) || u(2) + u(4) > w || u(3) + u(5) > u(1)) { ok("sizes", false); exit(1); }
  for (int y = 0, i = 1 + c * 2; y < u(5); y++) for (int x = 0; x < u(4); x++, i++) phone[(u(3) + y) * w + u(2) + x] = b[1 + b[i] * 2] | b[2 + b[i] * 2] << 8;
  have = a[0]; return true;
}
static int settle() { int k = 0; while (step()) if (++k > 2000) { ok("comes to rest", false); exit(1); } return k; }
static bool same() { return !memcmp(m.px, phone, sizeof(phone)); }
static void rect(int x, int y, int w, int h, uint16_t c) { m.window(x, y, x + w - 1, y + h - 1); m.fill(c, w * h); }
int main() {
  s.sent = sent; s.work = work; memory[ScreenMirror::PIXELS] = 0x1234;
  rect(0, 0, 10, 10, 1); ok("no memory, no harm", !m.px);
  m.begin(memory); rect(0, 0, 240, 320, 0); rect(4, 40, 114, 51, 0x07E0);
  ok("first picture", settle() == 4 && same()); ok("then silence", !step());
  m.window(10, 50, 14, 52); uint16_t sw[15]; for (int i = 0; i < 15; i++) sw[i] = 0xE007; m.copy(sw, 15, false);
  ok("swapped colours", m.px[50 * 240 + 10] == 0x07E0 && !step());
  m.window(3, 3, 3, 3); m.put(0xFFFF); total = 0; ok("one dot is tiny", step() && same() && total < 30);
  step(true); m.window(5, 5, 5, 5); m.put(0x1111); step(true); ok("a lost answer is made good", settle() >= 1 && same());
  srand(5);
  for (int round = 0; round < 3000; round++) {
    const int x = rand() % m.w, y = rand() % m.h, w = 1 + rand() % (m.w - x), h = 1 + rand() % (m.h - y);
    if (rand() % 3) rect(x, y, w, h, rand() % 9 * 0x0841); else { m.window(x, y, x + w - 1, y + h - 1); for (int i = rand() % 200; i--;) m.put(rand() % 40 * 77); }
    if (rand() % 90 == 0) m.turn(m.h, m.w);
    if (rand() % 4) step(rand() % 25 == 0);
    if (round % 50 == 0) { settle(); if (!same()) { ok("random drawing", false); return 1; } }
  }
  ok("3000 random drawings, turned, answers lost", true);
  if (m.w != 240) m.turn(240, 320);
  m.window(0, 0, 239, 319); for (int i = 0; i < 76800; i++) m.put(rand()); most = 0; settle();
  int far = 0; for (int i = 0; i < 76800; i++) far += (memory[i] & 0xC618) != (phone[i] & 0xC618); ok("noise: close colours, never too big", !far && most <= sharkscreen::ANSWER);
  m.window(-5, 0, 10, 10); m.fill(7, 99); m.window(230, 310, 250, 330); m.fill(7, 99); ok("outside is ignored", memory[ScreenMirror::PIXELS] == 0x1234 && !step());
  // A moving top line must not keep the bottom waiting.
  int k = 0; for (rect(0, 300, 9, 9, 0x2222); k < 5; k++) { rect(0, 0, 240, 2, 100 + k); step(); if (phone[300 * 240] == 0x2222) break; } ok("everything gets its turn", k < 3);
  sharkscreen::Finger f; f.press(9, 8, 80, 1000);
  ok("tap: down until 80 ms after it was seen", f.touching(1400) && f.touching(1470) && !f.touching(1481) && !f.touching(1482));
  f.press(1, 1, 80, 2000); ok("nobody looked: forgotten", !f.touching(4100));
  f.press(1, 1, 500, 5000); f.touching(5010); f.press(2, 2, 500, 5300); ok("held and moved", f.touching(5700) && f.x == 2); f.press(2, 2, 0, 5710); ok("lifted", !f.touching(5711));
  f.press(1, 1, 500, 6000); f.press(1, 1, 0, 6001); ok("quick lift still counts once", f.touching(6100) && !f.touching(6170));
  printf("%s\n", bad ? "FAILED" : "ALL PASSED"); return bad != 0;
}
