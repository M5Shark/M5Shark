#include "SharkApps.h"
#include "configs.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8)

#include <SD.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/idf_additions.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include "Display.h"
#include "SDInterface.h"
#include "BatteryInterface.h"
#include "GpsInterface.h"
#include "MenuFunctions.h"
#include "SharkLink.h"
#include "SharkMem.h"
#include "SharkTheme.h"
#include "Fonts/glcdfont.c"
#include "SharkAppsCore.h"

extern Display display_obj;
extern SDInterface sd_obj;
extern BatteryInterface battery_obj;
extern MenuFunctions menu_function_obj;
#ifdef HAS_GPS
  extern GpsInterface gps_obj;
#endif

SharkApps shark_apps_obj;

using namespace sharkapps;

namespace {
  constexpr int TOP = 42, BACK_Y = 296, STRIP = 12, APPS_MOST = 60;
  constexpr size_t POOL = 512 * 1024, STACK = 64 * 1024, HEAD = 1536;
  const char* const DIR = "/APPS";
  TFT_eSPI& tft = display_obj.tft;

  uint32_t ms() { return millis(); }

  // ---- the part of the screen an app draws on
  struct Pane {
    Canvas cv; uint8_t* shown = nullptr; uint16_t* out = nullptr; uint16_t pal[COLOURS];
    bool begin() {
      cv.px = (uint8_t*)sharkBig(W * H); shown = (uint8_t*)sharkBig(W * H); out = (uint16_t*)sharkBig(W * STRIP * 2);
      const uint16_t p[COLOURS] = {TFT_BLACK, WD_SURFACE, WD_EDGE, WD_DIM, WD_BONE, WD_CYAN, WD_WHITE, WD_AMBER};
      memcpy(pal, p, sizeof(pal));
      return cv.px && shown && out;
    }
    ~Pane() { free(cv.px); free(shown); free(out); }
    // Only what changed goes to the display, so nothing blinks and the phone's copy stays quick.
    void push() {
      const bool swap = tft.getSwapBytes();
      tft.setSwapBytes(true);
      for (int y = 0; y < H;) {
        int a = W, b = -1, n = 0;
        for (; y + n < H && n < STRIP; n++) {
          const uint8_t* p = cv.px + (y + n) * W; const uint8_t* q = shown + (y + n) * W;
          if (!memcmp(p, q, W)) { if (b < 0) { y++; n--; continue; } break; }
          int l = 0, r = W - 1;
          while (p[l] == q[l]) l++;
          while (p[r] == q[r]) r--;
          if (l < a) a = l;
          if (r > b) b = r;
        }
        if (b < 0) break;
        const int w = b - a + 1; uint16_t* o = out;
        for (int j = 0; j < n; j++) { const uint8_t* p = cv.px + (y + j) * W + a; for (int i = 0; i < w; i++) *o++ = pal[p[i]]; memcpy(shown + (y + j) * W, cv.px + (y + j) * W, W); }
        tft.pushImage(a, TOP + y, w, n, out);
        y += n;
      }
      tft.setSwapBytes(swap);
    }
  };

  void frame(String title) {
    title.toUpperCase();
    tft.fillScreen(TFT_BLACK);
    tft.setFreeFont(NULL); tft.setTextWrap(false); tft.setTextSize(1);
    menu_function_obj.drawStatusBar();
    tft.setTextDatum(ML_DATUM); tft.setTextColor(WD_CYAN, TFT_BLACK);
    tft.drawString("// " + title, 6, 30, 2);
    tft.drawFastHLine(0, 40, W, WD_EDGE); tft.drawFastHLine(0, 40, 60, WD_CYAN);
    tft.fillRect(6, BACK_Y, W - 12, 20, WD_SURFACE); tft.drawRect(6, BACK_Y, W - 12, 20, WD_GREY);
    tft.setTextDatum(MC_DATUM); tft.setTextColor(WD_GREY, WD_SURFACE);
    tft.drawString("BACK", W / 2, BACK_Y + 10, 1);
    tft.setTextDatum(TL_DATUM);
  }

