#include "SharkPolice.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8)

#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
#include "SharkTheme.h"
#include "SharkBands.h"
#include "Display.h"
#include "MenuFunctions.h"
#include "WiFiScan.h"
#include "SharkLink.h"
#include "SDInterface.h"
#include "GpsInterface.h"
#include "SharkPoliceView.h"
#ifdef HAS_BT
  #include <NimBLEDevice.h>
#endif

extern Display display_obj;
extern MenuFunctions menu_function_obj;
extern WiFiScan wifi_scan_obj;
extern SDInterface sd_obj;
extern GpsInterface gps_obj;

SharkPolice shark_police_obj;

using namespace police;

namespace {
  const int16_t BODY_Y = 46;                 // below the title, above the keys
  const uint32_t BLE_MS = 12000;             // Bluetooth, then one Wi-Fi pass
  const uint32_t WIFI_MAX_MS = 12000;
  const char* const CAM_PATH = "/police/cameras.csv";
  const char* const OWN_PATH = "/police/my-spots.csv";

  // Matches go from the Bluetooth task to the screen loop through a small ring.
  const uint8_t RING = 16;
  struct Rec { const Sig* sig; uint8_t mac[6]; int8_t rssi; };
  Rec ring[RING];
  volatile uint8_t head = 0, tail = 0;

  #ifdef HAS_BT
    class PoliceScanCb : public NimBLEScanCallbacks {
      void onResult(const NimBLEAdvertisedDevice* d) override {
        const NimBLEAddress& a = d->getAddress();
        const uint8_t* v = a.getVal();        // last byte first
        const uint8_t mac[6] = {v[5], v[4], v[3], v[2], v[1], v[0]};
        const Sig* s = a.getType() == BLE_ADDR_PUBLIC ? matchMac(mac) : nullptr;
        if (!s) { const auto& p = d->getPayload(); s = matchAdvert(p.data(), p.size()); }
        if (!s) return;
        const uint8_t next = (head + 1) % RING;
        if (next == tail) return;
        ring[head].sig = s; memcpy(ring[head].mac, mac, 6); ring[head].rssi = d->getRSSI();
        __sync_synchronize();
        head = next;
      }
    };
    PoliceScanCb scan_cb;

    bool bleStart() {
      if (!wifi_scan_obj.ensureBLE("", true)) return false;
      NimBLEScan* s = NimBLEDevice::getScan();
      s->stop();
      s->clearResults();
      s->setScanCallbacks(&scan_cb, true);
      s->setMaxResults(0);
      s->setActiveScan(false);
      s->setInterval(60);
      s->setWindow(shark_link_obj.live() ? 45 : 60);   // leave room for the phone app
      return s->start(0, false, true);
    }
    void blePause() { if (NimBLEDevice::isInitialized()) NimBLEDevice::getScan()->stop(); }
    void bleEnd() {
      if (!NimBLEDevice::isInitialized()) return;
      NimBLEScan* s = NimBLEDevice::getScan();
      s->stop();
      s->setScanCallbacks(nullptr, false);
      s->setMaxResults(0xFF);
      s->clearResults();
      wifi_scan_obj.bleSoftStop();
    }
  #else
    bool bleStart() { return false; }
    void blePause() {}
    void bleEnd() {}
  #endif

  struct Loader {
    File f; Reader<File> r; CamFile state = F_NONE;

    void begin(CamSet& s, int32_t la, int32_t lo) {
      end();
      s.begin(la, lo);
      if (!sd_obj.supported) return;
      if (SD.exists(OWN_PATH)) {              // own spots: a small file, read at once
        File o = SD.open(OWN_PATH, FILE_READ);
        char line[64];
        while (o && o.available() && o.position() < 65536) {
          const int n = o.readBytesUntil('\n', line, sizeof(line) - 1); line[n] = 0;
          Cam c; if (parseCam(line, c)) { c.own = true; s.offer(c); }
        }
        o.close();
      }
      if (!SD.exists(CAM_PATH)) return;
      f = SD.open(CAM_PATH, FILE_READ);
      if (!f) return;
      r.start(f, s);
      state = F_LOADING;
    }

    void step() {
      if (state == F_LOADING && r.step()) { f.close(); state = F_READY; }
    }

