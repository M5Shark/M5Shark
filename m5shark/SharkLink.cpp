#include "SharkLink.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8) && defined(HAS_BT)

#include <NimBLEDevice.h>
#include <Preferences.h>
#include <esp_mac.h>
#include <esp_app_desc.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/md.h>
#include <esp_random.h>
#include "SharkLinkCore.h"
#include "SharkFirmwareCore.h"
#include "SharkScreenCore.h"
#include "SharkMem.h"
#include <miniz.h>
#include <freertos/idf_additions.h>
#include "SharkTheme.h"
#include "SharkWeb.h"
#include "Display.h"
#include "MenuFunctions.h"
#include "WiFiScan.h"

extern Display display_obj;
extern MenuFunctions menu_function_obj;
extern WiFiScan wifi_scan_obj;

SharkLink shark_link_obj;

namespace {
  const char SERVICE[] = "5a4b0001-4d35-5348-4152-4b4c494e4b00";
  const char ASK[]     = "5a4b0002-4d35-5348-4152-4b4c494e4b00";   // phone writes here
  const char ANSWER[]  = "5a4b0003-4d35-5348-4152-4b4c494e4b00";   // and is told here
  const size_t   NEED_HEAP = 75000;      // the Bluetooth stack takes most of this
  const uint32_t SETTLE_MS = 1200;       // stay off the radio while tools start and stop
  const uint32_t FRESH_MS  = 1500;       // main loop counted as stuck in a tool after this

  sharklink::Inbox* inbox = nullptr;
  NimBLECharacteristic* answer = nullptr;
  NimBLEService* service = nullptr;
  volatile uint16_t conn = BLE_HS_CONN_HANDLE_NONE;
  volatile bool trusted = false, live = false;        // live: the link is up
  volatile uint32_t code = 0, last_tick = 0;
  uint32_t shown_code = 0, quiet_since = 0;
  uint32_t menu_tick = 0, back_asked = 0;             // last menu loop / last takeBack()
  bool back_wanted = false;
  int8_t on_state = -1;

