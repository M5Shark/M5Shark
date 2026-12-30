#include "SharkSense.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8)

#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include "ping/ping_sock.h"
#include "SharkTheme.h"
#include "SharkBands.h"
#include "Display.h"
#include "MenuFunctions.h"
#include "WiFiScan.h"
#include "SharkLink.h"
#include "SharkSenseView.h"
#ifdef HAS_BT
  #include <NimBLEDevice.h>
#endif

extern Display display_obj;
extern MenuFunctions menu_function_obj;
extern WiFiScan wifi_scan_obj;

SharkSense shark_sense_obj;

using namespace sense;

namespace {
  const int16_t BODY_Y = 46;                 // below the title, above the keys
  const uint32_t PING_MS = 50;

  // Frames go from the Wi-Fi task to the screen loop through a small ring.
  const uint8_t RING = 16;
  struct Slot { uint32_t ms; int8_t rssi; uint16_t a[SUBS]; };
  struct Shared {
    volatile uint8_t head, tail;
    uint8_t bssid[6];
    Slot slot[RING];
    Engine engine;
  };
  Shared* sh = nullptr;

  void csiCallback(void*, wifi_csi_info_t* d) {
    if (!sh || !d || !d->buf || memcmp(d->mac, sh->bssid, 6) != 0) return;
    const uint8_t next = (sh->head + 1) % RING;
    if (next == sh->tail) return;            // screen busy: drop this one
    Slot& s = sh->slot[sh->head];
    if (!decodeLltf12(d->buf, d->len, d->first_word_invalid, s.a)) return;
    s.ms = millis();
    s.rssi = d->rx_ctrl.rssi;
    __sync_synchronize();
    sh->head = next;
  }

  bool csiStart() {
    #if defined(CONFIG_SOC_WIFI_CSI_SUPPORT) && CONFIG_SOC_WIFI_CSI_SUPPORT && \
        defined(CONFIG_SOC_WIFI_MAC_VERSION_NUM) && CONFIG_SOC_WIFI_MAC_VERSION_NUM == 3
      // L-LTF only: every Wi-Fi generation sends it, so all frames have the
      // same 52 subcarriers whatever the router replies with.
      wifi_csi_config_t cfg = {};
      cfg.enable = 1;
      cfg.acquire_csi_legacy = 1;
      cfg.acquire_csi_force_lltf = 1;
      cfg.acquire_csi_ht20 = 1;
      cfg.acquire_csi_ht40 = 1;
      cfg.acquire_csi_vht = 1;
      cfg.acquire_csi_su = 1;
      return esp_wifi_set_csi_config(&cfg) == ESP_OK &&
             esp_wifi_set_csi_rx_cb(csiCallback, nullptr) == ESP_OK &&
             esp_wifi_set_csi(true) == ESP_OK;
    #else
      return false;
    #endif
  }

  void csiStop() {
    esp_wifi_set_csi(false);
    esp_wifi_set_csi_rx_cb(nullptr, nullptr);
    delay(30);
  }

  const char* const TITLE[V_COUNT] = {"WI-FI BODY", "BREATHING", "CSI WAVES", "CSI HEATMAP", "SUBCARRIERS"};

  void key(int16_t cx, const char* label, bool fill) {
    TFT_eSPI& tft = display_obj.tft;
    const uint16_t bg = fill ? WD_CYAN : WD_SURFACE;
    tft.fillRect(cx - 36, 285, 72, 34, bg);
    tft.drawRect(cx - 36, 285, 72, 34, WD_CYAN);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(fill ? TFT_BLACK : WD_CYAN, bg);
    tft.drawString(label, cx, 302, 2);
    tft.setTextDatum(TL_DATUM);
  }

  void chrome(uint8_t view) {
    TFT_eSPI& tft = display_obj.tft;
    tft.fillScreen(TFT_BLACK);
    menu_function_obj.drawStatusBar();
    const int16_t y0 = STATUS_BAR_WIDTH + 1;
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(WD_CYAN, TFT_BLACK);
    tft.drawString(TITLE[view], 6, y0 + 8, 2);
    tft.setTextDatum(TL_DATUM);
    tft.drawFastHLine(0, y0 + 16, tft.width(), WD_EDGE);
    tft.drawFastHLine(0, y0 + 16, 46, WD_CYAN);
    key(40, "BACK", false);
    key(120, "VIEW", true);
    key(200, "RELEARN", false);
  }

