#pragma once
// Police Detector: the drawing, 240 x 234 pixels. G is TFT_eSprite on the
// device and a small stand-in on a computer (tools/police_test).
#include "SharkPoliceCore.h"

namespace police {

constexpr int VW = 240, VH = 234;

struct Palette { uint16_t accent, dim, content, label, grey, edge, surface, warn, danger; };

enum CamFile : uint8_t { F_NONE, F_LOADING, F_READY };

struct Status {
  bool ble, wifi;              // which radio is listening right now
  bool ble_ok;
  bool gps, fix; int sats;
  float kmh;
  CamFile file; int cams;
  Near near;
  bool test;
  const char* note;            // short message, or nullptr
};

template <class G> struct View {
  G& g; const Palette& c;

  void text(const char* s, int x, int y, int font, uint16_t col, uint8_t datum = 0, uint16_t bg = 0) {
    g.setTextDatum(datum); g.setTextColor(col, bg); g.drawString(s, x, y, font); g.setTextDatum(0);
  }

  static bool camAlert(const Status& s) { return s.near.cam && s.near.ahead && s.near.dist <= warnM(s.kmh); }

  void draw(const Tracker& t, const Status& s, uint32_t now) {
    char b[40];
    const bool blink = (now / 250) & 1;
    const int lv = t.level();

    // Radios
    text("BT", 6, 2, 1, !s.ble_ok ? c.danger : s.ble ? c.accent : c.dim);
    text("WIFI", 26, 2, 1, s.wifi ? c.accent : c.dim);
    if (!s.gps) snprintf(b, sizeof(b), "NO GPS"); else snprintf(b, sizeof(b), "%s %d SAT", s.fix ? "GPS" : "GPS SEARCH", s.sats);
    text(b, VW - 6, 2, 1, s.fix ? c.accent : c.warn, 2);
    if (s.test) text("TEST - NOT REAL", 118, 6, 1, c.warn, 4);

    // Verdict
    const uint16_t hot = lv == 2 ? c.danger : c.warn;
    const uint16_t bg = lv && blink ? hot : c.surface;
    const uint16_t fg = lv ? (blink ? 0x0000 : hot) : c.accent;
    g.fillRect(6, 14, 228, 40, bg);
    g.drawRect(6, 14, 228, 40, lv ? hot : c.edge);
    static const char* const WHAT[] = {"POLICE GEAR", "POLICE RADAR UNIT", "SPEED CAMERA", "PLATE CAMERA"};
    if (!lv) snprintf(b, sizeof(b), "ALL QUIET");
    else snprintf(b, sizeof(b), "%s%s", lv == 1 ? "MAYBE " : "", WHAT[t.h[0].sig->kind]);
    text(b, 120, 27, 2, fg, 4, bg);
    text(s.note ? s.note : lv == 2 ? "NEARBY" : lv ? "maker also sells to others" : "listening for known equipment",
         120, 45, 1, lv ? fg : c.label, 4, bg);

    // Strength, like the lights on a radar detector
    const int on = lv ? bars(t.h[0].rssi, 12) : 0;
    for (int i = 0; i < 12; i++)
      g.fillRect(6 + i * 19, 60, 17, 10, i >= on ? c.edge : i < 5 ? c.accent : i < 9 ? c.warn : c.danger);

    // Devices
    for (int i = 0; i < 3; i++) {
      const int y = 78 + i * 20;
      if (i >= t.n) { if (!i) text("no known police equipment", 6, y + 4, 1, c.grey); continue; }
      const Hit& h = t.h[i];
      text(h.sig->name, 6, y, 2, h.sig->conf == 2 ? c.content : c.label);
      snprintf(b, sizeof(b), "%s %d", h.wifi ? "WIFI" : "BT", (int)h.rssi);
      text(b, VW - 6, y + 4, 1, c.grey, 2);
    }
    if (t.n > 3) { snprintf(b, sizeof(b), "+%d more", t.n - 3); text(b, VW - 6, 136, 1, c.grey, 2); }

    camera(s, blink);
    text("BT + WIFI + GPS. CANNOT HEAR RADAR GUNS", 120, 228, 1, c.grey, 4);
  }

  void camera(const Status& s, bool blink) {
    char b[40];
    const int y = 146;
    const bool alert = camAlert(s);
    const Cam* k = s.near.cam;
    const bool over = alert && k->kmh && s.kmh > k->kmh + 2;
    const uint16_t col = over ? c.danger : alert ? c.warn : c.edge;
    g.fillRect(6, y, 228, 74, c.surface);
    g.drawRect(6, y, 228, 74, col);
    if (alert && blink) g.drawRect(7, y + 1, 226, 72, col);
    text(over ? "SLOW DOWN - CAMERA" : alert ? (k->own ? "YOUR SPOT AHEAD" : "SPEED CAMERA AHEAD") : k && k->own ? "YOUR SPOT" : "SPEED CAMERAS", 12, y + 5, 1, alert ? col : c.grey, 0, c.surface);

    const char* why = !s.gps ? "no GPS module" : !s.fix ? "waiting for GPS" : s.file == F_LOADING ? "reading camera list" : nullptr;
    if (!why && !k) {
      if (s.file == F_NONE && !s.cams) why = "no list on SD card";
      else { snprintf(b, sizeof(b), s.cams ? "none ahead (%d in area)" : "none within 15 km", s.cams); why = b; }
    }
    if (why) text(why, 12, y + 28, 2, c.label, 0, c.surface);
    else {
      char d[16];
      if (s.near.dist < 1000) snprintf(d, sizeof(d), "%d m", (int)(s.near.dist / 10) * 10);
      else snprintf(d, sizeof(d), "%.1f km", s.near.dist / 1000);
      g.setTextSize(2);
      text(d, 12, y + 18, 2, alert ? col : c.content, 0, c.surface);
      g.setTextSize(1);
      // Limit sign
      g.fillCircle(202, y + 37, 27, c.danger); g.fillCircle(202, y + 37, 21, 0xFFFF);
      if (k->kmh) snprintf(d, sizeof(d), "%d", k->kmh); else snprintf(d, sizeof(d), "?");
      text(d, 202, y + 37, 2, 0x0000, 4, 0xFFFF);
    }
    if (s.fix) {
      snprintf(b, sizeof(b), "YOU %d km/h", (int)lroundf(s.kmh));
      text(b, 12, y + 54, 2, over ? c.danger : c.content, 0, c.surface);
    }
  }
};

}  // namespace police
