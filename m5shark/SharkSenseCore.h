#pragma once
// Wi-Fi Sensing: signal processing (no Arduino dependencies, so it also builds
// on a computer; see tools/wifi_sense_test).
//
// Input: one amplitude vector per Wi-Fi frame from the joined access point
// (CSI = how strongly each of the 52 subcarriers arrived). People change the
// reflections in a room, which changes the SHAPE of that vector.
//
//   motion     how much the shape changes from one frame to the next; breathing
//              changes it 5-10 times more slowly than even a small movement
//   walking    the shape is completely different every frame (fast movement)
//   breathing  a steady 6-36 per minute rhythm in the shape while nobody moves
//
// What it can NOT do: one receiver with one antenna cannot tell where a person
// is, how fast they go, how many there are, or what pose they hold.
#include <stdint.h>
#include <string.h>
#include <math.h>

namespace sense {

constexpr int SUBS = 52;            // subcarriers kept per frame
constexpr int HIST = 46;            // rows of history for the waves / heatmap
constexpr int BR_RATE_MS = 200;     // breathing samples: 5 per second
constexpr int BR_N = 150;           // 30 s window
constexpr int BR_MIN = 100;         // first estimate after 20 s
constexpr int BPM_LO = 6, BPM_HI = 36;
constexpr uint32_t SETTLE_MS = 2000, CAL_MS = 10000;

enum State : uint8_t { ST_WAIT, ST_CAL, ST_CLEAR, ST_BREATH, ST_MOVE, ST_WALK };

inline uint32_t isqrt32(uint32_t v) {
  uint32_t r = 0, b = 1UL << 30;
  while (b > v) b >>= 2;
  while (b) {
    if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
    else r >>= 1;
    b >>= 2;
  }
  return r;
}

// Scales the amplitudes so their mean is 1024. False when there is no signal.
inline bool scaleShape(const uint32_t* amp, uint16_t* out) {
  uint32_t sum = 0;
  for (int k = 0; k < SUBS; k++) sum += amp[k];
  if (sum < SUBS * 8) return false;
  for (int k = 0; k < SUBS; k++) {
    const uint32_t s = (amp[k] * 1024u) / (sum / SUBS);
    out[k] = s > 8191 ? 8191 : (uint16_t)s;
  }
  return true;
}

// ESP32-C5 with acquire_csi_force_lltf: every value is a 12-bit signed number
// in a little-endian 16-bit word, two words per subcarrier, plus 2 spare bytes
// at the end (same decoding as Espressif's esp-csi csi_recv_router example).
// Writes SUBS amplitudes scaled so their mean is 1024, which removes the
// receiver's per-frame gain changes. Integer only: runs in the Wi-Fi task.
inline bool decodeLltf12(const int8_t* buf, uint16_t len, bool first_bad, uint16_t* out) {
  if (!buf || len < 2 + 4 * 32) return false;
  const int n = (len - 2) / 4;
  auto w = [&](int i) -> int32_t {
    const uint16_t u = (uint16_t)((uint8_t)buf[2 * i] | ((uint16_t)(uint8_t)buf[2 * i + 1] << 8));
    const int32_t v = u & 0x0FFF;
    return (v & 0x800) ? v - 0x1000 : v;
  };
  uint32_t amp[SUBS];
  for (int k = 0; k < SUBS; k++) {
    int i = (n == SUBS + 1) ? (k < SUBS / 2 ? k : k + 1)   // 53 tones: skip the empty centre one
                            : k * n / SUBS;
    if (first_bad && i == 0) i = 1;                         // first 4 bytes are junk
    const int32_t a = w(2 * i), b = w(2 * i + 1);
    amp[k] = isqrt32((uint32_t)(a * a + b * b) << 4);       // 2 fractional bits
  }
  return scaleShape(amp, out);
}

// Chips and modes that deliver plain 8-bit pairs.
inline bool decode8(const int8_t* buf, uint16_t len, bool first_bad, uint16_t* out) {
  if (!buf || len < 2 * 32) return false;
  const int n = len / 2;
  uint32_t amp[SUBS];
  for (int k = 0; k < SUBS; k++) {
    int i = k * n / SUBS;
    if (first_bad && i < 2) i = 2;
    const int32_t a = buf[2 * i], b = buf[2 * i + 1];
    amp[k] = isqrt32((uint32_t)(a * a + b * b) << 8);
  }
  return scaleShape(amp, out);
}

// Mean squared difference between two shapes (1024 * 1024 = 100 %).
inline uint32_t shapeDiff2(const uint16_t* a, const uint16_t* b) {
  uint64_t s = 0;
  for (int k = 0; k < SUBS; k++) { const int32_t d = (int32_t)a[k] - b[k]; s += (uint32_t)(d * d); }
  return (uint32_t)(s / SUBS);
}

class Engine {
  public:
    // Results
    State    state = ST_WAIT;
    float    score = 0;             // motion energy / threshold (1 = detected)
    uint8_t  level = 0;             // 0-100 for the meter; 20 = threshold
    float    bpm = 0;               // 0 = no breathing rhythm found
    uint8_t  bpm_quality = 0;       // 0-100: share of the band in the peak
    uint32_t frames = 0;
    float    energy = 0, baseline = 0, threshold = 0;
    float    fast[SUBS], slow[SUBS];
    int8_t   hist[HIST][SUBS];      // newest row at hist_head - 1
    int      hist_head = 0;
    int      br_n = 0;              // breathing samples collected
    float    br_trace[BR_N];        // rhythm of the strongest subcarrier, -1..1
    int      br_trace_n = 0;
    // Analysis
    uint8_t  top_tone = 0;          // 1-52: subcarrier that changes most, 0 = none
    uint8_t  spread = 0;            // 0-100: share of subcarriers clearly above their quiet level
    uint8_t  speed_pct = 0;         // 0-100: how different each frame is from the last
    uint32_t state_since = 0;       // when the motion / no motion answer last changed

