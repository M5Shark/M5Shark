#pragma once
// Apps for the M5Shark: small Lua files in /APPS on the SD card. This is the box
// they run in, free of Arduino, so tools/apps can run the same code on a computer.
//
// An app draws on its own canvas, reads the finger, keeps a few values, and may be
// told about GPS and the Wi-Fi networks nearby when its first lines say so ("uses").
// There is nothing here that sends, joins, types, or opens a file.
//
// Whoever includes this has the two fonts of TFT_eSPI in scope: font, widtbl_f16, chrtbl_f16.
#include <initializer_list>
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
  #include <multi_heap.h>
#endif
extern "C" {
#include "src/lua/lua.h"
#include "src/lua/lauxlib.h"
#include "src/lua/lualib.h"
}

namespace sharkapps {

constexpr int W = 240, H = 252, API = 1;
constexpr size_t FILE_MAX = 65536, SAVE_MAX = 4096;
constexpr uint32_t STUCK_MS = 3000;                  // the longest one frame may take
enum Colour : uint8_t { BLACK, DARK, EDGE, DIM, SOFT, MAIN, WHITE, WARN, COLOURS };

// ---- what the first lines of an app say about it
struct Info {
  char id[25] = "", name[25] = "", about[64] = "", by[25] = "";
  int version = 0, api = 0;
  bool gps = false, wifi = false, icon = false;
  uint32_t rows[22] = {};                            // 22x22 picture, bit 23 is the left column
};
inline bool goodId(const char* s) {
  const size_t n = strlen(s);
  if (!n || n > 24 || s[0] == '-') return false;
  for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '-')) return false;
  return true;
}
// "-- name: Reef Run" and so on, until the first line that is no comment.
inline bool readInfo(const char* id, const char* t, size_t n, Info& f) {
  f = Info();
  if (!goodId(id)) return false;
  strcpy(f.id, id);
  const char* const end = t + n;
  auto put = [](char* to, size_t cap, const char* v, size_t k) {
    size_t o = 0;
    for (size_t i = 0; i < k && o + 1 < cap; i++) to[o++] = v[i] == '"' || v[i] == '\\' ? '\'' : v[i] >= 32 && v[i] < 127 ? v[i] : '?';
    to[o] = 0;
  };
  while (t < end && end - t > 2 && t[0] == '-' && t[1] == '-') {
    const char* e = (const char*)memchr(t, '\n', end - t); if (!e) e = end;
    const char* k = t + 2; while (k < e && *k == ' ') k++;
    const char* c = (const char*)memchr(k, ':', e - k);
    if (c) {
      const char* v = c + 1; while (v < e && *v == ' ') v++;
      size_t l = e - v; while (l && (v[l - 1] == '\r' || v[l - 1] == ' ')) l--;
      auto is = [&](const char* w) { return (size_t)(c - k) == strlen(w) && !strncmp(k, w, c - k); };
      auto has = [&](const char* w) { const size_t z = strlen(w); for (size_t i = 0; i + z <= l; i++) if (!strncmp(v + i, w, z)) return true; return false; };
      if (is("name")) put(f.name, sizeof(f.name), v, l);
      else if (is("about")) put(f.about, sizeof(f.about), v, l);
      else if (is("by")) put(f.by, sizeof(f.by), v, l);
      else if (is("version") && l) f.version = atoi(v);
      else if (is("api") && l) f.api = atoi(v);
      else if (is("uses")) { f.gps = has("gps"); f.wifi = has("wifi"); }
      else if (is("icon") && l == 132) {
        f.icon = true;
        for (int i = 0; i < 132; i++) {
          const char h = v[i]; const int x = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : -1;
          if (x < 0) { f.icon = false; break; }
          f.rows[i / 6] = f.rows[i / 6] << 4 | x;
        }
      }
    }
    t = e + 1;
  }
  return f.name[0] && f.version > 0 && f.api > 0;
}

