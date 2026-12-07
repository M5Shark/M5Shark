#include "SharkLab.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8)

#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_wifi.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include "esp_ieee802154.h"
#include "mdns.h"
#include "lwip/etharp.h"
#include "lwip/tcpip.h"
#include "SharkTheme.h"
#include "Display.h"
#include "MenuFunctions.h"
#include "WiFiScan.h"
#ifdef HAS_SD
  #include <SD.h>
  #include "SDInterface.h"
  extern SDInterface sd_obj;
#endif
#if defined(HAS_BT)
  #include <NimBLEDevice.h>
#endif

extern Display display_obj;
extern MenuFunctions menu_function_obj;
extern WiFiScan wifi_scan_obj;

SharkLab shark_lab_obj;

// ============================================================================
// Shared screen chrome (same look and touch zones as the Prank suite)
// ============================================================================
namespace {
  const int16_t CY0 = 46, CY1 = 280;   // content area (between title and keys)

  TFT_eSPI& T() { return display_obj.tft; }

  void drawKey(int16_t cx, int16_t cy, int16_t w, int16_t h, const char* label,
               uint16_t fill, uint16_t edge, uint16_t txt) {
    TFT_eSPI& tft = T();
    const int16_t x = cx - w / 2, y = cy - h / 2, cut = 6;
    tft.fillRect(x, y, w, h, fill);
    tft.fillTriangle(x + w - cut, y, x + w, y, x + w, y + cut, TFT_BLACK);
    tft.drawFastVLine(x, y, h, edge);
    tft.drawFastHLine(x, y + h - 1, w, edge);
    tft.drawFastVLine(x + w - 1, y + cut, h - cut, edge);
    tft.drawLine(x, y, x + w - cut, y, edge);
    tft.drawLine(x + w - cut, y, x + w - 1, y + cut, edge);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(txt, fill);
    tft.drawString(label, cx, cy, 2);
    tft.setTextDatum(TL_DATUM);
  }

  void keys(bool running, const char* go = "START", const char* halt = "STOP") {
    const int16_t y = 302, h = 34, w = 72;
    drawKey(40,  y, w, h, "BACK", WD_SURFACE, WD_CYAN, WD_CYAN);
    drawKey(120, y, w, h, go, running ? WD_SURFACE : WD_CYAN,
            running ? WD_DIM : WD_CYAN, running ? WD_DIM : TFT_BLACK);
    drawKey(200, y, w, h, halt, running ? WD_RED : WD_SURFACE,
            running ? WD_AMBER : WD_DIM, running ? TFT_BLACK : WD_DIM);
  }

  void frame(const char* title, bool running, const char* go = "START",
             const char* halt = "STOP") {
    TFT_eSPI& tft = T();
    tft.fillScreen(TFT_BLACK);
    menu_function_obj.drawStatusBar();
    const int16_t y0 = STATUS_BAR_WIDTH + 1;
    tft.setTextDatum(ML_DATUM);
    tft.setTextColor(WD_CYAN, TFT_BLACK);
    tft.drawString(title, 6, y0 + 8, 2);
    tft.drawFastHLine(0, y0 + 16, tft.width(), WD_EDGE);
    tft.drawFastHLine(0, y0 + 16, 46, WD_CYAN);
    tft.setTextDatum(TL_DATUM);
    keys(running, go, halt);
  }

  void clearBody() { T().fillRect(0, CY0, T().width(), CY1 - CY0, TFT_BLACK); }

  void msg(const char* l1, const char* l2, const char* l3, uint16_t col) {
    TFT_eSPI& tft = T();
    const int16_t w = tft.width();
    clearBody();
    tft.setTextDatum(MC_DATUM);
    if (l1 && l1[0]) { tft.setTextColor(col, TFT_BLACK);     tft.drawString(l1, w / 2, 96, 4); }
    if (l2 && l2[0]) { tft.setTextColor(WD_BONE, TFT_BLACK); tft.drawString(l2, w / 2, 150, 2); }
    if (l3 && l3[0]) { tft.setTextColor(WD_GREY, TFT_BLACK); tft.drawString(l3, w / 2, 180, 2); }
    tft.setTextDatum(TL_DATUM);
  }

  // 0=BACK 1=START 2=STOP 3=tap in content (tx/ty set) -1=nothing
  uint16_t g_tx = 0, g_ty = 0;
  int control() {
    uint16_t tx, ty;
    if (!display_obj.updateTouch(&tx, &ty, 350)) return -1;
    while (display_obj.updateTouch(&tx, &ty, 350)) delay(10);
    g_tx = tx; g_ty = ty;
    if (ty >= CY0 && ty < 278) return 3;
    if (ty < 278) return -1;
    if (tx < 80) return 0;
    if (tx < 162) return 1;
    return 2;
  }

  // Draws a string clipped to max_w pixels.
  void clip(String s, int16_t x, int16_t y, int16_t max_w, uint8_t font) {
    while (s.length() > 1 && T().textWidth(s, font) > max_w) s.remove(s.length() - 1);
    T().drawString(s, x, y, font);
  }

  void rightText(const String& s, int16_t y, uint8_t font) {
    T().setTextDatum(TR_DATUM);
    T().drawString(s, T().width() - 6, y, font);
    T().setTextDatum(TL_DATUM);
  }

  String ipStr(uint32_t a) { return IPAddress(a).toString(); }

  String macStr(const uint8_t* m) {
    char b[18];
    snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
    return String(b);
  }

  bool onLan() { return WiFi.status() == WL_CONNECTED; }

  void needLan(const char* title) {
    frame(title, false);
    msg("NOT ON WIFI", "join a network first:", "WiFi > General > Join WiFi", WD_AMBER);
    while (control() != 0) delay(20);
  }

  esp_netif_t* staIf() { return esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"); }

  // Next free SD file name like /lab/zb_3.pcap (returns "" when no SD).
  String sdName(const char* stem, const char* ext) {
    #ifdef HAS_SD
      if (!sd_obj.supported) return "";
      if (!SD.exists("/lab")) SD.mkdir("/lab");
      for (int i = 0; i < 1000; i++) {
        String p = String("/lab/") + stem + "_" + i + "." + ext;
        if (!SD.exists(p)) return p;
      }
    #endif
    return "";
  }

  // Page arrows for long lists: tap the top half = previous, bottom = next.
  void pageTap(int& page, int pages) {
    if (pages < 1) pages = 1;
    if (g_ty < (CY0 + CY1) / 2) page = page > 0 ? page - 1 : pages - 1;
    else page = (page + 1) % pages;
  }
}

// ============================================================================
// 1) Zigbee / Thread sniffer (IEEE 802.15.4 radio of the ESP32-C5)
// ============================================================================
namespace {
  struct ZbFrame { uint8_t len, ch; int8_t rssi; uint8_t lqi; uint8_t d[127]; };
  const uint8_t ZB_RING = 32;
  ZbFrame zb_ring[ZB_RING];
  volatile uint8_t zb_head = 0, zb_tail = 0;
  volatile uint32_t zb_drop = 0;
  volatile bool zb_on = false;