  // Back: the key on the screen or on the phone. A touch belongs to where it began.
  struct Hand {
    Touches t; int8_t owner = 0; uint32_t last = 0;
    void settle() { uint16_t x, y; for (const uint32_t s = ms(); ms() - s < 1000 && display_obj.updateTouch(&x, &y, 350);) delay(10); owner = 0; }
    bool back() {
      if (shark_link_obj.takeBack()) return true;
      uint16_t x, y;
      const bool on = display_obj.updateTouch(&x, &y, 350);
      if (on) { last = ms(); if (!owner) owner = y >= BACK_Y - 2 ? 2 : y >= TOP ? 1 : 3; }
      else if (owner && ms() - last > 40) { const bool b = owner == 2; if (owner == 1) t.sample(false, 0, 0, ms()); if (!t.last || owner != 1) owner = 0; if (b) return true; }
      if (owner == 1) t.sample(on, on ? min((int)x, W - 1) : 0, on ? constrain((int)y - TOP, 0, H - 1) : 0, ms());
      return false;
    }
  };

  // ---- files
  String fileOf(const String& id, const char* end) { return String(DIR) + "/" + id + end; }
  bool infoOf(const String& path, const String& name, Info& f, size_t* size = nullptr) {
    File file = SD.open(path, FILE_READ);
    if (!file || file.isDirectory()) return false;
    if (size) *size = file.size();
    if (!file.size() || file.size() > FILE_MAX) return false;
    char* b = (char*)sharkBig(HEAD); if (!b) return false;
    const int n = file.read((uint8_t*)b, HEAD);
    const bool ok = n > 0 && readInfo(name.substring(0, name.length() - 4).c_str(), b, n, f);
    free(b);
    return ok;
  }
  // Every app on the card, by name. The caller frees it.
  Info* all(int& n, size_t* sizes = nullptr) {
    n = 0;
    Info* a = sd_obj.supported ? (Info*)sharkBig(APPS_MOST * sizeof(Info)) : nullptr;
    if (!a) return nullptr;
    File dir = SD.open(DIR);
    if (!dir || !dir.isDirectory()) return a;
    for (String p = dir.getNextFileName(); p.length() && n < APPS_MOST; p = dir.getNextFileName()) {
      const String name = p.substring(p.lastIndexOf('/') + 1);
      Info f; size_t size = 0;
      if (!SharkApps::goodFile(name) || !infoOf(fileOf(name.substring(0, name.length() - 4), ".lua"), name, f, &size)) continue;
      int i = n++;
      for (; i && strcasecmp(a[i - 1].name, f.name) > 0; i--) { a[i] = a[i - 1]; if (sizes) sizes[i] = sizes[i - 1]; }
      a[i] = f; if (sizes) sizes[i] = size;
    }
    return a;
  }
  void keep(App& a) {
    if (!a.saved.changed) return;
    a.saved.changed = false;
    const String to = fileOf(a.info.id, ".sav"), part = fileOf(a.info.id, ".new");
    if (!a.saved.t[0]) { if (SD.exists(to)) SD.remove(to); return; }
    File f = SD.open(part, FILE_WRITE);
    if (!f) return;
    const size_t n = strlen(a.saved.t); const bool ok = f.write((const uint8_t*)a.saved.t, n) == n;
    f.close();
    if (!ok) { SD.remove(part); return; }
    if (SD.exists(to)) SD.remove(to);
    SD.rename(part, to);
  }
  void recall(App& a) {
    File f = SD.open(fileOf(a.info.id, ".sav"), FILE_READ);
    if (!f) return;
    char* b = (char*)sharkBig(SAVE_MAX); if (!b) return;
    const int n = f.read((uint8_t*)b, SAVE_MAX);
    if (n > 0) a.saved.read(b, n);
    free(b);
  }

  // ---- an app thinks in a task of its own: its stack is in the big memory, and
  // Back, the phone and the screen go on while it is busy or hangs
  struct Work { App* a; const char* code; size_t size; void* pool; float dt; volatile bool busy; bool started; };
  void worker(void* p) {
    Work& w = *(Work*)p;
    for (;;) {
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      if (!w.started) { w.started = true; w.a->open(w.code, w.size, w.pool, POOL); }
      else w.a->frame(w.dt);
      w.busy = false;
    }
  }