// ---- the canvas: one byte a pixel, a Colour
struct Canvas {
  uint8_t* px = nullptr;                             // W * H
  void rect(int x, int y, int w, int h, uint8_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > W) w = W - x;
    if (y + h > H) h = H - y;
    if (w <= 0 || h <= 0) return;
    for (uint8_t* p = px + y * W + x; h--; p += W) memset(p, c, w);
  }
  void dot(int x, int y, uint8_t c) { if (x >= 0 && y >= 0 && x < W && y < H) px[y * W + x] = c; }
  void box(int x, int y, int w, int h, uint8_t c) {
    if (w <= 0 || h <= 0) return;
    rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c);
  }
  void line(int x0, int y0, int x1, int y1, uint8_t c) {
    const int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    for (int e = dx + dy;;) {
      dot(x0, y0, c);
      if (x0 == x1 && y0 == y1) return;
      const int e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }
  void disc(int cx, int cy, int r, uint8_t c) {
    if (r < 0 || r > 400) return;
    for (int y = -r; y <= r; y++) { const int k = (int)sqrtf((float)(r * r + r - y * y)); rect(cx - k, cy + y, 2 * k + 1, 1, c); }
  }
  void circle(int cx, int cy, int r, uint8_t c) {
    if (r < 0 || r > 400) return;
    for (int x = r, y = 0, e = 1 - r; x >= y;) {
      const int p[8][2] = {{x, y}, {y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
      for (auto& q : p) dot(cx + q[0], cy + q[1], c);
      y++;
      if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
    }
  }
  // size 1: small letters, 2: the menu's letters, 3 and more: the small ones, so many times as big
  static int width(const char* s, int size) {
    int w = 0;
    for (; *s; s++) w += size == 2 ? widtbl_f16[letter(*s) - 32] : 6 * size;
    return size == 2 ? w : w ? w - size : 0;
  }
  static int height(int size) { return size == 2 ? 16 : 8 * size; }
  void text(const char* s, int x, int y, uint8_t c, int size, int align) {      // align -1 left, 0 middle, 1 right
    if (align >= 0) x -= align ? width(s, size) : width(s, size) / 2;
    for (; *s && x < W; s++) {
      const int l = letter(*s);
      if (size == 2) {
        const int cw = widtbl_f16[l - 32], bytes = (cw + 6) / 8;
        const uint8_t* p = (const uint8_t*)chrtbl_f16[l - 32];
        for (int j = 0; j < 16; j++) for (int i = 0; i < cw && i < bytes * 8; i++) if (p[j * bytes + i / 8] >> (7 - i % 8) & 1) dot(x + i, y + j, c);
        x += cw;
      } else {
        for (int i = 0; i < 5; i++) for (int j = 0; j < 8; j++) if (font[l * 5 + i] >> j & 1) rect(x + i * size, y + j * size, size, size, c);
        x += 6 * size;
      }
    }
  }
  // Rows of '#' and anything else, with '/' or a new line between them.
  void art(const char* s, int x, int y, uint8_t c, int scale) {
    int cx = 0, cy = 0;
    for (; *s; s++) {
      if (*s == '/' || *s == '\n') { cx = 0; cy++; continue; }
      if (*s == '#') rect(x + cx * scale, y + cy * scale, scale, scale, c);
      cx++;
    }
  }
  void icon(const uint32_t* rows, int x, int y, uint8_t c, int scale = 1) {
    for (int j = 0; j < 22; j++) for (int i = 0; i < 22; i++) if (rows[j] >> (23 - i) & 1) rect(x + i * scale, y + j * scale, scale, scale, c);
  }
  void key(const char* s, int x, int y, int w, int h, bool on) {
    rect(x, y, w, h, on ? MAIN : DARK); box(x, y, w, h, on ? MAIN : EDGE);
    if (!on && w > 12 && h > 12) { rect(x, y, 5, 1, MAIN); rect(x, y, 1, 5, MAIN); rect(x + w - 5, y + h - 1, 5, 1, MAIN); rect(x + w - 1, y + h - 5, 1, 5, MAIN); }
    const int size = h >= 18 && width(s, 2) <= w - 6 ? 2 : 1;
    text(s, x + w / 2, y + (h - height(size)) / 2 + (size == 1), on ? BLACK : WHITE, size, 0);
  }
 private:
  static int letter(char c) { return c >= 32 && c < 127 ? c : '?'; }
};

// ---- what an app may be told
struct Finger {
  bool down = false, tap = false;                    // tap: it went down since the last frame
  int x = 0, y = 0;
  char swipe = 0;                                    // u d l r, when it was lifted after a long way
  void now(bool touching, int nx, int ny) {
    if (touching && !down) { tap = true; sx = nx; sy = ny; }
    if (touching) { x = nx; y = ny; }
    else if (down) {
      const int dx = x - sx, dy = y - sy;
      if (abs(dx) > 24 || abs(dy) > 24) swipe = abs(dx) > abs(dy) ? (dx > 0 ? 'r' : 'l') : (dy > 0 ? 'd' : 'u');
    }
    down = touching;
  }
  void seen() { tap = false; swipe = 0; }
 private: int sx = 0, sy = 0;
};
// What the finger did while an app was still busy, one step for each frame.
struct Touches {
  struct Step { bool down, first; int x, y; } q[8];
  int n = 0; bool last = false; uint32_t up_at = 0;
  void sample(bool touching, int x, int y, uint32_t now) {
    if (touching) {
      up_at = 0;
      if (!last) { add({true, true, x, y}); last = true; }
      else if (n && q[n - 1].down && !q[n - 1].first) { q[n - 1].x = x; q[n - 1].y = y; }
      else add({true, false, x, y});
    } else if (last) {                               // the panel flickers: gone means gone for 30 ms
      if (!up_at) up_at = now | 1;
      else if (now - up_at >= 30) { add({false, false, 0, 0}); last = false; up_at = 0; }
    }
  }
  void next(Finger& f) { if (!n) return; f.now(q[0].down, q[0].x, q[0].y); memmove(q, q + 1, --n * sizeof(Step)); }
 private: void add(Step s) { if (n < 8) q[n++] = s; else if (!s.down) q[7] = s; }
};
// How far someone went. Standing still, a GPS wanders; that doesn't count.
struct Walk {
  bool known = false; int32_t lat = 0, lon = 0; uint32_t at = 0;                 // millionths of a degree
  float step(bool fix, int32_t la, int32_t lo, float kmh, uint32_t now) {
    if (!fix || (!la && !lo)) return 0;
    const float k = 0.11132f, dx = (lo - lon) * k * cosf(la * 1.745329e-8f), dy = (la - lat) * k, d = sqrtf(dx * dx + dy * dy), secs = (now - at) / 1000.0f;
    const bool jump = known && d > 30 + secs * 100;                              // faster than 360 km/h: a wrong fix
    if (!known || jump) { known = true; lat = la; lon = lo; at = now; return 0; }
    if (d < (kmh > 2 ? 4 : 25)) return 0;
    lat = la; lon = lo; at = now;
    return d;
  }
};
struct Gps { bool on = false, fix = false; int sats = 0; char lat[16] = "", lon[16] = "", time[9] = ""; float kmh = 0, alt = 0, course = 0, metres = 0; };
struct Net { char name[33] = "", mac[18] = ""; int8_t rssi = 0; uint8_t ch = 0; bool open = false; };

// A few values an app keeps, one line each: name, type, value.
struct Saved {
  char t[SAVE_MAX] = "";
  bool changed = false;
  static bool goodKey(const char* k) { const size_t n = strlen(k); if (!n || n > 24) return false; for (; *k; k++) if (*k <= 32 || *k > 126) return false; return true; }
  const char* find(const char* k) const {
    const size_t n = strlen(k);
    for (const char* p = t; *p;) { if (!strncmp(p, k, n) && p[n] == '\t') return p; p = strchr(p, '\n'); if (!p) break; p++; }
    return nullptr;
  }
  bool set(const char* k, char type, const char* v) {                            // type 0 takes it out
    char* p = (char*)find(k);
    const size_t old = p ? strchr(p, '\n') + 1 - p : 0, need = type ? strlen(k) + strlen(v) + 4 : 0, all = strlen(t);
    if (type && p && p[strlen(k) + 1] == type && !strncmp(p + strlen(k) + 3, v, strlen(v)) && p[strlen(k) + 3 + strlen(v)] == '\n') return true;
    if (all - old + need >= SAVE_MAX) return false;
    if (p) memmove(p, p + old, strlen(p + old) + 1);
    if (type) { char* e = t + strlen(t); snprintf(e, SAVE_MAX - all, "%s\t%c\t", k, type); e += strlen(e); for (; *v; v++) *e++ = (uint8_t)*v < 32 ? ' ' : *v; *e++ = '\n'; *e = 0; }
    changed = true;
    return true;
  }
  void read(const char* from, size_t n) {                                        // keeps only lines that make sense
    t[0] = 0; char* o = t;
    for (const char* p = from, * const end = from + n; p < end;) {
      const char* e = (const char*)memchr(p, '\n', end - p); if (!e) break;
      const char* a = (const char*)memchr(p, '\t', e - p);
      if (a && a > p && a - p <= 24 && e - a >= 3 && a[2] == '\t' && strchr("nsb", a[1]) && a[1] && !memchr(p, 0, e - p) && (o - t) + (e - p) + 2 < (long)SAVE_MAX) { memcpy(o, p, e + 1 - p); o += e + 1 - p; *o = 0; }
      p = e + 1;
    }
    changed = false;
  }
};

// ---- the box itself
struct App {
  Canvas cv; Finger finger; Gps gps; Saved saved; Info info;
  Net nets[40]; int net_count = 0; uint32_t nets_at = 0; bool nets_known = false;
  int battery = -1;
  volatile bool stop = false;                        // close now, whatever it is doing
  bool over = false;                                 // it ended: by itself, or `error` says why
  char error[160] = "";
  uint32_t (*clock)() = nullptr;
  uint32_t (*dice)() = nullptr;

  // pool: memory for everything the app makes. Freed as a whole by the owner.
  bool open(const char* code, size_t n, void* pool, size_t pool_size) {
    began = frame_at = clock();
    #ifdef ESP_PLATFORM
      heap = multi_heap_register(pool, pool_size);
      if (!heap) { fail("Not enough memory"); return false; }
    #else
      (void)pool;
    #endif
    room = pool_size;
    L = lua_newstate(memory, this, dice());
    if (!L) { fail("Not enough memory"); return false; }
    *(App**)lua_getextraspace(L) = this;
    lua_atpanic(L, [](lua_State* l) -> int { App* a = of(l); a->fail("It ran out of memory"); longjmp(a->out, 1); return 0; });
    if (setjmp(out)) return false;
    lua_sethook(L, watch, LUA_MASKCOUNT, 1000);
    lua_pushcfunction(L, setup); lua_pushlightuserdata(L, (void*)code); lua_pushinteger(L, (lua_Integer)n);
    return done(lua_pcall(L, 2, 0, 0));
  }
  bool frame(float dt) {
    if (over || !L) return false;
    if (setjmp(out)) return false;
    frame_at = clock();
    lua_getglobal(L, "update");
    if (!lua_isfunction(L, -1)) { fail("It has no update()"); return false; }
    lua_pushnumber(L, dt);
    const bool ok = done(lua_pcall(L, 1, 0, 0));
    finger.seen();
    return ok;
  }
  void close() { if (L) { if (!setjmp(out)) lua_close(L); L = nullptr; } }       // a computer's memory; the device drops the pool
  size_t used() const { return taken; }

 private:
  lua_State* L = nullptr;
  jmp_buf out;
  uint32_t began = 0, frame_at = 0;
  size_t room = 0, taken = 0;
  #ifdef ESP_PLATFORM
    multi_heap_handle_t heap = nullptr;
  #endif

  static App* of(lua_State* l) { return *(App**)lua_getextraspace(l); }
  void fail(const char* why) { over = true; if (!error[0]) snprintf(error, sizeof(error), "%s", why); }
  bool done(int status) {
    if (status == LUA_OK) return !over;
    const char* m = lua_tostring(L, -1);
    if (!over && !stop) fail(status == LUA_ERRMEM ? "It ran out of memory" : m ? m : "It stopped");
    over = true;
    lua_settop(L, 0);
    return false;
  }
  static void* memory(void* ud, void* p, size_t before, size_t want) {
    App* a = (App*)ud;
    if (!p) before = 0;
    if (want > before && a->taken - before + want > a->room) return nullptr;
    #ifdef ESP_PLATFORM
      void* q = nullptr;
      if (want) { q = multi_heap_realloc(a->heap, p, want); if (!q) return nullptr; } else if (p) multi_heap_free(a->heap, p);
    #else
      void* q = nullptr;
      if (want) { q = realloc(p, want); if (!q) return nullptr; } else free(p);
    #endif
    a->taken += want; a->taken -= before;
    return q;
  }
  // Called every 1000 steps. Once it has to stop, on every step, so pcall can't hold it up.
  static void watch(lua_State* l, lua_Debug*) {
    App* a = of(l);
    if (!a->stop && !a->over && a->clock() - a->frame_at > STUCK_MS) a->fail("It got stuck");
    if (a->stop || a->over) { lua_sethook(l, watch, LUA_MASKCOUNT, 1); luaL_error(l, "closed"); }
  }

  static int whole(lua_State* l, int i) {
    const lua_Number v = luaL_checknumber(l, i);
    return v != v ? 0 : v > 4000 ? 4000 : v < -4000 ? -4000 : (int)floorf((float)v);
  }
  static int whole(lua_State* l, int i, int other) { return lua_isnoneornil(l, i) ? other : whole(l, i); }
  static uint8_t colour(lua_State* l, int i, int other = MAIN) { const int c = whole(l, i, other); luaL_argcheck(l, c >= 0 && c < COLOURS, i, "no such colour"); return (uint8_t)c; }
  static int size(lua_State* l, int i) { const int s = whole(l, i, 2); return s < 1 ? 1 : s > 12 ? 12 : s; }

  static int setup(lua_State* l) {
    static const luaL_Reg libs[] = {{"_G", luaopen_base}, {"string", luaopen_string}, {"table", luaopen_table}, {"math", luaopen_math}};
    for (auto& b : libs) { luaL_requiref(l, b.name, b.func, 1); lua_pop(l, 1); }
    for (const char* n : {"dofile", "loadfile", "load", "collectgarbage", "print", "warn"}) { lua_pushnil(l); lua_setglobal(l, n); }
    lua_getglobal(l, "string"); lua_pushnil(l); lua_setfield(l, -2, "dump"); lua_pop(l, 1);
    static const luaL_Reg own[] = {
      {"cls", [](lua_State* q) { of(q)->cv.rect(0, 0, W, H, colour(q, 1, BLACK)); return 0; }},
      {"rect", [](lua_State* q) { of(q)->cv.rect(whole(q, 1), whole(q, 2), whole(q, 3), whole(q, 4), colour(q, 5)); return 0; }},
      {"box", [](lua_State* q) { of(q)->cv.box(whole(q, 1), whole(q, 2), whole(q, 3), whole(q, 4), colour(q, 5)); return 0; }},
      {"line", [](lua_State* q) { of(q)->cv.line(whole(q, 1), whole(q, 2), whole(q, 3), whole(q, 4), colour(q, 5)); return 0; }},
      {"disc", [](lua_State* q) { of(q)->cv.disc(whole(q, 1), whole(q, 2), whole(q, 3), colour(q, 4)); return 0; }},
      {"circle", [](lua_State* q) { of(q)->cv.circle(whole(q, 1), whole(q, 2), whole(q, 3), colour(q, 4)); return 0; }},
      {"dot", [](lua_State* q) { of(q)->cv.dot(whole(q, 1), whole(q, 2), colour(q, 3)); return 0; }},
      {"text", text}, {"textw", [](lua_State* q) { lua_pushinteger(q, Canvas::width(luaL_tolstring(q, 1, nullptr), size(q, 2))); return 1; }},
      {"art", [](lua_State* q) { const int s = whole(q, 5, 1); of(q)->cv.art(luaL_checkstring(q, 1), whole(q, 2), whole(q, 3), colour(q, 4), s < 1 ? 1 : s); return 0; }},
      {"button", button}, {"tapped", tapped}, {"finger", finger_}, {"swipe", swipe},
      {"now", [](lua_State* q) { lua_pushinteger(q, (lua_Integer)(of(q)->clock() - of(q)->began)); return 1; }},
      {"rnd", rnd}, {"save", save}, {"load", load},
      {"battery", [](lua_State* q) { if (of(q)->battery < 0) lua_pushnil(q); else lua_pushinteger(q, of(q)->battery); return 1; }},
      {"quit", [](lua_State* q) { of(q)->over = true; return luaL_error(q, "closed"); }},
    };
    for (auto& f : own) { lua_pushcfunction(l, f.func); lua_setglobal(l, f.name); }
    // Lua's own dice start from the time and an address, which is the same after every switch-on here.
    lua_getglobal(l, "math"); lua_pushnil(l); lua_setfield(l, -2, "randomseed");
    lua_pushcfunction(l, [](lua_State* q) { if (!lua_isnoneornil(q, 1)) return rnd(q); lua_pushnumber(q, (lua_Number)(of(q)->dice() >> 8) / 16777216); return 1; }); lua_setfield(l, -2, "random"); lua_pop(l, 1);
    App* a = of(l);
    if (a->info.gps) { lua_pushcfunction(l, gps_); lua_setglobal(l, "gps"); }
    if (a->info.wifi) { lua_pushcfunction(l, wifi_); lua_setglobal(l, "wifi"); }
    static const char* const names[COLOURS] = {"BLACK", "DARK", "EDGE", "DIM", "SOFT", "MAIN", "WHITE", "WARN"};
    for (int i = 0; i < COLOURS; i++) { lua_pushinteger(l, i); lua_setglobal(l, names[i]); }
    lua_pushinteger(l, W); lua_setglobal(l, "W"); lua_pushinteger(l, H); lua_setglobal(l, "H");
    const char* code = (const char*)lua_touserdata(l, 1); const size_t n = (size_t)lua_tointeger(l, 2);
    char chunk[28]; snprintf(chunk, sizeof(chunk), "=%s", a->info.id);
    if (luaL_loadbufferx(l, code, n, chunk, "t") != LUA_OK) return lua_error(l);   // text only, never ready-made bytecode
    lua_call(l, 0, 0);
    return 0;
  }
  static int text(lua_State* l) {                    // text(what, x, y, colour, size, "left" | "middle" | "right")
    const char* how = luaL_optstring(l, 6, "left"); const int x = whole(l, 2), y = whole(l, 3), s = size(l, 5); const uint8_t c = colour(l, 4);
    of(l)->cv.text(luaL_tolstring(l, 1, nullptr), x, y, c, s, how[0] == 'm' ? 0 : how[0] == 'r' ? 1 : -1);
    return 0;
  }
  static int button(lua_State* l) {                  // button(label, x, y, w, h, on) -> was it tapped
    App* a = of(l); const int x = whole(l, 2), y = whole(l, 3), w = whole(l, 4), h = whole(l, 5); const bool on = lua_toboolean(l, 6);
    a->cv.key(luaL_tolstring(l, 1, nullptr), x, y, w, h, on);
    const Finger& f = a->finger;
    lua_pushboolean(l, f.tap && f.x >= x && f.x < x + w && f.y >= y && f.y < y + h);
    return 1;
  }
  static int spot(lua_State* l, bool yes) { if (!yes) { lua_pushnil(l); return 1; } lua_pushinteger(l, of(l)->finger.x); lua_pushinteger(l, of(l)->finger.y); return 2; }
  static int tapped(lua_State* l) { return spot(l, of(l)->finger.tap); }
  static int finger_(lua_State* l) { return spot(l, of(l)->finger.down); }
  static int swipe(lua_State* l) {
    const char c = of(l)->finger.swipe;
    if (!c) lua_pushnil(l); else lua_pushstring(l, c == 'u' ? "up" : c == 'd' ? "down" : c == 'l' ? "left" : "right");
    return 1;
  }
  static int rnd(lua_State* l) {                     // rnd(6): 1 to 6. rnd(0, 9): 0 to 9. From the chip's own noise.
    lua_Integer lo = 1, hi = luaL_checkinteger(l, 1);
    if (!lua_isnoneornil(l, 2)) { lo = hi; hi = luaL_checkinteger(l, 2); }
    luaL_argcheck(l, lo <= hi, 1, "nothing to choose from");
    const uint32_t span = (uint32_t)hi - (uint32_t)lo + 1;
    uint32_t v = of(l)->dice();
    if (span) { const uint32_t limit = UINT32_MAX - UINT32_MAX % span; while (v >= limit) v = of(l)->dice(); v %= span; }
    lua_pushinteger(l, (lua_Integer)((uint32_t)lo + v));
    return 1;
  }
  static int save(lua_State* l) {
    const char* k = luaL_checkstring(l, 1); luaL_argcheck(l, Saved::goodKey(k), 1, "use a short name without spaces");
    char b[32]; const char* v = b; char type = 'n';
    if (lua_isnoneornil(l, 2)) type = 0;
    else if (lua_isboolean(l, 2)) { type = 'b'; strcpy(b, lua_toboolean(l, 2) ? "1" : "0"); }
    else if (lua_type(l, 2) == LUA_TNUMBER) { if (lua_isinteger(l, 2)) snprintf(b, sizeof(b), "%ld", (long)lua_tointeger(l, 2)); else snprintf(b, sizeof(b), "%.7g", (double)lua_tonumber(l, 2)); }
    else { type = 's'; v = luaL_checkstring(l, 2); }
    lua_pushboolean(l, of(l)->saved.set(k, type, v));
    return 1;
  }
  static int load(lua_State* l) {
    const char* k = luaL_checkstring(l, 1); const char* p = Saved::goodKey(k) ? of(l)->saved.find(k) : nullptr;
    if (!p) { lua_settop(l, 2); return 1; }
    p += strlen(k) + 1; const char type = *p; p += 2; const size_t n = strchr(p, '\n') - p;
    lua_pushlstring(l, p, n);
    if (type == 'b') lua_pushboolean(l, *p == '1');
    else if (type == 'n' && !lua_stringtonumber(l, lua_tostring(l, -1))) lua_pushvalue(l, 2);
    return 1;
  }
  static void field(lua_State* l, const char* k, const char* v) { lua_pushstring(l, v); lua_setfield(l, -2, k); }
  static void field(lua_State* l, const char* k, float v) { lua_pushnumber(l, v); lua_setfield(l, -2, k); }
  static void field(lua_State* l, const char* k, int v) { lua_pushinteger(l, v); lua_setfield(l, -2, k); }
  static void field(lua_State* l, const char* k, bool v) { lua_pushboolean(l, v); lua_setfield(l, -2, k); }
  static int gps_(lua_State* l) {
    Gps& g = of(l)->gps;
    lua_createtable(l, 0, 10);
    field(l, "on", g.on); field(l, "fix", g.fix); field(l, "sats", g.sats); field(l, "lat", g.lat); field(l, "lon", g.lon); field(l, "time", g.time);
    field(l, "kmh", g.kmh); field(l, "alt", g.alt); field(l, "course", g.course); field(l, "metres", g.metres);
    g.metres = 0;                                    // how far since it was last asked
    return 1;
  }
  static int wifi_(lua_State* l) {                   // the networks nearby, strongest first, and how old that is
    App* a = of(l);
    lua_createtable(l, a->net_count, 0);
    for (int i = 0; i < a->net_count; i++) {
      const Net& n = a->nets[i];
      lua_createtable(l, 0, 5);
      field(l, "name", n.name); field(l, "mac", n.mac); field(l, "rssi", (int)n.rssi); field(l, "ch", (int)n.ch); field(l, "open", n.open);
      lua_rawseti(l, -2, i + 1);
    }
    if (a->nets_known) lua_pushinteger(l, (lua_Integer)(a->clock() - a->nets_at)); else lua_pushnil(l);
    return 2;
  }
};

// ---- the list on the device
constexpr int ROW = 42, ROWS = 5, KEYS_Y = ROW * ROWS + 6;
inline void drawList(Canvas& cv, const Info* a, int n, int page, bool card = true) {
  cv.rect(0, 0, W, H, BLACK);
  if (!card) { cv.text("No SD card", W / 2, 60, WHITE, 2, 0); cv.text("Apps are kept on the SD card.", W / 2, 92, SOFT, 2, 0); return; }
  if (!n) {
    cv.text("No apps yet", W / 2, 60, WHITE, 2, 0);
    const char* const t[] = {"Get them with the M5Shark app", "on your phone, or copy .lua", "files to /APPS on the SD card."};
    for (int i = 0; i < 3; i++) cv.text(t[i], W / 2, 92 + i * 18, SOFT, 2, 0);
    return;
  }
  for (int i = 0; i < ROWS && page * ROWS + i < n; i++) {
    const Info& f = a[page * ROWS + i]; const int y = i * ROW + 2;
    cv.rect(6, y, W - 12, ROW - 4, DARK); cv.box(6, y, W - 12, ROW - 4, EDGE); cv.rect(6, y, 2, ROW - 4, MAIN);
    if (f.icon) cv.icon(f.rows, 15, y + 8, MAIN);
    cv.text(f.name, 46, y + 5, WHITE, 2, -1);
    char s[32]; snprintf(s, sizeof(s), "%.30s", f.api > API ? "Needs a newer firmware" : f.about); cv.text(s, 46, y + 25, f.api > API ? WARN : SOFT, 1, -1);
  }
  const int pages = (n + ROWS - 1) / ROWS;
  if (pages < 2) return;
  cv.key("PREV", 6, KEYS_Y, 80, 32, false); cv.key("NEXT", W - 86, KEYS_Y, 80, 32, false);
  char s[16]; snprintf(s, sizeof(s), "%d/%d", page + 1, pages); cv.text(s, W / 2, KEYS_Y + 9, SOFT, 2, 0);
}
// what a tap on it means: a row, -2 back one page, -3 on, -1 nothing
inline int listTap(int x, int y, int n, int page) {
  if (y < ROW * ROWS) { const int i = page * ROWS + y / ROW; return i < n ? i : -1; }
  if (n > ROWS && y >= KEYS_Y && y < KEYS_Y + 32) return x < 90 ? -2 : x > W - 90 ? -3 : -1;
  return -1;
}
inline void drawStopped(Canvas& cv, const char* name, const char* why) {
  cv.rect(0, 0, W, H, BLACK);
  cv.text(name, W / 2, 30, WHITE, 2, 0); cv.text("stopped because of a fault", W / 2, 50, SOFT, 2, 0);
  char line[37]; int y = 90;
  while (*why && y < 200) {
    size_t n = strlen(why); if (n > 36) { n = 36; while (n > 18 && why[n] != ' ') n--; if (n == 18) n = 36; }
    memcpy(line, why, n); line[n] = 0; cv.text(line, W / 2, y, WARN, 1, 0); why += n; while (*why == ' ') why++; y += 14;
  }
}
}  // namespace sharkapps
