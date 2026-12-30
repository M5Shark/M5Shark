#pragma once
// What the phone app may do and what it is told, free of Arduino so
// tools/phone_test and the app's link test can run it on a computer.
//
// The app is a remote for looking, listening and protecting. Everything that
// attacks, jams, fakes or types starts on the device only: runNode() refuses
// these tiles when the phone pressed them, and while one is open the phone gets
// neither the screen nor the touch.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace sharkphone {

static const char* const DEVICE_ONLY[] = {
  "Attacks", "Bluetooth Attacks", "Targets", "BadUSB Tools", "Set MACs",
  "WiFi Pranks", "Bluetooth Pranks", "Attack PIN", "Attack Cap",
  "Port Scan All", "Service Scans", "Exposed Services", "Web App Finder", "API Exposure Scan",
  "Police Detector",
};
inline bool deviceOnly(const char* tile) {
  size_t n = strlen(tile);
  while (n && tile[n - 1] == ' ') n--;
  for (const char* d : DEVICE_ONLY) if (strlen(d) == n && !strncmp(d, tile, n)) return true;
  return false;
}

enum Kind : uint8_t { NOTHING = 0, ATTACK, FAKE, SPAM, TRACKER, CAMERA, SKIMMER, NETWORK, CHECK };
inline const char* key(uint8_t k) {
  static const char* const n[] = {"", "attack", "fake", "spam", "tracker", "camera", "skimmer", "network", "check"};
  return k <= CHECK ? n[k] : "";
}

// Adds text to a fixed buffer as the inside of a JSON string. Names come from
// the air, so anything that is not plain text becomes '?'.
struct Text {
  char* p; size_t cap, n = 0;
  Text(char* b, size_t c) : p(b), cap(c) { if (cap) p[0] = 0; }
  void raw(const char* s) { while (*s && n + 1 < cap) p[n++] = *s++; if (cap) p[n] = 0; }
  void number(long v) { char b[16]; snprintf(b, sizeof(b), "%ld", v); raw(b); }
  void quoted(const char* s) {
    raw("\"");
    for (; *s; s++) { const char c[2] = {(uint8_t)*s < 32 || (uint8_t)*s > 126 ? '?' : *s, 0}; if (*s == '"' || *s == '\\') raw("\\"); raw(c); }
    raw("\"");
  }
};

// The last warnings, for the app to collect. `add` may run in a radio task.
struct Alert { uint16_t id = 0; uint8_t level = 0, kind = 0; char text[44] = ""; uint32_t at = 0; };
struct Alerts {
  static constexpr int KEEP = 12;
  static constexpr uint32_t AGAIN_MS = 600000;      // the same warning is not repeated sooner
  Alert a[KEEP];
  uint16_t last = 0;
  volatile bool fresh = false;                      // the phone has to be told
  bool add(uint8_t level, uint8_t kind, const char* text, uint32_t now) {
    for (auto& x : a) if (x.id && x.kind == kind && !strncmp(x.text, text, sizeof(x.text) - 1) && now - x.at < AGAIN_MS) return false;
    Alert& x = a[last % KEEP];
    x.level = level; x.kind = kind; x.at = now;
    strncpy(x.text, text, sizeof(x.text) - 1); x.text[sizeof(x.text) - 1] = 0;
    if (++last == 0) last = 1;
    x.id = last;
    fresh = true;
    return true;
  }
  // {"boot":7,"last":3,"alerts":[{"id":3,"level":2,"kind":"attack","text":"...","ago":4}]}
  size_t json(char* out, size_t cap, uint32_t boot, uint16_t since, uint32_t now) const {
    Text t(out, cap);
    t.raw("{\"boot\":"); t.number(boot); t.raw(",\"last\":"); t.number(last); t.raw(",\"alerts\":[");
    bool first = true;
    for (int i = KEEP - 1; i >= 0; i--) {           // oldest first
      if (last <= i) continue;
      const Alert& x = a[(last - 1 - i) % KEEP];
      if (!x.id || x.id <= since) continue;
      if (!first) t.raw(",");
      first = false;
      t.raw("{\"id\":"); t.number(x.id); t.raw(",\"level\":"); t.number(x.level); t.raw(",\"kind\":\""); t.raw(key(x.kind));
      t.raw("\",\"text\":"); t.quoted(x.text); t.raw(",\"ago\":"); t.number((now - x.at) / 1000); t.raw("}");
    }
    t.raw("]}");
    return t.n;
  }
};

