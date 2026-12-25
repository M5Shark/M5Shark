// Host test for the Wi-Fi Sensing maths. Build and run: ./run.sh
#include <cstdio>
#include <memory>
#include "sim.h"
using namespace sense;

int main() {
  int bad = 0;
  auto check = [&](bool ok, const char* what, double v, double lim) {
    printf("%s  %-52s %.1f (limit %.1f)\n", ok ? "PASS" : "FAIL", what, v, lim);
    if (!ok) bad++;
  };
  {  // decoder: sign extension, junk high nibble, gain removal
    int8_t b[214] = {0}; uint16_t q[SUBS];
    for (int k = 0; k < 53; k++) { int v = -300; b[k*4+2] = v & 0xFF; b[k*4+3] = (int8_t)(((v >> 8) & 0xF) | 0x50); }
    bool ok = decodeLltf12(b, sizeof(b), false, q);
    for (int k = 0; k < SUBS; k++) ok = ok && q[k] == 1024;
    check(ok, "decoder reads 12-bit values", q[0], 1024);
    check(!decodeLltf12(b, 20, false, q), "decoder refuses short frames", 0, 0);
  }
  {  // RuView: average shape change per frame, in percent
    double lo = 1e9; int8_t b8[104]; uint16_t q[SUBS];
    for (int i = 0; i < 104; i++) b8[i] = i & 1 ? 0 : -40;
    check(decode8(b8, 104, false, q) && q[0] == 1024 && q[51] == 1024, "8-bit decoder (other chips)", q[0], 1024);
    for (int seed = 1; seed <= 40; seed++) {
      Room r(seed); r.noise = 0.01f + 0.03f * (seed % 4) / 3;
      std::vector<int8_t> f; uint16_t p[SUBS];
      double en[2];
      for (int walking = 0; walking < 2; walking++) {
        double s = 0; int n = 0;
        for (int i = 0; i < 400; i++) {
          r.frame(walking ? 0.45f : 0, i * 0.08f * walking, f);
          decodeLltf12(f.data(), f.size(), false, q);
          if (i) { s += shapeDiff2(q, p); n++; }
          memcpy(p, q, sizeof(p));
        }
        en[walking] = sqrt(s / n) * 100 / 1024;
      }
      const double limit = std::max(en[0] * 1.8, en[0] + 0.75);   // RuView's own rule
      lo = std::min(lo, en[1] / limit);
    }
    check(lo > 1, "RuView: walking over its limit, worst room (x)", lo, 1);
  }
  const int SEEDS = 40;
  auto e = std::make_unique<Engine>();
  double cnt[4][6] = {}, tot[4] = {};
  int br_found = 0, br_total = 0, br_ghost = 0; double err = 0, worst = 0;
  for (int seed = 1; seed <= SEEDS; seed++) {
    e->reset();
    Sim s(*e, seed);
    s.room.noise = 0.01f + 0.03f * (seed % 4) / 3;       // -40 dB to -28 dB
    s.bpm = 9 + seed % 14;
    s.run(EMPTY, 14);
    const Scene order[] = {EMPTY, FIDGET, WALKING, EMPTY, SITTING};
    const float secs[] = {60, 20, 20, 40, 50};
    for (int i = 0; i < 5; i++) {
      s.run(order[i], 4);                                 // change-over, not scored
      s.run(order[i], secs[i], [&](uint32_t) { cnt[order[i]][e->state]++; tot[order[i]]++; });
      if (order[i] == EMPTY && e->bpm > 0) br_ghost++;
      if (order[i] == SITTING) {
        br_total++;
        if (e->bpm > 0) { br_found++; const double d = fabs(e->bpm - s.bpm); err += d; if (d > worst) worst = d; }
      }
    }
  }
  auto pct = [&](Scene s, State a, State b) { return 100 * (cnt[s][a] + (a == b ? 0 : cnt[s][b])) / tot[s]; };
  const char* sn[] = {"empty", "sitting", "fidget", "walking"};
  printf("\n%-9s   wait  cal  clear breath move walk (%% of time)\n", "scene");
  for (int i = 0; i < 4; i++) { printf("%-9s", sn[i]); for (int j = 0; j < 6; j++) printf(" %5.1f", 100 * cnt[i][j] / tot[i]); puts(""); }
  puts("");
  check(pct(EMPTY, ST_MOVE, ST_WALK) <= 2, "false motion in an empty room, %", pct(EMPTY, ST_MOVE, ST_WALK), 2);
  check(pct(SITTING, ST_MOVE, ST_WALK) <= 10, "false motion while sitting still, %", pct(SITTING, ST_MOVE, ST_WALK), 10);
  check(pct(FIDGET, ST_MOVE, ST_WALK) >= 85, "small movements noticed, %", pct(FIDGET, ST_MOVE, ST_WALK), 85);
  check(pct(WALKING, ST_WALK, ST_WALK) >= 85, "walking shown as walking, %", pct(WALKING, ST_WALK, ST_WALK), 85);
  check(pct(FIDGET, ST_WALK, ST_WALK) <= 40, "small movements shown as walking, %", pct(FIDGET, ST_WALK, ST_WALK), 40);
  check(br_ghost <= SEEDS * 2 / 50, "breathing reported in an empty room, runs", br_ghost, SEEDS * 2 / 50);
  check(br_found >= br_total * 0.8, "breathing found while sitting, % of runs", 100.0 * br_found / br_total, 80);
  check(br_found && err / br_found <= 1, "breathing rate mean error, per minute", br_found ? err / br_found : -1, 1);
  check(worst <= 3, "breathing rate worst error, per minute", worst, 3);
  {  // analysis
    e->reset(); Sim s(*e, 9);
    s.run(EMPTY, 25);
    check(e->spread <= 10 && e->top_tone == 0, "analysis: spread in an empty room, %", e->spread, 10);
    s.run(FIDGET, 10); const int slow = e->speed_pct;
    s.run(WALKING, 10);
    check(e->spread >= 60 && e->top_tone > 0, "analysis: spread while walking, %", e->spread, 60);
    check(e->speed_pct > slow + 20, "analysis: walking faster than small movements", e->speed_pct, slow + 20);
    const uint32_t held = (s.t - e->state_since) / 1000;
    check(held >= 17 && held <= 21, "analysis: seconds of movement", held, 20);
  }
  {  // router goes silent
    e->reset(); Sim s(*e, 5); s.run(EMPTY, 14); s.t += 4000; e->tick(s.t);
    check(e->state == ST_WAIT, "stops claiming results when frames stop", e->state, ST_WAIT);
  }
  printf("\n%s\n", bad ? "SOME CHECKS FAILED" : "ALL PASSED");
  return bad;
}
