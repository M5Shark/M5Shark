// Tests the Police Detector's matching, camera maths and list reader.
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include "../../m5shark/SharkPoliceCore.h"
using namespace police;

static int bad = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); bad++; } } while (0)

struct MemFile {
  std::string d; size_t p = 0; size_t bytes = 0;
  int available() { return (int)(d.size() - p); }
  int read() { bytes++; return p < d.size() ? (uint8_t)d[p++] : -1; }
  int read(uint8_t* b, size_t n) { n = std::min(n, d.size() - p); memcpy(b, d.data() + p, n); p += n; bytes += n; return (int)n; }
  bool seek(uint32_t to) { if (to > d.size()) return false; p = to; return true; }
  size_t size() { return d.size(); }
};

static std::vector<uint8_t> ad(std::initializer_list<std::pair<int, std::string>> parts) {
  std::vector<uint8_t> v;
  for (auto& x : parts) { v.push_back(x.second.size() + 1); v.push_back(x.first); v.insert(v.end(), x.second.begin(), x.second.end()); }
  return v;
}
static const Sig* adv(std::vector<uint8_t> v) { return matchAdvert(v.data(), v.size()); }

int main(int argc, char** argv) {
  // Address matching
  { uint8_t m[6] = {0x00, 0x25, 0xDF, 1, 2, 3}; CHECK(matchMac(m) && matchMac(m)->conf == C_LIKELY); }
  { uint8_t m[6] = {0x1C, 0x82, 0x59, 0xD7, 2, 3}; CHECK(matchMac(m) && matchMac(m)->kind == K_RADAR); m[3] = 0xC7; CHECK(!matchMac(m)); }
  { uint8_t m[6] = {0x58, 0xE8, 0x76, 0xA0, 2, 3}; CHECK(!matchMac(m)); m[3] = 0xCF; CHECK(matchMac(m)); }
  { uint8_t m[6] = {0x38, 0x73, 0xEA, 0x0F, 2, 3}; CHECK(matchMac(m)); m[3] = 0x10; CHECK(!matchMac(m)); }
  { uint8_t m[6] = {0x4C, 0xCC, 0x34, 0x99, 2, 3}; CHECK(matchMac(m)->conf == C_MAYBE); }
  { uint8_t m[6] = {0xDF, 0x25, 0x00, 0, 0, 0}; CHECK(!matchMac(m)); }
  for (const Sig& s : SIGS) CHECK(strlen(s.name) <= 19 && (s.bits == 24 || s.bits == 28));

  // Flock battery adverts
  const std::string mk("\xC8\x09\x01", 3);
  CHECK(adv(ad({{0xFF, mk}, {0x09, "FS Ext Battery"}})));
  CHECK(adv(ad({{0x09, "Penguin-0123456789"}, {0xFF, mk}})));
  CHECK(adv(ad({{0x09, "0123456789"}, {0xFF, mk}})));
  CHECK(!adv(ad({{0xFF, mk}})));                              // chip vendor alone
  CHECK(!adv(ad({{0x09, "FS Ext Battery"}})));                // name alone
  CHECK(!adv(ad({{0x09, "01234567x9"}, {0xFF, mk}})));
  { std::vector<uint8_t> t = {30, 0xFF, 0xC8, 0x09}; CHECK(!adv(t)); CHECK(!adv({0, 0, 0})); CHECK(!adv({})); CHECK(!adv({1, 0xFF})); CHECK(!adv({2, 0xFF, 0xC8})); }
  srand(1);
  for (int i = 0; i < 200000; i++) { std::vector<uint8_t> v(rand() % 32); for (auto& b : v) b = rand(); adv(v); }

  // Tracker
  { Tracker t; uint8_t m[6] = {0, 0x25, 0xDF, 0, 0, 1};
    CHECK(t.level() == 0);
    CHECK(t.add(&SIGS[14], m, true, -40, 1000)); CHECK(t.level() == 1);
    CHECK(t.add(&SIGS[0], m, false, -90, 1000)); t.expire(1000);
    CHECK(t.level() == 2 && t.h[0].sig == &SIGS[0]);          // likely beats stronger maybe
    CHECK(!t.add(&SIGS[0], m, false, -60, 2000)); CHECK(t.n == 2 && t.total == 2);
    t.expire(23000); CHECK(t.n == 1 && t.level() == 1);
    t.expire(42000); CHECK(t.n == 0);
    CHECK(!t.add(nullptr, m, false, -60, 0));
    for (int i = 0; i < 50; i++) { m[5] = i; t.add(&SIGS[0], m, false, -90 + i, 0xFFFFFF00u + i); }
    t.expire(0xFFFFFF80u); CHECK(t.n == HITS && t.h[0].rssi == -41);
    t.expire(10); CHECK(t.n == HITS); t.expire(30000); CHECK(t.n == 0); }   // clock wraps round
  CHECK(bars(-120, 12) == 1 && bars(-95, 12) == 1 && bars(-45, 12) == 12 && bars(-10, 12) == 12);

  // Camera lines
  { Cam c; CHECK(parseCam("51.69676,-0.37567,113", c) && c.lat == 51696760 && c.lon == -375670 && c.kmh == 113);
    CHECK(parseCam("1.5,2.5", c) && c.kmh == 0); CHECK(parseCam("1.5,2.5,50\r", c) && c.kmh == 50);
    CHECK(!parseCam("#sorted", c)); CHECK(!parseCam("", c)); CHECK(!parseCam("91,0,50", c)); CHECK(!parseCam("lat,lon", c)); CHECK(!parseCam("nan,1", c)); }

  // Distance and bearing
  { float b; CHECK(fabsf(distM(0, 0, 1000000, 0, &b) - 111195) < 60 && b < .1f);
    CHECK(fabsf(distM(48856600, 2352200, 48857600, 2352200) - 111.2f) < .3f);
    CHECK(fabsf(distM(60000000, 10000000, 60000000, 10010000, &b) - 556) < 2 && fabsf(b - 90) < .1f);
    CHECK(distM(0, 179999000, 0, -179999000) < 230); }

  // Driving north towards a camera, past it, and on
  { auto s = std::make_unique<CamSet>(); s->begin(48000000, 2000000);
    s->offer({48010000, 2000000, 50, false});                 // 1112 m north
    s->offer({47995000, 2000000, 30, false});                 // behind
    s->offer({48010000, 2300000, 30, false});                 // too far away
    CHECK(s->n == 2);
    Near n = s->nearest(48000000, 2000000, 90, 0); CHECK(n.ahead && n.cam->kmh == 50 && fabsf(n.dist - 1112) < 3);
    n = s->nearest(48000000, 2000000, 90, 355); CHECK(n.cam && n.cam->kmh == 50);
    n = s->nearest(48011000, 2000000, 90, 0); CHECK(!n.cam);                 // passed
    n = s->nearest(48000000, 2000000, 0, 0); CHECK(n.cam->kmh == 30 && !n.ahead);
    CHECK(warnM(0) == 300 && fabsf(warnM(90) - 500) < 1 && warnM(250) == 1000);
    CHECK(s->covers(48050000, 2000000) && !s->covers(48070000, 2000000));
    s->begin(0, 0); for (int i = 0; i < 1000; i++) s->offer({(1000 - i) * 100, 0, 1, false});
    float far = 0; for (int i = 0; i < s->n; i++) far = std::max(far, distM(0, 0, s->c[i].lat, 0));
    CHECK(s->n == CAMS && s->full && far < 4500); }

  // The list reader must find exactly what a plain full search finds.
  auto compare = [&](const std::string& data, int32_t la, int32_t lo, size_t* bytes) {
    auto a = std::make_unique<CamSet>(), b = std::make_unique<CamSet>();
    a->begin(la, lo); b->begin(la, lo);
    MemFile f{data}; Reader<MemFile> r; r.start(f, *a);
    while (!r.step()) {}
    if (bytes) *bytes = std::max(*bytes, f.bytes);
    std::istringstream in(data); std::string l; while (std::getline(in, l)) { Cam c; if (parseCam(l.c_str(), c)) b->offer(c); }
    if (a->n != b->n || a->full != b->full) return -1;
    auto key = [](const Cam& x, const Cam& y) { return x.lat != y.lat ? x.lat < y.lat : x.lon != y.lon ? x.lon < y.lon : x.kmh < y.kmh; };
    if (!a->full) { std::sort(a->c, a->c + a->n, key); std::sort(b->c, b->c + b->n, key); 
      for (int i = 0; i < a->n; i++) {        // field by field: a Cam has a padding byte
        const Cam &x = a->c[i], &y = b->c[i];
        if (x.lat != y.lat || x.lon != y.lon || x.kmh != y.kmh || x.own != y.own) { printf("differs at %d: %d,%d,%d / %d,%d,%d\n", i, x.lat, x.lon, x.kmh, y.lat, y.lon, y.kmh); return -1; }
      } }
    return a->n;
  };
  for (const char* d : {"", "\n", "#sorted", "#sorted\n", "1,1,50", "#sorted\n1,1,50", "2,2,1\n1,1,50\n"}) CHECK(compare(d, 1000000, 1000000, nullptr) >= 0);
  CHECK(compare("#sorted\n1,1,50", 1000000, 1000000, nullptr) == 1);
  CHECK(compare("2,2,1\n1,1,50\n", 1000000, 1000000, nullptr) == 1);
  if (argc > 1) {
    std::ifstream in(argv[1]); std::stringstream ss; ss << in.rdbuf(); const std::string data = ss.str();
    std::vector<Cam> all; std::istringstream li(data); std::string l; while (std::getline(li, l)) { Cam c; if (parseCam(l.c_str(), c)) all.push_back(c); }
    size_t bytes = 0; int most = 0;
    for (int i = 0; i < 150; i++) {
      const Cam& c = i == 0 ? all.front() : i == 1 ? all.back() : all[(size_t)rand() * 7919 % all.size()];
      const int n = compare(data, c.lat + rand() % 20000 - 10000, c.lon, &bytes); CHECK(n > 0); most = std::max(most, n);
    }
    printf("real list: %zu cameras, 150 places checked, at most %d in one area, at most %zu KB read of %zu KB\n", all.size(), most, bytes / 1024, data.size() / 1024);
  }
  puts(bad ? "TESTS FAILED" : "ALL PASSED");
  return bad != 0;
}