    void reset() { memset((void*)this, 0, sizeof(*this)); }

    void recalibrate(uint32_t now) {
      cal_start = now; cal_n = 0; cal_sum = cal_sq = cal_var = 0;
      memset(act_quiet, 0, sizeof(act_quiet)); top_tone = spread = speed_pct = 0; state_since = now;
      baseline = threshold = score = 0; level = 0;
      clearBreath();
      state = frames ? ST_CAL : ST_WAIT;
    }

    uint8_t calPercent(uint32_t now) const {
      if (state != ST_CAL) return 0;
      const uint32_t e = now - cal_start;
      return e >= CAL_MS ? 100 : (uint8_t)(e * 100 / CAL_MS);
    }

    void push(const uint16_t* q, uint32_t now) {
      if (!frames) {
        for (int k = 0; k < SUBS; k++) fast[k] = slow[k] = prev[k] = q[k] / 1024.0f;
        last_frame = last_hist = last_bin = now;
        frames = 1;
        recalibrate(now);
        return;
      }
      frames++;
      uint32_t dt = now - last_frame;
      last_frame = now;
      if (dt > 500) dt = 500;
      const float af = dt / (120.0f + dt), as = dt / (1500.0f + dt), ae = dt / (300.0f + dt);
      const bool row = now - last_hist >= 100;
      float dq = 0, vq = 0;
      for (int k = 0; k < SUBS; k++) {
        const float s = q[k] / 1024.0f;
        fast[k] += (s - fast[k]) * af;
        slow[k] += (s - slow[k]) * as;
        const float d = fast[k] - slow[k];
        const float j = s - prev[k], v = s - slow[k];
        act[k] += (j * j - act[k]) * ae;
        prev[k] = s;
        dq += j * j; vq += v * v;
        bin[k] += q[k];
        if (row) hist[hist_head][k] = (int8_t)(d > 0.4f ? 127 : d < -0.4f ? -127 : d * 317.0f);
      }
      bin_n++;
      diff2 += (dq / SUBS - diff2) * ae;
      var2  += (vq / SUBS - var2) * ae;
      energy = sqrtf(diff2);
      if (row) { last_hist = now; hist_head = (hist_head + 1) % HIST; }

      const bool was = moving();
      const State before = state;
      classify(now);
      if (was != moving() || before == ST_CAL) state_since = now;
      if (row) analyse();
      breathBin(now);
    }

    bool moving() const { return state == ST_MOVE || state == ST_WALK; }

    // Breathing-band signal of one subcarrier, age in 0.2 s samples, about -1..1.
    // Valid once br_trace_n > 0.
    float breathAt(int age, int k) const {
      if (age >= br_n || br_scale <= 0) return 0;
      const float v = br[(br_head - 1 - age + 2 * BR_N) % BR_N][k] - br_mean[k];
      return v / br_scale;
    }

    // Call every loop; notices when the access point goes quiet.
    void tick(uint32_t now) {
      if (frames && now - last_frame > 3000) {
        frames = 0; state = ST_WAIT; score = 0; level = 0;
        clearBreath();
      }
    }