  enum { ZK_UNKNOWN = 0, ZK_ZIGBEE, ZK_THREAD };
  struct ZbNet {
    uint16_t pan; uint8_t ch, kind; int8_t rssi;
    uint32_t frames, last;
    char name[17];
    uint16_t dev[24]; uint8_t ndev;
  };
  const uint8_t ZB_MAXNET = 12;
  ZbNet* zb_net = nullptr;
  uint8_t zb_nnet = 0;
  uint32_t zb_chfr[16];
  uint32_t zb_total = 0, zb_acks = 0;
}

// Called by the 802.15.4 driver from interrupt context for every received
// frame (overrides the driver's weak default). frame[0] is the PHR length
// (PSDU incl. 2 trailing bytes, which the driver replaces with RSSI + LQI).
// Copy into the ring and give the buffer straight back to the driver.
void IRAM_ATTR esp_ieee802154_receive_done(uint8_t* frame, esp_ieee802154_frame_info_t* info) {
  if (zb_on) {
    const uint8_t next = (zb_head + 1) % ZB_RING;
    if (next != zb_tail) {
      ZbFrame& f = zb_ring[zb_head];
      uint8_t n = frame[0] & 0x7F;
      f.len = n; f.ch = info->channel; f.rssi = info->rssi; f.lqi = info->lqi;
      memcpy(f.d, frame + 1, n);
      zb_head = next;
    } else {
      zb_drop++;
    }
  }
  esp_ieee802154_receive_handle_done(frame);
}

namespace {
  ZbNet* zbNet(uint16_t pan, uint8_t ch) {
    for (uint8_t i = 0; i < zb_nnet; i++)
      if (zb_net[i].pan == pan && zb_net[i].ch == ch) return &zb_net[i];
    uint8_t slot = zb_nnet;
    if (zb_nnet < ZB_MAXNET) zb_nnet++;
    else {                                 // full: recycle the stalest entry
      slot = 0;
      for (uint8_t i = 1; i < ZB_MAXNET; i++)
        if (zb_net[i].last < zb_net[slot].last) slot = i;
    }
    ZbNet& n = zb_net[slot];
    memset(&n, 0, sizeof(n));
    n.pan = pan; n.ch = ch;
    return &n;
  }

  void zbParse(const ZbFrame& f) {
    const uint8_t* p = f.d;
    const int n = (int)f.len - 2;          // drop RSSI/LQI (was FCS)
    if (n < 3) return;
    zb_total++;
    if (f.ch >= 11 && f.ch <= 26) zb_chfr[f.ch - 11]++;
    const uint16_t fcf = p[0] | (p[1] << 8);
    const uint8_t type = fcf & 7;
    if (type == 2) { zb_acks++; return; }   // ACKs carry no addressing
    const bool sec = fcf & 0x08, panc = fcf & 0x40;
    const uint8_t dm = (fcf >> 10) & 3, sm = (fcf >> 14) & 3;
    int i = 3;
    uint16_t dpan = 0xFFFF, span = 0xFFFF, saddr = 0xFFFF;
    if (dm) {
      if (i + 2 > n) return;
      dpan = p[i] | (p[i + 1] << 8); i += 2;
      i += (dm == 2) ? 2 : (dm == 3) ? 8 : 0;
    }
    if (sm) {
      if (!panc) { if (i + 2 > n) return; span = p[i] | (p[i + 1] << 8); i += 2; }
      else span = dpan;
      if (sm == 2) { if (i + 2 > n) return; saddr = p[i] | (p[i + 1] << 8); i += 2; }
      else if (sm == 3) i += 8;
    }
    const uint16_t pan = sm ? span : dpan;
    if (pan == 0xFFFF) return;              // broadcast-PAN beacon requests etc.

    ZbNet* net = zbNet(pan, f.ch);
    net->frames++; net->rssi = f.rssi; net->last = millis();
    if (sm == 2 && saddr < 0xFFF8) {
      bool seen = false;
      for (uint8_t k = 0; k < net->ndev; k++) if (net->dev[k] == saddr) { seen = true; break; }
      if (!seen && net->ndev < 24) net->dev[net->ndev++] = saddr;
    }

    if (type == 0 && !sec) {                // beacon: read the payload protocol id
      i += 2;                               // superframe spec
      if (i >= n) return;
      const uint8_t gc = p[i++] & 7;        // GTS spec
      if (gc) i += 1 + 3 * gc;
      if (i >= n) return;
      const uint8_t pend = p[i++];          // pending address spec
      i += 2 * (pend & 7) + 8 * ((pend >> 4) & 7);
      if (i >= n) return;
      if (p[i] == 0x00) net->kind = ZK_ZIGBEE;
      else if (p[i] == 0x03 && i + 18 <= n) {
        net->kind = ZK_THREAD;
        memcpy(net->name, p + i + 2, 16);
        net->name[16] = 0;
      }
    } else if (type == 1 && net->kind == ZK_UNKNOWN && i < n) {
      if (sec) net->kind = ZK_THREAD;       // MAC-layer security = Thread style
      else if (((p[i] >> 2) & 0x0F) == 2) net->kind = ZK_ZIGBEE;   // NWK v2 (PRO)
      else if ((p[i] & 0xE0) == 0x60) net->kind = ZK_THREAD;       // 6LoWPAN IPHC
    }
  }

  void zbTune(uint8_t ch) {
    esp_ieee802154_set_channel(ch);
    esp_ieee802154_receive();
  }

