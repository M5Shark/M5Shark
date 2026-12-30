#pragma once
// Police Detector: matching and maths (no Arduino dependencies, so it also
// builds on a computer; see tools/police_test).
//
// What it can NOT do: hear a radar or laser gun. Those transmit at 10.5, 24 and
// 33-36 GHz (or with light); this board's radio covers 2.4 and 5 GHz only.
//
// Address blocks are from the public IEEE registry. An address block names the
// maker of a device, not who is using it.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

namespace police {

enum Kind : uint8_t { K_GEAR, K_RADAR, K_SPEEDCAM, K_PLATE };
enum Conf : uint8_t { C_MAYBE = 1, C_LIKELY = 2 };

struct Sig { uint8_t p[4]; uint8_t bits; Kind kind; Conf conf; const char* name; };

constexpr Sig SIGS[] = {
  {{0x00, 0x25, 0xDF, 0x00}, 24, K_GEAR,     C_LIKELY, "AXON BODYCAM/TASER"},
  {{0x00, 0x1D, 0x96, 0x00}, 24, K_GEAR,     C_LIKELY, "WATCHGUARD VIDEO"},
  {{0x00, 0x23, 0xBD, 0x00}, 24, K_GEAR,     C_LIKELY, "DIGITAL ALLY CAM"},
  {{0x00, 0x09, 0xBC, 0x00}, 24, K_GEAR,     C_LIKELY, "UTILITY BODYWORN"},
  {{0x00, 0x16, 0xED, 0x00}, 24, K_GEAR,     C_LIKELY, "UTILITY BODYWORN"},
  {{0x48, 0x46, 0x8D, 0x00}, 24, K_GEAR,     C_LIKELY, "ZEPCAM BODYCAM"},
  {{0x38, 0x73, 0xEA, 0x00}, 28, K_GEAR,     C_LIKELY, "L3 MOBILE-VISION"},
  {{0x1C, 0x82, 0x59, 0xD0}, 28, K_RADAR,    C_LIKELY, "STALKER RADAR UNIT"},
  {{0x58, 0xE8, 0x76, 0xC0}, 28, K_RADAR,    C_LIKELY, "KUSTOM RADAR UNIT"},
  {{0x00, 0x18, 0x29, 0x00}, 24, K_SPEEDCAM, C_LIKELY, "GATSO SPEED CAM"},
  {{0x00, 0x30, 0x7E, 0x00}, 24, K_SPEEDCAM, C_LIKELY, "REDFLEX SPEED CAM"},
  {{0x98, 0x6D, 0x35, 0x60}, 28, K_SPEEDCAM, C_LIKELY, "VITRONIC SPEED CAM"},
  {{0xB4, 0x1E, 0x52, 0x00}, 24, K_PLATE,    C_LIKELY, "FLOCK PLATE CAM"},
  // Makers that also sell plenty of non-police equipment.
  {{0x00, 0x04, 0x4C, 0x00}, 24, K_SPEEDCAM, C_MAYBE,  "JENOPTIK DEVICE"},
  {{0x00, 0x04, 0x7D, 0x00}, 24, K_GEAR,     C_MAYBE,  "MOTOROLA RADIO/CAM"},
  {{0x00, 0x18, 0x85, 0x00}, 24, K_GEAR,     C_MAYBE,  "MOTOROLA RADIO/CAM"},
  {{0x00, 0x1F, 0x92, 0x00}, 24, K_GEAR,     C_MAYBE,  "MOTOROLA RADIO/CAM"},
  {{0x4C, 0xCC, 0x34, 0x00}, 24, K_GEAR,     C_MAYBE,  "MOTOROLA RADIO/CAM"},
};
constexpr int SIG_N = sizeof(SIGS) / sizeof(SIGS[0]);
constexpr Sig SIG_FLOCK_BLE = {{0, 0, 0, 0}, 0, K_PLATE, C_LIKELY, "FLOCK BATTERY"};
constexpr Sig SIG_TEST = {{0, 0, 0, 0}, 0, K_GEAR, C_LIKELY, "TEST SIGNAL"};

// mac: as printed, first byte first. Random Bluetooth addresses say nothing
// about the maker, so the caller must only pass public ones.
inline const Sig* matchMac(const uint8_t* mac) {
  for (const Sig& s : SIGS)
    if (!memcmp(mac, s.p, 3) && (s.bits == 24 || (mac[3] & 0xF0) == s.p[3])) return &s;
  return nullptr;
}

// Flock Safety external battery: maker id 0x09C8 plus one of its known names.
// (The maker id alone is a common Bluetooth chip vendor, so it is not enough.)
inline const Sig* matchAdvert(const uint8_t* d, int len) {
  bool maker = false, named = false;
  for (int i = 0; i + 1 < len;) {
    const int l = d[i];
    if (!l || i + 1 + l > len) break;
    const uint8_t type = d[i + 1];
    const char* v = (const char*)d + i + 2;
    const int n = l - 1;
    if (type == 0xFF && n >= 2 && d[i + 2] == 0xC8 && d[i + 3] == 0x09) maker = true;
    if (type == 0x08 || type == 0x09) {
      auto digits = [&](int from) { for (int k = from; k < n; k++) if (v[k] < '0' || v[k] > '9') return false; return true; };
      named = (n == 14 && !memcmp(v, "FS Ext Battery", 14)) ||
              (n == 18 && !memcmp(v, "Penguin-", 8) && digits(8)) || (n == 10 && digits(0));
    }
    i += 1 + l;
  }
  return maker && named ? &SIG_FLOCK_BLE : nullptr;
}

// ---- what is around right now ------------------------------------------------
// Entries live in memory only and disappear on their own; addresses are kept
// just to count devices and are never shown, logged or saved.
struct Hit { const Sig* sig; uint8_t mac[6]; bool wifi; float rssi; int8_t peak; uint32_t seen; };
constexpr int HITS = 10;
constexpr uint32_t BLE_KEEP_MS = 20000, WIFI_KEEP_MS = 40000;

struct Tracker {
  Hit h[HITS]; int n = 0;
  uint32_t total = 0;          // separate detections since the screen opened

