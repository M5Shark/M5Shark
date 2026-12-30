#pragma once
// Start-up animations for the green themes (Watch Dogs, Matrix): three film-style hacks around
// the original start-up skull, with its rippling characters, its fade and its
// jaw-drop. Text only, green only, and the skull never turns.
//   0 BREACH   a terminal types, code falls and leaves the skull behind
//   1 DECRYPT  a screen of noise locks into place cell by cell
//   2 RAIN     the skull rises out of rain that never stops
// Each frame is a 40x40 grid of characters worked out from the time alone, so
// the preview in tools/skull_splash draws what the device shows.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SharkGlitchSkullArt.h"

namespace gskull {
  constexpr int COLS = GSKULL_COLS, ROWS = 40, CW = GSKULL_CW, CH = 8;   // 240 x 320 pixels
  constexpr int TOP = 2, ART = GSKULL_ROWS;                               // the picture's rows
  constexpr uint32_t DURATION = 6900;
  // Colours 1-6 are greys from dark to white.
  enum Ink : uint8_t { NONE = 0, DARK = 1, DIM = 2, GREY = 4, WHITE = 6, ACC, ACC_DIM, RED, AMBER,
    SKULL, SKULL_RED = SKULL + 8, INKS = SKULL_RED + 8 };              // two fades, bright to dark

  constexpr int SCENES = 3;

  // Every colour on screen: shades of green, whatever the theme.
  inline void greens(uint16_t* k) {
    static const uint16_t BASE[] = {0x0000, 0x0180, 0x02A1, 0x03E2, 0x0503, 0x0644, 0x77EE, 0x07E8, 0x03A2, 0x3FE7, 0x57EA};
    for (int i = 0; i < SKULL; i++) k[i] = BASE[i];
    auto mix = [](int r0, int g0, int b0, int r1, int g1, int b1, int i) {
      auto m = [&](int a, int b) { return a + (b - a) * i / 7; };
      return (uint16_t)((m(r0, r1) >> 3) << 11 | (m(g0, g1) >> 2) << 5 | m(b0, b1) >> 3); };
    for (int i = 0; i < 8; i++) {
      k[SKULL + i] = mix(110, 255, 110, 0, 84, 8, i);
      k[SKULL_RED + i] = mix(130, 255, 130, 0, 200, 30, i);       // jaw-drop: glows
    }
  }

  struct Text { const char *name, *theme, *tag, *version, *hardware, *ready; };
  struct Grid {
    char c[ROWS][COLS]; uint8_t ink[ROWS][COLS];
    void clear() { memset(c, ' ', sizeof c); memset(ink, 0, sizeof ink); }
    void put(int x, int y, char ch, uint8_t k) { if ((unsigned)x < COLS && (unsigned)y < ROWS) { c[y][x] = ch; ink[y][x] = k; } }
    void art(int x, int y, char ch, uint8_t k) { if ((unsigned)y < ART) put(x, y + TOP, ch, k); }
    void text(int x, int y, const char* s, uint8_t k) { for (; *s; s++) put(x++, y, *s, k); }
    void fill(int x, int y, int n, char ch, uint8_t k) { while (n-- > 0) put(x++, y, ch, k); }
  };

  inline uint32_t hash(uint32_t a, uint32_t b = 0) {
    a = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u; a ^= a >> 15; a *= 0xC2B2AE3Du; return a ^ (a >> 13);
  }
  inline float ramp(uint32_t t, uint32_t a, uint32_t b) { float k = ((float)t - a) / (float)(b - a); k = k < 0 ? 0 : k > 1 ? 1 : k; return k * k * (3 - 2 * k); }
  inline char noise(uint32_t h) { return "0123456789ABCDEF#$%&*+=<>/\\|!?@X"[h & 31]; }

  // Short bursts of interference: 0 = calm, 1 = strongest.
  inline float glitchAt(uint32_t t) {
    static const uint16_t HIT[][2] = { {3850, 180}, {4950, 160}, {5700, 300} };
    for (auto& h : HIT) if (t >= h[0] && t < (uint32_t)h[0] + h[1]) return 1 - (float)(t - h[0]) / h[1] * .6f;
    return 0;
  }