  class ServerCB : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* s, NimBLEConnInfo& c) override {
      // One phone at a time, and only while someone can answer it.
      if (!live || conn != BLE_HS_CONN_HANDLE_NONE || millis() - last_tick > FRESH_MS) { s->disconnect(c.getConnHandle()); return; }
      trusted = false; code = 0;
      if (inbox) inbox->reset();
      conn = c.getConnHandle();
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo& c, int) override {
      if (c.getConnHandle() != conn) return;
      conn = BLE_HS_CONN_HANDLE_NONE; trusted = false; code = 0;
    }
    uint32_t onPassKeyDisplay() override {
      uint32_t c; do c = esp_random() % 1000000; while (c < 1000 || c == 123456);
      code = c;
      return c;
    }
    void onAuthenticationComplete(NimBLEConnInfo& c) override {
      if (c.getConnHandle() != conn) return;
      code = 0;
      trusted = c.isEncrypted() && c.isAuthenticated() && c.isBonded();
      if (!trusted) NimBLEDevice::getServer()->disconnect(conn);
    }
  } server_cb;

  class AskCB : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* ch, NimBLEConnInfo& c) override {
      if (!inbox || !trusted || c.getConnHandle() != conn) return;
      const NimBLEAttValue v = ch->getValue();
      inbox->packet(v.data(), v.size(), millis());
    }
  } ask_cb;

  bool idle() {
    const uint8_t m = wifi_scan_obj.currentScanMode;
    return m == WIFI_SCAN_OFF || m == WIFI_CONNECTED || m == SHOW_INFO;
  }

  // The live screen, and the finger that comes with it.
  sharkscreen::Sender<ScreenMirror> screen_sender;
  sharkscreen::Finger finger;
  tdefl_compressor* zipper = nullptr;
  uint8_t* screen_answer = nullptr;
  uint32_t screen_at = 0;
  uint16_t quick_conn = BLE_HS_CONN_HANDLE_NONE;

  // 15 ms between radio meetings while the phone watches or sends firmware, 30-50 ms otherwise.
  void quick(bool on) {
    const uint16_t h = conn;
    if (h == BLE_HS_CONN_HANDLE_NONE) { quick_conn = h; return; }
    if (on == (quick_conn == h)) return;
    if (on) NimBLEDevice::getServer()->updateConnParams(h, 12, 12, 0, 500);
    else if (quick_conn != BLE_HS_CONN_HANDLE_NONE) NimBLEDevice::getServer()->updateConnParams(h, 24, 40, 0, 500);
    quick_conn = on ? h : BLE_HS_CONN_HANDLE_NONE;
  }

  // Compressing takes about 5 KB of stack, more than a running tool leaves. So it
  // has a task of its own, in the extra memory, and the main task waits for it.
  TaskHandle_t screen_task = nullptr, screen_asker = nullptr;
  volatile int screen_have = 0;
  volatile size_t screen_size = 0;
  void screenLoop(void*) {
    while (true) {
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      screen_size = screen_sender.make(tftMirror, screen_have, screen_answer, sharkscreen::ANSWER, [](const uint8_t* in, size_t n, uint8_t* out, size_t room) -> size_t {
        size_t took = n, made = room;
        tdefl_init(zipper, nullptr, nullptr, 12 | TDEFL_GREEDY_PARSING_FLAG);
        return tdefl_compress(zipper, in, &took, out, &made, TDEFL_FINISH) == TDEFL_STATUS_DONE ? made : 0;
      });
      xTaskNotifyGive(screen_asker);
    }
  }
  size_t screenPart(int have) {
    if (!screen_task) {
      if (!tftMirror.px) return 0;
      if (!screen_answer) {
        uint8_t* m = (uint8_t*)sharkBig(ScreenMirror::PIXELS * 2 + sharkscreen::PACKED + sharkscreen::ANSWER + 8);
        zipper = (tdefl_compressor*)sharkBig(sizeof(tdefl_compressor));
        if (!m || !zipper) { free(m); free(zipper); zipper = nullptr; return 0; }
        screen_sender.sent = (uint16_t*)m; screen_sender.work = m + ScreenMirror::PIXELS * 2;
        screen_answer = screen_sender.work + sharkscreen::PACKED;
      }
      if (xTaskCreateWithCaps(screenLoop, "screen", 12288, nullptr, 2, &screen_task, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) { screen_task = nullptr; return 0; }
    }
    screen_asker = xTaskGetCurrentTaskHandle(); screen_have = have;
    ulTaskNotifyTake(pdTRUE, 0);                     // nothing old may count as the answer
    xTaskNotifyGive(screen_task);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    return screen_size;
  }

  // The slot that is not running. A failed or stopped update leaves the device as it was.
  struct FlashPort : sharkfw::Port {
    mbedtls_md_context_t md; bool on = false;
    void close() { if (on) mbedtls_md_free(&md); on = false; }
    bool begin(uint32_t n) override {
      close(); Update.abort(); Update.clearError();
      if (!Update.begin(n, U_FLASH)) return false;
      mbedtls_md_init(&md); on = true;
      if (!mbedtls_md_setup(&md, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0) && !mbedtls_md_starts(&md)) return true;
      abort(); return false;
    }
    bool write(const uint8_t* d, size_t n) override { return !mbedtls_md_update(&md, d, n) && Update.write((uint8_t*)d, n) == n; }
    void sum(uint8_t out[32]) override { mbedtls_md_finish(&md, out); }
    bool finish() override { close(); return Update.end(); }      // reads the image back and checks it
    void abort() override { close(); Update.abort(); }
  } flash_port;
  sharkfw::Update fw(flash_port, 23 /* ESP32-C5 */, SERVICE);

  // The phone app sends new firmware in blocks. 409: not from here, or not in order.
  uint16_t firmware(const sharklink::Request& r, String& out, bool allowed, bool& restart) {
    char v[80];
    auto number = [&](const char* n, uint32_t& x) {
      if (!sharklink::value(r.form, n, v, sizeof(v)) || *v < '0' || *v > '9') return false;
      char* e; x = strtoul(v, &e, 10); return !*e;
    };
    const char* what = r.path + 7;                   // after "/api/fw"
    uint16_t c = 200; uint32_t n = 0;
    if (r.method == 'P') {
      if (!allowed && strcmp(what, "/stop")) return 409;
      if (!strcmp(what, "/begin")) {
        const esp_partition_t* to = esp_ota_get_next_update_partition(nullptr);
        if (!number("size", n)) return 400;
        c = !to ? 500 : fw.begin(n, sharklink::value(r.form, "sha", v, sizeof(v)) ? v : nullptr, to->size, millis());
      } else if (!strcmp(what, "/put")) c = number("off", n) ? fw.put(n, r.data, r.size, millis()) : 400;
      else if (!strcmp(what, "/end")) { c = fw.end(); restart = c == 200; }
      else if (!strcmp(what, "/stop")) fw.stop();
      else return 404;
    } else if (*what) return 404;
    out = "{\"got\":" + String(fw.got) + ",\"size\":" + String(fw.size) + ",\"build\":\"";
    const uint8_t* id = esp_app_get_description()->app_elf_sha256;          // which build is running, to check the result
    for (int i = 0; i < 32; i++) { snprintf(v, 3, "%02x", id[i]); out += v; }
    out += "\"}";
    return c;
  }
}

