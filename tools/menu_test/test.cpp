// Applies SharkMenuMap.h to the menus found in the source. With --list it prints the result.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "../../m5shark/SharkMenuMap.h"
#include "../../m5shark/SharkIconNames.h"
using namespace sharkmenu;
struct Node { std::string name, go; int built = 0; };
struct List { std::vector<Node> v; int size() { return v.size(); } Node get(int i) { return v[i]; } Node remove(int i) { Node n = v[i]; v.erase(v.begin() + i); return n; } };
static const char* VARS[M_COUNT] = {"", "", "mainMenu", "wifiMenu", "bluetoothMenu", "gpsMenu", "deviceMenu", "prankMenu", "btPrankMenu", "wifiSenseMenu", "wifiScannerMenu",
  "sharkDefenseMenu", "sharkLabMenu", "appHackMenu", "wifiSnifferMenu", "wifiGeneralMenu", "bluetoothSnifferMenu",
  "protectMenu", "detectMenu", "networkMenu", "findMenu", "trafficMenu", "connectMenu", "targetsMenu", "filesMenu", "safetyMenu"};
static int bad = 0;
static void check(bool ok, const std::string& what) { if (!ok) { bad++; } fprintf(stderr, "%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); }
static int id(const std::string& v) { for (int i = M_MAIN; i < M_COUNT; i++) if (v == VARS[i]) return i; return 0; }

static std::map<int, List*> build(const char* file, bool gps, std::vector<std::string>* other) {
  std::map<int, List*> m;
  for (int i = M_MAIN; i < M_PROTECT; i++) if (gps || i != M_GPS) m[i] = new List;
  std::ifstream f(file); std::string line;
  while (std::getline(f, line)) {
    std::stringstream s(line); std::string a, b, c; std::getline(s, a, '\t'); std::getline(s, b, '\t'); std::getline(s, c, '\t');
    if (!gps && (a == "gpsMenu" || (a == "mainMenu" && b == "GPS") || b == "Wardrive")) continue;
    if (!id(a)) { if (other) other->push_back(line); continue; }
    if (m.count(id(a))) m[id(a)]->v.push_back({b, c});
  }
  return m;
}
static int apply(std::map<int, List*>& m) {
  std::map<int, List*> old = m;
  int left = organize([&](uint8_t i) -> List* { return m.count(i) ? m[i] : nullptr; },
    [&](uint8_t i, bool was) { if (!was && i < M_PROTECT) return; m[i] = new List; if (i != M_MAIN && !Homes::emptied(i)) m[i]->v.push_back({"Back", "-"}); },
    [&](uint8_t to, uint8_t from, Node n, const char* r) { if (r) n.name = r; n.built = to == from ? 0 : from; m[to]->v.push_back(n); },
    [&](uint8_t to, const char* name) { int g = 0; for (auto& x : SHARK_GROUPS) if (same(x.name, name)) g = x.id; check(g, std::string("group tile opens something: ") + name); m[to]->v.push_back({name, VARS[g]}); },
    [](List*) {});
  return left;
}

int main(int n, char** a) {
  std::vector<std::string> other;
  auto before = build(a[1], true, nullptr); size_t total = 0, copies = 0, tiles = 0;
  for (auto& [i, l] : before) for (auto& x : l->v) total += x.name != "Back";
  auto m = build(a[1], true, &other); const int left = apply(m);
  check(total > 120, "source has " + std::to_string(total) + " tiles"); check(!left, "no tool is without a group");
  for (auto& r : SHARK_MENU_MAP) {
    if (r.from == M_NEW) continue;
    int hits = 0; for (auto& x : before[r.from]->v) hits += same(x.name.c_str(), r.name);
    if (hits != 1) check(false, std::string("table row matches one tile: ") + VARS[r.from] + " / " + r.name);
    copies += r.to == M_NONE;
  }
  size_t groups = 0; for (auto& r : SHARK_MENU_MAP) groups += r.from == M_NEW;
  for (auto& [i, l] : m) for (auto& x : l->v) tiles += x.name != "Back";
  check(tiles == total - copies + groups, "nothing lost: " + std::to_string(tiles) + " = " + std::to_string(total) + " - " + std::to_string(copies) + " + " + std::to_string(groups));
  for (int i = M_DEFENSE; i <= M_BT_SNIFF; i++) check(m[i]->v.empty(), std::string("emptied: ") + VARS[i]);
  std::set<int> open = {M_MAIN};
  for (int round = 0; round < 5; round++) for (int i : std::set<int>(open)) for (auto& x : m[i]->v) if (id(x.go) && x.name != "Back") {
    int g = id(x.go); if (x.built && g == x.built) g = i; open.insert(g); }
  for (int i = M_MAIN; i < M_COUNT; i++) if (!Homes::emptied(i)) check(open.count(i), std::string("can be reached: ") + VARS[i]);
  check(m[M_MAIN]->v.size() == 8, "main menu fits on one page");
  for (auto& [i, l] : m) { std::set<std::string> s; for (auto& x : l->v) s.insert(x.name); check(s.size() == l->v.size() && l->v.size() <= 16, std::string(VARS[i]) + ": " + std::to_string(l->v.size()) + " tiles, no name twice, two pages at most"); }

  std::map<int, std::string> used;
  for (auto& [i, l] : m) for (auto& x : l->v) {
    const int icon = sharkIconFor(x.name.c_str());
    if (icon < 0 || icon >= SHARK_ICON_COUNT) { check(false, "has its own icon: " + x.name); continue; }
    if (used.count(icon) && used[icon] != x.name) check(false, "two tools share an icon: " + x.name + " / " + used[icon]);
    used[icon] = x.name;
  }
  check(used.size() > 120, "every tile has its own icon: " + std::to_string(used.size()));
  for (auto& l : other) { std::stringstream s(l); std::string a, b; std::getline(s, a, '\t'); std::getline(s, b, '\t');
    if (sharkIconFor(b.c_str()) < 0) printf("note: no icon by name: %s / %s\n", a.c_str(), b.c_str()); }

  // Going back: a moved tool returns to the menu it was opened from.
  Homes h; auto back = [&](int to) { return h.home[to] ? h.home[to] : to; };
  h.start(M_MAIN, M_DETECT); check(back(M_MAIN) == M_DETECT, "Police returns to Detectors"); h.end(M_MAIN); check(back(M_MAIN) == M_MAIN, "Home still opens the main menu");
  h.start(M_WIFI_SNIFF, M_FIND); h.end(M_WIFI_SNIFF); check(back(M_WIFI_SNIFF) == M_FIND, "a picker that goes back later returns to its group");
  h.start(0, M_WIFI); h.end(0); check(back(M_WIFI) == M_WIFI, "tools that did not move are as before");
  auto g = build(a[1], false, nullptr); check(!apply(g), "without a GPS module nothing is left over");
  for (auto& x : g[M_MAIN]->v) if (x.name == "GPS") check(false, "no GPS tile without a GPS module");

  if (n > 2) {
    for (int i = M_MAIN; i < M_COUNT; i++) for (auto& x : m[i]->v) printf("%s\t%s\t%s\n", VARS[i], x.name.c_str(), x.built && id(x.go) == x.built ? "-" : x.go.c_str());
    for (auto& l : other) puts(l.c_str());
  }
  fprintf(stderr, bad ? "%d FAILED\n" : "ALL PASSED\n", bad); return bad != 0;
}