// Safety Check: what was heard in one round, and what it means.
struct Heard {
  bool wifi = false, ble = false;                   // could it listen at all
  uint32_t kicks = 0, kicks_peak = 0;               // deauth packets, and the most in one second
  uint32_t late_names = 0;                          // access points that appeared after the first look round
  int twins = 0; char twin[33] = "";
  int spam_peak = 0;                                // popup senders in 5 seconds
  int trackers = 0; char tracker[24] = "";          // close by, away from their owner
  int cameras = 0;
  int skimmers = 0;
};
struct Finding { uint8_t kind = 0, level = 0; char text[44] = ""; };   // 0 nothing found, 1 look at it, 2 warning, 9 not checked
struct Check {
  enum State : uint8_t { NONE = 0, RUNNING, DONE } state = NONE;
  uint8_t left = 0;                                 // seconds
  uint16_t round = 0;
  Finding f[6];
  void judge(const Heard& h) {
    auto set = [&](int i, uint8_t kind, bool listened, uint8_t level, const char* text) {
      f[i].kind = kind; f[i].level = listened ? level : 9;
      snprintf(f[i].text, sizeof(f[i].text), "%s", !listened ? "Could not check" : level ? text : "Nothing found");
    };
    char b[44];
    snprintf(b, sizeof(b), "%lu packets that cut Wi-Fi", (unsigned long)h.kicks);
    set(0, ATTACK, h.wifi, h.kicks_peak >= 8 ? 2 : h.kicks >= 12 ? 1 : 0, b);
    if (h.twins == 1) snprintf(b, sizeof(b), "Open copy of %.28s", h.twin); else snprintf(b, sizeof(b), "%d open copies of networks", h.twins);
    if (!h.twins) snprintf(b, sizeof(b), "Many made-up networks");
    set(1, FAKE, h.wifi, h.twins || h.late_names > 60 ? 2 : 0, b);
    set(2, SPAM, h.ble, h.spam_peak > 8 ? 2 : 0, "Someone sends fake popups");
    if (h.trackers == 1) snprintf(b, sizeof(b), "%s close to you", h.tracker); else snprintf(b, sizeof(b), "%d trackers close to you", h.trackers);
    set(3, TRACKER, h.ble, h.trackers ? 1 : 0, b);
    snprintf(b, sizeof(b), h.cameras == 1 ? "%d possible Wi-Fi camera" : "%d possible Wi-Fi cameras", h.cameras);
    set(4, CAMERA, h.wifi, h.cameras ? 1 : 0, b);
    snprintf(b, sizeof(b), h.skimmers == 1 ? "%d radio often used in skimmers" : "%d radios often used in skimmers", h.skimmers);
    set(5, SKIMMER, h.ble, h.skimmers ? 1 : 0, b);
  }
  uint8_t worst() const { uint8_t w = 0; for (auto& x : f) if (x.level < 9 && x.level > w) w = x.level; return w; }
  int found() const { int n = 0; for (auto& x : f) n += x.level == 1 || x.level == 2; return n; }
  bool complete() const { for (auto& x : f) if (x.level == 9) return false; return true; }
  size_t json(char* out, size_t cap) const {
    Text t(out, cap);
    t.raw("{\"state\":"); t.number(state); t.raw(",\"left\":"); t.number(left); t.raw(",\"round\":"); t.number(round); t.raw(",\"items\":[");
    for (int i = 0; i < 6 && state != NONE; i++) {
      if (i) t.raw(",");
      t.raw("{\"kind\":\""); t.raw(key(f[i].kind)); t.raw("\",\"level\":"); t.number(f[i].level); t.raw(",\"text\":"); t.quoted(f[i].text); t.raw("}");
    }
    t.raw("]}");
    return t.n;
  }
};
}  // namespace sharkphone