  void clear() { n = 0; total = 0; }

  // Returns true when this device was not on the list yet.
  bool add(const Sig* s, const uint8_t* mac, bool wifi, int rssi, uint32_t now) {
    if (!s) return false;
    for (int i = 0; i < n; i++)
      if (h[i].sig == s && !memcmp(h[i].mac, mac, 6)) {
        h[i].rssi += (rssi - h[i].rssi) * 0.4f;
        if (rssi > h[i].peak) h[i].peak = rssi;
        h[i].seen = now;
        return false;
      }
    int at = n;
    if (n == HITS) { at = 0; for (int i = 1; i < n; i++) if (better(h[at], h[i])) at = i; }
    else n++;
    h[at] = {s, {}, wifi, (float)rssi, (int8_t)rssi, now};
    memcpy(h[at].mac, mac, 6);
    total++;
    return true;
  }

  void expire(uint32_t now) {
    for (int i = 0; i < n;)
      if (now - h[i].seen > (h[i].wifi ? WIFI_KEEP_MS : BLE_KEEP_MS)) h[i] = h[--n];
      else i++;
    for (int i = 1; i < n; i++)      // surest and strongest first
      for (int j = i; j && better(h[j], h[j - 1]); j--) { Hit t = h[j]; h[j] = h[j - 1]; h[j - 1] = t; }
  }

  static bool better(const Hit& a, const Hit& b) {
    return a.sig->conf != b.sig->conf ? a.sig->conf > b.sig->conf : a.rssi > b.rssi;
  }
  int level() const { return n ? h[0].sig->conf : 0; }     // 0 clear, 1 maybe, 2 likely
};

inline int bars(float rssi, int count) {                   // -95 dBm: 1, -45 dBm: all
  int b = (int)lroundf((rssi + 95) / 50 * (count - 1)) + 1;
  return b < 1 ? 1 : b > count ? count : b;
}

// ---- speed cameras -----------------------------------------------------------
struct Cam { int32_t lat, lon; uint16_t kmh; bool own; };  // degrees x 1e6; kmh 0 = unknown

// "lat,lon[,km/h]" ; false for comments and anything that is not a position.
inline bool parseCam(const char* s, Cam& c) {
  char* e;
  const double la = strtod(s, &e);
  if (e == s || *e != ',') return false;
  s = e + 1;
  const double lo = strtod(s, &e);
  if (e == s || !(la >= -90 && la <= 90 && lo >= -180 && lo <= 180) || (la == 0 && lo == 0)) return false;
  long k = *e == ',' ? strtol(e + 1, nullptr, 10) : 0;
  if (k < 0 || k > 200) k = 0;
  c.lat = (int32_t)lround(la * 1e6); c.lon = (int32_t)lround(lo * 1e6); c.kmh = (uint16_t)k; c.own = false;
  return true;
}

// Metres and compass bearing from a to b; flat-earth, fine within ~50 km.
inline float distM(int32_t la, int32_t lo, int32_t lb, int32_t lob, float* bearing = nullptr) {
  int64_t dl = (int64_t)lob - lo;
  if (dl > 180000000) dl -= 360000000; else if (dl < -180000000) dl += 360000000;
  const float y = (float)(lb - la) * 0.111195f;
  const float x = (float)dl * 0.111195f * cosf((la / 2e6f + lb / 2e6f) * 0.0174533f);
  if (bearing) { float b = atan2f(x, y) * 57.29578f; *bearing = b < 0 ? b + 360 : b; }
  return sqrtf(x * x + y * y);
}

constexpr float LOAD_M = 15000, RELOAD_M = 7000;
constexpr int CAMS = 400;

struct Near { const Cam* cam; float dist; bool ahead; };

struct CamSet {
  Cam c[CAMS]; int n = 0; bool full = false;
  int32_t lat0 = 0, lon0 = 0;

