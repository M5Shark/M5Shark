#pragma once
// Synthetic room: a few fixed reflections plus one from a person, turned into
// the same byte format the ESP32-C5 delivers.
#include <complex>
#include <random>
#include <vector>
#include "../../m5shark/SharkSenseCore.h"

struct Room {
  std::mt19937 rng;
  std::normal_distribution<float> gauss{0, 1};
  std::vector<std::pair<float, std::complex<float>>> paths;   // delay ns, gain
  float noise = 0.03f;     // per value, relative to the main path
  float agc = 0.15f;       // random receiver gain change per frame
  explicit Room(unsigned seed) : rng(seed) {
    std::uniform_real_distribution<float> u(0, 1);
    paths.push_back({5, {1, 0}});
    for (int i = 0; i < 6; i++)
      paths.push_back({20 + 180 * u(rng), std::polar(0.15f + 0.35f * u(rng), 6.283f * u(rng))});
    body_delay = 20 + 60 * u(rng);
  }
  float body_delay;
  // body_gain: strength of the person's reflection; path_m: its length change.
  void frame(float body_gain, float path_m, std::vector<int8_t>& out) {
    out.assign(53 * 4 + 2, 0);
    const float g = 500 * (1 + agc * gauss(rng));
    for (int k = 0; k < 53; k++) {
      const float df = (k - 26) * 312.5e3f;
      std::complex<float> h(0, 0);
      for (auto& p : paths) h += p.second * std::polar(1.0f, -6.283f * df * p.first * 1e-9f);
      h += body_gain * std::polar(1.0f, -6.283f * (df * body_delay * 1e-9f + path_m / 0.058f));
      if (k == 26) h = 0;
      h += std::complex<float>(gauss(rng), gauss(rng)) * noise;
      const int v[2] = {(int)(h.imag() * g), (int)(h.real() * g)};
      for (int j = 0; j < 2; j++) {
        int c = v[j] > 2047 ? 2047 : v[j] < -2048 ? -2048 : v[j];
        out[k * 4 + j * 2] = (int8_t)(c & 0xFF);
        // Bits 12-15 are not part of the value: fill them with junk.
        out[k * 4 + j * 2 + 1] = (int8_t)(((c >> 8) & 0x0F) | ((rng() & 0x0F) << 4));
      }
    }
  }
};

enum Scene { EMPTY, SITTING, FIDGET, WALKING };

struct Sim {
  Room room; sense::Engine& e; uint32_t t = 1000; float walk = 0, est = 0;
  float bpm = 15, drop = 0.05f; float chest_m = 0.010f; uint32_t next_est = 0;
  Sim(sense::Engine& en, unsigned seed) : room(seed), e(en) {}
  template <class F> void run(Scene s, float seconds, F each) {
    std::uniform_real_distribution<float> u(0, 1);
    const uint32_t end = t + (uint32_t)(seconds * 1000);
    std::vector<int8_t> b; uint16_t q[sense::SUBS];
    while (t < end) {
      const uint32_t dt = 40 + (uint32_t)(20 * u(room.rng));
      t += dt;
      float gain = 0, pos = 0;
      const float sec = t / 1000.0f;
      if (s == SITTING) { gain = 0.35f; pos = chest_m * 0.5f * sinf(6.283f * bpm / 60 * sec); }
      if (s == FIDGET)  { gain = 0.35f; walk += 0.10f * dt / 1000 * (sinf(sec * 2.1f)); pos = walk; }
      if (s == WALKING) { gain = 0.45f; walk += 1.6f * dt / 1000 * (0.7f + 0.3f * sinf(sec * 6)); pos = walk; }
      if (u(room.rng) >= drop) {
        room.frame(gain, pos, b);
        if (sense::decodeLltf12(b.data(), b.size(), false, q)) e.push(q, t);
      }
      e.tick(t);
      if (t >= next_est) { next_est = t + 1000; e.estimateBreathing(); }
      each(t);
    }
  }
  void run(Scene s, float seconds) { run(s, seconds, [](uint32_t) {}); }
};