namespace {
  sharkphone::Alerts alerts;
  portMUX_TYPE alerts_mux = portMUX_INITIALIZER_UNLOCKED;
  const uint8_t PING = 255;                          // a message id the app never asks with
}

void SharkLink::alert(uint8_t level, uint8_t kind, const char* text) {
  const uint32_t now = millis();
  portENTER_CRITICAL(&alerts_mux);
  alerts.add(level, kind, text, now);
  portEXIT_CRITICAL(&alerts_mux);
}

// Wakes the app up, also when it is in the background. It asks for the rest.
void SharkLink::ping() {
  static uint32_t tried = 0;
  if (!alerts.fresh || !connected() || millis() - tried < 1000) return;
  tried = millis();
  const uint16_t h = conn;
  alerts.fresh = false;
  if (!sharklink::reply(PING, 200, nullptr, 0, 20, [&](const uint8_t* p, size_t n) { return answer->notify(p, n, h); })) alerts.fresh = true;
}

bool SharkLink::isOn() {
  if (on_state < 0) {
    Preferences p; p.begin("shark_link", true);
    on_state = p.getBool("on", true); p.end();
  }
  return on_state;
}

void SharkLink::setOn(bool on) {
  if (isOn() == on) return;
  Preferences p; p.begin("shark_link", false);
  p.putBool("on", on); p.end();
  on_state = on;
  if (!on) suspend();
}

bool SharkLink::connected() { return trusted && conn != BLE_HS_CONN_HANDLE_NONE; }
bool SharkLink::pairing() { return code != 0; }
bool SharkLink::live() { return ::live; }

bool SharkLink::touched(uint16_t* x, uint16_t* y) {
  if (!finger.touching(millis())) return false;
  *x = finger.x; *y = finger.y;
  from_phone = true;
  return true;
}

bool SharkLink::takeBack() {
  back_asked = millis();
  const bool b = back_wanted; back_wanted = false;
  return b;
}

// A tool stopped the advertising, or the phone went away during one. The
// address stays the same, so this is fine while a scan runs.
void SharkLink::keepFindable() {
  static uint32_t checked = 0;
  if (!::live || conn != BLE_HS_CONN_HANDLE_NONE || millis() - checked < 500) return;
  checked = millis();
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  if (adv && !adv->isAdvertising() && NimBLEDevice::getNumBonds() > 0) adv->start();
}