  void fail(uint8_t view, const char* l1, const char* l2) {
    TFT_eSPI& tft = display_obj.tft;
    chrome(view);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(WD_AMBER, TFT_BLACK); tft.drawString(l1, 120, 130, 2);
    tft.setTextColor(WD_GREY, TFT_BLACK);  tft.drawString(l2, 120, 154, 2);
    tft.setTextDatum(TL_DATUM);
    uint16_t x, y;
    while (display_obj.updateTouch(&x, &y, 350)) delay(10);
    for (;;) {
      if (display_obj.updateTouch(&x, &y, 350)) {
        while (display_obj.updateTouch(&x, &y, 350)) delay(10);
        return;
      }
      delay(20);
    }
  }
}

// Steady replies from the router give a steady stream of measurements.
// Wi-Fi power saving delays those replies, but it may only be switched off
// while the Bluetooth stack is not loaded (the driver aborts otherwise).
namespace {
  esp_ping_handle_t ping_session = nullptr;
  wifi_ps_type_t old_ps = WIFI_PS_MIN_MODEM;
  bool ps_changed = false;
}

bool SharkSense::trafficStart() {
  trafficStop();
  bool bt_loaded = false;
  #ifdef HAS_BT
    bt_loaded = NimBLEDevice::isInitialized();
    if (bt_loaded) wifi_scan_obj.bleSoftStop();
  #endif
  if (!bt_loaded && esp_wifi_get_ps(&old_ps) == ESP_OK)
    ps_changed = esp_wifi_set_ps(WIFI_PS_NONE) == ESP_OK;

  esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
  ip_addr_set_ip4_u32(&cfg.target_addr, (uint32_t)WiFi.gatewayIP());
  cfg.count = ESP_PING_COUNT_INFINITE;
  cfg.interval_ms = PING_MS;
  cfg.timeout_ms = 200;
  cfg.data_size = 1;
  cfg.task_stack_size = 3072;
  esp_ping_callbacks_t cbs = {};
  if (esp_ping_new_session(&cfg, &cbs, &ping_session) != ESP_OK) {
    ping_session = nullptr;
    trafficStop();
    return false;
  }
  return esp_ping_start(ping_session) == ESP_OK;
}

void SharkSense::trafficStop() {
  if (ping_session) {
    esp_ping_stop(ping_session);
    esp_ping_delete_session(ping_session);
    ping_session = nullptr;
  }
  if (ps_changed) { esp_wifi_set_ps(old_ps); ps_changed = false; }
}