    // Heavy step (about 100k float operations): call once a second.
    void estimateBreathing() {
      if (state != ST_CLEAR && state != ST_BREATH) return;
      if (br_n < BR_MIN) return;
      const int N = br_n, first = (br_head - br_n + BR_N) % BR_N;

      // Variance of every subcarrier after removing its straight-line drift.
      float var[SUBS], mean[SUBS], slope[SUBS];
      const float mid = (N - 1) * 0.5f, sxx = N * ((float)N * N - 1) / 12.0f;
      for (int k = 0; k < SUBS; k++) {
        float s = 0, sx = 0;
        for (int i = 0; i < N; i++) {
          const float v = br[(first + i) % BR_N][k];
          s += v; sx += v * (i - mid);
        }
        mean[k] = s / N; slope[k] = sx / sxx;
        float vv = 0;
        for (int i = 0; i < N; i++) {
          const float r = br[(first + i) % BR_N][k] - mean[k] - slope[k] * (i - mid);
          vv += r * r;
        }
        var[k] = vv;
      }

      constexpr int F = BPM_HI - BPM_LO + 1, TOP = 8;
      float P[F]; memset(P, 0, sizeof(P));
      int best = -1;
      static float x[BR_N];
      for (int t = 0; t < TOP; t++) {
        int m = 0;
        for (int k = 1; k < SUBS; k++) if (var[k] > var[m]) m = k;
        if (var[m] <= 0) break;
        const float norm = 1.0f / var[m];
        var[m] = -1;
        if (t == 0) best = m;
        for (int i = 0; i < N; i++) {
          const float hann = 0.5f - 0.5f * cosf(6.2831853f * i / (N - 1));
          x[i] = (br[(first + i) % BR_N][m] - mean[m] - slope[m] * (i - mid)) * hann;
        }
        for (int f = 0; f < F; f++) {       // Goertzel per candidate rate
          const float c = 2.0f * cosf(6.2831853f * (BPM_LO + f) / 60.0f * BR_RATE_MS / 1000.0f);
          float s1 = 0, s2 = 0;
          for (int i = 0; i < N; i++) { const float s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
          P[f] += (s1 * s1 + s2 * s2 - c * s1 * s2) * norm;
        }
      }
      float tot = 0; int pk = 0;
      for (int f = 0; f < F; f++) { tot += P[f]; if (P[f] > P[pk]) pk = f; }
      float hit = 0, cand = 0;
      if (tot > 0 && pk > 0 && pk < F - 1) {   // a peak on the edge is drift, not a rhythm
        for (int f = pk - 2; f <= pk + 2; f++) if (f >= 0 && f < F) hit += P[f];
        hit /= tot;
        const float a = P[pk - 1], b = P[pk], c = P[pk + 1], den = a - 2 * b + c;
        cand = BPM_LO + pk + (den != 0 ? 0.5f * (a - c) / den : 0);
        // Share of all the change in those subcarriers that sits in the peak:
        // white noise spreads far outside the breathing band.
        const float strength = P[pk] / TOP / (N * 0.125f);   // 1 = a pure rhythm
        if (strength < 0.22f) hit = 0;
      }
      bpm_quality = (uint8_t)(hit * 100);
      if (hit >= 0.50f && (br_hits == 0 || fabsf(cand - br_last) <= 2.5f)) {
        br_last = cand;
        if (br_hits < 6) br_hits++;
      } else if (br_hits) br_hits--;
      if (br_hits >= 3) bpm = bpm > 0 ? bpm + (br_last - bpm) * 0.4f : br_last;
      else if (br_hits == 0) bpm = 0;

      // Trace for the screen.
      if (best >= 0) {
        float mx = 1e-6f, lp = 0;
        for (int i = 0; i < N; i++) {
          const float r = br[(first + i) % BR_N][best] - mean[best] - slope[best] * (i - mid);
          lp = i ? lp + (r - lp) * 0.45f : r;
          br_trace[i] = lp;
          if (fabsf(lp) > mx) mx = fabsf(lp);
        }
        for (int i = 0; i < N; i++) br_trace[i] /= mx;
        br_scale = mx;
        memcpy(br_mean, mean, sizeof(br_mean));
        br_trace_n = N;
      }
      state = bpm > 0 ? ST_BREATH : ST_CLEAR;
    }

  private:
    uint32_t last_frame, last_hist, last_bin, cal_start, last_motion, strong_since;
    uint32_t bin[SUBS]; int bin_n;
    float net_min, prev[SUBS], diff2, var2, base_var;
    int   cal_n; float cal_sum, cal_sq, cal_var;
    int16_t br[BR_N][SUBS]; int br_head;
    float br_last; int br_hits;
    float br_mean[SUBS], br_scale;
    float act[SUBS], act_quiet[SUBS];   // change per subcarrier, now and while learning

    void analyse() {
      if (state == ST_CAL || state == ST_WAIT) { top_tone = spread = speed_pct = 0; return; }
      int n = 0, top = -1; float best = 0;
      for (int k = 0; k < SUBS; k++) {
        const float d = act[k] - act_quiet[k];
        if (d > 3 * act_quiet[k] + 1e-4f) n++;
        if (d > best) { best = d; top = k; }
      }
      spread = (uint8_t)(n * 100 / SUBS);
      top_tone = moving() && top >= 0 ? top + 1 : 0;
      if (!moving()) speed_pct = 0;
    }

    void clearBreath() {
      br_n = br_head = br_hits = 0; bpm = 0; bpm_quality = 0; br_trace_n = 0;
    }

    // Smallest extra change (on top of the noise) that counts as movement.
    void setThreshold(float sd) {
      net_min = 0.022f;                                  // above calm breathing
      if (baseline * 0.45f > net_min) net_min = baseline * 0.45f;
      const float n = sqrtf((baseline + 6 * sd) * (baseline + 6 * sd) - baseline * baseline);
      if (n > net_min) net_min = n;
      threshold = sqrtf(baseline * baseline + net_min * net_min);
    }

    void classify(uint32_t now) {
      if (state == ST_CAL) {
        const uint32_t e = now - cal_start;
        if (e >= SETTLE_MS) { cal_n++; cal_sum += energy; cal_sq += energy * energy; cal_var += var2;
          for (int k = 0; k < SUBS; k++) act_quiet[k] += act[k]; }
        if (e < CAL_MS) return;
        if (cal_n < 30) { recalibrate(now); return; }   // too few frames to learn from
        baseline = cal_sum / cal_n;
        for (int k = 0; k < SUBS; k++) act_quiet[k] /= cal_n;
        base_var = cal_var / cal_n;
        const float v = cal_sq / cal_n - baseline * baseline;
        setThreshold(v > 0 ? sqrtf(v) : 0);
        state = ST_CLEAR; last_motion = now - 5000; strong_since = 0;
        return;
      }
      const float net2 = diff2 - baseline * baseline;
      score = net2 > 0 ? sqrtf(net2) / net_min : 0;
      // 1 = nothing in common with the previous frame, near 0 = slow change.
      const float v2 = var2 - base_var;
      const float speed = v2 > 0 && net2 > 0 ? net2 / (2 * v2) : 0;
      speed_pct = speed > 1 ? 100 : (uint8_t)(speed * 100);
      const float l = score * 20.0f;
      level = (uint8_t)(l > 100 ? 100 : l);
      if (score >= 1.0f) last_motion = now;
      if (score >= 1.5f && speed > 0.40f) { if (!strong_since) strong_since = now; }
      else if (score < 1.0f || speed < 0.30f) strong_since = 0;

      if (now - last_motion < 1200) {
        state = (strong_since && now - strong_since > 800) ? ST_WALK : ST_MOVE;
        clearBreath();
      } else {
        if (state == ST_MOVE || state == ST_WALK) state = ST_CLEAR;
        if (score < 0.6f) {                              // follow slow drift only
          baseline += (energy - baseline) * 0.0005f;
          base_var += (var2 - base_var) * 0.0005f;
          threshold = sqrtf(baseline * baseline + net_min * net_min);
        }
      }
    }

    void breathBin(uint32_t now) {
      if (now - last_bin < (uint32_t)BR_RATE_MS) return;
      int slots = (now - last_bin) / BR_RATE_MS;
      last_bin += slots * BR_RATE_MS;
      if (slots > 5) { clearBreath(); slots = 1; }       // hole in the data: start over
      if (state == ST_CLEAR || state == ST_BREATH) {
        while (slots--) {
          for (int k = 0; k < SUBS; k++) br[br_head][k] = (int16_t)(bin[k] * 4 / bin_n);
          br_head = (br_head + 1) % BR_N;
          if (br_n < BR_N) br_n++;
        }
      }
      memset(bin, 0, sizeof(bin)); bin_n = 0;
    }
};

}  // namespace sense