  // Name in 5-row letters built from '#'.
  inline void bigName(Grid& g, int x, int y, uint8_t k) {
    static const char* const L[5] = {
      "#   # #### #### #  # #### #### #  #",
      "## ## #    #    #  # #  # #  # # #",
      "# # # #### #### #### #### #### ##",
      "#   #    #    # #  # #  # # #  # #",
      "#   # #### #### #  # #  # #  # #  #" };
    for (int r = 0; r < 5; r++) for (int i = 0; L[r][i]; i++) if (L[r][i] != ' ') g.art(x + i, y + r, '#', k);
  }

  // What the terminal types before the code starts to fall.
  static const char* const TYPED[] = {
    "$ ssh ghost@ctos-core", "password: ************", "", "ctOS KERNEL 4.0.19", "loading exploit........ OK",
    "bypassing firewall..... OK", "cracking key", "  7F 3A C1 09 E4 5B 88 D2", "  1E 90 AF 66 0C B7 F3 24", "  D8 4D 72 EB 35 9A 01 CE",
    "KEY FOUND", "", "root access............ OK", "disabling cameras...... OK", "opening backdoor....... OK", "", "# ./wake_up" };
  constexpr int TYPED_N = sizeof(TYPED) / sizeof(TYPED[0]);
  constexpr uint32_t FALL = 1200, FORMED = 2500, ANOMALY = 3900, CALM = 5000, NAME = 5700;

  // Row of the first falling stream in a column; it wipes the terminal and
  // leaves the skull behind.
  inline int frontAt(int x, uint32_t t) {
    const uint32_t h = hash(x, 41), from = FALL + h % 650;
    return t < from ? -1 : (int)((t - from) * ART / (420 + (h >> 12) % 280));
  }

  // Scene 1: when a cell stops being noise.
  inline uint32_t lockAt(int x, int y) { return 700 + hash(y * COLS + x, 7) % 1500 + (hash(y, 8) % 200); }

  inline bool shownAt(int scene, int x, int y, uint32_t t) {
    return scene == 1 ? t >= lockAt(x, y) : y <= frontAt(x, scene == 2 ? t + 300 : t);
  }

  // Terminal lines above and below the picture, with what is happening now.
  inline void frame(Grid& g, uint32_t t, uint32_t length, const Text& tx, const char* msg, bool warn) {
    const bool done = t >= length;
    char buf[COLS + 1];
    snprintf(buf, sizeof buf, "[%s]", tx.name); g.text(0, 0, buf, ACC);
    g.text((int)strlen(buf) + 1, 0, tx.theme, WHITE);
    snprintf(buf, sizeof buf, "%s %s", tx.tag, tx.version); g.text(COLS - (int)strlen(buf), 0, buf, AMBER);
    g.fill(0, 1, COLS, '-', DIM); g.fill(0, 38, COLS, '-', DIM);
    g.put(0, 36, '>', ACC); g.text(2, 36, msg, done ? (uint8_t)ACC : warn ? (uint8_t)AMBER : (uint8_t)WHITE);
    if (done || (t / 250) % 2) g.put(3 + (int)strlen(msg), 36, '_', ACC);
    const int pct = done ? 100 : (int)(t * 100 / length), bar = pct * 33 / 100;
    g.put(0, 37, '[', GREY); g.fill(1, 37, 33, '.', DIM); g.fill(1, 37, bar, '#', ACC); g.put(34, 37, ']', GREY);
    snprintf(buf, sizeof buf, "%3d%%", pct); g.text(36, 37, buf, WHITE);
    g.text((COLS - (int)strlen(tx.hardware)) / 2, 39, tx.hardware, DIM);
  }