  void zbDraw(uint8_t ch, bool hop, const String& pcap) {
    TFT_eSPI& tft = T();
    clearBody();
    tft.setTextColor(WD_BONE, TFT_BLACK);
    tft.drawString(String("CH ") + ch + (hop ? " HOP" : " LOCK") + "   FRAMES " + zb_total
                   + "   DROP " + zb_drop, 6, 50, 1);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(pcap.length() ? String("PCAP ") + pcap : String("PCAP off (no SD)"), 6, 62, 1);
    tft.drawString("tap list: HOP / lock channel", 6, 74, 1);

    // Networks, most active first.
    uint8_t order[ZB_MAXNET];
    for (uint8_t i = 0; i < zb_nnet; i++) order[i] = i;
    for (uint8_t a = 0; a < zb_nnet; a++)
      for (uint8_t b = a + 1; b < zb_nnet; b++)
        if (zb_net[order[b]].frames > zb_net[order[a]].frames) { uint8_t t = order[a]; order[a] = order[b]; order[b] = t; }
    if (!zb_nnet) {
      tft.setTextColor(WD_DIM, TFT_BLACK);
      tft.drawString("listening... no 802.15.4 PANs yet", 6, 100, 2);
    }
    const uint8_t rows = zb_nnet < 6 ? zb_nnet : 6;
    for (uint8_t r = 0; r < rows; r++) {
      const ZbNet& n = zb_net[order[r]];
      const int16_t y = 90 + r * 24;
      const char* k = n.kind == ZK_ZIGBEE ? "ZIGBEE" : n.kind == ZK_THREAD ? "THREAD" : "802.15.4";
      const uint16_t col = n.kind == ZK_ZIGBEE ? WD_AMBER : n.kind == ZK_THREAD ? WD_CYAN : WD_BONE;
      char head[40];
      snprintf(head, sizeof(head), "PAN %04X  CH%u  %s", n.pan, n.ch, k);
      tft.setTextColor(col, TFT_BLACK);
      tft.drawString(head, 6, y, 2);
      rightText(String(n.rssi) + "dBm", y + 4, 1);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      String l2 = String("fr ") + n.frames + "  dev " + n.ndev;
      if (n.name[0]) l2 += String("  \"") + n.name + "\"";
      clip(l2, 6, y + 15, 228, 1);
    }

    // Per-channel activity strip (11..26).
    uint32_t mx = 1;
    for (uint8_t i = 0; i < 16; i++) if (zb_chfr[i] > mx) mx = zb_chfr[i];
    for (uint8_t i = 0; i < 16; i++) {
      const int16_t x = 8 + i * 14, h = zb_chfr[i] ? 3 + (int)(30 * zb_chfr[i] / mx) : 1;
      tft.fillRect(x, 268 - h, 11, h, (i + 11 == ch) ? WD_CYAN : WD_DIM);
    }
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString("11", 8, 270, 1);
    rightText("26", 270, 1);
  }
}

void SharkLab::zigbeeSniffer() {
  bool running = false, hop = true;
  uint8_t ch = 11;
  uint32_t last_hop = 0, last_draw = 0, last_flush = 0;
  String pcap_name;
  #ifdef HAS_SD
    File pcap;
  #endif

  auto stop = [&]() {
    if (!running) return;
    zb_on = false;
    esp_ieee802154_set_promiscuous(false);
    esp_ieee802154_disable();
    #ifdef HAS_SD
      if (pcap) pcap.close();
    #endif
    running = false;
  };

  frame("ZIGBEE / THREAD", running);
  msg("802.15.4 SNIFF", "Zigbee, Thread, Matter", "WiFi pauses while sniffing", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) { stop(); if (zb_net) { free(zb_net); zb_net = nullptr; } return; }
    if (c == 1 && !running) {
      if (!zb_net) zb_net = (ZbNet*)calloc(ZB_MAXNET, sizeof(ZbNet));
      if (!zb_net) { msg("NO MEMORY", "", "", WD_RED); continue; }
      zb_nnet = 0; zb_total = zb_acks = zb_drop = 0;
      memset(zb_chfr, 0, sizeof(zb_chfr));
      // The 2.4 GHz radio is shared: park WiFi and BLE so 802.15.4 owns it.
      esp_wifi_set_promiscuous(false);
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
      #ifdef HAS_BT
        if (wifi_scan_obj.ble_initialized) wifi_scan_obj.bleSoftStop();
      #endif
      zb_head = zb_tail = 0;
      if (esp_ieee802154_enable() != ESP_OK) { msg("RADIO FAIL", "802.15.4 enable failed", "", WD_RED); continue; }
      esp_ieee802154_set_promiscuous(true);
      esp_ieee802154_set_rx_when_idle(true);
      pcap_name = sdName("zb", "pcap");
      #ifdef HAS_SD
        if (pcap_name.length()) {
          pcap = SD.open(pcap_name, FILE_WRITE);
          if (pcap) {
            // libpcap global header, LINKTYPE_IEEE802_15_4_NOFCS (230).
            const uint32_t hdr[6] = {0xa1b2c3d4, 0x00040002, 0, 0, 256, 230};
            pcap.write((const uint8_t*)hdr, sizeof(hdr));
          } else pcap_name = "";
        }
      #endif
      zb_on = true;
      ch = 11; zbTune(ch); last_hop = millis();
      running = true;
      frame("ZIGBEE / THREAD", running);
      zbDraw(ch, hop, pcap_name);
    }
    if (c == 2 && running) {
      stop();
      frame("ZIGBEE / THREAD", running);
      char l2[40];
      snprintf(l2, sizeof(l2), "%lu frames, %u PANs", (unsigned long)zb_total, zb_nnet);
      msg("STOPPED", l2, pcap_name.length() ? pcap_name.c_str() : "", WD_AMBER);
    }
    if (c == 3 && running) {                // cycle HOP -> lock current ch -> next...
      if (hop) hop = false;
      else if (ch < 26) { ch++; zbTune(ch); }
      else { hop = true; ch = 11; zbTune(ch); }
      last_draw = 0;
    }
    if (running) {
      while (zb_tail != zb_head) {
        const ZbFrame& f = zb_ring[zb_tail];
        zbParse(f);
        #ifdef HAS_SD
          if (pcap && f.len > 2) {
            const uint32_t ms = millis();
            const uint32_t rec[4] = {ms / 1000, (ms % 1000) * 1000,
                                     (uint32_t)(f.len - 2), (uint32_t)(f.len - 2)};
            pcap.write((const uint8_t*)rec, sizeof(rec));
            pcap.write(f.d, f.len - 2);
          }
        #endif
        zb_tail = (zb_tail + 1) % ZB_RING;
      }
      const uint32_t now = millis();
      if (hop && now - last_hop > 350) { last_hop = now; ch = ch >= 26 ? 11 : ch + 1; zbTune(ch); }
      #ifdef HAS_SD
        if (pcap && now - last_flush > 2000) { last_flush = now; pcap.flush(); }
      #endif
      if (now - last_draw > 600) { last_draw = now; zbDraw(ch, hop, pcap_name); }
    }
    delay(10);
  }
}

// ============================================================================
// 2) LAN discovery: mDNS + SSDP/UPnP + NetBIOS
// ============================================================================
namespace {
  struct LanHost { uint32_t ip; char name[26]; char kind[12]; uint8_t src; };
  const uint8_t LAN_MAX = 48;
  enum { SRC_MDNS = 1, SRC_SSDP = 2, SRC_NBNS = 4, SRC_NET = 8 };

  LanHost* lan = nullptr;
  uint8_t lan_n = 0;

  bool genericKind(const char* k) { return !k[0] || !strcmp(k, "WEB") || !strcmp(k, "UPNP"); }

  LanHost* lanAdd(uint32_t ip, const String& name, const char* kind, uint8_t src) {
    if (!ip) return nullptr;
    LanHost* h = nullptr;
    for (uint8_t i = 0; i < lan_n; i++) if (lan[i].ip == ip) { h = &lan[i]; break; }
    if (!h) {
      if (lan_n >= LAN_MAX) return nullptr;
      h = &lan[lan_n++];
      memset(h, 0, sizeof(*h));
      h->ip = ip;
    }
    h->src |= src;
    if (name.length() && !h->name[0]) strlcpy(h->name, name.c_str(), sizeof(h->name));
    if (kind && kind[0] && genericKind(h->kind)) strlcpy(h->kind, kind, sizeof(h->kind));
    return h;
  }

  // --- mDNS ------------------------------------------------------------------
  const char* const MDNS_SVC[][2] = {
    {"_ipp", "PRINTER"}, {"_printer", "PRINTER"}, {"_googlecast", "CHROMECAST"},
    {"_airplay", "AIRPLAY"}, {"_raop", "SPEAKER"}, {"_hap", "HOMEKIT"},
    {"_smb", "FILESHARE"}, {"_ssh", "SSH"}, {"_spotify-connect", "SPEAKER"},
    {"_amzn-wplay", "FIRE TV"}, {"_rtsp", "CAMERA"}, {"_matter", "MATTER"},
    {"_esphomelib", "ESPHOME"}, {"_companion-link", "APPLE"}, {"_sonos", "SONOS"},
    {"_workstation", "PC"}, {"_http", "WEB"},
  };
  const uint8_t MDNS_N = sizeof(MDNS_SVC) / sizeof(MDNS_SVC[0]);

  void mdnsResult(mdns_result_t* res, const char* kind) {
    for (mdns_result_t* r = res; r; r = r->next) {
      String nm = r->hostname ? String(r->hostname) : String(r->instance_name ? r->instance_name : "");
      uint32_t ip = 0;
      for (mdns_ip_addr_t* a = r->addr; a; a = a->next)
        if (a->addr.type == ESP_IPADDR_TYPE_V4) { ip = a->addr.u_addr.ip4.addr; break; }
      if (!ip && r->hostname) {
        esp_ip4_addr_t a4;
        if (mdns_query_a(r->hostname, 400, &a4) == ESP_OK) ip = a4.addr;
      }
      if (r->instance_name && r->instance_name[0]) nm = r->instance_name;
      lanAdd(ip, nm, kind, SRC_MDNS);
    }
  }

  void runMdns() {
    const bool mine = mdns_init() == ESP_OK;   // already running (Web Control) is fine
    if (mine) mdns_hostname_set("m5shark-lab");
    mdns_search_once_t* s[MDNS_N];
    for (uint8_t k = 0; k < MDNS_N; k++)
      s[k] = mdns_query_async_new(NULL, MDNS_SVC[k][0], "_tcp", MDNS_TYPE_PTR, 2500, 12, NULL);
    const uint32_t t0 = millis();
    uint8_t left = MDNS_N;
    while (left && millis() - t0 < 4000) {
      for (uint8_t k = 0; k < MDNS_N; k++) {
        if (!s[k]) continue;
        mdns_result_t* res = nullptr;
        uint8_t num = 0;
        if (mdns_query_async_get_results(s[k], 0, &res, &num)) {
          if (res) { mdnsResult(res, MDNS_SVC[k][1]); mdns_query_results_free(res); }
          mdns_query_async_delete(s[k]);
          s[k] = nullptr; left--;
        }
      }
      delay(50);
    }
    for (uint8_t k = 0; k < MDNS_N; k++) if (s[k]) mdns_query_async_delete(s[k]);
    if (mine) mdns_free();
  }

