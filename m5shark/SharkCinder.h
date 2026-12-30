#pragma once
// Start-up animation of the green themes: "Cinder", an 18-second skull of 0s
// and 1s. It is a port of tools/cinder/caveira.py, picture by picture: 360
// pictures, 20 a second. The original is 280x350; the screen shows its middle.
// The chip has no unit for fractions, so the digits are placed with whole
// numbers (Fix). tools/cinder/run.sh compares every picture with the original.
#include <math.h>
#include <string.h>
#include "SharkCinderArt.h"

namespace cinder {
  constexpr int W = 280, H = 350, LEFT = 17, UP = 15;                 // the original, and where the screen starts in it
  constexpr int SW = 240, SH = 320, ROWS = 8, BANDS = SH / ROWS;
  constexpr int FPS = 20, FRAMES = 360, MARKS = 1700;
  constexpr double TAU = 6.283185307179586;

  // A number in 1/65536.
  struct Fix {
    int32_t v;
    constexpr Fix() : v(0) {}
    constexpr Fix(int i) : v(i * 65536) {}
    __attribute__((always_inline)) constexpr Fix(double d) : v((int32_t)(d * 65536 + (d < 0 ? -.5 : .5))) {}
    static constexpr Fix raw(int32_t r) { Fix f; f.v = r; return f; }
    constexpr Fix operator+(Fix o) const { return raw(v + o.v); }
    constexpr Fix operator-(Fix o) const { return raw(v - o.v); }
    constexpr Fix operator-() const { return raw(-v); }
    constexpr Fix operator*(Fix o) const { return raw((int32_t)(((int64_t)v * o.v + 32768) >> 16)); }
    constexpr Fix operator*(int i) const { return raw(v * i); }
    constexpr Fix operator/(int i) const { return raw(v / i); }
    constexpr bool operator<(Fix o) const { return v < o.v; }
    constexpr bool operator>(Fix o) const { return v > o.v; }
  };
  inline Fix sine(Fix x) {
    const int64_t at = ((int64_t)x.v * 10680707) >> 16;                // 65536 x 1024 / TAU
    const int i = (int)(at >> 16) & 1023, f = (int)(at & 65535); const int32_t* s = CINDER_SINE;
    return Fix::raw(s[i] + (int32_t)(((int64_t)(s[i + 1] - s[i]) * f) >> 16));
  }
  inline int nearest(Fix x) { return (x.v + 32768) >> 16; }
  inline Fix part(Fix x) { return Fix::raw(x.v & 65535); }
  inline Fix from16(int32_t v, Fix) { return Fix::raw(v); }
  // The same with full precision, for the comparison on a computer.
  inline double sine(double x) { return sin(x); }
  inline int nearest(double x) { return (int)lrint(x); }
  inline double part(double x) { return x - floor(x); }
  inline double from16(int32_t v, double) { return v / 65536.0; }

  template <class N> inline N most(N a, N b) { return a < b ? b : a; }
  template <class N> inline N least(N a, N b) { return b < a ? b : a; }
  template <class N> inline N size(N a) { return a < N(0) ? -a : a; }
  template <class N> inline N smooth(N p) { p = most(N(0), least(N(1), p)); return p * p * (N(3) - p * 2); }
  template <class N> inline N lerp(N a, N b, N u) { return a + (b - a) * u; }

  inline int fixed(int x, int y) {
    auto mod = [](int32_t v) { v %= 7919; return v < 0 ? v + 7919 : v; };
    return mod(mod(x * 1531 + y * 193 + 1207) * mod(1709 + x * 2333 + y * 3373));
  }