    void end() { if (f) f.close(); state = F_NONE; }
  };

  const char* markSpot(CamSet& set, bool fix) {
    if (!fix) return "no GPS position yet";
    if (!sd_obj.supported) return "no SD card";
    if (!SD.exists("/police") && !SD.mkdir("/police")) return "SD card write failed";
    File f = SD.open(OWN_PATH, FILE_APPEND);
    if (!f) return "SD card write failed";
    const int32_t la = gps_obj.getLatInt(), lo = gps_obj.getLonInt();
    const size_t n = f.printf("%.6f,%.6f,0\n", la / 1e6, lo / 1e6);
    f.close();
    if (!n) return "SD card write failed";
    set.offer({la, lo, 0, true});
    return "spot saved";
  }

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

  void chrome() {
    TFT_eSPI& tft = display_obj.tft;
    tft.fillScreen(TFT_BLACK);
    menu_function_obj.drawStatusBar();
    const int16_t y0 = STATUS_BAR_WIDTH + 1;
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(WD_CYAN, TFT_BLACK);
    tft.drawString("POLICE DETECTOR", 6, y0 + 8, 2);
    tft.setTextDatum(TL_DATUM);
    tft.drawFastHLine(0, y0 + 16, tft.width(), WD_EDGE);
    tft.drawFastHLine(0, y0 + 16, 46, WD_CYAN);
    key(40, "BACK", false);
    key(120, "MARK", true);
    key(200, "TEST", false);
  }
}