  // --- SSDP / UPnP -----------------------------------------------------------
  String header(const String& pkt, const char* key) {   // key in lower case
    String low = pkt; low.toLowerCase();
    int i = low.indexOf(key);
    if (i < 0) return "";
    i += strlen(key);
    int e = pkt.indexOf('\r', i);
    String v = pkt.substring(i, e < 0 ? pkt.length() : e);
    v.trim();
    return v;
  }

  String xmlTag(const String& x, const char* tag) {
    String open = String("<") + tag + ">";
    int a = x.indexOf(open);
    if (a < 0) return "";
    a += open.length();
    int b = x.indexOf('<', a);
    return b > a ? x.substring(a, b) : "";
  }

  // Fetches a UPnP description (LOCATION URL) and returns its XML (<= 6 KB).
  String fetchDesc(const String& url) {
    if (!url.startsWith("http://")) return "";
    String rest = url.substring(7);
    int slash = rest.indexOf('/');
    String hostport = slash < 0 ? rest : rest.substring(0, slash);
    String path = slash < 0 ? "/" : rest.substring(slash);
    int colon = hostport.indexOf(':');
    String host = colon < 0 ? hostport : hostport.substring(0, colon);
    uint16_t port = colon < 0 ? 80 : hostport.substring(colon + 1).toInt();
    WiFiClient cl;
    if (!cl.connect(host.c_str(), port, 1200)) return "";
    cl.print(String("GET ") + path + " HTTP/1.0\r\nHost: " + hostport + "\r\nConnection: close\r\n\r\n");
    String body;
    const uint32_t t0 = millis();
    while ((cl.connected() || cl.available()) && millis() - t0 < 1800 && body.length() < 6144) {
      while (cl.available() && body.length() < 6144) body += (char)cl.read();
      delay(5);
    }
    cl.stop();
    return body;
  }

  const char* ssdpKind(const String& all) {
    String s = all; s.toLowerCase();
    if (s.indexOf("internetgatewaydevice") >= 0 || s.indexOf("wanconnection") >= 0) return "ROUTER";
    if (s.indexOf("roku") >= 0) return "ROKU";
    if (s.indexOf("sonos") >= 0) return "SONOS";
    if (s.indexOf("hue") >= 0 || s.indexOf("philips") >= 0) return "HUE";
    if (s.indexOf("samsung") >= 0 || s.indexOf("webos") >= 0 || s.indexOf("lg") == 0 ||
        s.indexOf("dial") >= 0 || s.indexOf("tv") >= 0) return "SMART TV";
    if (s.indexOf("printer") >= 0) return "PRINTER";
    if (s.indexOf("mediaserver") >= 0 || s.indexOf("nas") >= 0 || s.indexOf("synology") >= 0) return "NAS/MEDIA";
    if (s.indexOf("mediarenderer") >= 0) return "MEDIA";
    if (s.indexOf("camera") >= 0 || s.indexOf("ipcam") >= 0) return "CAMERA";
    return "UPNP";
  }

  void runSsdp() {
    WiFiUDP u;
    if (!u.begin(1901)) return;
    const char* ms = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\n"
                     "MAN: \"ssdp:discover\"\r\nMX: 2\r\nST: ssdp:all\r\n\r\n";
    struct Loc { uint32_t ip; String url, server; };
    Loc locs[12];
    uint8_t nloc = 0;
    char buf[640];
    const uint32_t t0 = millis();
    uint8_t sent = 0;
    while (millis() - t0 < 3500) {
      if (sent < 2 && millis() - t0 >= sent * 1000u) {
        u.beginPacket(IPAddress(239, 255, 255, 250), 1900);
        u.write((const uint8_t*)ms, strlen(ms));
        u.endPacket();
        sent++;
      }
      int sz = u.parsePacket();
      if (sz > 0) {
        int n = u.read((uint8_t*)buf, sizeof(buf) - 1);
        buf[n > 0 ? n : 0] = 0;
        uint32_t ip = (uint32_t)u.remoteIP();
        String pkt(buf);
        String server = header(pkt, "\nserver:");
        lanAdd(ip, "", ssdpKind(server), SRC_SSDP);
        bool have = false;
        for (uint8_t i = 0; i < nloc; i++) if (locs[i].ip == ip) { have = true; break; }
        if (!have && nloc < 12) {
          String loc = header(pkt, "\nlocation:");
          if (loc.length()) { locs[nloc].ip = ip; locs[nloc].url = loc; locs[nloc].server = server; nloc++; }
        }
      }
      delay(5);
    }
    u.stop();
    for (uint8_t i = 0; i < nloc; i++) {
      String x = fetchDesc(locs[i].url);
      if (!x.length()) continue;
      String fn = xmlTag(x, "friendlyName");
      String model = xmlTag(x, "modelName");
      String nm = fn.length() ? fn : model;
      String kind = ssdpKind(xmlTag(x, "deviceType") + " " + locs[i].server + " " +
                             xmlTag(x, "manufacturer") + " " + model);
      LanHost* h = lanAdd(locs[i].ip, nm, kind.c_str(), SRC_SSDP);
      if (h && nm.length() && !strcmp(h->name, "")) strlcpy(h->name, nm.c_str(), sizeof(h->name));
    }
  }

  // --- NetBIOS node-status sweep of the /24 -----------------------------------
  void runNbns() {
    const uint32_t me = (uint32_t)WiFi.localIP();
    const uint32_t base = me & 0x00FFFFFF;            // a.b.c.0 (lwip byte order)
    WiFiUDP u;
    if (!u.begin(1137)) return;
    uint8_t q[50] = {0x13, 0x37, 0x00, 0x00, 0x00, 0x01, 0, 0, 0, 0, 0, 0, 0x20, 'C', 'K'};
    for (uint8_t i = 15; i < 45; i++) q[i] = 'A';     // "*" + 15 NULs, half-ASCII encoded
    q[45] = 0x00; q[46] = 0x00; q[47] = 0x21; q[48] = 0x00; q[49] = 0x01;
    uint8_t buf[600];
    auto drain = [&]() {
      int sz;
      while ((sz = u.parsePacket()) > 0) {
        int n = u.read(buf, sizeof(buf));
        if (n < 57) continue;
        uint8_t cnt = buf[56];
        for (uint8_t k = 0; k < cnt && 57 + k * 18 + 18 <= n; k++) {
          const uint8_t* e = buf + 57 + k * 18;
          if (e[15] == 0x00 && !(e[16] & 0x80)) {    // workstation name, unique
            char nm[16]; memcpy(nm, e, 15); nm[15] = 0;
            String s(nm); s.trim();
            lanAdd((uint32_t)u.remoteIP(), s, "WINDOWS", SRC_NBNS);
            break;
          }
        }
      }
    };
    for (uint16_t h = 1; h < 255; h++) {
      const uint32_t ip = base | ((uint32_t)h << 24);
      if (ip == me) continue;
      u.beginPacket(IPAddress(ip), 137);
      u.write(q, sizeof(q));
      u.endPacket();
      if ((h & 15) == 0) { delay(4); drain(); }
    }
    const uint32_t t0 = millis();
    while (millis() - t0 < 2000) { drain(); delay(10); }
    u.stop();
  }