  // What to draw, in order. kind: 0 and 1 digits, 2 a 3x3 block, + 4 clears the space around it first.
  struct Mark { int16_t x, y, next[2]; uint8_t ink, kind; };
  struct Work { Mark mark[MARKS]; int count; int16_t first[BANDS], last[BANDS]; };
  inline void add(Work& w, int x, int y, int ink, int kind) {
    x -= LEFT; y -= UP;
    const int a = (y - 3) >> 3; if (w.count >= MARKS || a + 1 < 0 || a >= BANDS) return;
    const int i = w.count++; Mark& m = w.mark[i]; m = {(int16_t)x, (int16_t)y, {-1, -1}, (uint8_t)ink, (uint8_t)kind};
    for (int b = a; b <= (y + 3) >> 3; b++) if (b >= 0 && b < BANDS) {
      if (w.first[b] < 0) w.first[b] = i;
      else { Mark& p = w.mark[w.last[b]]; p.next[b != (p.y - 3) >> 3] = i; }
      w.last[b] = i;
    }
  }

  inline double ignition(double t) {
    return smooth((t - 1.65) / .63) - smooth((t - 8.7) / .60) + smooth((t - 12.85) / .63) - smooth((t - 16.45) / .60);
  }
  inline double hinge(double t) {
    static const float BEAT[][3] = { {2.52f, .27f, 3.8f}, {3.14f, .20f, 2.2f}, {3.68f, .21f, 2.8f}, {6.57f, .30f, 4.3f}, {7.24f, .22f, 2.7f},
      {7.91f, .33f, 3.9f}, {13.55f, .23f, 3.1f}, {14.12f, .18f, 2.0f}, {15.37f, .41f, 4.5f}, {16.01f, .19f, 2.4f} };
    double lift = 0;
    for (auto& b : BEAT) { const double d = (t - b[0]) / b[1]; if (d * d < 24) lift += b[2] * exp(-d * d); }
    return lift;
  }

  // The turn: digits travel between the drawings of the front, the side and the back.
  struct Marks { float upper[6], lower[6]; };
  template <class N, class F> void tween(int from, int to, const Marks& A, const Marks& B, N u, int flip, int stage, F&& cell) {
    for (int y = 0; y < 38; y++) {
      const N mouth = smooth(N(y - 22) / 6);
      N xa[6], xb[6];
      for (int i = 0; i < 6; i++) { xa[i] = lerp(N((double)A.upper[i]), N((double)A.lower[i]), mouth); xb[i] = lerp(N((double)B.upper[i]), N((double)B.lower[i]), mouth); }
      for (int i = 0; i < 5; i++) {
        const int n = nearest(lerp(xa[i + 1] - xa[i], xb[i + 1] - xb[i], u));
        for (int j = 0; j < n; j++) {
          const N at = N(2 * j + 1) / (2 * n), x1 = lerp(xa[i], xa[i + 1], at), x2 = lerp(xb[i], xb[i + 1], at);
          const int k1 = nearest(flip < 0 && stage == 0 ? -x1 : x1) + 28, k2 = nearest(flip < 0 && stage == 1 ? -x2 : x2) + 28;
          const int src = (unsigned)k1 < 57 ? CINDER_VIEW[from][y][k1] : 0, dst = (unsigned)k2 < 57 ? CINDER_VIEW[to][y][k2] : 0;
          if (!src && !dst) continue;
          N mix = smooth((u - N(.16) - N(.21) * (N(fixed(i * 20 + j, y)) / 7919)) * N(1 / .48));
          if (i == 0 && stage == 0) mix = smooth((u - N(.58)) * N(1 / .4));
          if (i == 4 && stage == 0) mix = smooth(u * N(1 / .36));
          const N v = lerp(N(src & 15), N(dst & 15), mix); if (v < N(.99)) continue;
          N dx = 0, dy = 0;
          if (src && from == 0) { dx = from16(CINDER_SHIFT[y][k1][0] * 4, N()); dy = from16(CINDER_SHIFT[y][k1][1] * 4, N()); }
          const N x = lerp(x1, x2, u) + dx * (N(1) - u);
          cell(flip < 0 ? -x : x, N(y) + dy * (N(1) - u), nearest(v), (dst && (!src || u > N(.5)) ? dst : src) >> 4, y >= 31 ? 2 : 0, 0);
        }
      }
    }
  }