void SharkLink::poll() {
  if (!::live) return;
  const uint32_t now = millis();
  if (now - menu_tick < 400) {                       // the menu loop is running and does it
    // except while it waits for the phone's finger to lift
    if (now - menu_tick < 30 || !inbox || !inbox->ready.load() || inbox->need < 12 ||
        (memcmp(inbox->buf, "P /api/touch", 12) && memcmp(inbox->buf, "G /api/screen", 12))) return;
  }
  last_tick = now;
  if (code) { drop(); return; }                      // no place for a code on a tool's screen
  handle(true);
  ping();
  if (now - screen_at > 3000) quick(false);
  keepFindable();
  static uint32_t logged = 0;
  if (now - logged > 10000) {
    logged = now;
    Serial.printf("[LINK] sharing with a tool, phone=%d scan=%d heap=%u stack=%u\n", connected(), NimBLEDevice::getScan()->isScanning(),
                  (unsigned)ESP.getFreeHeap(), (unsigned)uxTaskGetStackHighWaterMark(nullptr));
  }
}

void SharkLink::drop() {
  const uint16_t h = conn;
  if (h == BLE_HS_CONN_HANDLE_NONE) return;
  if (NimBLEServer* s = NimBLEDevice::getServer()) s->disconnect(h);
  for (int i = 0; i < 40 && conn != BLE_HS_CONN_HANDLE_NONE; i++) delay(10);
  conn = BLE_HS_CONN_HANDLE_NONE; trusted = false; code = 0;
}

void SharkLink::suspend() {
  if (own_init) return;
  quiet_since = millis();
  if (!::live) return;
  ::live = false;
  if (!NimBLEDevice::isInitialized()) return;
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  drop();
  if (adv) adv->reset();                             // tools expect a clean one
  NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_PUBLIC);
}

// Brings the stack up once and registers the service.
bool SharkLink::start() {
  if (!NimBLEDevice::isInitialized()) {
    if (wifi_scan_obj.ble_guard_locked || ESP.getFreeHeap() < NEED_HEAP) {
      static uint32_t said = 0;
      if (!said || millis() - said > 60000) {
        said = millis();
        Serial.printf("[LINK] can't start: %s, %u bytes free\n", wifi_scan_obj.ble_guard_locked ? "Bluetooth is locked by the crash guard" : "not enough memory", (unsigned)ESP.getFreeHeap());
      }
      return false;
    }
    own_init = true;
    const bool ok = wifi_scan_obj.ensureBLE("M5Shark");
    own_init = false;
    if (!ok) return false;
    wifi_scan_obj.ble_initialized = false;           // no tool owns it
    Serial.printf("[LINK] Bluetooth ready, %u bytes free\n", (unsigned)ESP.getFreeHeap());
  }
  if (!inbox) inbox = new (std::nothrow) sharklink::Inbox();
  if (!inbox) return false;
  NimBLEDevice::setMTU(247);                         // fits one radio packet
  NimBLEDevice::setSecurityAuth(true, true, true);   // remember it, code needed, modern keys
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  NimBLEServer* s = NimBLEDevice::createServer();
  s->setCallbacks(&server_cb, false);
  s->advertiseOnDisconnect(false);
  if (!service) {
    service = s->createService(SERVICE);
    NimBLECharacteristic* ask = service->createCharacteristic(ASK,
      NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN, 247);
    ask->setCallbacks(&ask_cb);
    // Reading it is what makes the phone ask for the code.
    answer = service->createCharacteristic(ANSWER,
      NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN, 247);
    answer->setValue("M5SHARK 1");
  }
  return s->start();
}

void SharkLink::advertise() {
  if (!start()) { quiet_since = millis() + 8000; return; }
  // An address of its own, so a phone waiting for the link never grabs BadUSB.
  uint8_t a[6];
  esp_read_mac(a, ESP_MAC_BT);
  uint8_t own[6] = {a[5], a[4], a[3], a[2], (uint8_t)(a[1] ^ 0x5A), (uint8_t)(a[0] | 0xC0)};
  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  if (!adv || !adv->reset() || !NimBLEDevice::setOwnAddr(own) || !NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_RANDOM)) { quiet_since = millis() + 8000; return; }
  adv->setConnectableMode(BLE_GAP_CONN_MODE_UND);
  adv->setDiscoverableMode(BLE_GAP_DISC_MODE_GEN);
  adv->setMinInterval(244); adv->setMaxInterval(338);   // 152-211 ms, found quickly by an iPhone
  adv->enableScanResponse(true);
  adv->addServiceUUID(SERVICE);
  adv->setName("M5Shark");
  ::live = true;
  if (!adv->start()) { ::live = false; quiet_since = millis() + 8000; }
  else Serial.println(F("[LINK] waiting for a phone"));
}