  void lanDraw(int page) {
    TFT_eSPI& tft = T();
    clearBody();
    // Sort by IP (last octet) for a stable list.
    for (uint8_t a = 0; a < lan_n; a++)
      for (uint8_t b = a + 1; b < lan_n; b++)
        if (__builtin_bswap32(lan[b].ip) < __builtin_bswap32(lan[a].ip)) { LanHost t = lan[a]; lan[a] = lan[b]; lan[b] = t; }
    const int per = 8, pages = lan_n ? (lan_n + per - 1) / per : 1;
    tft.setTextColor(WD_BONE, TFT_BLACK);
    tft.drawString(String("HOSTS ") + lan_n + "   page " + (page + 1) + "/" + pages, 6, 50, 1);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    rightText("M=mDNS U=UPnP N=NetBIOS", 50, 1);
    for (int r = 0; r < per; r++) {
      const int idx = page * per + r;
      if (idx >= lan_n) break;
      const LanHost& h = lan[idx];
      const int16_t y = 64 + r * 26;
      tft.setTextColor(WD_CYAN, TFT_BLACK);
      tft.drawString(ipStr(h.ip), 6, y, 2);
      tft.setTextColor(strcmp(h.kind, "ROUTER") ? WD_AMBER : WD_RED, TFT_BLACK);
      rightText(h.kind[0] ? String(h.kind) : String("HOST"), y + 1, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      String tag = String((h.src & SRC_MDNS) ? "M" : "") + ((h.src & SRC_SSDP) ? "U" : "") +
                   ((h.src & SRC_NBNS) ? "N" : "");
      clip(String(h.name[0] ? h.name : "-") + "  [" + tag + "]", 6, y + 16, 228, 1);
    }
  }

  void lanSave() {
    #ifdef HAS_SD
      String p = sdName("lan", "csv");
      if (!p.length()) return;
      File f = SD.open(p, FILE_WRITE);
      if (!f) return;
      f.println("ip,name,kind,sources");
      for (uint8_t i = 0; i < lan_n; i++)
        f.printf("%s,\"%s\",%s,%u\n", ipStr(lan[i].ip).c_str(), lan[i].name, lan[i].kind, lan[i].src);
      f.close();
    #endif
  }
}

void SharkLab::lanDiscovery() {
  if (!onLan()) { needLan("LAN DISCOVERY"); return; }
  if (!lan) lan = (LanHost*)calloc(LAN_MAX, sizeof(LanHost));
  if (!lan) return;
  int page = 0;
  bool have = false;
  frame("LAN DISCOVERY", false, "SCAN", "CLEAR");
  msg("READY", WiFi.SSID().c_str(), "finds printers, TVs, cams, PCs", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) { free(lan); lan = nullptr; lan_n = 0; return; }
    if (c == 1) {
      if (!onLan()) { msg("WIFI LOST", "join again and rescan", "", WD_RED); continue; }
      lan_n = 0; page = 0;
      frame("LAN DISCOVERY", true, "SCAN", "CLEAR");
      lanAdd((uint32_t)WiFi.gatewayIP(), "gateway", "ROUTER", SRC_NET);
      msg("mDNS...", "Bonjour / Avahi services", "", WD_CYAN);   runMdns();
      msg("SSDP...", "UPnP devices + descriptions", "", WD_CYAN); runSsdp();
      msg("NETBIOS...", "Windows names on the /24", "", WD_CYAN); runNbns();
      lanSave();
      have = true;
      frame("LAN DISCOVERY", false, "SCAN", "CLEAR");
      lanDraw(page);
    }
    if (c == 2) { lan_n = 0; have = false; frame("LAN DISCOVERY", false, "SCAN", "CLEAR");
                  msg("CLEARED", "", "", WD_AMBER); }
    if (c == 3 && have) { pageTap(page, (lan_n + 7) / 8); lanDraw(page); }
    delay(20);
  }
}

// ============================================================================
// 3) WiFi security audit
// ============================================================================
namespace {
  struct AuditRow { char ssid[33]; uint8_t ch, sev; int8_t rssi; char issue[34]; };

  uint8_t auditOne(const wifi_ap_record_t* r, char* issue, size_t n) {
    const wifi_auth_mode_t a = r->authmode;
    const bool tkip = r->pairwise_cipher == WIFI_CIPHER_TYPE_TKIP ||
                      r->pairwise_cipher == WIFI_CIPHER_TYPE_TKIP_CCMP ||
                      r->group_cipher == WIFI_CIPHER_TYPE_TKIP ||
                      r->group_cipher == WIFI_CIPHER_TYPE_TKIP_CCMP;
    if (a == WIFI_AUTH_OPEN)    { strlcpy(issue, "OPEN: no encryption", n); return 3; }
    if (a == WIFI_AUTH_WEP)     { strlcpy(issue, "WEP: breakable in minutes", n); return 3; }
    if (a == WIFI_AUTH_WPA_PSK) { strlcpy(issue, "WPA1: obsolete, TKIP", n); return 2; }
    if (tkip)                   { strlcpy(issue, "TKIP cipher still allowed", n); return 2; }
    if (r->wps)                 { strlcpy(issue, "WPS on: PIN / Pixie risk", n); return 2; }
    if (a == WIFI_AUTH_OWE)     { strlcpy(issue, "OWE enhanced open", n); return 0; }
    if (a == WIFI_AUTH_WPA2_PSK || a == WIFI_AUTH_WPA_WPA2_PSK) {
      strlcpy(issue, "WPA2-PSK only, no WPA3", n); return 1;
    }
    if (a == WIFI_AUTH_WPA2_WPA3_PSK) { strlcpy(issue, "WPA2/WPA3 transition", n); return 0; }
    if (a == WIFI_AUTH_WPA3_PSK)      { strlcpy(issue, "WPA3-SAE", n); return 0; }
    strlcpy(issue, "enterprise / other", n);
    return 0;
  }
}

void SharkLab::wifiAudit() {
  const char* SEV[4] = {"OK", "WARN", "HIGH", "CRIT"};
  AuditRow* rows = nullptr;
  int nrows = 0, page = 0;
  frame("WIFI AUDIT", false, "SCAN", "CLEAR");
  msg("READY", "rates every nearby network", "open / WEP / TKIP / WPS / WPA2", WD_DIM);

  auto draw = [&]() {
    TFT_eSPI& tft = T();
    clearBody();
    int cnt[4] = {0, 0, 0, 0};
    for (int i = 0; i < nrows; i++) cnt[rows[i].sev]++;
    const int per = 8, pages = nrows ? (nrows + per - 1) / per : 1;
    tft.setTextColor(WD_RED, TFT_BLACK);   tft.drawString(String("CRIT ") + cnt[3], 6, 50, 1);
    tft.setTextColor(WD_AMBER, TFT_BLACK); tft.drawString(String("HIGH ") + cnt[2], 56, 50, 1);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK); tft.drawString(String("WARN ") + cnt[1], 106, 50, 1);
    tft.setTextColor(WD_CYAN, TFT_BLACK);  tft.drawString(String("OK ") + cnt[0], 156, 50, 1);
    tft.setTextColor(WD_GREY, TFT_BLACK);  rightText(String(page + 1) + "/" + pages, 50, 1);
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= nrows) break;
      const AuditRow& a = rows[i];
      const int16_t y = 64 + r * 26;
      const uint16_t col = a.sev == 3 ? WD_RED : a.sev == 2 ? WD_AMBER : a.sev == 1 ? TFT_YELLOW : WD_CYAN;
      tft.fillRect(6, y + 2, 34, 12, col);
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(TFT_BLACK, col);
      tft.drawString(SEV[a.sev], 23, y + 8, 1);
      tft.setTextDatum(TL_DATUM);
      tft.setTextColor(WD_BONE, TFT_BLACK);
      clip(a.ssid[0] ? String(a.ssid) : String("<hidden>"), 46, y, 130, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      rightText(String("ch") + a.ch + " " + a.rssi, y + 4, 1);
      tft.drawString(a.issue, 46, y + 16, 1);
    }
  };

  while (true) {
    int c = control();
    if (c == 0) { if (rows) free(rows); WiFi.scanDelete(); return; }
    if (c == 1) {
      frame("WIFI AUDIT", true, "SCAN", "CLEAR");
      msg("SCANNING", "2.4 + 5 GHz, hidden too", "", WD_CYAN);
      if (!onLan()) { esp_wifi_set_promiscuous(false); WiFi.mode(WIFI_STA); }
      int n = WiFi.scanNetworks(false, true);
      if (rows) { free(rows); rows = nullptr; }
      nrows = 0; page = 0;
      if (n > 0) rows = (AuditRow*)calloc(n, sizeof(AuditRow));
      for (int i = 0; rows && i < n; i++) {
        const wifi_ap_record_t* r = (const wifi_ap_record_t*)WiFi.getScanInfoByIndex(i);
        if (!r) continue;
        AuditRow& a = rows[nrows++];
        strlcpy(a.ssid, (const char*)r->ssid, sizeof(a.ssid));
        a.ch = r->primary; a.rssi = r->rssi;
        a.sev = auditOne(r, a.issue, sizeof(a.issue));
      }
      WiFi.scanDelete();
      for (int x = 0; x < nrows; x++)       // worst first, then strongest
        for (int y = x + 1; y < nrows; y++)
          if (rows[y].sev > rows[x].sev || (rows[y].sev == rows[x].sev && rows[y].rssi > rows[x].rssi)) {
            AuditRow t = rows[x]; rows[x] = rows[y]; rows[y] = t;
          }
      #ifdef HAS_SD
        String p = sdName("audit", "csv");
        if (p.length() && nrows) {
          File f = SD.open(p, FILE_WRITE);
          if (f) {
            f.println("severity,ssid,channel,rssi,issue");
            for (int i = 0; i < nrows; i++)
              f.printf("%s,\"%s\",%u,%d,%s\n", SEV[rows[i].sev], rows[i].ssid, rows[i].ch, rows[i].rssi, rows[i].issue);
            f.close();
          }
        }
      #endif
      frame("WIFI AUDIT", false, "SCAN", "CLEAR");
      if (nrows) draw(); else msg("NO NETWORKS", "", "", WD_AMBER);
    }
    if (c == 2) { if (rows) { free(rows); rows = nullptr; } nrows = 0;
                  frame("WIFI AUDIT", false, "SCAN", "CLEAR"); msg("CLEARED", "", "", WD_AMBER); }
    if (c == 3 && nrows) { pageTap(page, (nrows + 7) / 8); draw(); }
    delay(20);
  }
}

