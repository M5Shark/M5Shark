#pragma once
// Wi-Fi Sensing: the drawing of every view, 240 x 234 pixels. G is TFT_eSprite
// on the device and a small stand-in on a computer (tools/wifi_sense_test).
#include <stdio.h>
#include "SharkSenseCore.h"

namespace sense {

constexpr int VW = 240, VH = 234;
constexpr int TAB_Y = 158, TAB_H = 22;      // body view: MESH / SKELETON / POINTS

enum View : uint8_t { V_BODY, V_BREATH, V_WAVES, V_HEAT, V_BARS, V_COUNT };
enum BodyStyle : uint8_t { B_MESH, B_SKEL, B_POINTS };

struct Palette { uint16_t accent, soft, dim, content, label, grey, edge, surface, warn, danger; };
struct Link { int channel; int rssi; int fps; };

inline uint16_t mix(uint16_t a, uint16_t b, int t) {   // t 0..255: a -> b
  auto ch = [&](int sh, int m) { const int x = (a >> sh) & m, y = (b >> sh) & m; return (x + (y - x) * t / 255) << sh; };
  return (uint16_t)(ch(11, 31) | ch(5, 63) | ch(0, 31));
}

inline const char* stateName(State s) {
  switch (s) {
    case ST_WAIT:   return "NO SIGNAL";
    case ST_CAL:    return "LEARNING";
    case ST_CLEAR:  return "NO MOTION";
    case ST_BREATH: return "BREATHING";
    case ST_MOVE:   return "MOVING";
    default:        return "WALKING";
  }
}

template <class G> struct Views {
  G& g; const Palette& c; const Engine& e;

  void text(const char* s, int x, int y, int font, uint16_t col, uint8_t datum = 0, uint16_t bg = 0) {
    g.setTextDatum(datum); g.setTextColor(col, bg); g.drawString(s, x, y, font); g.setTextDatum(0);
  }

  void linkLine(const Link& l, const char* right) {
    char b[48];
    snprintf(b, sizeof(b), "%s CH%d  %ddBm  %d/s", l.channel > 14 ? "5GHz" : "2.4GHz", l.channel, l.rssi, l.fps);
    text(b, 6, 2, 1, c.grey);
    if (right) text(right, VW - 6, 2, 1, c.grey, 2);
  }

  // Shown on top of every view until there is something to say.
  bool notReady(uint32_t now) {
    if (e.state != ST_WAIT && e.state != ST_CAL) return false;
    const int y = 62;
    g.fillRect(20, y, 200, 74, c.surface);
    g.drawRect(20, y, 200, 74, c.accent);
    if (e.state == ST_WAIT) {
      text("WAITING FOR ROUTER", 120, y + 24, 2, c.warn, 4, c.surface);
      text("no signal data yet", 120, y + 50, 1, c.label, 4, c.surface);
    } else {
      text("LEARNING THE ROOM", 120, y + 18, 2, c.content, 4, c.surface);
      text("put it down, nobody moving", 120, y + 38, 1, c.label, 4, c.surface);
      g.drawRect(36, y + 52, 168, 10, c.edge);
      g.fillRect(38, y + 54, 164 * e.calPercent(now) / 100, 6, c.accent);
    }
    return true;
  }

  void stateBar(int y) {
    const bool on = e.state >= ST_BREATH;
    const uint16_t bg = e.state == ST_WALK ? c.warn : on ? c.accent : c.surface;
    g.fillRoundRect(6, y, 112, 28, 3, bg);
    if (!on) g.drawRoundRect(6, y, 112, 28, 3, c.edge);
    text(stateName(e.state), 62, y + 14, 2, on ? 0x0000 : c.label, 4, bg);
    g.drawRoundRect(122, y, 112, 28, 3, c.edge);
    text("MOTION", 128, y + 5, 1, c.grey);
    char b[8]; snprintf(b, sizeof(b), "%d%%", e.level);
    text(b, 229, y + 5, 1, c.content, 2);
    for (int i = 0; i < 17; i++)
      g.fillRect(128 + i * 6, y + 17, 4, 6, i * 100 / 17 < e.level ? (i * 100 / 17 >= 20 ? c.content : c.soft) : c.edge);
  }

  // ------------------------------------------------------------------ body
  struct P3 { float x, y, z; };
  struct P2 { int16_t x, y; float d; };
  float cy = 1, sy = 0;

  void setYaw(float a) { cy = cosf(a); sy = sinf(a); }

  P2 proj(const P3& p) const {
    const float x = p.x * cy + p.z * sy, z = p.z * cy - p.x * sy;
    const float zz = z * 0.966f + (p.y - 0.9f) * 0.259f, yy = (p.y - 0.9f) * 0.966f - z * 0.259f;  // 15 deg down
    const float f = 300.0f / (4.2f - zz);
    return {(int16_t)(120 + x * f), (int16_t)(84 - yy * f), zz};
  }
  void line3(const P3& a, const P3& b, uint16_t col) {
    const P2 p = proj(a), q = proj(b); g.drawLine(p.x, p.y, q.x, q.y, col);
  }

  // Tapered tube between two joints, drawn as rings plus long lines.
  void tube(const P3& a, const P3& b, float ax, float az, float bx, float bz, int rings, bool points, float bulge = 0) {
    const int SEG = 8;
    static const float C[SEG] = {1, .707f, 0, -.707f, -1, -.707f, 0, .707f};
    static const float S[SEG] = {0, .707f, 1, .707f, 0, -.707f, -1, -.707f};
    const float dy = b.y - a.y, dz = b.z - a.z, len = sqrtf(dy * dy + dz * dz) + 1e-4f;
    const float vy = -dz / len, vz = dy / len;           // ring axis at right angles to the limb
    P2 prev[SEG];
    for (int r = 0; r <= rings; r++) {
      const float t = (float)r / rings, k = 1 + bulge * 4 * t * (1 - t);
      const float rx = (ax + (bx - ax) * t) * k, rz = (az + (bz - az) * t) * k;
      const P3 m = {a.x + (b.x - a.x) * t, a.y + dy * t, a.z + dz * t};
      const float md = proj(m).d;
      P2 q[SEG];
      for (int i = 0; i < SEG; i++) q[i] = proj({m.x + C[i] * rx, m.y + S[i] * rz * vy, m.z + S[i] * rz * vz});
      for (int i = 0; i < SEG; i++) {
        const P2& n = q[(i + 1) % SEG];
        const bool front = (q[i].d + n.d) * 0.5f >= md;
        if (points) { g.drawPixel(q[i].x, q[i].y, front ? c.content : c.dim); continue; }
        if (!front) continue;                            // hidden side
        g.drawLine(q[i].x, q[i].y, n.x, n.y, c.accent);
        if (r) g.drawLine(prev[i].x, prev[i].y, q[i].x, q[i].y, c.dim);
      }
      memcpy(prev, q, sizeof(q));
    }
  }

  // phase: walk cycle; amp 0 = standing, 0.3 = shifting about, 1 = walking.
  void figure(float phase, float amp, float chest, BodyStyle style) {
    const float hip = 0.92f - 0.02f * amp * fabsf(sinf(phase));
    P3 J[17];   // 0 head 1 neck 2 chest 3 belly 4 pelvis, then L/R: shoulder elbow hand hip knee foot
    J[0] = {0, hip + 0.70f, 0.02f}; J[1] = {0, hip + 0.54f, 0};
    J[2] = {0, hip + 0.38f, 0};     J[3] = {0, hip + 0.18f, 0}; J[4] = {0, hip, 0};
    for (int s = 0; s < 2; s++) {
      const float side = s ? 1.0f : -1.0f, ph = phase + (s ? 3.14159f : 0);
      const float leg = 0.50f * amp * sinf(ph), knee = 0.08f + 0.75f * amp * (cosf(ph) > 0 ? cosf(ph) : 0);
      const float arm = -0.55f * amp * sinf(ph), elbow = 0.15f + 0.45f * amp;
      const int o = 5 + s * 6;
      J[o]     = {side * 0.20f, hip + 0.48f, 0};
      J[o + 1] = {side * 0.25f, J[o].y - 0.28f * cosf(arm), 0.28f * sinf(arm)};
      J[o + 2] = {side * 0.26f, J[o + 1].y - 0.26f * cosf(arm + elbow), J[o + 1].z + 0.26f * sinf(arm + elbow)};
      J[o + 3] = {side * 0.09f, hip - 0.02f, 0};
      J[o + 4] = {side * 0.10f, J[o + 3].y - 0.43f * cosf(leg), 0.43f * sinf(leg)};
      J[o + 5] = {side * 0.10f, J[o + 4].y - 0.43f * cosf(leg - knee), J[o + 4].z + 0.43f * sinf(leg - knee)};
    }
    if (style == B_SKEL) {
      static const uint8_t bone[16][2] = {{0,1},{1,2},{2,3},{3,4},{1,5},{5,6},{6,7},{4,8},{8,9},{9,10},
                                          {1,11},{11,12},{12,13},{4,14},{14,15},{15,16}};
      for (auto& b : bone) {
        const P2 p = proj(J[b[0]]), q = proj(J[b[1]]);
        g.drawLine(p.x, p.y, q.x, q.y, c.accent); g.drawLine(p.x + 1, p.y, q.x + 1, q.y, c.accent);
      }
      for (int i = 1; i < 17; i++) { const P2 p = proj(J[i]); g.fillCircle(p.x, p.y, 2, c.content); }
      const P2 h = proj(J[0]); g.drawCircle(h.x, h.y, 9, c.content);
      return;
    }
    const bool pt = style == B_POINTS;
    const float ch = 1 + chest;
    for (int s = 0; s < 2; s++) {
      const int o = 5 + s * 6;
      tube(J[o + 3], J[o + 4], .080f, .085f, .052f, .055f, pt ? 9 : 6, pt);
      tube(J[o + 4], J[o + 5], .055f, .060f, .032f, .035f, pt ? 9 : 6, pt, .12f);
      tube(J[o], J[o + 1], .050f, .050f, .038f, .038f, pt ? 7 : 4, pt);
      tube(J[o + 1], J[o + 2], .038f, .038f, .024f, .026f, pt ? 7 : 4, pt);
      const P3 toe = {J[o + 5].x, J[o + 5].y - .02f, J[o + 5].z + .14f};
      line3(J[o + 5], toe, c.accent);
    }
    tube({0, hip - 0.06f, 0}, J[3], .150f, .100f, .130f, .085f, pt ? 7 : 4, pt);
    tube(J[3], {0, hip + 0.50f, 0}, .130f, .085f, .175f * ch, .110f * ch, pt ? 10 : 7, pt, .10f);
    tube({0, hip + 0.50f, 0}, {0, hip + 0.58f, 0}, .100f, .070f, .048f, .050f, 2, pt);
    tube({0, hip + 0.58f, .01f}, {0, hip + 0.82f, .02f}, .045f, .055f, .040f, .050f, pt ? 9 : 6, pt, .85f);
  }

  void body(const Link& l, float yaw, float phase, float amp, float chest, BodyStyle style, uint32_t now) {
    linkLine(l, "DRAG TO TURN");
    setYaw(yaw);
    for (int i = -3; i <= 3; i++) {
      const float p = i * 0.42f;
      line3({p, 0, -1.26f}, {p, 0, 1.26f}, c.edge); line3({-1.26f, 0, p}, {1.26f, 0, p}, c.edge);
    }
    if (!notReady(now)) {
      if (e.state == ST_CLEAR) {
        text("nobody noticed", 120, 74, 2, c.label, 4);
        text("someone very still can be missed", 120, 92, 1, c.grey, 4);
      } else {
        P2 pr{};
        for (int i = 0; i <= 16; i++) {
          const float a = i * 0.3927f; const P2 q = proj({0.36f * cosf(a), 0, 0.36f * sinf(a)});
          if (i) g.drawLine(pr.x, pr.y, q.x, q.y, c.soft);
          pr = q;
        }
        figure(phase, amp, chest, style);
        if (e.state == ST_BREATH) {
          char b[16]; snprintf(b, sizeof(b), "%.0f / min", e.bpm);
          text(b, VW - 6, 14, 2, c.content, 2);
        }
      }
    }
    static const char* const tab[3] = {"MESH", "SKELETON", "POINTS"};
    g.fillRect(0, TAB_Y - 2, VW, VH - TAB_Y + 2, 0x0000);
    g.drawRoundRect(6, TAB_Y, 228, TAB_H, 3, c.edge);
    for (int i = 0; i < 3; i++) {
      if (i == style) g.fillRoundRect(7 + i * 76, TAB_Y + 1, 74, TAB_H - 2, 3, c.accent);
      text(tab[i], 44 + i * 76, TAB_Y + 11, 2, i == style ? 0x0000 : c.label, 4, i == style ? c.accent : 0x0000);
    }
    stateBar(186);
    text("Shows motion, not a real pose", 120, 226, 1, c.grey, 4);
  }

  // ------------------------------------------------------------- breathing
  void breathing(const Link& l, float pulse, uint32_t now) {
    linkLine(l, "HOLD STILL");
    const bool ok = e.state == ST_BREATH;
    const int cx = 66, cy0 = 76, r = 24 + (int)(pulse * 9);
    for (int i = 0; i < 32; i++) {
      const float a = i * 0.19635f, ca = cosf(a), sa = sinf(a);
      const int r0 = r + 5, r1 = r + 11 + (ok ? (int)(pulse * 6) : 0);
      g.drawLine(cx + (int)(ca * r0), cy0 + (int)(sa * r0), cx + (int)(ca * r1), cy0 + (int)(sa * r1), ok ? c.accent : c.edge);
    }
    if (ok) g.fillCircle(cx, cy0, r, c.dim);
    g.drawCircle(cx, cy0, r, ok ? c.content : c.edge);
    char b[24];
    if (ok) snprintf(b, sizeof(b), "%.0f", e.bpm); else snprintf(b, sizeof(b), "--");
    g.setTextSize(3); text(b, 178, 58, 2, ok ? c.content : c.dim, 4); g.setTextSize(1);
    text("breaths / min", 178, 92, 2, c.label, 4);
    if (ok) { snprintf(b, sizeof(b), "signal quality %d%%", e.bpm_quality); text(b, 178, 108, 1, c.grey, 4); }

    g.drawRect(6, 126, 228, 54, c.edge);
    for (int x = 10; x < 232; x += 6) g.drawPixel(x, 153, c.edge);
    for (int i = 1; i < e.br_trace_n; i++)
      g.drawLine(8 + (i - 1) * 223 / (BR_N - 1), 153 - (int)(e.br_trace[i - 1] * 23),
                 8 + i * 223 / (BR_N - 1), 153 - (int)(e.br_trace[i] * 23), ok ? c.accent : c.soft);
    if (!e.br_trace_n && e.state >= ST_CLEAR) {
      if (e.state >= ST_MOVE) snprintf(b, sizeof(b), "movement: starting over");
      else snprintf(b, sizeof(b), "listening %d / %d s", e.br_n * BR_RATE_MS / 1000, BR_MIN * BR_RATE_MS / 1000);
      text(b, 120, 153, 2, c.label, 4);
    }
    stateBar(186);
    text("Estimate only. Not a medical device", 120, 226, 1, c.grey, 4);
    notReady(now);
  }

  // ---------------------------------------------------------- raw CSI views
  const int8_t* row(int age) const { return e.hist[(e.hist_head - 1 - age + 2 * HIST) % HIST]; }

  void waves(const Link& l, uint32_t now) {
    linkLine(l, "52 CHANNELS");
    const int R = 15;
    for (int r = R - 1; r >= 0; r--) {                   // back to front, newest in front
      const int8_t* h = row(r * 2);
      const int inset = r * 2, w = VW - 16 - inset * 2, y = 172 - r * 9;
      const uint16_t col = mix(c.content, c.dim, r * 255 / (R - 1));
      int px = 0, py = 0;
      for (int k = 0; k < SUBS; k++) {
        const int x = 8 + inset + k * w / (SUBS - 1);
        int v = h[k] * 40 / (50 + (h[k] < 0 ? -h[k] : h[k]));   // squeeze, never clip
        if (v < -12) v = -12;
        if (k) {
          for (int xx = px; xx < x; xx++) {              // black skirt hides the rows behind
            const int yy = py + (y - v - py) * (xx - px) / (x - px);
            g.drawFastVLine(xx, yy, y + 10 - yy > 0 ? y + 10 - yy : 1, 0x0000);
          }
          g.drawLine(px, py, x, y - v, col);
        }
        px = x; py = y - v;
      }
    }
    stateBar(196);
    notReady(now);
  }

  void heat(const Link& l, uint32_t now) {
    linkLine(l, "NEWEST ON TOP");
    for (int r = 0; r < 44; r++) {
      const int8_t* h = row(r);
      for (int k = 0; k < SUBS; k++) {
        int v = (h[k] < 0 ? -h[k] : h[k]) * 6;
        if (v > 510) v = 510;
        const uint16_t col = v < 255 ? mix(0x0000, h[k] < 0 ? c.soft : c.accent, v) : mix(c.accent, c.content, v - 255);
        g.fillRect(16 + k * 4, 14 + r * 4, 4, 4, col);
      }
    }
    stateBar(196);
    notReady(now);
  }

  void bars(const Link& l, uint32_t now) {
    linkLine(l, "NOW / AVERAGE");
    for (int k = 0; k < SUBS; k++) {
      int h = (int)(e.fast[k] * 76), a = (int)(e.slow[k] * 76);
      if (h > 168) h = 168;
      if (a > 168) a = 168;
      g.fillRect(16 + k * 4, 188 - h, 3, h, c.dim);
      g.fillRect(16 + k * 4, 188 - h, 3, 2, c.accent);
      g.drawFastHLine(16 + k * 4, 188 - a, 3, c.content);
    }
    g.drawFastHLine(14, 189, 212, c.edge);
    stateBar(196);
    notReady(now);
  }
};

}  // namespace sense