void SharkSense::run(uint8_t view) {
  if (view >= V_COUNT) view = V_BODY;
  if (WiFi.status() != WL_CONNECTED || !WiFi.BSSID()) { fail(view, "NOT ON WI-FI", "join a network first"); return; }

  sh = (Shared*)heap_caps_calloc(1, sizeof(Shared), MALLOC_CAP_SPIRAM);
  if (!sh) sh = (Shared*)calloc(1, sizeof(Shared));
  SharkBands bands(&display_obj.tft);
  if (!sh || !bands.begin(VW, VH, 1, 30000)) {
    free(sh); sh = nullptr;
    fail(view, "NOT ENOUGH MEMORY", "restart and try again");
    return;
  }
  Engine& eng = sh->engine;
  eng.reset();
  memcpy(sh->bssid, WiFi.BSSID(), 6);

  auto cleanup = [&]() {
    trafficStop();
    csiStop();
    bands.end();
    free(sh); sh = nullptr;
  };
  if (!csiStart()) { cleanup(); fail(view, "CSI NOT AVAILABLE", "the radio refused"); return; }
  if (!trafficStart()) { cleanup(); fail(view, "PING FAILED", "restart and try again"); return; }
  Serial.printf("[SENSE] started bands=%d heap=%u; nothing is saved or sent\n", bands.bands, (unsigned)ESP.getFreeHeap());

  const Palette pal = {WD_CYAN, WD_CYAN_SOFT, WD_CYAN_DIM, WD_WHITE, WD_BONE, WD_GREY,
                       WD_EDGE, WD_SURFACE, WD_AMBER, WD_RED};
  Views<TFT_eSprite> draw{bands.spr, pal, eng};
  Link link = {(int)WiFi.channel(), (int)WiFi.RSSI(), 0};
  BodyStyle style = B_MESH;
  bool flat = false;
  float yaw = 0.6f, phase = 0, amp = 0, breath = 0;
  uint32_t last_ms = millis(), last_sec = last_ms, last_draw = 0;
  int got = 0, draws = 0;
  bool down = false, lost = false;
  uint16_t px = 0;
  State told = ST_WAIT;
  uint8_t quiet_s = 0;

  chrome(view);
  uint16_t tx, ty;
  while (display_obj.updateTouch(&tx, &ty, 350)) delay(10);   // finger still on the menu

  for (;;) {
    while (sh->tail != sh->head) {
      const Slot& s = sh->slot[sh->tail];
      eng.push(s.a, s.ms);
      link.rssi = s.rssi;
      got++;
      __sync_synchronize();
      sh->tail = (sh->tail + 1) % RING;
    }
    const uint32_t now = millis();
    eng.tick(now);
    if (Serial.available()) break;                           // a serial command ends the view

    if (now - last_sec >= 1000) {
      link.fps = got * 1000 / (now - last_sec);
      got = 0; last_sec = now;
      const int drawn = draws; draws = 0;
      if (WiFi.status() != WL_CONNECTED) { lost = true; break; }
      const uint8_t* b = WiFi.BSSID();
      if (b && memcmp(b, sh->bssid, 6) != 0) {               // moved to another access point
        memcpy(sh->bssid, b, 6);
        eng.recalibrate(now);
      }
      link.channel = WiFi.channel();
      eng.estimateBreathing();
      if (eng.state != told || ++quiet_s >= 5) {
        told = eng.state; quiet_s = 0;
        Serial.printf("[SENSE] %s frames/s=%d rssi=%d energy=%.4f limit=%.4f score=%.2f bpm=%.0f quality=%d draw=%dfps\n",
                      stateName(told), link.fps, link.rssi, eng.energy, eng.threshold, eng.score, eng.bpm, eng.bpm_quality, drawn);
      }
    }

    // Touch: keys and tabs act on press, dragging turns the figure.
    if (shark_link_obj.takeBack()) break;
    if (display_obj.updateTouch(&tx, &ty, 350)) {
      const int by = (int)ty - BODY_Y;
      if (!down) {
        if (ty >= 281) {
          if (tx < 80) break;
          if (tx < 162) { view = (view + 1) % V_COUNT; chrome(view); }
          else eng.recalibrate(now);
        } else if (view == V_BODY && by >= TAB_Y - 6 && by < TAB_Y + TAB_H + 6) {
          style = (BodyStyle)(tx < 82 ? 0 : tx < 158 ? 1 : 2);
        } else if (view != V_BODY && by >= MODE_Y - 6 && by < MODE_Y + MODE_H + 6) {
          flat = tx >= 120;
        }
      } else if (by >= 0 && by < (view == V_BODY ? TAB_Y : MODE_Y) - 6) {
        const int dx = (int)tx - (int)px;
        if (dx > -60 && dx < 60) yaw = fmodf(yaw + dx * 0.02f, 6.2831853f);
      }
      px = tx; down = true;
    } else {
      down = false;
    }

    if (now - last_draw >= 60) {
      const float dt = (now - last_ms) / 1000.0f;
      last_ms = last_draw = now;
      const float want = eng.state == ST_WALK ? 1.0f : eng.state == ST_MOVE ? 0.30f : 0.0f;
      amp += (want - amp) * (dt > 0.25f ? 1.0f : dt * 4);
      phase = fmodf(phase + dt * (2.5f + 3.2f * amp), 6.2831853f);
      breath = eng.bpm > 0 ? fmodf(breath + dt * eng.bpm / 60.0f, 1.0f) : 0;
      const float pulse = 0.5f - 0.5f * cosf(6.2831853f * breath);
      bands.frame(0, BODY_Y, [&]() { switch (view) {
        case V_BREATH: draw.breathing(link, pulse, yaw, flat, now); break;
        case V_WAVES:  draw.waves(link, yaw, flat, now); break;
        case V_HEAT:   draw.heat(link, yaw, flat, now); break;
        case V_BARS:   draw.bars(link, yaw, flat, now); break;
        default:       draw.body(link, yaw, phase, amp, pulse * 0.08f, style, now); break;
      } });
      draws++;
    }
    delay(5);
  }

  cleanup();
  Serial.println(F("[SENSE] stopped"));
  if (lost) fail(view, "WI-FI LOST", "tap to go back");
  else while (display_obj.updateTouch(&tx, &ty, 350)) delay(10);
}

#endif