// ============================================================================
// 4) Rogue DHCP detector
// ============================================================================
namespace {
  struct Offer { uint32_t server, from, yi, router, dns; };

  // Sends DHCPDISCOVER (broadcast flag set, so every server broadcasts its
  // OFFER back) and collects the offers. The DHCP client is paused for the
  // probe so this tool can own UDP port 68, then restarted (lease renews).
  int dhcpProbe(Offer* out, int max) {
    esp_netif_t* nif = staIf();
    if (!nif) return -1;
    esp_netif_ip_info_t saved;
    esp_netif_dns_info_t dns;
    esp_netif_get_ip_info(nif, &saved);
    esp_netif_get_dns_info(nif, ESP_NETIF_DNS_MAIN, &dns);
    esp_netif_dhcpc_stop(nif);
    esp_netif_set_ip_info(nif, &saved);          // keep the address during the probe
    esp_netif_set_dns_info(nif, ESP_NETIF_DNS_MAIN, &dns);

    int n = 0;
    WiFiUDP u;
    if (u.begin(68)) {
      uint8_t mac[6];
      WiFi.macAddress(mac);
      const uint32_t xid = esp_random();
      uint8_t pkt[300] = {0};
      pkt[0] = 1; pkt[1] = 1; pkt[2] = 6;
      memcpy(pkt + 4, &xid, 4);
      pkt[10] = 0x80;                            // BROADCAST flag
      memcpy(pkt + 28, mac, 6);
      const uint8_t opts[] = {0x63, 0x82, 0x53, 0x63, 53, 1, 1, 55, 4, 1, 3, 6, 54, 255};
      memcpy(pkt + 236, opts, sizeof(opts));
      uint8_t buf[600];
      const uint32_t t0 = millis();
      uint8_t sent = 0;
      while (millis() - t0 < 5000) {
        if (sent < 3 && millis() - t0 >= sent * 1500u) {
          u.beginPacket(IPAddress(255, 255, 255, 255), 67);
          u.write(pkt, sizeof(pkt));
          u.endPacket();
          sent++;
        }
        int sz = u.parsePacket();
        if (sz > 0) {
          int len = u.read(buf, sizeof(buf));
          if (len > 240 && buf[0] == 2 && !memcmp(buf + 4, &xid, 4) &&
              buf[236] == 0x63 && buf[237] == 0x82 && buf[238] == 0x53 && buf[239] == 0x63) {
            Offer o = {0, (uint32_t)u.remoteIP(), 0, 0, 0};
            memcpy(&o.yi, buf + 16, 4);
            uint8_t type = 0;
            for (int i = 240; i + 1 < len && buf[i] != 255; ) {
              const uint8_t code = buf[i], l = buf[i + 1];
              if (code == 0) { i++; continue; }
              if (i + 2 + l > len) break;
              const uint8_t* v = buf + i + 2;
              if (code == 53 && l >= 1) type = v[0];
              if (code == 54 && l >= 4) memcpy(&o.server, v, 4);
              if (code == 3 && l >= 4) memcpy(&o.router, v, 4);
              if (code == 6 && l >= 4) memcpy(&o.dns, v, 4);
              i += 2 + l;
            }
            if (type == 2) {
              if (!o.server) o.server = o.from;
              bool dup = false;
              for (int k = 0; k < n; k++) if (out[k].server == o.server) { dup = true; break; }
              if (!dup && n < max) out[n++] = o;
            }
          }
        }
        delay(5);
      }
      u.stop();
    } else n = -1;
    esp_netif_dhcpc_start(nif);                  // hand the lease back to the client
    return n;
  }
}

void SharkLab::rogueDhcp() {
  if (!onLan()) { needLan("ROGUE DHCP"); return; }
  frame("ROGUE DHCP", false, "PROBE", "CLEAR");
  msg("READY", "counts DHCP servers on this LAN", "more than one = rogue / MITM", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) return;
    if (c == 2) { frame("ROGUE DHCP", false, "PROBE", "CLEAR"); msg("CLEARED", "", "", WD_AMBER); }
    if (c != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again", "", WD_RED); continue; }
    const uint32_t gw = (uint32_t)WiFi.gatewayIP();
    frame("ROGUE DHCP", true, "PROBE", "CLEAR");
    msg("PROBING", "3x DHCPDISCOVER, 5 s", "lease renews afterwards", WD_CYAN);
    Offer off[6];
    const int n = dhcpProbe(off, 6);
    frame("ROGUE DHCP", false, "PROBE", "CLEAR");
    if (n < 0) { msg("PORT BUSY", "could not open UDP 68", "", WD_RED); continue; }
    if (n == 0) { msg("NO OFFER", "server stayed silent", "some routers ignore re-probes", WD_AMBER); continue; }
    TFT_eSPI& tft = T();
    clearBody();
    bool mismatch = false;
    for (int i = 0; i < n; i++) if (off[i].router && off[i].router != gw) mismatch = true;
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(n > 1 ? WD_RED : mismatch ? WD_AMBER : WD_CYAN, TFT_BLACK);
    tft.drawString(n > 1 ? "ROGUE DHCP!" : mismatch ? "GATEWAY DIFFERS" : "1 SERVER - OK", tft.width() / 2, 66, 4);
    tft.setTextDatum(TL_DATUM);
    for (int i = 0; i < n && i < 4; i++) {
      const int16_t y = 92 + i * 46;
      tft.setTextColor(WD_BONE, TFT_BLACK);
      tft.drawString(String("server ") + ipStr(off[i].server) + (off[i].from != off[i].server ? String(" via ") + ipStr(off[i].from) : ""), 6, y, 2);
      tft.setTextColor(off[i].router && off[i].router != gw ? WD_AMBER : WD_GREY, TFT_BLACK);
      tft.drawString(String("router ") + ipStr(off[i].router) + "  dns " + ipStr(off[i].dns), 6, y + 17, 1);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      tft.drawString(String("offered ") + ipStr(off[i].yi), 6, y + 28, 1);
    }
  }
}