void SharkPolice::run() {
  wifi_scan_obj.StartScan(WIFI_SCAN_OFF);
  chrome();
  uint16_t tx, ty;

  CamSet* set = (CamSet*)heap_caps_calloc(1, sizeof(CamSet), MALLOC_CAP_SPIRAM);
  if (!set) set = (CamSet*)calloc(1, sizeof(CamSet));
  SharkBands bands(&display_obj.tft);

  // The radios come first: they need the most memory, the picture takes the rest.
  const wifi_mode_t old_mode = WiFi.getMode();
  auto wifiBack = [&]() {
    if (old_mode == WIFI_MODE_NULL) WiFi.mode(WIFI_OFF);
    else if (old_mode == WIFI_MODE_AP) WiFi.mode(WIFI_AP);
  };
  if (old_mode == WIFI_MODE_NULL) WiFi.mode(WIFI_STA);
  else if (old_mode == WIFI_MODE_AP) WiFi.mode(WIFI_AP_STA);
  head = tail = 0;
  const bool ble = set && bleStart();

  if (!set || !bands.begin(VW, VH, 3, 14000)) {
    if (ble) bleEnd();
    wifiBack();
    free(set);
    TFT_eSPI& tft = display_obj.tft;
    tft.setTextDatum(MC_DATUM); tft.setTextColor(WD_AMBER, TFT_BLACK);
    tft.drawString("NOT ENOUGH MEMORY", 120, 140, 2);
    tft.setTextDatum(TL_DATUM);
    delay(1800);
    return;
  }

  Tracker track;
  Loader load;
  Status st = {};
  st.ble_ok = st.ble = ble;
  bool have_area = false, down = false;
  uint32_t phase_ms = millis(), last_draw = 0, last_log = 0, test_ms = 0, note_ms = 0;
  const Palette pal = {WD_CYAN, WD_CYAN_DIM, WD_WHITE, WD_BONE, WD_GREY, WD_EDGE, WD_SURFACE, WD_AMBER, WD_RED};
  View<TFT_eSprite> view{bands.spr, pal};
  Tracker demo;
  const Cam demo_cam = {0, 0, 50, false};
  Serial.printf("[POLICE] started bt=%d bands=%d heap=%u; listening only, nothing is sent\n", st.ble_ok, bands.bands, (unsigned)ESP.getFreeHeap());
  while (display_obj.updateTouch(&tx, &ty, 350)) delay(10);   // finger still on the menu

  for (;;) {
    const uint32_t now = millis();
    if (Serial.available()) break;                            // a serial command ends the screen

    while (tail != head) {
      const Rec r = ring[tail];
      __sync_synchronize();
      tail = (tail + 1) % RING;
      if (track.add(r.sig, r.mac, false, r.rssi, now)) Serial.printf("[POLICE] bt %s rssi=%d\n", r.sig->name, r.rssi);
    }

    // The two radios share one antenna: Bluetooth first, then a silent Wi-Fi pass.
    if (!st.wifi && (now - phase_ms >= BLE_MS || !st.ble_ok)) {
      if (st.ble) { blePause(); st.ble = false; }
      st.wifi = WiFi.scanNetworks(true, true, true, 110) == WIFI_SCAN_RUNNING;
      phase_ms = now;
      if (!st.wifi) { if (st.ble_ok) st.ble = st.ble_ok = bleStart(); else delay(200); }
    } else if (st.wifi) {
      const int n = WiFi.scanComplete();
      if (n != WIFI_SCAN_RUNNING || now - phase_ms > WIFI_MAX_MS) {
        for (int i = 0; i < n; i++) {
          const uint8_t* m = WiFi.BSSID(i);
          const Sig* s = m ? matchMac(m) : nullptr;
          if (track.add(s, m, true, WiFi.RSSI(i), now)) Serial.printf("[POLICE] wifi %s rssi=%d\n", s->name, (int)WiFi.RSSI(i));
        }
        if (n == WIFI_SCAN_RUNNING) esp_wifi_scan_stop();
        WiFi.scanDelete();
        st.wifi = false;
        phase_ms = now;
        if (st.ble_ok) st.ble = st.ble_ok = bleStart();
      }
    }
    track.expire(now);

    gps_obj.main();
    st.gps = gps_obj.getGpsModuleStatus();
    st.fix = st.gps && gps_obj.getFixStatus();
    st.sats = st.gps ? gps_obj.getNumSats() : 0;
    st.kmh = st.fix ? gps_obj.getSpeedKmph() : 0;
    st.near = {nullptr, 0, false};
    if (st.fix) {
      const int32_t la = gps_obj.getLatInt(), lo = gps_obj.getLonInt();
      if (!have_area || !set->covers(la, lo)) { load.begin(*set, la, lo); have_area = true; }
      load.step();
      st.near = set->nearest(la, lo, st.kmh, gps_obj.getCourseDeg());
    }
    st.file = load.state;
    st.cams = set->n;
    if (note_ms && now - note_ms > 2500) { note_ms = 0; st.note = nullptr; }

    if (shark_link_obj.takeBack()) break;
    const bool press = display_obj.updateTouch(&tx, &ty, 350);
    if (press && !down && ty >= 281) {
      if (tx < 80) break;
      if (tx < 162) { st.note = markSpot(*set, st.fix); note_ms = now; }
      else { test_ms = test_ms ? 0 : now; demo.clear(); }
    }
    down = press;

    if (now - last_draw >= 100) {
      last_draw = now;
      if (test_ms && now - test_ms > 8000) test_ms = 0;
      if (test_ms) {                                         // shows what an alert looks like
        const float t = (now - test_ms) / 8000.0f;
        const uint8_t mac[6] = {0};
        demo.add(&SIG_TEST, mac, false, -90 + (int)(45 * t), now);
        Status d = st;
        d.test = true; d.gps = d.fix = true; d.kmh = 62; d.cams = 1; d.file = F_READY;
        d.near = {&demo_cam, 340 * (1 - t) + 10, true};
        bands.frame(0, BODY_Y, [&]() { view.draw(demo, d, now); });
      } else {
        bands.frame(0, BODY_Y, [&]() { view.draw(track, st, now); });
      }
    }
    if (now - last_log >= 10000) {
      last_log = now;
      Serial.printf("[POLICE] level=%d devices=%d seen=%lu gps=%d fix=%d cameras=%d heap=%u\n", track.level(), track.n,
                    (unsigned long)track.total, st.gps, st.fix, st.cams, (unsigned)ESP.getFreeHeap());
    }
    delay(5);
  }

  if (st.wifi) esp_wifi_scan_stop();
  WiFi.scanDelete();
  bleEnd();
  wifiBack();
  load.end();
  bands.end();
  free(set);
  Serial.println(F("[POLICE] stopped"));
  while (display_obj.updateTouch(&tx, &ty, 350)) delay(10);
}

#endif