  template <class N> void render(Work& w, int frame) {
    static const double DEPTH[] = {0, -.5, .2, 1, .17};
    static const Marks FACE = { {-24.5f, -3.5f, 3.5f, 21.5f, 22.5f, 24.5f}, {-15.5f, -.5f, 3.5f, 11.5f, 14.5f, 15.5f} },
      SIDE = { {-27, -26.5f, -25.5f, -14.5f, 4.5f, 28.5f}, {-25.5f, -24.5f, -20.5f, -8.5f, 1.5f, 9.5f} },
      BEHIND = { {-27, -14.5f, 2.5f, 12.5f, 26.5f, 28.5f}, {-25.5f, -11.5f, .5f, 5.5f, 8.5f, 10.5f} },
      AWAY = { {-24.5f, -24, -23.5f, -17.5f, -.5f, 24.5f}, {-16.5f, -16, -15.5f, -11.5f, .5f, 16.5f} };
    w.count = 0; memset(w.first, 0xFF, sizeof w.first);
    // Once per picture.
    const double t = (frame % FRAMES) / (double)FPS, a = t * TAU / 6, color = ignition(t);
    const double angle = 360 * smooth((t - 4.02) / 2.36), degree = angle < 360 - angle ? angle : 360 - angle;
    const int side = angle <= 180 ? 1 : -1; const bool rotating = degree > 4.2;
    const double jaw = .13 + .12 * sin(3 * a + .2) + hinge(t);
    const double turn = (.65 * sin(a - .54) + .50 * sin(5 * a / 3 + .6)) * (1 - smooth(degree / 20));
    const double tilt = (-.115 * cos(2 * a - .55) + .052 * sin(a) + .019 * sin(3 * a)) * (.55 + .45 * color);
    const double lift = 3.6 * sin(2 * a + .4) - jaw * 2.42;
    const double zoom = .94 + .021 * sin(2 * a + .4) + .017 * jaw + .032 * color - .072 * smooth(degree / 80);
    const N cx = W * .5 - 2.6 * turn, cy = H * .5 + 3 + lift, c = cos(tilt), s = sin(tilt), Z = zoom, T = turn, J = jaw;
    const N wide = 4.31 * (1 - .023 * turn * turn), brow = 1 - smooth(degree / 85), chew = 1 - .006 * jaw, A = a;

    auto mark = [&](N x, N y, int ink, int kind) {
      const int u = nearest(cx + x * c - y * s), v = nearest(cy + x * s + y * c);
      if (u >= 3 && u < W - 3 && v >= 4 && v < H - 4) add(w, u, v, ink, kind); };
    auto xy = [&](N x, N y, int part, N depth, N& px, N& py) {
      const bool hung = part == 1 && depth < N(0);
      const N q = x / 24, bulge = N(1) - q * q;
      px = x * wide + T * (bulge * N(13.4) + depth * 2);
      if (part != 3) {
        px = px - N(.003) * x * size(x) * most(N(0), N(1) - y * N(.027));
        const N top = most(N(0), (N(8) - y) / 8); px = px - N(.22) * x * top * top;
      }
      if (hung) px = px * N(.966);
      py = (y - N(18.77)) * N(6.92) + (N(.72) - N(.038) * y) * bulge * 9;
      py = py - most(N(0), N(1) - y * N(.094)) * bulge * 7;
      const N near = most(N(0), N(1) - size(y - N(14)) * N(.28));
      if (near > N(0)) py = py + near * (most(N(-.86), least(N(1), (N(11.5) - size(x)) * N(.124))) * N(4.15) + most(N(0), size(x) - N(16)) * N(.94)) * brow;
      py = py + x * T * N(.074) * sine(y * N(.22) + N(TAU / 4)) + N(.77) * sine(N(.51) * x + N(.21) * y);
      if (hung) py = py + J * least(N(1), most(N(0), (y - N(24)) / 10)) * N(5.8);
      if (part == 2) { py = py + J * N(6.69) - N(.016) * x * x; px = px * chew; }
      px = px * Z; py = py * Z; };

    const N edge0 = color * 50 - 6, shake = sin(frame * .73), hornsFrom = 10.9 - 12.5 * color;
    const bool scan = color < 1;
    auto cell = [&](N x, N y, int l, int d, int part, int depth, int seed) {
      if (part == 3 && y < hornsFrom) return;
      N u, v; xy(x, y, part, N(DEPTH[depth]), u, v);
      if (!(y < N(0)) && !(y > N(12))) l += nearest(N(.7) * sine(A * 2 - x * N(.07)) * least(N(1), N(l) / 8));
      bool red = true;
      if (scan) {                                              // a ragged line changes the colour
        const N edge = edge0 - y + N(2.1) * sine(x * N(.41) + A) + N(seed % 25) / 8 - N(1.5);
        red = edge > N(0);
        if (size(edge) < N(2.3)) { l += 5; u = u + shake * (seed % 15 - 7); v = v - N(seed % 8); }
      }
      mark(u, v, (l < 1 ? 1 : l > 15 ? 15 : l) + (red ? 0 : 16), d | (part == 3 || depth == 3 ? 4 : 0)); };

    if (!rotating) {
      const bool bare = !(color > .005);
      for (int i = 0; i < CINDER_CELLS; i++) {
        const CinderCell& q = CINDER_CELL[i]; if (bare && (q.kind & 3) == 3) continue;
        cell(from16(q.x, N()), from16(q.y, N()), q.ink & 15, q.ink >> 4, q.kind & 3, q.kind >> 2, q.seed);
      }
    } else {
      auto turned = [&](N x, N y, int l, int d, int part, int depth) { cell(x, y, l, d, part, depth, 0); };
      if (degree < 90) tween<N>(0, 1, FACE, SIDE, N(degree / 90), side, 0, turned);
      else tween<N>(1, 2, BEHIND, AWAY, N((degree - 90) / 90), side, 1, turned);
      const double u = degree * TAU / 360;                     // horns go round and slip behind
      for (int e = -1; e <= 1; e += 2) {
        const double hidden = smooth((degree - (e < 0 ? 28 : 123)) / 35); if (hidden >= .999) continue;
        const int mid = e * 15; const N at = mid * cos(u) - 16 * sin(u), squeeze = .69 + .31 * cos(u), up = .67 + .48 * sin(u);
        for (const CinderHorn& h : CINDER_HORN) if (!(h.y < 10.98 * hidden)) for (int k = 0; k < 8 && h.ink[k]; k++) {
          const N x = at + ((N(23.18) - N(h.x + k)) * e - N(mid)) * squeeze;
          cell(side < 0 ? -x : x, N(h.y) - up, h.ink[k], fixed(k, h.y) % 2, 3, 2, 0);
        }
      }
    }

    if (degree < 102) for (int e = -1; e <= 1; e += 2) {
      const int scene = t < 1.65 ? 0 : t < 8.7 ? 1 : t < 10.45 ? 2 : t < 11.95 ? 3 : t < 12.85 ? 2 : t < 16.45 ? 1 : 0;
      N u, v;
      if (color < .42) {
        if (e < 0 && (scene == 0 || scene == 2)) {             // LAN or >_ in one eye
          struct Letter { uint8_t wide, row[7]; };
          static const Letter L[] = { {4, {8, 8, 8, 8, 8, 8, 15}}, {5, {14, 27, 17, 31, 17, 17, 17}}, {5, {17, 25, 25, 21, 19, 19, 17}}, {5, {16, 8, 4, 2, 4, 8, 16}}, {5, {0, 0, 0, 0, 0, 0, 31}} };
          xy(N(-12), N(18), 0, N(0), u, v);
          int x = nearest(cx + u * c - v * s - N(scene ? 18 : 24)); const int top = nearest(cy + u * s + v * c - N(10));
          const double beat = t - floor(t);
          for (int l = scene ? 3 : 0; l < (scene ? 5 : 3); l++) {
            if (l != 4 || !(beat > .52 && beat < .87))
              for (int j = 0; j < 7; j++) for (int i = 0; i < L[l].wide; i++) if (L[l].row[j] >> (L[l].wide - 1 - i) & 1) add(w, x + i * 3, top + j * 3, 30, 2);
            x += L[l].wide * 3 + 3;
          }
        } else {
          const N sway = .76 * sin(a * 2);
          for (int j = -1; j <= 1; j++) for (int i = -2; i <= 2; i++) if (i * i + j * j * 2 <= 4) {
            xy(N(12 * e + i) + sway, N(18 + j), 0, N(0), u, v); mark(u, v, 30 - i * i - j * j, (i + j + e) & 1); }
        }
        continue;
      }
      const double dr = degree / 90; const bool far = side * e < 0; double center, width;      // the far flame goes behind the nose first
      if (far && dr > .76) continue;
      if (far) { const double k = dr * 1.32; center = lerp(-12., -24., k < 1 ? k : 1.); width = k < 1 ? 1 - k : 0; }
      else { center = lerp(12., -20., dr < 1 ? dr : 1.); width = most(0., 1 - dr * .45) * most(0., 1 - 8 * most(0., dr - 1)); }
      const int cols = (int)lrint(width * 15);
      const N grown = smooth((color - .42) / .58), mid = side * center, clock = t * 6 - floor(t * 6), a7 = fmod(7 * a, TAU), a8 = fmod(8 * a, TAU), a9 = fmod(9 * a, TAU), a11 = fmod(11 * a, TAU), a17 = fmod(17 * a, TAU);
      for (int j = 0; j < cols; j++) {
        const N at = N(2 * j - (cols - 1)) / (cols - 1 > 2 ? cols - 1 : 2), floor_ = N(20.1) - N(.20) * at * at - N(.22) * at, wave = N(4.15) * at + N(1.2 * e);
        N tall = N(1.39) + N(.43) * sine(wave + a7) + N(.45) * (N(1) + sine(wave * 2 + a11));
        tall = tall + (N(2.57) + N(1.8) * sine(wave * N(1.53) - a8)) * (N(1) - size(at)) + N(.75) * sine(wave * 4 - a17 + N(TAU / 4));
        tall = tall * N(.86) * grown;
        const N drop = N(.36) * part(clock + N(.412) * j);
        for (int r = 0; r < 6 && !(N(r) > tall); r++) {
          const N f = N(r) / 6;
          xy(mid + at * (e * (cols - 1)) * N(.5) + N(.44) * f * sine(a9 + wave - f * 2), floor_ - N(r) - drop, 0, N(0), u, v);
          int light = nearest(N(13.7) - N(1.06) * r + N(1.7) * sine(N(r * 3) + wave * 5 - a17) - N(1.88) * size(at));
          if (N(r) + N(.75) > tall) light -= 3;
          mark(u, v, light < 2 ? 2 : light > 15 ? 15 : light, fixed(j, (r + (int)(t * 14)) % 84 + e * 6) / 13 % 2);
        }
      }
    }
  }