// ============================================================================
// 5) ARP guard: gateway MAC + DNS change alarm
// ============================================================================
namespace {
  // Asks lwIP for the gateway's MAC (sends an ARP request, then reads the
  // cache) and counts other IPs that share that same MAC.
  bool gwMac(uint32_t gw_ip, uint8_t out[6], uint8_t& shared, uint32_t& shared_ip) {
    struct netif* nif = (struct netif*)esp_netif_get_netif_impl(staIf());
    if (!nif) return false;
    ip4_addr_t gw; gw.addr = gw_ip;
    LOCK_TCPIP_CORE();
    etharp_request(nif, &gw);
    UNLOCK_TCPIP_CORE();
    delay(350);
    bool ok = false;
    shared = 0; shared_ip = 0;
    LOCK_TCPIP_CORE();
    struct eth_addr* eth = nullptr;
    const ip4_addr_t* ipr = nullptr;
    if (etharp_find_addr(nif, &gw, &eth, &ipr) >= 0 && eth) { memcpy(out, eth->addr, 6); ok = true; }
    if (ok) {
      for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
        ip4_addr_t* ip; struct netif* n; struct eth_addr* e;
        if (etharp_get_entry(i, &ip, &n, &e) && ip->addr != gw_ip && !memcmp(e->addr, out, 6)) {
          shared++; shared_ip = ip->addr;
        }
      }
    }
    UNLOCK_TCPIP_CORE();
    return ok;
  }
}