  inline void render(Grid& g, uint32_t t, const Text& tx, int scene) {
    g.clear();
    const uint32_t beat = t / 65;                             // everything moves in steps
    const float gl = glitchAt(t);
    const bool done = t >= DURATION;

    // Terminal: typed fast, with a block of cursor at the end.
    if (scene == 0 && t < FALL + 1400) {
      int left = (int)(t * .37f), r = 1;
      for (int i = 0; i < TYPED_N && left > 0; i++, r++) {
        const int n = (int)strlen(TYPED[i]);
        for (int j = 0; j < n && j < left; j++) g.art(1 + j, r, TYPED[i][j], TYPED[i][0] == '$' || TYPED[i][0] == '#' || i == 10 ? WHITE : TYPED[i][0] == ' ' ? ACC_DIM : ACC);
        if (left <= n || i == TYPED_N - 1) { g.art(1 + (left < n ? left : n), r, '_', WHITE); }
        left -= n + 3;
      }
    }

    // Falling code.
    if (scene == 0 && t >= FALL) for (int x = 0; x < COLS; x++) {
      const int front = frontAt(x, t);
      for (int y = 0; y < ART && y <= front; y++) g.art(x, y, ' ', NONE);
      const int len = 7 + (hash(x, 90) >> 9) % 9;
      for (int i = 0; i < len; i++) {
        const int y = front - i; if (y < 0) break;
        g.art(x, y, noise(hash(x * 64 + y, beat / (2 + (x + y) % 5))), i == 0 ? WHITE : i < 3 ? ACC : i < len / 2 ? ACC_DIM : DARK);
      }
    }

    // Noise that settles.
    if (scene == 1 && t < FORMED) for (int y = 0; y < ART; y++) for (int x = 0; x < COLS; x++) {
      const uint32_t at = lockAt(x, y), h = hash(y * COLS + x, beat); if (t >= at) continue;
      if (t < (uint32_t)y * 9) break;                           // fills from the top
      g.art(x, y, noise(h), at - t < 160 ? ACC : h >> 8 & 7 ? (h >> 12 & 1 ? DIM : DARK) : GREY);
    }

    // Rain that never stops, two streams per column.
    if (scene == 2) for (int x = 0; x < COLS; x++) for (int s = 0; s < 2; s++) {
      const uint32_t h = hash(x, 90 + s); const int len = 8 + (h >> 9) % 12, loop = ART + len + (h >> 14) % 14;
      const int step = (int)(beat * (2 + h % 3) / 2) - (int)((h >> 20) % 24); if (step < 0) continue;
      const int top = step % loop; const bool calm = t > FORMED;  // steps back once the skull is there
      for (int i = 0; i < len; i++) {
        const int y = top - i;
        g.art(x, y, hash(x, 5) % 3 ? (char)('0' + (hash(x * 64 + y, beat / 6) & 1)) : noise(hash(x * 64 + y, beat / 5)),
              i == 0 ? (calm ? GREY : WHITE) : i < 3 ? (calm ? DIM : ACC) : i < len / 2 ? (calm ? DARK : GREY) : DARK);
      }
    }

    // The original skull. Its brightness ripples up and down and picks the
    // characters; now and then a band turns into hex codes. It fades from a
    // bright top to a dark bottom and lights up when the jaw drops.
    const bool lit = t >= ANOMALY && t < CALM;
    const float jaw = ramp(t, ANOMALY, ANOMALY + 220) - ramp(t, CALM - 220, CALM), sec = t * .001f;
    const uint32_t step = t / 45;
    for (int r = 0; r < GSKULL_H; r++) {
      const int y = GSKULL_TOP + r; const float row = r * 17.0f / GSKULL_H;      // in rows of the original
      int off = 0;
      if (gl > 0) { const uint32_t h = hash(y / 2, beat); if (h % 100 < 60 * gl) off = (int)(h >> 8) % 9 - 4; }
      const float band = sinf(sec * 4 - row * 2), add = sinf(sec * 3 - row * .5f) * .15f + (band > .95f ? .4f : 0);
      const uint8_t ink = (lit ? SKULL_RED : SKULL) + r * 8 / GSKULL_H;
      if (scene == 2) {                                         // no rain behind the eyes
        int lo = COLS, hi = -1;
        for (int x = 0; x < COLS; x++) if (pgm_read_byte(&GSKULL[0][y * COLS + x]) || (jaw > .1f && pgm_read_byte(&GSKULL[1][y * COLS + x]))) { if (x < lo) lo = x; hi = x; }
        for (int x = lo - 1; x <= hi + 1; x++) if (x >= 0 && shownAt(scene, x, y, t)) g.art(x, y, ' ', NONE);
      }
      for (int x = 0; x < COLS; x++) {
        const int i = y * COLS + x; if (!shownAt(scene, x, y, t)) continue;
        const float a = pgm_read_byte(&GSKULL[0][i]), b = pgm_read_byte(&GSKULL[1][i]), base = (a + (b - a) * jaw) / 255;
        if (base < .05f) continue;
        const uint32_t h = hash(i, step);
        float d = base + add + (h & 255) / 255.0f * .2f - .1f; d = d < 0 ? 0 : d > 1 ? 1 : d;
        const bool hex = band > .98f || (jaw > .3f && jaw < .7f && (h >> 8) % 5 == 0) || (gl > 0 && (h >> 8) % 6 == 0);
        const char c = hex ? "0123456789ABCDEF"[(h >> 16) & 15] : " .,:;i1tfLCG08@#$"[(int)(d * 16)];
        if (c == ' ') { g.art(x + off, y, ' ', NONE); continue; }
        if (gl > 0) { g.art(x + off - 1, y, c, ACC); g.art(x + off + 1, y, c, RED); }
        g.art(x + off, y, c, t < FORMED && !shownAt(scene, x, y + (scene == 1 ? 0 : 4), scene == 1 ? t - 130 : t) ? (uint8_t)WHITE : ink);
      }
    }
    if (t >= FORMED) {
      static const char* const TITLE[SCENES] = {"SKULL_RENDER.EXE", "SKULL_DECRYPT.EXE", "SKULL_RAIN.EXE"};
      const int n = (int)strlen(TITLE[scene]), x = (COLS - n) / 2;
      g.fill(x - 1, TOP + 1, n + 2, ' ', NONE); g.text(x, TOP + 1, TITLE[scene], ACC);
      for (int s = 0; s < 2; s++) { const int cy = s ? ART - 1 : 0, in = s ? -1 : 1;        // corner frame
        g.text(0, TOP + cy, "+--", ACC_DIM); g.text(COLS - 3, TOP + cy, "--+", ACC_DIM);
        g.art(0, cy + in, '|', ACC_DIM); g.art(COLS - 1, cy + in, '|', ACC_DIM); }
    }

    // The name, under the skull.
    if (t >= NAME) {
      const int j = gl > 0 ? (int)(hash(beat, 9) % 5) - 2 : 0, y = GSKULL_TOP + GSKULL_H + 1;
      if (scene == 2) for (int r = -1; r < 6; r++) g.fill(1, TOP + y + r, COLS - 2, ' ', NONE);
      if (gl > 0) { bigName(g, 1 + j, y, GREY); bigName(g, 4 + j, y, RED); }
      bigName(g, 3 + j, y, WHITE);
    }

    static const uint16_t FROM[5] = {0, FALL, FORMED, ANOMALY, CALM};
    static const char* const STEP[SCENES][5] = {
      {"CONNECTING", "INJECTING CODE", "SCAN: ANTERIOR CRANIUM", "WARNING: BIO-ANOMALY", "DECRYPTING IDENTITY"},
      {"INTERCEPTING SIGNAL", "BREAKING CIPHER", "MESSAGE DECODED", "WARNING: IT SEES YOU", "TAKING CONTROL"},
      {"TRACING SIGNAL", "SOMETHING IS IN THE CODE", "GHOST FOUND", "WARNING: GHOST AWAKE", "JOINING NETWORK"} };
    int s = 0; while (s < 4 && t >= FROM[s + 1]) s++;
    frame(g, t, DURATION, tx, done ? tx.ready : STEP[scene][s], s == 3);
  }

  // Draws one row of the grid as 240 x 8 pixels.
  inline void drawRow(const Grid& g, int r, const uint16_t* inks, uint16_t* out) {
    memset(out, 0, COLS * CW * CH * sizeof(uint16_t));
    for (int c = 0; c < COLS; c++) {
      const char ch = g.c[r][c]; if (ch <= ' ' || ch > '~') continue;
      const uint16_t k = inks[g.ink[r][c]];
      for (int x = 0; x < 5; x++) { const uint8_t bits = pgm_read_byte(&GSKULL_FONT[ch - 32][x]); for (int y = 0; y < CH; y++) if (bits >> y & 1) out[y * COLS * CW + c * CW + x] = k; }
    }
  }
}