  // Draws 8 rows of the screen.
  inline void drawBand(const Work& w, int band, uint16_t* out) {
    static const uint8_t DIGIT[2][5] = { {7, 5, 5, 5, 7}, {2, 3, 2, 2, 7} };
    memset(out, 0, SW * ROWS * sizeof(uint16_t));
    const int y0 = band * ROWS;
    auto dot = [&](int x, int y, uint16_t v) { if ((unsigned)x < SW && (unsigned)(y - y0) < ROWS) out[(y - y0) * SW + x] = v; };
    for (int i = w.first[band]; i >= 0;) {
      const Mark& m = w.mark[i]; const uint16_t ink = CINDER_INK[m.ink];
      if (m.kind & 4) for (int y = -3; y <= 3; y++) for (int x = -2; x <= 2; x++) dot(m.x + x, m.y + y, 0);
      if (m.kind == 2) for (int y = 0; y < 3; y++) for (int x = 0; x < 3; x++) dot(m.x + x, m.y + y, ink);
      else for (int y = 0; y < 5; y++) for (int x = 0; x < 3; x++) if (DIGIT[m.kind & 1][y] >> x & 1) dot(m.x + x - 1, m.y + y - 2, ink);
      i = m.next[band != (m.y - 3) >> 3];
    }
  }
}