void SharkLab::arpGuard() {
  if (!onLan()) { needLan("ARP GUARD"); return; }
  bool running = false, alarm = false;
  uint8_t base[6] = {0}, cur[6] = {0};
  uint32_t base_dns = 0, checks = 0, changes = 0, last = 0;
  String logp;
  frame("ARP GUARD", running);
  msg("READY", "alarms if the gateway MAC", "or DNS server changes (MITM)", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) return;
    if (c == 1 && !running) {
      running = true; alarm = false; checks = changes = 0;
      memset(base, 0, 6); base_dns = (uint32_t)WiFi.dnsIP();
      logp = sdName("arp", "log");
      frame("ARP GUARD", running);
      msg("LEARNING", "reading gateway MAC...", "", WD_CYAN);
      last = 0;
    }
    if (c == 2 && running) { running = false; frame("ARP GUARD", running); msg("STOPPED", "", "", WD_AMBER); }
    if (c == 3 && alarm) { alarm = false; memcpy(base, cur, 6); base_dns = (uint32_t)WiFi.dnsIP(); last = 0; }
    if (running && millis() - last > 3000) {
      last = millis();
      if (!onLan()) { msg("WIFI LOST", "guard paused", "", WD_AMBER); continue; }
      const uint32_t gw = (uint32_t)WiFi.gatewayIP(), dns = (uint32_t)WiFi.dnsIP();
      uint8_t shared = 0; uint32_t shared_ip = 0;
      if (!gwMac(gw, cur, shared, shared_ip)) { msg("NO ARP REPLY", ipStr(gw).c_str(), "retrying...", WD_AMBER); continue; }
      checks++;
      bool z = true;
      for (int i = 0; i < 6; i++) if (base[i]) z = false;
      if (z) memcpy(base, cur, 6);
      String why = "";
      if (memcmp(base, cur, 6)) why = "GATEWAY MAC CHANGED";
      else if (dns != base_dns) why = "DNS SERVER CHANGED";
      else if (shared) why = "MAC SHARED WITH " + ipStr(shared_ip);
      if (why.length() && !alarm) {
        alarm = true; changes++;
        #ifdef HAS_SD
          if (logp.length()) {
            File f = SD.open(logp, FILE_APPEND);
            if (f) {
              f.printf("%lu,%s,gw=%s,was=%s,now=%s,dns=%s\n", (unsigned long)(millis() / 1000), why.c_str(),
                       ipStr(gw).c_str(), macStr(base).c_str(), macStr(cur).c_str(), ipStr(dns).c_str());
              f.close();
            }
          }
        #endif
      }
      TFT_eSPI& tft = T();
      clearBody();
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(alarm ? WD_RED : WD_CYAN, TFT_BLACK);
      tft.drawString(alarm ? "SPOOF ALERT" : "SAFE", tft.width() / 2, 74, 4);
      if (alarm) { tft.setTextColor(WD_AMBER, TFT_BLACK); tft.drawString(why, tft.width() / 2, 100, 2); }
      tft.setTextDatum(TL_DATUM);
      tft.setTextColor(WD_BONE, TFT_BLACK);
      tft.drawString(String("gateway ") + ipStr(gw), 6, 124, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      tft.drawString(String("learned ") + macStr(base), 6, 146, 2);
      tft.setTextColor(memcmp(base, cur, 6) ? WD_RED : WD_GREY, TFT_BLACK);
      tft.drawString(String("now     ") + macStr(cur), 6, 166, 2);
      tft.setTextColor(dns != base_dns ? WD_RED : WD_GREY, TFT_BLACK);
      tft.drawString(String("dns ") + ipStr(dns), 6, 190, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      tft.drawString(String("checks ") + checks + "   alerts " + changes, 6, 216, 2);
      if (alarm) tft.drawString("tap here to accept new values", 6, 246, 1);
      else if (logp.length()) tft.drawString(String("log ") + logp, 6, 246, 1);
    }
    delay(20);
  }
}

// ============================================================================
// 6) BLE GATT explorer (read-only)
// ============================================================================
#if defined(HAS_BT)
namespace {
  struct GattDev { NimBLEAddress addr; char name[24]; int8_t rssi; bool conn; };

  const char* uuid16Name(uint16_t u) {
    switch (u) {
      case 0x1800: return "Generic Access";   case 0x1801: return "Generic Attribute";
      case 0x180A: return "Device Info";      case 0x180F: return "Battery";
      case 0x180D: return "Heart Rate";       case 0x1812: return "HID";
      case 0x1805: return "Current Time";     case 0x181A: return "Environment";
      case 0x1802: return "Immediate Alert";  case 0x1803: return "Link Loss";
      case 0x1804: return "Tx Power";         case 0x1809: return "Thermometer";
      case 0x1810: return "Blood Pressure";   case 0x181D: return "Weight Scale";
      case 0x1816: return "Cycling S&C";      case 0x1814: return "Running S&C";
      case 0xFE2C: return "Google Fast Pair"; case 0xFD6F: return "Exposure Notif";
      case 0xFEAA: return "Eddystone";        case 0xFE59: return "Nordic DFU";
      case 0x2A00: return "Device Name";      case 0x2A01: return "Appearance";
      case 0x2A04: return "Conn Params";      case 0x2A05: return "Service Changed";
      case 0x2A19: return "Battery Level";    case 0x2A23: return "System ID";
      case 0x2A24: return "Model";            case 0x2A25: return "Serial";
      case 0x2A26: return "Firmware";         case 0x2A27: return "Hardware";
      case 0x2A28: return "Software";         case 0x2A29: return "Manufacturer";
      case 0x2A50: return "PnP ID";           case 0x2A37: return "HR Measurement";
      case 0x2A4D: return "HID Report";       case 0x2A4B: return "Report Map";
      case 0x2AA6: return "Central Addr Res"; case 0x2A06: return "Alert Level";
      default: return nullptr;
    }
  }

  uint16_t uuid16(const NimBLEUUID& u) {
    if (u.bitSize() != 16) return 0;
    String s = u.toString().c_str();               // "0x180f"
    return (uint16_t)strtol(s.c_str() + 2, nullptr, 16);
  }

  String uuidLabel(const NimBLEUUID& u) {
    const uint16_t v = uuid16(u);
    if (v) { const char* n = uuid16Name(v); char b[8]; snprintf(b, sizeof(b), "%04X", v);
             return n ? String(b) + " " + n : String(b); }
    String s = u.toString().c_str();
    if (s.startsWith("6e400001")) return "Nordic UART";
    return s.substring(0, 8) + "-..";
  }

  String valueText(uint16_t u, const NimBLEAttValue& v) {
    const size_t n = v.size();
    const uint8_t* d = v.data();
    if (!n) return "(empty)";
    if (u == 0x2A19) return String(d[0]) + "%";
    bool txt = true;
    for (size_t i = 0; i < n; i++) if (d[i] < 0x20 || d[i] > 0x7E) { if (!(i == n - 1 && d[i] == 0)) txt = false; }
    String s;
    if (txt) { s = "\""; for (size_t i = 0; i < n && i < 22; i++) if (d[i]) s += (char)d[i]; s += "\""; }
    else { char b[4]; for (size_t i = 0; i < n && i < 10; i++) { snprintf(b, sizeof(b), "%02X", d[i]); s += b; } if (n > 10) s += ".."; }
    return s;
  }
}

void SharkLab::gattExplorer() {
  TFT_eSPI& tft = T();
  bool ble_up = false, detail = false;
  GattDev devs[8];
  int ndev = 0, page = 0;
  std::vector<String>* lines = nullptr;

  auto bleStop = [&]() {
    if (!ble_up) return;
    wifi_scan_obj.bleSoftStop();
    wifi_scan_obj.ble_initialized = false;
    ble_up = false;
  };
  auto drawList = [&]() {
    clearBody();
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(String(ndev) + " devices - tap one to explore", 6, 50, 1);
    for (int i = 0; i < ndev; i++) {
      const int16_t y = 64 + i * 26;
      tft.setTextColor(devs[i].conn ? WD_CYAN : WD_DIM, TFT_BLACK);
      clip(devs[i].name[0] ? String(devs[i].name) : String("(no name)"), 6, y, 160, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      rightText(String(devs[i].rssi) + "dBm", y + 3, 1);
      tft.drawString(String(devs[i].addr.toString().c_str()) + (devs[i].conn ? "" : "  not connectable"), 6, y + 16, 1);
    }
  };
  auto drawDetail = [&]() {
    clearBody();
    const int per = 13, total = lines ? (int)lines->size() : 0;
    const int pages = total ? (total + per - 1) / per : 1;
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString("STOP = device list   tap = page", 6, 50, 1);
    rightText(String(page + 1) + "/" + pages, 50, 1);
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= total) break;
      const String& s = (*lines)[i];
      tft.setTextColor(s.startsWith("S ") ? WD_CYAN : s.startsWith("!") ? WD_AMBER : WD_BONE, TFT_BLACK);
      clip(s, 6, 64 + r * 16, 228, 1);
    }
  };

  frame("GATT EXPLORER", false, "SCAN", "STOP");
  msg("READY", "browse BLE services + values", "read-only, never writes", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) {
      if (lines) { delete lines; lines = nullptr; }
      bleStop();
      return;
    }
    if (c == 1) {
      detail = false;
      if (!ble_up) {
        if (!wifi_scan_obj.ensureBLE("")) { msg("BT LOCKED", "crash guard active", "", WD_AMBER); continue; }
        ble_up = true;
      }
      frame("GATT EXPLORER", true, "SCAN", "STOP");
      msg("SCANNING", "5 seconds...", "", WD_CYAN);
      NimBLEScan* scan = NimBLEDevice::getScan();
      scan->setActiveScan(true);
      scan->setInterval(50);
      scan->setWindow(30);
      scan->clearResults();
      NimBLEScanResults res = scan->getResults(5000, false);
      ndev = 0;
      for (int i = 0; i < res.getCount(); i++) {
        const NimBLEAdvertisedDevice* d = res.getDevice(i);
        GattDev g;
        g.addr = d->getAddress(); g.rssi = d->getRSSI(); g.conn = d->isConnectable();
        strlcpy(g.name, d->getName().c_str(), sizeof(g.name));
        // keep the 8 strongest, connectable devices first
        int pos = ndev < 8 ? ndev : -1;
        for (int k = 0; k < ndev; k++) {
          const bool better = (g.conn && !devs[k].conn) || (g.conn == devs[k].conn && g.rssi > devs[k].rssi);
          if (better) { pos = k; break; }
        }
        if (pos < 0) continue;
        for (int k = (ndev < 8 ? ndev : 7); k > pos; k--) devs[k] = devs[k - 1];
        devs[pos] = g;
        if (ndev < 8) ndev++;
      }
      scan->clearResults();
      frame("GATT EXPLORER", false, "SCAN", "STOP");
      if (ndev) drawList(); else msg("NOTHING FOUND", "", "", WD_AMBER);
    }
    if (c == 2 && detail) { detail = false; frame("GATT EXPLORER", false, "SCAN", "STOP"); drawList(); }
    if (c == 3 && detail) { const int total = lines ? lines->size() : 0; pageTap(page, (total + 12) / 13); drawDetail(); }
    else if (c == 3 && ndev && g_ty >= 64) {
      const int i = (g_ty - 64) / 26;
      if (i >= ndev || !devs[i].conn) { delay(20); continue; }
      frame("GATT EXPLORER", true, "SCAN", "STOP");
      msg("CONNECTING", devs[i].addr.toString().c_str(), "", WD_CYAN);
      if (!lines) lines = new std::vector<String>();
      lines->clear();
      NimBLEClient* cl = NimBLEDevice::createClient();
      cl->setConnectTimeout(8000);
      if (!cl->connect(devs[i].addr)) {
        NimBLEDevice::deleteClient(cl);
        frame("GATT EXPLORER", false, "SCAN", "STOP");
        msg("CONNECT FAILED", "device refused or moved away", "tap another / SCAN again", WD_AMBER);
        delay(1200);
        drawList();
        continue;
      }
      msg("READING", "services + characteristics", "", WD_CYAN);
      lines->push_back(String("! ") + (devs[i].name[0] ? devs[i].name : "(no name)") + "  " + devs[i].addr.toString().c_str());
      int reads = 0;
      const std::vector<NimBLERemoteService*>& svcs = cl->getServices(true);
      for (NimBLERemoteService* s : svcs) {
        if (lines->size() > 120) break;
        lines->push_back("S " + uuidLabel(s->getUUID()));
        const std::vector<NimBLERemoteCharacteristic*>& chrs = s->getCharacteristics(true);
        for (NimBLERemoteCharacteristic* ch : chrs) {
          String props = String(ch->canRead() ? "R" : "") + (ch->canWrite() || ch->canWriteNoResponse() ? "W" : "") +
                         (ch->canNotify() ? "N" : "") + (ch->canIndicate() ? "I" : "");
          String line = "  " + uuidLabel(ch->getUUID()) + " [" + props + "]";
          if (ch->canRead() && reads < 24 && cl->isConnected()) {
            reads++;
            line += " = " + valueText(uuid16(ch->getUUID()), ch->readValue());
          }
          lines->push_back(line);
        }
      }
      if (cl->isConnected()) cl->disconnect();
      NimBLEDevice::deleteClient(cl);
      #ifdef HAS_SD
        String p = sdName("gatt", "txt");
        if (p.length()) {
          File f = SD.open(p, FILE_WRITE);
          if (f) { for (const String& s : *lines) f.println(s); f.close(); }
        }
      #endif
      detail = true; page = 0;
      frame("GATT EXPLORER", false, "SCAN", "STOP");
      drawDetail();
    }
    delay(20);
  }
}
#endif

#endif
