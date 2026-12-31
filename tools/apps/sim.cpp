// Runs an app of the M5Shark on a computer, with the code the device uses.
//   sim app.lua script.txt [folder for pictures] [seed]
// The script has one thing to do per line:
//   run 500            let half a second pass            tap 120 90
//   drag 20 200 200 200 300   from, to, milliseconds     shot name       a picture, name.ppm
//   gps 48.8584 2.2945 25 9   place, km/h, satellites    gps off         no GPS there
//   wifi Home 48:0F:CF:11:22:33 -52 6                    save best 120   a value it kept from last time
//   pilot return 9, 9    from here on, this Lua plays: where the finger is, or nil. It sees the app's own values
//   until score > 5      let it play until this is true, a minute at most
//   expect text        the save has this text in it      ends            it has to be closed by now
#include <chrono>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <math.h>
#include <setjmp.h>
#include <sstream>
#include <string>
#include <vector>
#define private public                               // the pilot looks inside
#include "fonts.h"
#include "../../m5shark/SharkAppsCore.h"
using namespace sharkapps;
static uint32_t virt = 0; static std::chrono::steady_clock::time_point real_at;
static uint32_t tick() { return virt + (uint32_t)(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - real_at).count() / 20 * 20); }
static uint32_t seed = 7;
static uint32_t dice() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
static std::string slurp(const char* p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }

int main(int n, char** v) {
  if (n < 3) { puts("sim app.lua script.txt [folder] [seed]"); return 2; }
  std::string code = slurp(v[1]); const std::string dir = n > 3 ? v[3] : ".";
  if (n > 4) seed = atoi(v[4]) * 2654435761u | 1;
  std::string id = v[1]; id = id.substr(id.rfind('/') + 1); id = id.substr(0, id.rfind('.'));
  static App a; static uint8_t px[W * H]; a.cv.px = px; a.clock = tick; a.dice = dice; a.battery = 86;
  if (!readInfo(id.c_str(), code.data(), code.size(), a.info)) { printf("%s: the first lines are not complete\n", id.c_str()); return 1; }
  if (code.size() > FILE_MAX) { puts("too big"); return 1; }
  if (slurp(v[2]).find("\npilot ") != std::string::npos) {   // its own values become visible for the pilot
    std::stringstream in(code); std::string l, o;
    while (std::getline(in, l)) { if (!l.rfind("local function ", 0)) l = l.substr(6); else if (!l.rfind("local ", 0)) { l = l.substr(6); if (l.find('=') == std::string::npos) l += " = nil"; } o += l + "\n"; }
    code = o;
  }
  // Values from last time have to be there before it starts.
  { std::ifstream f(v[2]); std::string l; while (std::getline(f, l)) if (!l.rfind("save ", 0)) { std::stringstream s(l.substr(5)); std::string k, x; s >> k; std::getline(s, x); x = x.substr(1); a.saved.set(k.c_str(), strspn(x.c_str(), "-0123456789.") == x.size() ? 'n' : 's', x.c_str()); } }
  real_at = std::chrono::steady_clock::now();
  int frames = 0, shots = 0; double worst = 0; size_t most = 0;
  auto bad = [&](const char* why) { printf("%s: %s %s (after %.1f s)\n", id.c_str(), why, a.error, virt / 1000.0); return 1; };
  static long steps; long busiest = 0;
  static auto count = [](lua_State* l, lua_Debug* d) { steps++; App::watch(l, d); };
  if (!a.open(code.data(), code.size(), nullptr, 768 * 1024)) return bad("did not start:");
  bool down = false; int x = 0, y = 0;
  std::string pilot;
  auto ask = [&](const std::string& c, int want) { lua_sethook(a.L, nullptr, 0, 0); const bool ok = luaL_loadbufferx(a.L, c.data(), c.size(), "=pilot", "t") == LUA_OK && lua_pcall(a.L, 0, want, 0) == LUA_OK; if (!ok) { printf("%s: pilot: %s\n", id.c_str(), lua_tostring(a.L, -1)); exit(1); } };
  auto frame = [&]() {
    if (!pilot.empty() && !a.over) { ask(pilot, 2); down = lua_isnumber(a.L, -2); if (down) { x = (int)lua_tonumber(a.L, -2); y = (int)lua_tonumber(a.L, -1); } lua_settop(a.L, 0); }
    virt += 33; real_at = std::chrono::steady_clock::now(); a.finger.now(down, x, y);
    lua_sethook(a.L, count, LUA_MASKCOUNT, 1000); steps = 0;
    a.frame(0.033f); frames++;
    if (steps > busiest) busiest = steps;
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - real_at).count();
    if (ms > worst) worst = ms;
    if (a.used() > most) most = a.used();
  };
  std::ifstream f(v[2]); std::string l;
  while (std::getline(f, l)) {
    std::stringstream s(l); std::string w; s >> w;
    if (w.empty() || w[0] == '#' || w == "save") continue;
    if (w == "ends") { if (!a.over) return bad("is still running"); continue; }
    if (a.over) return bad(a.error[0] ? "stopped:" : "closed itself");
    if (w == "run") { int ms = 0; s >> ms; for (int i = 0; i < ms / 33 + 1 && !a.over; i++) frame(); }
    else if (w == "pilot") { std::getline(s, pilot); down = false; }
    else if (w == "until") { std::string c; std::getline(s, c); bool yes = false; for (int i = 0; i < 1800 && !yes && !a.over; i++) { frame(); if (a.over) break; ask("return " + c, 1); yes = lua_toboolean(a.L, -1); lua_settop(a.L, 0); } if (!yes) return bad(("never came to" + c).c_str()); }
    else if (w == "tap") { s >> x >> y; down = true; frame(); if (!a.over) frame(); down = false; if (!a.over) frame(); }
    else if (w == "drag") { int x0, y0, x1, y1, ms; s >> x0 >> y0 >> x1 >> y1 >> ms; const int k = ms / 33 + 1; down = true; for (int i = 0; i <= k && !a.over; i++) { x = x0 + (x1 - x0) * i / k; y = y0 + (y1 - y0) * i / k; frame(); } down = false; if (!a.over) frame(); }
    else if (w == "gps") { std::string la, lo; s >> la; Gps& g = a.gps; if (la == "off") { g = Gps(); continue; }
      s >> lo >> g.kmh >> g.sats; g.on = true; g.fix = g.sats > 3; snprintf(g.lat, 16, "%s", la.c_str()); snprintf(g.lon, 16, "%s", lo.c_str()); strcpy(g.time, "12:34:56"); g.alt = 35; g.course = 90; float m = 0; if (s >> m) g.metres += m; }
    else if (w == "wifi") { Net& t = a.nets[a.net_count++]; std::string nm, mac; int r, c; s >> nm >> mac >> r >> c; snprintf(t.name, 33, "%s", nm.c_str()); snprintf(t.mac, 18, "%s", mac.c_str()); t.rssi = r; t.ch = c; a.nets_at = tick(); a.nets_known = true; }
    else if (w == "level") { int i, r; s >> i >> r; a.nets[i].rssi = r; a.nets_at = tick(); }
    else if (w == "expect") { std::string t; std::getline(s, t); t = t.substr(1); if (!strstr(a.saved.t, t.c_str())) { printf("saved:\n%s", a.saved.t); return bad(("did not save " + t).c_str()); } }
    else if (w == "shot") {
      std::string nm; s >> nm; shots++;
      static const uint8_t rgb[COLOURS][3] = {{0, 0, 0}, {0, 36, 8}, {0, 85, 16}, {0, 113, 16}, {0, 162, 33}, {0, 255, 66}, {115, 255, 115}, {107, 255, 49}};
      std::ofstream o(dir + "/" + nm + ".ppm", std::ios::binary); o << "P6 " << W << " " << H << " 255\n";
      for (int i = 0; i < W * H; i++) o.write((const char*)rgb[px[i]], 3);
    } else { printf("unknown line: %s\n", l.c_str()); return 2; }
  }
  if (a.over && a.error[0]) return bad("stopped:");
  a.close();
  if (a.used()) return bad("left memory behind");
  printf("%-12s ok  %5zu bytes, %d frames, busiest %ldk steps, %zu KB of memory, %zu bytes saved, %d pictures\n", id.c_str(), code.size(), frames, busiest, most / 1024, strlen(a.saved.t), shots);
}