  // ---- what is told to an app that asked for it
  void tellGps(App& a, Walk& walk) {
    #ifdef HAS_GPS
      gps_obj.main();
      Gps& g = a.gps;
      g.on = gps_obj.getGpsModuleStatus(); g.fix = g.on && gps_obj.getFixStatus(); g.sats = gps_obj.getNumSats();
      const int32_t la = gps_obj.getLatInt(), lo = gps_obj.getLonInt();
      auto place = [](char* s, int32_t v) { snprintf(s, 16, "%s%ld.%06ld", v < 0 ? "-" : "", labs((long)v) / 1000000, labs((long)v) % 1000000); };
      if (!g.fix) { g.lat[0] = g.lon[0] = g.time[0] = 0; g.kmh = 0; return; }
      place(g.lat, la); place(g.lon, lo);
      const String d = gps_obj.getDatetime(); const int s = d.indexOf(' ');
      snprintf(g.time, sizeof(g.time), "%s", s > 0 ? d.substring(s + 1, s + 9).c_str() : "");
      g.kmh = gps_obj.getSpeedKmph(); g.alt = gps_obj.getAlt(); g.course = gps_obj.getCourseDeg();
      g.metres += walk.step(true, la, lo, g.kmh, ms());
    #endif
  }
  struct Ears {                                        // only listens for the networks nearby
    bool own = false, waiting = false; uint32_t asked = 0;
    void look(App& a) {
      if (waiting) {
        const int n = WiFi.scanComplete();
        if (n == WIFI_SCAN_RUNNING) return;
        waiting = false;
        if (n >= 0) {
          a.net_count = 0;
          for (int i = 0; i < n; i++) {
            Net t; const int r = WiFi.RSSI(i); const uint8_t* m = WiFi.BSSID(i);
            const String s = WiFi.SSID(i);
            for (size_t k = 0; k < s.length() && k < 32; k++) t.name[k] = s[k] >= 32 && s[k] < 127 ? s[k] : '?';
            if (m) snprintf(t.mac, sizeof(t.mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
            t.rssi = r < -127 ? -127 : r > 0 ? 0 : r; t.ch = WiFi.channel(i); t.open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
            int k = a.net_count < 40 ? a.net_count++ : a.nets[39].rssi < t.rssi ? 39 : -1;
            if (k < 0) continue;
            for (; k && a.nets[k - 1].rssi < t.rssi; k--) a.nets[k] = a.nets[k - 1];
            a.nets[k] = t;
          }
          a.nets_at = ms(); a.nets_known = true;
          WiFi.scanDelete();
        }
      }
      if (asked && ms() - asked < 3000) return;
      asked = ms();
      if (WiFi.getMode() == WIFI_MODE_NULL) { own = WiFi.mode(WIFI_STA); if (!own) return; }
      waiting = WiFi.scanNetworks(true, true) == WIFI_SCAN_RUNNING;
    }
    ~Ears() {
      if (!asked) return;
      for (const uint32_t t = ms(); waiting && WiFi.scanComplete() == WIFI_SCAN_RUNNING && ms() - t < 6000;) { uint16_t x, y; display_obj.updateTouch(&x, &y, 350); delay(10); }
      WiFi.scanDelete();
      if (own) WiFi.mode(WIFI_OFF);
    }
  };

  void showStopped(Pane& pane, Hand& hand, const char* name, const char* why) {
    drawStopped(pane.cv, name, why); pane.push();
    hand.settle();
    while (!hand.back()) { hand.t.n = 0; delay(10); }
  }

  bool play(Pane& pane, const String& id) {
    App* a = (App*)sharkBig(sizeof(App));
    if (!a) return false;
    new (a) App();
    Hand hand;
    char* code = nullptr; void* pool = nullptr; TaskHandle_t task = nullptr;
    static Work w;                                     // outlives a task that had to be cut off
    auto done = [&](bool r) { if (task) vTaskDeleteWithCaps(task); free(code); free(pool); a->~App(); free(a); return r; };

    if (!infoOf(fileOf(id, ".lua"), id + ".lua", a->info)) return done(false);
    frame(a->info.name);
    if (a->info.api > API) { showStopped(pane, hand, a->info.name, "It needs a newer firmware. Update the device first."); return done(true); }
    File f = SD.open(fileOf(id, ".lua"), FILE_READ);
    const size_t size = f ? f.size() : 0;
    if (!size || size > FILE_MAX) return done(false);
    code = (char*)sharkBig(size); pool = heap_caps_malloc(POOL, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    const bool read = code && f.read((uint8_t*)code, size) == (int)size;
    f.close();
    if (!read || !pool) { showStopped(pane, hand, a->info.name, read ? "Not enough memory" : "The SD card could not be read"); return done(true); }
    recall(*a);
    a->cv = pane.cv; a->clock = ms; a->dice = esp_random;
    if (xTaskCreatePinnedToCoreWithCaps(worker, "app", STACK, &w, 1, &task, tskNO_AFFINITY, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
      task = nullptr; showStopped(pane, hand, a->info.name, "Not enough memory"); return done(true);
    }

    char why[sizeof(a->error)] = "";
    {
      Walk walk; Ears ears;
      w = {a, code, size, pool, 0, true, false};
      memset(pane.cv.px, BLACK, W * H); pane.push();
      hand.settle();
      uint32_t began = ms(), kept = ms(), charge = 0;
      xTaskNotifyGive(task);
      for (;; delay(2)) {
        if (hand.back()) a->stop = true;
        if (w.busy) {
          if (ms() - began < STUCK_MS + (a->stop ? 500 : 1500)) continue;
          vTaskDeleteWithCaps(task); task = nullptr;   // stuck where the box can't reach it
          if (!a->stop) snprintf(why, sizeof(why), "It got stuck");
          break;
        }
        pane.push();
        if (a->over || a->stop) { if (!a->stop) memcpy(why, a->error, sizeof(why)); break; }
        if (ms() - began < 33) continue;
        if (a->saved.changed && ms() - kept > 5000) { keep(*a); kept = ms(); }
        if (!charge || ms() - charge > 15000) { charge = ms() | 1; a->battery = battery_obj.i2c_supported || battery_obj.has_adc_battery ? battery_obj.battery_level : -1; }
        if (a->info.gps) tellGps(*a, walk);
        if (a->info.wifi) ears.look(*a);
        hand.t.next(a->finger);
        w.dt = min((ms() - began) / 1000.0f, 0.25f);
        began = ms(); w.busy = true;
        xTaskNotifyGive(task);
      }
      keep(*a);
    }
    if (why[0]) showStopped(pane, hand, a->info.name, why);
    hand.settle();
    return done(true);
  }
}

bool SharkApps::goodFile(const String& name) {
  return name.endsWith(".lua") && goodId(name.substring(0, name.length() - 4).c_str());
}
bool SharkApps::looksRight(const String& path, const String& name) { Info f; return goodFile(name) && infoOf(path, name, f); }

bool SharkApps::run(const String& id) {
  if (!sd_obj.supported || !goodId(id.c_str())) return false;
  Pane pane;
  return pane.begin() && play(pane, id);
}

void SharkApps::menu() {
  Pane pane;
  if (!pane.begin()) return;
  int n = 0, page = 0; Info* a = all(n);
  Hand hand;
  for (bool fresh = true;; delay(10)) {
    if (fresh) { memset(pane.shown, BLACK, W * H); frame("Apps"); drawList(pane.cv, a, n, page, sd_obj.supported); pane.push(); hand.settle(); fresh = false; }
    if (hand.back()) break;
    Finger f; hand.t.next(f);
    if (!f.tap) continue;
    const int i = listTap(f.x, f.y, n, page);
    if (i == -2 || i == -3) {
      const int to = page + (i == -3 ? 1 : -1);
      if (to >= 0 && to * ROWS < n) { page = to; drawList(pane.cv, a, n, page, true); pane.push(); }
    } else if (i >= 0) {
      memset(pane.shown, BLACK, W * H);
      play(pane, a[i].id);
      hand = Hand(); fresh = true;
    }
  }
  free(a);
  hand.settle();
}

String SharkApps::json() {
  int n = 0; size_t* sizes = (size_t*)sharkBig(APPS_MOST * sizeof(size_t)); Info* a = sizes ? all(n, sizes) : nullptr;
  String s = String("{\"api\":") + API + ",\"card\":" + (sd_obj.supported ? "true" : "false") + ",\"apps\":[";
  s.reserve(n * 96 + 64);
  char b[120];
  for (int i = 0; i < n; i++) {
    snprintf(b, sizeof(b), "%s{\"id\":\"%s\",\"name\":\"%s\",\"v\":%d,\"api\":%d,\"size\":%u}", i ? "," : "", a[i].id, a[i].name, a[i].version, a[i].api, (unsigned)sizes[i]);
    s += b;
  }
  free(a); free(sizes);
  return s + "]}";
}

bool SharkApps::remove(const String& id) {
  if (!sd_obj.supported || !goodId(id.c_str())) return false;
  const String kept = fileOf(id, ".sav");
  if (SD.exists(kept)) SD.remove(kept);
  return SD.remove(fileOf(id, ".lua"));
}

#endif