  void begin(int32_t la, int32_t lo) { n = 0; full = false; lat0 = la; lon0 = lo; }
  bool covers(int32_t la, int32_t lo) const { return distM(lat0, lon0, la, lo) < RELOAD_M; }

  void offer(const Cam& k) {
    const float d = distM(lat0, lon0, k.lat, k.lon);
    if (d > LOAD_M) return;
    if (n < CAMS) { c[n++] = k; return; }
    full = true;                                           // keep the closest ones
    int far = 0; float fd = -1;
    for (int i = 0; i < n; i++) { const float e = distM(lat0, lon0, c[i].lat, c[i].lon); if (e > fd) { fd = e; far = i; } }
    if (d < fd) c[far] = k;
  }

  // Closest camera in front of the car; when standing still or slow the GPS
  // heading means nothing, so then simply the closest one.
  Near nearest(int32_t la, int32_t lo, float kmh, float course) const {
    Near best = {nullptr, 1e9f, false};
    for (int i = 0; i < n; i++) {
      float b; const float d = distM(la, lo, c[i].lat, c[i].lon, &b);
      float off = fabsf(b - course); if (off > 180) off = 360 - off;
      const bool moving = kmh >= 12, ahead = moving && (off < 40 || d < 30);
      if (moving && !ahead) continue;
      if (d < best.dist) best = {&c[i], d, ahead};
    }
    return best;
  }
};

// Reads the part of a camera list around one position, a little per call so the
// screen, GPS and touch keep running. A list whose first line starts with
// "#sorted" is ordered by latitude, so most of it can be skipped.
// F: Arduino's File (read, seek, size, available).
template <class F> struct Reader {
  F* f = nullptr; CamSet* set = nullptr;
  bool sorted = false; uint8_t len = 0; char line[64];

  bool getLine() {                            // false at the end of the file
    int n = 0, ch = -1; bool any = false;
    while (f->available() && (ch = f->read()) >= 0 && ch != '\n') { any = true; if (n < (int)sizeof(line) - 1) line[n++] = (char)ch; }
    line[n] = 0;
    return any || ch == '\n';
  }

  void start(F& file, CamSet& s) {
    f = &file; set = &s; len = 0;
    getLine();
    sorted = !strncmp(line, "#sorted", 7);
    uint32_t from = 0;
    if (sorted) {
      const int32_t want = s.lat0 - (int32_t)(LOAD_M / 0.111195f) - 100;
      uint32_t hi = f->size();
      while (hi - from > 512) {
        const uint32_t mid = from + (hi - from) / 2;
        f->seek(mid); getLine();              // the rest of a cut line
        Cam c; bool ok = false;
        while (!ok && getLine()) ok = parseCam(line, c);
        if (ok && c.lat < want) from = mid; else hi = mid;
      }
    }
    f->seek(from);
    if (from) getLine();
  }

  bool step() {                               // true when finished
    uint8_t buf[1024];
    const int n = f->read(buf, sizeof(buf));
    for (int i = 0; i < n; i++) {
      if (buf[i] != '\n') { if (len < sizeof(line) - 1) line[len++] = (char)buf[i]; }
      else if (take()) return true;
    }
    if (n > 0) return false;
    if (len) take();
    return true;
  }

  bool take() {                               // true: past the last useful line
    line[len] = 0; len = 0;
    Cam c; if (!parseCam(line, c)) return false;
    set->offer(c);
    return sorted && c.lat > set->lat0 + (int32_t)(LOAD_M / 0.111195f) + 100;
  }
};

// Warn about 20 seconds before the camera, never later than 300 m.
inline float warnM(float kmh) { const float d = kmh / 3.6f * 20; return d < 300 ? 300 : d > 1000 ? 1000 : d; }

}  // namespace police