void SharkLink::drawCode(uint32_t c) {
  TFT_eSPI& tft = display_obj.tft;
  tft.fillScreen(TFT_BLACK);
  tft.setFreeFont(NULL); tft.setTextSize(1); tft.setTextWrap(false);
  menu_function_obj.drawStatusBar();
  const int16_t w = tft.width();
  wdPanel(tft, 10, 90, w - 20, 130, WD_SURFACE, WD_EDGE, WD_CYAN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(WD_CYAN, WD_SURFACE); tft.drawString("PAIR WITH YOUR PHONE", w / 2, 112, 2);
  char t[8]; snprintf(t, sizeof(t), "%03u %03u", (unsigned)(c / 1000), (unsigned)(c % 1000));
  tft.setTextColor(WD_WHITE, WD_SURFACE); tft.setTextSize(2); tft.drawString(t, w / 2, 154, 4);
  tft.setTextSize(1);
  tft.setTextColor(WD_CYAN, WD_SURFACE); tft.drawString("Type this code on the phone", w / 2, 198, 2);
  tft.setTextDatum(TL_DATUM);
}

// Answers one question from the phone. Menus and tools open only after the
// answer has gone out, because some of them keep the main task to themselves.
void SharkLink::handle(bool in_tool) {
  if (!inbox || !inbox->ready.load()) return;
  const uint16_t h = conn; const uint8_t id = inbox->id;
  if (!connected() || millis() - inbox->at > sharklink::STALE_MS) { inbox->ready.store(false); return; }
  sharklink::Request r;
  String body; SharkWeb::After after;
  bool restart = false;
  const uint8_t* part = nullptr; size_t part_size = 0;
  auto number = [&](const char* n, int least, int most, int& x) {
    char v[8], *e;
    if (!sharklink::value(r.form, n, v, sizeof(v)) || !*v) return false;
    x = strtol(v, &e, 10); return !*e && x >= least && x <= most;
  };
  auto screen = [&]() -> uint16_t {                  // the part of the real screen that changed
    if (locked_) return 423;
    int have = 0; number("n", 0, 255, have);
    screen_at = millis(); quick(true);
    part_size = screenPart(have); part = screen_answer;
    return part_size ? 200 : 503;
  };
  auto touch = [&]() -> uint16_t {
    int x, y, t;
    if (locked_) return 423;
    if (!number("x", 0, tftMirror.w - 1, x) || !number("y", 0, tftMirror.h - 1, y) || !number("t", 0, 5000, t)) return 400;
    finger.press(x, y, t, millis());
    return 200;
  };
  auto warnings = [&]() -> uint16_t {
    static uint32_t boot = 0;
    if (!boot) boot = (esp_random() >> 1) | 1;       // the numbers start again with every start
    int since = 0; number("since", 0, 65535, since);
    portENTER_CRITICAL(&alerts_mux);
    const sharkphone::Alerts now_ = alerts;
    portEXIT_CRITICAL(&alerts_mux);
    char* b = (char*)malloc(2400);
    if (!b) return 503;
    now_.json(b, 2400, boot, since, millis());
    body = b; free(b);
    return 200;
  };
  auto checkup = [&]() -> uint16_t {
    if (r.method == 'P') {
      if (check_open) check_again = true;
      else if (in_tool || !idle()) return 409;
      else { after.kind = SharkWeb::After::Tool; after.n = SHARK_WEB_APP_SAFETY; }
      check.state = sharkphone::Check::RUNNING; check.left = 30;
    }
    char b[900]; check.json(b, sizeof(b)); body = b;
    return 200;
  };
  const uint16_t status = !sharklink::parse(inbox->buf, inbox->need, r) ? 400
    : r.method == 'G' && !strcmp(r.path, "/api/screen") ? screen()
    : r.method == 'P' && !strcmp(r.path, "/api/touch") ? touch()
    : r.method == 'G' && !strcmp(r.path, "/api/alerts") ? warnings()
    : !fw.open && !strcmp(r.path, "/api/check") ? checkup()
    : !strncmp(r.path, "/api/fw", 7) ? firmware(r, body, !in_tool && idle(), restart)
    : fw.open && r.method == 'P' ? 409               // nothing else while firmware comes in
    : shark_web_obj.serve(r, body, after, in_tool, millis() - back_asked < 1500);
  inbox->ready.store(false);
  const size_t room = NimBLEDevice::getServer()->getPeerMTU(h) - 3;
  const bool sent = sharklink::reply(id, status, part ? part : (const uint8_t*)body.c_str(), part ? part_size : body.length(), room, [&](const uint8_t* p, size_t n) {
    for (int i = 0; i < 250 && conn == h; i++) { if (answer->notify(p, n, h)) return true; delay(4); }   // buffers full
    return false;
  });
  body = String();
  if (restart) { delay(300); ESP.restart(); }        // also when the answer got lost
  if (!sent) { drop(); return; }
  if (after.kind == SharkWeb::After::Menu) from_phone = true;
  if (in_tool) { if (after.kind == SharkWeb::After::Menu) back_wanted = true; return; }
  back_wanted = false;
  if (after.kind != SharkWeb::After::Nothing) { delay(120); last_tick = millis(); shark_web_obj.runAfter(after); }
}

// New firmware is coming in: nothing else runs until it is complete or stopped.
void SharkLink::updating() {
  TFT_eSPI& tft = display_obj.tft;
  const int16_t w = tft.width();
  tft.fillScreen(TFT_BLACK); tft.setFreeFont(NULL); tft.setTextSize(1); tft.setTextWrap(false);
  menu_function_obj.drawStatusBar();
  wdPanel(tft, 10, 80, w - 20, 130, WD_SURFACE, WD_EDGE, WD_CYAN);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(WD_CYAN, WD_SURFACE); tft.drawString("NEW FIRMWARE", w / 2, 102, 2);
  tft.drawString("Keep the phone close", w / 2, 190, 2);
  tft.drawRect(22, 158, w - 44, 14, WD_CYAN);
  wdPanel(tft, 10, 270, w - 20, 34, WD_SURFACE, WD_EDGE, WD_CYAN);
  tft.setTextColor(WD_CYAN, WD_SURFACE); tft.drawString("STOP", w / 2, 287, 2);
  Serial.printf("[LINK] new firmware, %u bytes\n", (unsigned)fw.size);
  int shown = -1; uint16_t tx, ty; uint32_t looked = 0;
  while (fw.open) {
    last_tick = menu_tick = millis();
    if (code) drop();                                // no new phones now
    if (connected()) quick(true);
    handle(false);
    if (!fw.open) break;
    if (fw.quiet(millis())) { fw.stop(); break; }
    keepFindable();
    if (fw.percent() != shown) {
      shown = fw.percent();
      char t[8]; snprintf(t, sizeof(t), " %d%% ", shown);
      tft.setTextColor(WD_WHITE, WD_SURFACE); tft.drawString(t, w / 2, 132, 4);
      tft.fillRect(24, 160, (w - 48) * shown / 100, 10, WD_CYAN);
    }
    if (millis() - looked > 60) {
      looked = millis();
      if (display_obj.updateTouch(&tx, &ty) && ty >= 270) { while (display_obj.updateTouch(&tx, &ty)) delay(10); fw.stop(); }
    }
    delay(1);
  }
  tft.setTextDatum(TL_DATUM);
  Serial.println(F("[LINK] update stopped, nothing changed"));
  redraw = true;
  if (menu_function_obj.current_menu) menu_function_obj.changeMenu(menu_function_obj.current_menu, true);
}

void SharkLink::tick() {
  const uint32_t now = millis();
  last_tick = menu_tick = now;
  back_wanted = false;                               // no tool left to stop
  if (code && !idle()) drop();
  if (code != shown_code) {
    shown_code = code;
    if (shown_code) drawCode(shown_code);
    else if (idle() && menu_function_obj.current_menu) menu_function_obj.changeMenu(menu_function_obj.current_menu, true);
  }
  if (!isOn()) return;
  handle(false);
  ping();
  if (fw.open) updating();
  if (millis() - screen_at > 3000) quick(false);
  if (!idle()) { keepFindable(); return; }
  if (conn != BLE_HS_CONN_HANDLE_NONE || (int32_t)(now - quiet_since) < (int32_t)SETTLE_MS) return;
  static uint32_t checked = 0;
  if (now - checked < 500) return;
  checked = now;
  if (NimBLEDevice::isInitialized()) {
    if (NimBLEDevice::getScan()->isScanning()) return;
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    if (adv && adv->isAdvertising() && ::live) return;
  }
  advertise();
}

void SharkLink::screen() {
  TFT_eSPI& tft = display_obj.tft;
  const int16_t w = tft.width();
  int8_t drawn = -1; uint16_t tx, ty;
  while (display_obj.updateTouch(&tx, &ty)) delay(10);
  auto key = [&](int16_t y, const char* t) {
    wdPanel(tft, 10, y, w - 20, 34, WD_SURFACE, WD_EDGE, WD_CYAN);
    tft.setTextDatum(MC_DATUM); tft.setTextColor(WD_CYAN, WD_SURFACE); tft.drawString(t, w / 2, y + 17, 2); tft.setTextDatum(TL_DATUM);
  };
  while (true) {
    const bool showing = shown_code;
    tick();
    if ((showing && !shown_code) || redraw) { drawn = -1; redraw = false; }
    const int8_t s = !isOn() ? 0 : wifi_scan_obj.ble_guard_locked ? 1 : connected() ? 2 : ::live ? 3 : 4;
    if (s != drawn && !shown_code) {
      drawn = s;
      tft.fillScreen(TFT_BLACK); tft.setFreeFont(NULL); tft.setTextSize(1); tft.setTextWrap(false);
      menu_function_obj.drawStatusBar();
      tft.setTextDatum(ML_DATUM); tft.setTextColor(WD_CYAN, TFT_BLACK); tft.drawString("// PHONE APP", 6, 27, 1);
      tft.setTextDatum(MC_DATUM); tft.setTextColor(WD_WHITE, TFT_BLACK);
      static const char* const big[] = {"OFF", "BLUETOOTH LOCKED", "PHONE CONNECTED", "READY TO CONNECT", "STARTING"};
      static const char* const sub[] = {"Turn it on to use the app", "Restart a few times to unlock", "", "Open the M5Shark app", ""};
      tft.drawString(big[s], w / 2, 76, 2);
      tft.setTextColor(WD_CYAN, TFT_BLACK); tft.drawString(sub[s], w / 2, 100, 2);
      tft.setTextDatum(TL_DATUM);
      key(140, isOn() ? "TURN OFF" : "TURN ON");
      key(184, "FORGET ALL PHONES");
      key(270, "BACK");
    }
    if (display_obj.updateTouch(&tx, &ty)) {
      while (display_obj.updateTouch(&tx, &ty)) delay(10);
      if (ty >= 270) break;
      if (ty >= 140 && ty < 174) { setOn(!isOn()); quiet_since = millis(); drawn = -1; }
      else if (ty >= 184 && ty < 218 && NimBLEDevice::isInitialized()) {
        drop(); NimBLEDevice::deleteAllBonds();
        tft.fillRect(10, 184, w - 20, 34, TFT_BLACK); key(184, "FORGOTTEN"); delay(900); drawn = -1;
      }
    }
    delay(12);
  }
}

#endif
