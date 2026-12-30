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
#include "SharkLink.h"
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
    if (shark_link_obj.takeBack()) return 0;
    if (!display_obj.updateTouch(&tx, &ty, 350)) return -1;
    while (display_obj.updateTouch(&tx, &ty, 350)) delay(10);
    g_tx = tx; g_ty = ty;
    if (ty >= CY0 && ty < 278) return 3;
    if (ty < 278) return -1;
    if (tx < 80) return 0;
    if (tx < 162) return 1;
    return 2;
  }

  // The phone app gets it too.
  void tellPhone(uint8_t level, uint8_t kind, const String& s) {
    #if defined(HAS_BT)
      shark_link_obj.alert(level, kind, s.c_str());
    #endif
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
  ZbFrame* zb_ring = nullptr;                // fast memory (an interrupt fills it), only while the tool is open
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
    if (c == 0) { stop(); if (zb_net) { free(zb_net); zb_net = nullptr; } free(zb_ring); zb_ring = nullptr; return; }
    if (c == 1 && !running) {
      if (!zb_net) zb_net = (ZbNet*)calloc(ZB_MAXNET, sizeof(ZbNet));
      if (!zb_ring) zb_ring = (ZbFrame*)heap_caps_calloc(ZB_RING, sizeof(ZbFrame), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      if (!zb_net || !zb_ring) { msg("NO MEMORY", "", "", WD_RED); continue; }
      zb_nnet = 0; zb_total = zb_acks = zb_drop = 0;
      memset(zb_chfr, 0, sizeof(zb_chfr));
      // The 2.4 GHz radio is shared: park WiFi and BLE so 802.15.4 owns it.
      esp_wifi_set_promiscuous(false);
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
      #ifdef HAS_BT
        shark_link_obj.suspend();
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
        tellPhone(2, sharkphone::NETWORK, "Your router changed, maybe a spoof");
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

// ============================================================================
// R157 additions
// ============================================================================

// ============================================================================
// 7) Evil Twin Watch: same SSID served by APs that disagree
// ============================================================================
namespace {
  struct TwinAp { char ssid[33]; uint8_t bssid[6]; uint8_t auth, ch; int8_t rssi; };
  struct TwinRow { char ssid[33]; uint8_t sev, naps; char why[36]; };

  bool sameVendor(const uint8_t* a, const uint8_t* b) {
    // ignore the locally-administered bit: mesh/guest SSIDs often set it
    return (a[0] & 0xFD) == (b[0] & 0xFD) && a[1] == b[1] && a[2] == b[2];
  }
  const char* authName(uint8_t a) {
    switch (a) {
      case WIFI_AUTH_OPEN: return "OPEN";       case WIFI_AUTH_WEP: return "WEP";
      case WIFI_AUTH_WPA_PSK: return "WPA";     case WIFI_AUTH_WPA2_PSK: return "WPA2";
      case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/2";
      case WIFI_AUTH_WPA3_PSK: return "WPA3";   case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/3";
      case WIFI_AUTH_OWE: return "OWE";
      default: return "ENT";
    }
  }
}

void SharkLab::evilTwin() {
  const char* SEV[4] = {"OK", "WARN", "HIGH", "CRIT"};
  TwinRow rows[24];
  int nrows = 0, page = 0;
  uint32_t scans = 0, last = 0, alerts = 0;
  bool running = false;
  String logp;
  frame("EVIL TWIN WATCH", false);
  msg("READY", "finds cloned networks:", "same name, other security/vendor", WD_DIM);

  auto draw = [&]() {
    TFT_eSPI& tft = T();
    clearBody();
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(String("scans ") + scans + "   multi-AP names " + nrows + (running ? "   live" : ""), 6, 50, 1);
    const int per = 8, pages = nrows ? (nrows + per - 1) / per : 1;
    rightText(String(page + 1) + "/" + pages, 50, 1);
    if (!nrows) {
      tft.setTextColor(WD_CYAN, TFT_BLACK);
      tft.drawString("no shared names - no twins", 6, 100, 2);
      return;
    }
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= nrows) break;
      const TwinRow& a = rows[i];
      const int16_t y = 64 + r * 26;
      const uint16_t col = a.sev == 3 ? WD_RED : a.sev == 2 ? WD_AMBER : a.sev == 1 ? TFT_YELLOW : WD_CYAN;
      tft.fillRect(6, y + 2, 34, 12, col);
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(TFT_BLACK, col);
      tft.drawString(SEV[a.sev], 23, y + 8, 1);
      tft.setTextDatum(TL_DATUM);
      tft.setTextColor(WD_BONE, TFT_BLACK);
      clip(String(a.ssid), 46, y, 150, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      rightText(String(a.naps) + " APs", y + 4, 1);
      tft.drawString(a.why, 46, y + 16, 1);
    }
  };

  auto scanOnce = [&]() {
    if (!onLan()) { esp_wifi_set_promiscuous(false); WiFi.mode(WIFI_STA); }
    int n = WiFi.scanNetworks(false, false);
    scans++;
    TwinAp* aps = n > 0 ? (TwinAp*)calloc(n, sizeof(TwinAp)) : nullptr;
    int na = 0;
    for (int i = 0; aps && i < n; i++) {
      const wifi_ap_record_t* r = (const wifi_ap_record_t*)WiFi.getScanInfoByIndex(i);
      if (!r || !r->ssid[0]) continue;
      TwinAp& a = aps[na++];
      strlcpy(a.ssid, (const char*)r->ssid, sizeof(a.ssid));
      memcpy(a.bssid, r->bssid, 6);
      a.auth = r->authmode; a.ch = r->primary; a.rssi = r->rssi;
    }
    WiFi.scanDelete();
    nrows = 0;
    for (int i = 0; i < na && nrows < 24; i++) {
      bool first = true;
      for (int k = 0; k < i; k++) if (!strcmp(aps[k].ssid, aps[i].ssid)) { first = false; break; }
      if (!first) continue;
      int cnt = 0; bool open = false, closed = false, authDiff = false, vendDiff = false;
      uint8_t oc = 0;
      for (int k = i; k < na; k++) {
        if (strcmp(aps[k].ssid, aps[i].ssid)) continue;
        cnt++;
        if (aps[k].auth == WIFI_AUTH_OPEN) { open = true; oc = aps[k].ch; } else closed = true;
        if (aps[k].auth != aps[i].auth) authDiff = true;
        if (!sameVendor(aps[k].bssid, aps[i].bssid)) vendDiff = true;
      }
      if (cnt < 2) continue;
      TwinRow& t = rows[nrows++];
      strlcpy(t.ssid, aps[i].ssid, sizeof(t.ssid));
      t.naps = cnt;
      if (open && closed)  { t.sev = 3; tellPhone(2, sharkphone::FAKE, String("Open copy of ") + aps[i].ssid); snprintf(t.why, sizeof(t.why), "OPEN clone of secured net ch%u", oc); }
      else if (authDiff)   { t.sev = 2; strlcpy(t.why, "APs use different security", sizeof(t.why)); }
      else if (vendDiff)   { t.sev = 1; snprintf(t.why, sizeof(t.why), "different vendors, both %s", authName(aps[i].auth)); }
      else                 { t.sev = 0; strlcpy(t.why, "same vendor + security (mesh)", sizeof(t.why)); }
    }
    for (int x = 0; x < nrows; x++)
      for (int y = x + 1; y < nrows; y++)
        if (rows[y].sev > rows[x].sev) { TwinRow tmp = rows[x]; rows[x] = rows[y]; rows[y] = tmp; }
    #ifdef HAS_SD
      for (int i = 0; i < nrows && logp.length(); i++) {
        if (rows[i].sev < 2) continue;
        alerts++;
        File f = SD.open(logp, FILE_APPEND);
        if (!f) break;
        f.printf("%lu,%s,\"%s\",%s\n", (unsigned long)(millis() / 1000), SEV[rows[i].sev], rows[i].ssid, rows[i].why);
        for (int k = 0; k < na; k++)
          if (!strcmp(aps[k].ssid, rows[i].ssid))
            f.printf("  %s ch%u %ddBm %s\n", macStr(aps[k].bssid).c_str(), aps[k].ch, aps[k].rssi, authName(aps[k].auth));
        f.close();
      }
    #endif
    if (aps) free(aps);
  };

  while (true) {
    int c = control();
    if (c == 0) { WiFi.scanDelete(); return; }
    if (c == 1 && !running) {
      running = true; scans = 0; alerts = 0; page = 0; last = 0;
      logp = sdName("twin", "log");
      frame("EVIL TWIN WATCH", true);
      msg("SCANNING", "rescans every few seconds", "", WD_CYAN);
    }
    if (c == 2 && running) { running = false; frame("EVIL TWIN WATCH", false); draw(); }
    if (c == 3 && nrows) { pageTap(page, (nrows + 7) / 8); draw(); }
    if (running && millis() - last > 4000) {
      scanOnce();
      last = millis();
      draw();
    }
    delay(20);
  }
}

// ============================================================================
// Shared BLE advert ring (Tracker Watch + BLE Spam Detector)
// ============================================================================
#if defined(HAS_BT)
namespace {
  struct AdvRec { uint8_t addr[6]; int8_t rssi; uint8_t len; uint8_t d[31]; };
  const uint8_t ADV_RING = 48;
  AdvRec adv_ring[ADV_RING];
  volatile uint8_t adv_head = 0, adv_tail = 0;
  volatile uint32_t adv_drop = 0;
  portMUX_TYPE adv_mux = portMUX_INITIALIZER_UNLOCKED;

  class LabScanCb : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* d) override {
      const std::vector<uint8_t>& p = d->getPayload();
      portENTER_CRITICAL(&adv_mux);
      const uint8_t next = (adv_head + 1) % ADV_RING;
      if (next != adv_tail) {
        AdvRec& r = adv_ring[adv_head];
        memcpy(r.addr, d->getAddress().getVal(), 6);
        r.rssi = d->getRSSI();
        r.len = p.size() > 31 ? 31 : p.size();
        memcpy(r.d, p.data(), r.len);
        adv_head = next;
      } else adv_drop++;
      portEXIT_CRITICAL(&adv_mux);
    }
  };
  LabScanCb lab_scan_cb;

  bool advPop(AdvRec& out) {
    bool ok = false;
    portENTER_CRITICAL(&adv_mux);
    if (adv_tail != adv_head) { out = adv_ring[adv_tail]; adv_tail = (adv_tail + 1) % ADV_RING; ok = true; }
    portEXIT_CRITICAL(&adv_mux);
    return ok;
  }

  bool bleListenStart() {
    if (!wifi_scan_obj.ensureBLE("", true)) return false;
    NimBLEScan* s = NimBLEDevice::getScan();
    s->stop();
    s->clearResults();
    adv_head = adv_tail = 0; adv_drop = 0;
    s->setScanCallbacks(&lab_scan_cb, true);   // every advert, duplicates too
    s->setMaxResults(0);                       // don't keep a result list
    s->setActiveScan(false);
    s->setInterval(60);
    s->setWindow(shark_link_obj.live() ? 45 : 60);   // leave room for the phone app
    return s->start(0, false, true);
  }

  void bleListenStop() {
    NimBLEScan* s = NimBLEDevice::getScan();
    s->stop();
    s->setScanCallbacks(nullptr, false);
    s->setMaxResults(0xFF);
    s->clearResults();
    wifi_scan_obj.bleSoftStop();
  }

  // Walks the AD structures of an advert. Returns a pointer to the first
  // structure of `type`, with its data length in `n`.
  const uint8_t* adFind(const AdvRec& r, uint8_t type, uint8_t& n, uint8_t skip = 0) {
    for (int i = 0; i + 1 < r.len; ) {
      const uint8_t l = r.d[i];
      if (!l || i + 1 + l > r.len) break;
      if (r.d[i + 1] == type) { if (!skip) { n = l - 1; return r.d + i + 2; } skip--; }
      i += 1 + l;
    }
    return nullptr;
  }

  bool adHas16(const AdvRec& r, uint16_t uuid) {
    uint8_t n;
    for (uint8_t t : {(uint8_t)0x02, (uint8_t)0x03}) {
      const uint8_t* p = adFind(r, t, n);
      for (int i = 0; p && i + 1 < n; i += 2) if ((p[i] | (p[i + 1] << 8)) == uuid) return true;
    }
    for (uint8_t k = 0; k < 4; k++) {          // service data
      const uint8_t* p = adFind(r, 0x16, n, k);
      if (!p) break;
      if (n >= 2 && (p[0] | (p[1] << 8)) == uuid) return true;
    }
    return false;
  }

  const uint8_t* adSvcData(const AdvRec& r, uint16_t uuid, uint8_t& n) {
    for (uint8_t k = 0; k < 4; k++) {
      const uint8_t* p = adFind(r, 0x16, n, k);
      if (!p) break;
      if (n >= 2 && (p[0] | (p[1] << 8)) == uuid) { n -= 2; return p + 2; }
    }
    return nullptr;
  }

  // Manufacturer data: returns company id (or 0xFFFF) and payload after it.
  uint16_t adMfg(const AdvRec& r, const uint8_t*& p, uint8_t& n) {
    const uint8_t* m = adFind(r, 0xFF, n);
    if (!m || n < 2) return 0xFFFF;
    p = m + 2; n -= 2;
    return m[0] | (m[1] << 8);
  }

  String addrStr(const uint8_t* a) {        // NimBLE stores the address LSB first
    char b[18];
    snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X", a[5], a[4], a[3], a[2], a[1], a[0]);
    return String(b);
  }

  void rssiBar(int16_t x, int16_t y, int16_t w, int16_t h, int rssi) {
    int v = rssi + 100; if (v < 0) v = 0; if (v > 70) v = 70;
    const int16_t fw = (int32_t)w * v / 70;
    const uint16_t col = rssi > -50 ? WD_RED : rssi > -65 ? WD_AMBER : rssi > -80 ? TFT_YELLOW : WD_CYAN;
    T().fillRect(x, y, fw, h, col);
    T().fillRect(x + fw, y, w - fw, h, WD_SURFACE);
  }
}

// ============================================================================
// 8) Tracker Watch: AirTag / SmartTag / Tile / Chipolo / Google FMDN that
//    keep showing up near you over time (anti-stalking)
// ============================================================================
namespace {
  enum { TK_AIRTAG = 0, TK_FINDMY, TK_SMARTTAG, TK_TILE, TK_CHIPOLO, TK_GOOGLE, TK_N };
  const char* TK_NAME[TK_N] = {"AirTag (lost mode)", "Apple Find My", "Samsung SmartTag", "Tile", "Chipolo", "Google Find Hub"};
  struct Tracker { uint8_t addr[6]; uint8_t kind; int8_t rssi, best; uint32_t first, last, hits; };
  const uint8_t TK_MAX = 32;

  int trackerKind(const AdvRec& r) {
    const uint8_t* p; uint8_t n;
    const uint16_t co = adMfg(r, p, n);
    if (co == 0x004C && n >= 2 && p[0] == 0x12) return p[1] == 0x19 ? TK_AIRTAG : TK_FINDMY;
    if (adHas16(r, 0xFD5A) || adHas16(r, 0xFD59)) return TK_SMARTTAG;
    if (adHas16(r, 0xFEED) || adHas16(r, 0xFEEC)) return TK_TILE;
    if (adHas16(r, 0xFE33) || adHas16(r, 0xFE65)) return TK_CHIPOLO;
    const uint8_t* e = adSvcData(r, 0xFEAA, n);
    if (e && n >= 1 && (e[0] == 0x40 || e[0] == 0x41)) return TK_GOOGLE;
    return -1;
  }
}

void SharkLab::trackerWatch() {
  TFT_eSPI& tft = T();
  Tracker* tk = (Tracker*)calloc(TK_MAX, sizeof(Tracker));
  if (!tk) return;
  int ntk = 0, page = 0, focus = -1;
  bool running = false;
  uint32_t t0 = 0, lastDraw = 0;
  const uint32_t FOLLOW_MS = 10UL * 60UL * 1000UL;   // seen across 10+ minutes

  auto mins = [](uint32_t ms) { return String(ms / 60000) + "m" + String((ms / 1000) % 60) + "s"; };
  auto order = [&](uint8_t* o) {
    for (int i = 0; i < ntk; i++) o[i] = i;
    for (int a = 0; a < ntk; a++)
      for (int b = a + 1; b < ntk; b++) {
        const uint32_t sa = tk[o[a]].last - tk[o[a]].first, sb = tk[o[b]].last - tk[o[b]].first;
        if (sb > sa) { uint8_t t = o[a]; o[a] = o[b]; o[b] = t; }
      }
  };
  auto drawList = [&]() {
    clearBody();
    const uint32_t now = millis();
    int follow = 0;
    for (int i = 0; i < ntk; i++) if (tk[i].last - tk[i].first >= FOLLOW_MS && now - tk[i].last < 120000) follow++;
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(String("watching ") + mins(running ? now - t0 : 0) + "   trackers " + ntk, 6, 50, 1);
    const int per = 6, pages = ntk ? (ntk + per - 1) / per : 1;
    rightText(String(page + 1) + "/" + pages, 50, 1);
    static int told = 0;
    if (follow > told) tellPhone(2, sharkphone::TRACKER, "A tracker is near you for 10 min");
    told = follow;
    if (follow) {
      tft.fillRect(0, 60, tft.width(), 18, WD_RED);
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(TFT_BLACK, WD_RED);
      tft.drawString(String(follow) + " TRACKER" + (follow > 1 ? "S" : "") + " FOLLOWING YOU?", tft.width() / 2, 69, 2);
      tft.setTextDatum(TL_DATUM);
    }
    if (!ntk) {
      tft.setTextColor(WD_DIM, TFT_BLACK);
      tft.drawString(running ? "listening... no trackers yet" : "press START and carry the device", 6, 100, 2);
      return;
    }
    uint8_t o[TK_MAX]; order(o);
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= ntk) break;
      const Tracker& t = tk[o[i]];
      const int16_t y = 82 + r * 32;
      const uint32_t span = t.last - t.first;
      const bool fol = span >= FOLLOW_MS && now - t.last < 120000;
      tft.setTextColor(fol ? WD_RED : (now - t.last < 30000 ? WD_BONE : WD_DIM), TFT_BLACK);
      clip(TK_NAME[t.kind], 6, y, 150, 2);
      rssiBar(170, y + 4, 64, 8, t.rssi);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      tft.drawString(addrStr(t.addr) + "  near " + mins(span) + "  " + t.rssi + "dBm", 6, y + 17, 1);
    }
  };
  auto drawFocus = [&]() {
    const Tracker& t = tk[focus];
    clearBody();
    tft.setTextColor(WD_CYAN, TFT_BLACK);
    tft.drawString(TK_NAME[t.kind], 6, 52, 2);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(addrStr(t.addr) + "   STOP = list", 6, 72, 1);
    const bool fresh = millis() - t.last < 4000;
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(fresh ? WD_BONE : WD_DIM, TFT_BLACK);
    tft.drawString(fresh ? String(t.rssi) + " dBm" : String("lost signal"), tft.width() / 2, 130, 4);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(t.rssi > -50 ? "VERY CLOSE - check bag / car" : t.rssi > -65 ? "close - warmer" : "far - walk around", tft.width() / 2, 160, 2);
    tft.setTextDatum(TL_DATUM);
    rssiBar(10, 190, 220, 26, t.rssi);
    tft.drawString(String("best ") + t.best + "dBm   seen " + t.hits + "x", 6, 228, 2);
  };

  frame("TRACKER WATCH", false);
  msg("READY", "finds AirTag / SmartTag / Tile", "that keep following you", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) { if (running) bleListenStop(); free(tk); return; }
    if (c == 1 && !running) {
      if (!bleListenStart()) { msg("BT LOCKED", "crash guard active", "", WD_AMBER); continue; }
      running = true; t0 = millis(); ntk = 0; page = 0; focus = -1;
      frame("TRACKER WATCH", true);
      drawList();
    }
    if (c == 2) {
      if (focus >= 0) { focus = -1; drawList(); }
      else if (running) { bleListenStop(); running = false; frame("TRACKER WATCH", false); drawList(); }
    }
    if (c == 3 && focus < 0 && ntk) {
      if (g_ty >= 82) {
        const int r = (g_ty - 82) / 32, i = page * 6 + r;
        if (r < 6 && i < ntk) { uint8_t o[TK_MAX]; order(o); focus = o[i]; drawFocus(); }
      } else { pageTap(page, (ntk + 5) / 6); drawList(); }
    }
    AdvRec r;
    while (running && advPop(r)) {
      const int k = trackerKind(r);
      if (k < 0) continue;
      int i = 0;
      for (; i < ntk; i++) if (!memcmp(tk[i].addr, r.addr, 6)) break;
      if (i == ntk) {
        if (ntk < TK_MAX) ntk++;
        else { i = 0; for (int j = 1; j < TK_MAX; j++) if (tk[j].last < tk[i].last) i = j; }
        memcpy(tk[i].addr, r.addr, 6);
        tk[i].kind = k; tk[i].first = millis(); tk[i].hits = 0; tk[i].best = -127;
      }
      tk[i].last = millis(); tk[i].rssi = r.rssi; tk[i].hits++;
      if (r.rssi > tk[i].best) tk[i].best = r.rssi;
    }
    if (running && millis() - lastDraw > (focus >= 0 ? 400u : 1500u)) {
      lastDraw = millis();
      if (focus >= 0) drawFocus(); else drawList();
    }
    delay(15);
  }
}

// ============================================================================
// 9) BLE Spam Detector: popup floods (Apple / Samsung / Google / Windows)
// ============================================================================
namespace {
  enum { SP_APPLE = 0, SP_SAMSUNG, SP_GOOGLE, SP_WINDOWS, SP_N };
  const char* SP_NAME[SP_N] = {"Apple popups", "Samsung Easy Setup", "Google Fast Pair", "Windows Swift Pair"};

  int spamKind(const AdvRec& r) {
    const uint8_t* p; uint8_t n;
    const uint16_t co = adMfg(r, p, n);
    if (co == 0x004C && n >= 1 && (p[0] == 0x07 || p[0] == 0x0F)) return SP_APPLE;
    if (co == 0x0075 && n >= 2 && p[0] == 0x42) return SP_SAMSUNG;
    if (co == 0x0006 && n >= 2 && p[0] == 0x03 && p[1] == 0x00) return SP_WINDOWS;
    if (adSvcData(r, 0xFE2C, n)) return SP_GOOGLE;
    return -1;
  }
}

void SharkLab::bleSpamDetect() {
  TFT_eSPI& tft = T();
  // Distinct-address sets per 5 s window, per kind (hash of the address).
  const uint8_t HN = 64;
  uint32_t* seen = (uint32_t*)calloc(SP_N * HN, sizeof(uint32_t));
  if (!seen) return;
  uint8_t nseen[SP_N] = {0};
  uint16_t rate[SP_N] = {0}, peak[SP_N] = {0};
  uint32_t pkts[SP_N] = {0}, attacks = 0, win = 0, lastDraw = 0, alarmUntil = 0;
  int8_t loud[SP_N]; uint8_t loudAddr[SP_N][6];
  for (int k = 0; k < SP_N; k++) loud[k] = -127;
  bool running = false;
  String logp;
  const uint8_t SPAM_ADDRS = 8;      // >8 new addresses of one kind in 5 s = flood

  auto draw = [&]() {
    clearBody();
    const bool alarm = millis() < alarmUntil;
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(alarm ? WD_RED : WD_CYAN, TFT_BLACK);
    tft.drawString(alarm ? "SPAM ATTACK!" : running ? "QUIET" : "STOPPED", tft.width() / 2, 70, 4);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(String("floods seen ") + attacks + "   addrs per 5 s", 6, 92, 1);
    for (int k = 0; k < SP_N; k++) {
      const int16_t y = 108 + k * 40;
      const bool hot = rate[k] > SPAM_ADDRS;
      tft.setTextColor(hot ? WD_RED : WD_BONE, TFT_BLACK);
      tft.drawString(SP_NAME[k], 6, y, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      rightText(String(rate[k]) + " now / " + peak[k] + " peak", y + 4, 1);
      const int16_t w = rate[k] > 40 ? 228 : rate[k] * 228 / 40;
      tft.fillRect(6, y + 18, w, 6, hot ? WD_RED : WD_CYAN);
      tft.fillRect(6 + w, y + 18, 228 - w, 6, WD_SURFACE);
      if (loud[k] > -127) tft.drawString(String("loudest ") + addrStr(loudAddr[k]) + " " + loud[k] + "dBm", 6, y + 27, 1);
    }
  };

  frame("BLE SPAM DETECT", false);
  msg("READY", "alarms on popup-spam floods", "Flipper / ESP32 BLE spam", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) { if (running) bleListenStop(); free(seen); return; }
    if (c == 1 && !running) {
      if (!bleListenStart()) { msg("BT LOCKED", "crash guard active", "", WD_AMBER); continue; }
      running = true; win = millis(); attacks = 0; alarmUntil = 0;
      memset(nseen, 0, sizeof(nseen)); memset(rate, 0, sizeof(rate)); memset(peak, 0, sizeof(peak));
      for (int k = 0; k < SP_N; k++) loud[k] = -127;
      logp = sdName("blespam", "log");
      frame("BLE SPAM DETECT", true);
      draw();
    }
    if (c == 2 && running) { bleListenStop(); running = false; frame("BLE SPAM DETECT", false); draw(); }
    AdvRec r;
    while (running && advPop(r)) {
      const int k = spamKind(r);
      if (k < 0) continue;
      pkts[k]++;
      uint32_t h = 2166136261u;
      for (int i = 0; i < 6; i++) h = (h ^ r.addr[i]) * 16777619u;
      uint32_t* set = seen + k * HN;
      bool dup = false;
      for (int i = 0; i < nseen[k]; i++) if (set[i] == h) { dup = true; break; }
      if (!dup && nseen[k] < HN) set[nseen[k]++] = h;
      if (r.rssi > loud[k]) { loud[k] = r.rssi; memcpy(loudAddr[k], r.addr, 6); }
    }
    if (running && millis() - win >= 5000) {
      win = millis();
      for (int k = 0; k < SP_N; k++) {
        rate[k] = nseen[k];
        if (rate[k] > peak[k]) peak[k] = rate[k];
        if (rate[k] > SPAM_ADDRS) {
          if (millis() >= alarmUntil) {
            attacks++;
            tellPhone(2, sharkphone::SPAM, "Someone sends fake Bluetooth popups");
            #ifdef HAS_SD
              if (logp.length()) {
                File f = SD.open(logp, FILE_APPEND);
                if (f) { f.printf("%lu,%s,%u addrs/5s,loudest %s %ddBm\n", (unsigned long)(millis() / 1000), SP_NAME[k],
                                  rate[k], addrStr(loudAddr[k]).c_str(), loud[k]); f.close(); }
              }
            #endif
          }
          alarmUntil = millis() + 8000;
        }
        nseen[k] = 0;
        loud[k] = -127;
      }
    }
    if (running && millis() - lastDraw > 1000) { lastDraw = millis(); draw(); }
    delay(15);
  }
}
#endif  // HAS_BT

// ============================================================================
// 10) Hidden Cam Finder: camera APs + stations that stream upstream
// ============================================================================
namespace {
  // OUIs of common IP-camera makers (Hikvision, Dahua, Reolink, Wyze, Amcrest).
  const uint8_t CAM_OUI[][3] = {
    {0x4C,0xBD,0x8F},{0x44,0x19,0xB6},{0xC0,0x56,0xE3},{0xBC,0xAD,0x28},{0x28,0x57,0xBE},
    {0x3C,0xEF,0x8C},{0x90,0x02,0xA9},{0xE0,0x50,0x8B},{0x14,0xA7,0x8B},
    {0xEC,0x71,0xDB},{0x2C,0xAA,0x8E},{0x9C,0x8E,0xCD},
  };
  // SSID fragments used by cheap Wi-Fi cams in setup / hotspot mode.
  const char* CAM_SSID[] = {"HDWIFICAM", "IPC", "IPCAM", "WIFICAM", "V380", "LOOKCAM", "YI_", "YICAM",
                            "WANSVIEW", "CAMERA", "CAM_", "-CAM", "SPYCAM", "MINICAM", "CLOUDCAM",
                            "ICSEE", "XMEYE", "CAMHI", "ESP32-CAM", "EZVIZ", "IMOU", "REOLINK", "WYZE"};

  bool camOui(const uint8_t* m) {
    for (auto& o : CAM_OUI) if ((m[0] & 0xFD) == o[0] && m[1] == o[1] && m[2] == o[2]) return true;
    return false;
  }
  bool camSsid(const char* s) {
    char up[33]; size_t i = 0;
    for (; s[i] && i < 32; i++) up[i] = toupper((unsigned char)s[i]);
    up[i] = 0;
    for (const char* f : CAM_SSID) if (strstr(up, f)) return true;
    return false;
  }

  struct CamSta { uint8_t mac[6], ch; int8_t rssi; uint32_t up, frames; bool oui; };
  const uint8_t CS_MAX = 40;
  CamSta* cs = nullptr;
  volatile uint8_t cs_n = 0;
  volatile uint8_t cs_ch = 1;
  volatile int cs_focus = -1;
  portMUX_TYPE cs_mux = portMUX_INITIALIZER_UNLOCKED;

  void camSniff(void* buf, wifi_promiscuous_pkt_type_t type) {
    if (type != WIFI_PKT_DATA || !cs) return;
    const wifi_promiscuous_pkt_t* p = (const wifi_promiscuous_pkt_t*)buf;
    const uint8_t* f = p->payload;
    const uint16_t len = p->rx_ctrl.sig_len;
    if (len < 24) return;
    const uint8_t ds = f[1] & 3;
    if (ds != 1) return;                         // ToDS only: station -> AP (upload)
    const uint8_t* sa = f + 10;
    portENTER_CRITICAL(&cs_mux);
    int i = 0;
    for (; i < cs_n; i++) if (!memcmp(cs[i].mac, sa, 6)) break;
    if (i == cs_n && cs_n < CS_MAX) {
      memcpy(cs[i].mac, sa, 6);
      cs[i].up = 0; cs[i].frames = 0; cs[i].oui = camOui(sa);
      cs_n++;
    }
    if (i < cs_n) {
      cs[i].up += len; cs[i].frames++; cs[i].rssi = p->rx_ctrl.rssi; cs[i].ch = cs_ch;
    }
    portEXIT_CRITICAL(&cs_mux);
  }
}

void SharkLab::camFinder() {
  TFT_eSPI& tft = T();
  struct CamAp { char ssid[33]; uint8_t bssid[6], ch; int8_t rssi; bool byOui; };
  CamAp aps[8]; int naps = 0;
  int page = 0;
  bool done = false;
  cs = (CamSta*)calloc(CS_MAX, sizeof(CamSta));
  if (!cs) return;
  const bool lan = onLan();
  const uint8_t lanCh = lan ? WiFi.channel() : 0;
  uint32_t lastF = 0, lastUp = 0;

  auto sniffStop = [&]() {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
  };
  auto camOrder = [&](uint8_t* o, int& n) {
    n = 0;
    for (int i = 0; i < cs_n; i++) if (cs[i].oui || cs[i].up > 60000) o[n++] = i;
    for (int a = 0; a < n; a++)
      for (int b = a + 1; b < n; b++)
        if (cs[o[b]].oui > cs[o[a]].oui || (cs[o[b]].oui == cs[o[a]].oui && cs[o[b]].up > cs[o[a]].up)) { uint8_t t = o[a]; o[a] = o[b]; o[b] = t; }
  };
  auto drawResults = [&]() {
    clearBody();
    uint8_t o[CS_MAX]; int n; camOrder(o, n);
    const int total = naps + n, per = 7, pages = total ? (total + per - 1) / per : 1;
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(total ? WD_AMBER : WD_CYAN, TFT_BLACK);
    tft.drawString(total ? String(total) + " SUSPECT" + (total > 1 ? "S" : "") : String("NONE FOUND"), tft.width() / 2, 62, 4);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(String("tap a station to track it   ") + (page + 1) + "/" + pages, 6, 80, 1);
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= total) break;
      const int16_t y = 94 + r * 26;
      if (i < naps) {
        tft.setTextColor(WD_AMBER, TFT_BLACK);
        clip(String("AP ") + aps[i].ssid, 6, y, 170, 2);
        tft.setTextColor(WD_GREY, TFT_BLACK);
        rightText(String("ch") + aps[i].ch + " " + aps[i].rssi, y + 4, 1);
        tft.drawString(macStr(aps[i].bssid) + (aps[i].byOui ? "  cam vendor" : "  cam-style name"), 6, y + 16, 1);
      } else {
        const CamSta& s = cs[o[i - naps]];
        tft.setTextColor(s.oui ? WD_RED : WD_BONE, TFT_BLACK);
        tft.drawString(macStr(s.mac), 6, y, 2);
        tft.setTextColor(WD_GREY, TFT_BLACK);
        rightText(String("ch") + s.ch + " " + s.rssi, y + 4, 1);
        tft.drawString(String(s.oui ? "camera vendor  " : "streaming  ") + (s.up / 1024) + " KB up", 6, y + 16, 1);
      }
    }
  };

  frame("HIDDEN CAM FINDER", false, "SCAN", "STOP");
  msg("READY", lan ? "sniffs your WiFi channel" : "scans all channels",
      "cam APs + devices streaming video", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) { cs_focus = -1; sniffStop(); free(cs); cs = nullptr; cs_n = 0; return; }
    if (c == 2 && cs_focus >= 0) { cs_focus = -1; sniffStop(); frame("HIDDEN CAM FINDER", false, "SCAN", "STOP"); drawResults(); }
    if (c == 1) {
      cs_focus = -1; done = false; page = 0;
      frame("HIDDEN CAM FINDER", true, "SCAN", "STOP");
      msg("STEP 1/2", "looking for camera hotspots", "", WD_CYAN);
      if (!lan) { esp_wifi_set_promiscuous(false); WiFi.mode(WIFI_STA); }
      int n = WiFi.scanNetworks(false, true);
      naps = 0;
      for (int i = 0; i < n && naps < 8; i++) {
        const wifi_ap_record_t* r = (const wifi_ap_record_t*)WiFi.getScanInfoByIndex(i);
        if (!r) continue;
        const bool o = camOui(r->bssid), s = camSsid((const char*)r->ssid);
        if (!o && !s) continue;
        CamAp& a = aps[naps++];
        strlcpy(a.ssid, r->ssid[0] ? (const char*)r->ssid : "<hidden>", sizeof(a.ssid));
        memcpy(a.bssid, r->bssid, 6); a.ch = r->primary; a.rssi = r->rssi; a.byOui = o;
      }
      WiFi.scanDelete();
      cs_n = 0;
      const uint8_t CH[] = {1, 6, 11, 2, 3, 4, 5, 7, 8, 9, 10, 12, 13, 36, 40, 44, 48, 149, 153, 157, 161, 165};
      wifi_promiscuous_filter_t flt = {.filter_mask = WIFI_PROMIS_FILTER_MASK_DATA};
      esp_wifi_set_promiscuous_filter(&flt);
      esp_wifi_set_promiscuous_rx_cb(&camSniff);
      esp_wifi_set_promiscuous(true);
      const uint32_t dwell = lan ? 15000 : 700;
      const int nch = lan ? 1 : sizeof(CH);
      bool abort = false;
      for (int k = 0; k < nch && !abort; k++) {
        cs_ch = lan ? lanCh : CH[k];
        if (!lan) esp_wifi_set_channel(cs_ch, WIFI_SECOND_CHAN_NONE);
        msg("STEP 2/2", (String("sniffing uploads ch ") + cs_ch).c_str(), (String(cs_n) + " stations so far").c_str(), WD_CYAN);
        const uint32_t t = millis();
        while (millis() - t < dwell) { if (control() == 0) { abort = true; break; } delay(20); }
      }
      sniffStop();
      done = true;
      #ifdef HAS_SD
        String p = sdName("cams", "csv");
        if (p.length()) {
          File f = SD.open(p, FILE_WRITE);
          if (f) {
            f.println("kind,mac,ssid,channel,rssi,upload_bytes,cam_vendor");
            for (int i = 0; i < naps; i++)
              f.printf("ap,%s,\"%s\",%u,%d,,%d\n", macStr(aps[i].bssid).c_str(), aps[i].ssid, aps[i].ch, aps[i].rssi, aps[i].byOui);
            for (int i = 0; i < cs_n; i++)
              f.printf("sta,%s,,%u,%d,%lu,%d\n", macStr(cs[i].mac).c_str(), cs[i].ch, cs[i].rssi, (unsigned long)cs[i].up, cs[i].oui);
            f.close();
          }
        }
      #endif
      { uint8_t o[CS_MAX]; int n; camOrder(o, n); if (naps + n) tellPhone(1, sharkphone::CAMERA, "Possible camera close to you"); }
      frame("HIDDEN CAM FINDER", false, "SCAN", "STOP");
      drawResults();
    }
    if (c == 3 && done && cs_focus < 0) {
      uint8_t o[CS_MAX]; int n; camOrder(o, n);
      const int total = naps + n;
      if (g_ty >= 94) {
        const int r = (g_ty - 94) / 26, i = page * 7 + r;
        if (r < 7 && i >= naps && i < total) {
          cs_focus = o[i - naps];
          lastUp = cs[cs_focus].up; lastF = 0;
          frame("TRACK STATION", true, "SCAN", "STOP");
          cs_ch = cs[cs_focus].ch;
          if (!lan) esp_wifi_set_channel(cs_ch, WIFI_SECOND_CHAN_NONE);
          wifi_promiscuous_filter_t flt = {.filter_mask = WIFI_PROMIS_FILTER_MASK_DATA};
          esp_wifi_set_promiscuous_filter(&flt);
          esp_wifi_set_promiscuous_rx_cb(&camSniff);
          esp_wifi_set_promiscuous(true);
        }
      } else { pageTap(page, (total + 6) / 7); drawResults(); }
    }
    if (cs_focus >= 0) {
      if (millis() - lastF > 500) {
        lastF = millis();
        const CamSta& s = cs[cs_focus];
        const uint32_t kbs = (s.up - lastUp) * 2 / 1024; lastUp = s.up;
        clearBody();
        tft.setTextColor(s.oui ? WD_RED : WD_CYAN, TFT_BLACK);
        tft.drawString(macStr(s.mac), 6, 52, 2);
        tft.setTextColor(WD_GREY, TFT_BLACK);
        tft.drawString(String("ch ") + s.ch + "   STOP = results", 6, 72, 1);
        tft.setTextDatum(MC_DATUM);
        tft.setTextColor(WD_BONE, TFT_BLACK);
        tft.drawString(String(s.rssi) + " dBm", tft.width() / 2, 124, 4);
        tft.setTextColor(WD_GREY, TFT_BLACK);
        tft.drawString(s.rssi > -45 ? "VERY CLOSE - search here" : s.rssi > -60 ? "close - warmer" : "far - move around",
                       tft.width() / 2, 154, 2);
        tft.setTextDatum(TL_DATUM);
        rssiBar(10, 180, 220, 26, s.rssi);
        tft.drawString(String("upload ") + kbs + " KB/s   total " + (s.up / 1024) + " KB", 6, 220, 2);
      }
    }
    delay(20);
  }
}

// ============================================================================
// 11) DNS / MITM Check: DNS hijack, NXDOMAIN redirect, port-53 intercept,
//     captive portal / HTTP tamper
// ============================================================================
namespace {
  // Raw DNS A query. Returns number of A records, -1 timeout, -2 NXDOMAIN,
  // -3 other error.
  int dnsQuery(IPAddress server, const char* name, uint32_t* out, int max, uint16_t ms = 1500) {
    uint8_t q[128]; int n = 0;
    const uint16_t id = esp_random() & 0xFFFF;
    q[n++] = id >> 8; q[n++] = id & 0xFF; q[n++] = 0x01; q[n++] = 0x00;
    q[n++] = 0; q[n++] = 1; q[n++] = 0; q[n++] = 0; q[n++] = 0; q[n++] = 0; q[n++] = 0; q[n++] = 0;
    const char* s = name;
    while (*s && n < 110) {
      const char* dot = strchr(s, '.');
      const int l = dot ? dot - s : strlen(s);
      q[n++] = l; memcpy(q + n, s, l); n += l;
      s += l; if (*s == '.') s++;
    }
    q[n++] = 0; q[n++] = 0; q[n++] = 1; q[n++] = 0; q[n++] = 1;
    WiFiUDP u;
    if (!u.begin(40000 + (esp_random() % 20000))) return -3;
    u.beginPacket(server, 53); u.write(q, n); u.endPacket();
    const uint32_t t0 = millis();
    uint8_t b[512];
    int res = -1;
    while (millis() - t0 < ms) {
      int sz = u.parsePacket();
      if (sz <= 0) { delay(5); continue; }
      int len = u.read(b, sizeof(b));
      if (len < 12 || b[0] != (id >> 8) || b[1] != (id & 0xFF)) continue;
      const uint8_t rc = b[3] & 0x0F;
      if (rc == 3) { res = -2; break; }
      if (rc) { res = -3; break; }
      const int an = (b[6] << 8) | b[7];
      int i = 12;
      while (i < len && b[i]) { if ((b[i] & 0xC0) == 0xC0) { i++; break; } i += b[i] + 1; }
      i += 5;                                    // zero byte + qtype + qclass
      int got = 0;
      for (int a = 0; a < an && i + 10 < len; a++) {
        if ((b[i] & 0xC0) == 0xC0) i += 2; else { while (i < len && b[i]) i += b[i] + 1; i++; }
        if (i + 10 > len) break;
        const uint16_t type = (b[i] << 8) | b[i + 1];
        const uint16_t rl = (b[i + 8] << 8) | b[i + 9];
        i += 10;
        if (type == 1 && rl == 4 && i + 4 <= len && got < max) { memcpy(&out[got++], b + i, 4); }
        i += rl;
      }
      res = got;
      break;
    }
    u.stop();
    return res;
  }

  struct CheckRow { const char* name; int8_t state; char detail[40]; };   // state 0 pass 1 warn 2 fail -1 n/a
}

void SharkLab::dnsCheck() {
  if (!onLan()) { needLan("DNS / MITM CHECK"); return; }
  TFT_eSPI& tft = T();
  CheckRow rows[6];
  int nrows = 0;
  frame("DNS / MITM CHECK", false, "TEST", "CLEAR");
  msg("READY", "is this WiFi lying to you?", "DNS hijack / intercept / portal", WD_DIM);

  auto draw = [&]() {
    clearBody();
    int fails = 0, warns = 0;
    for (int i = 0; i < nrows; i++) { if (rows[i].state == 2) fails++; if (rows[i].state == 1) warns++; }
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(fails ? WD_RED : warns ? WD_AMBER : WD_CYAN, TFT_BLACK);
    tft.drawString(fails ? "TAMPERING FOUND" : warns ? "CHECK WARNINGS" : "NETWORK CLEAN", tft.width() / 2, 64, 4);
    tft.setTextDatum(TL_DATUM);
    for (int i = 0; i < nrows; i++) {
      const int16_t y = 86 + i * 31;
      const CheckRow& r = rows[i];
      const uint16_t col = r.state == 2 ? WD_RED : r.state == 1 ? WD_AMBER : r.state == 0 ? WD_CYAN : WD_DIM;
      const char* tag = r.state == 2 ? "FAIL" : r.state == 1 ? "WARN" : r.state == 0 ? "PASS" : "N/A";
      tft.fillRect(6, y + 2, 34, 12, col);
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(TFT_BLACK, col);
      tft.drawString(tag, 23, y + 8, 1);
      tft.setTextDatum(TL_DATUM);
      tft.setTextColor(WD_BONE, TFT_BLACK);
      tft.drawString(r.name, 46, y, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      clip(r.detail, 46, y + 16, 188, 1);
    }
  };

  while (true) {
    int c = control();
    if (c == 0) return;
    if (c == 2) { nrows = 0; frame("DNS / MITM CHECK", false, "TEST", "CLEAR"); msg("CLEARED", "", "", WD_AMBER); }
    if (c != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again", "", WD_RED); continue; }
    frame("DNS / MITM CHECK", true, "TEST", "CLEAR");
    nrows = 0;
    const IPAddress sys = WiFi.dnsIP();
    uint32_t a[4];

    // 1) Known answers through the network's resolver.
    msg("TEST 1/5", "known DNS answers", "", WD_CYAN);
    struct { const char* host; uint32_t ip1, ip2; } KN[] = {
      {"one.one.one.one", (uint32_t)IPAddress(1, 1, 1, 1), (uint32_t)IPAddress(1, 0, 0, 1)},
      {"dns.google",      (uint32_t)IPAddress(8, 8, 8, 8), (uint32_t)IPAddress(8, 8, 4, 4)},
      {"dns.quad9.net",   (uint32_t)IPAddress(9, 9, 9, 9), (uint32_t)IPAddress(149, 112, 112, 112)},
    };
    int ok = 0, bad = 0, silent = 0;
    String badHost;
    for (auto& k : KN) {
      const int n = dnsQuery(sys, k.host, a, 4);
      if (n <= 0) { silent++; continue; }
      bool good = false;
      for (int i = 0; i < n; i++) if (a[i] == k.ip1 || a[i] == k.ip2) good = true;
      if (good) ok++; else { bad++; badHost = String(k.host) + " -> " + ipStr(a[0]); }
    }
    { CheckRow& r = rows[nrows++]; r.name = "DNS answers";
      if (bad) { r.state = 2; snprintf(r.detail, sizeof(r.detail), "forged: %s", badHost.c_str()); }
      else if (!ok) { r.state = 1; snprintf(r.detail, sizeof(r.detail), "resolver %s silent", sys.toString().c_str()); }
      else { r.state = 0; snprintf(r.detail, sizeof(r.detail), "%d/3 correct via %s", ok, sys.toString().c_str()); } }

    // 2) NXDOMAIN redirect: a name that cannot exist.
    msg("TEST 2/5", "fake-domain redirect", "", WD_CYAN);
    char fake[48];
    snprintf(fake, sizeof(fake), "shark%08lx.example.com", (unsigned long)esp_random());
    { const int n = dnsQuery(sys, fake, a, 4);
      CheckRow& r = rows[nrows++]; r.name = "NXDOMAIN redirect";
      if (n > 0) { r.state = 2; snprintf(r.detail, sizeof(r.detail), "fake name -> %s (ad/MITM)", ipStr(a[0]).c_str()); }
      else if (n == -2 || n == 0) { r.state = 0; strlcpy(r.detail, "fake names correctly fail", sizeof(r.detail)); }
      else { r.state = 1; strlcpy(r.detail, "no reply from resolver", sizeof(r.detail)); } }

    // 3) Port-53 interception: ask a black-hole address (TEST-NET-1).
    msg("TEST 3/5", "DNS interception", "", WD_CYAN);
    { const int n = dnsQuery(IPAddress(192, 0, 2, 53), "one.one.one.one", a, 4, 1800);
      CheckRow& r = rows[nrows++]; r.name = "Port 53 intercept";
      if (n != -1) { r.state = 2; strlcpy(r.detail, "dead IP answered: DNS hijacked", sizeof(r.detail)); }
      else { r.state = 0; strlcpy(r.detail, "no transparent DNS proxy", sizeof(r.detail)); } }

    // 4) Direct to a public resolver (is outside DNS blocked / redirected?).
    msg("TEST 4/5", "public DNS reachable", "", WD_CYAN);
    { const int n = dnsQuery(IPAddress(1, 1, 1, 1), "dns.google", a, 4);
      CheckRow& r = rows[nrows++]; r.name = "Public DNS 1.1.1.1";
      bool good = false;
      for (int i = 0; i < n; i++) if (a[i] == (uint32_t)IPAddress(8, 8, 8, 8) || a[i] == (uint32_t)IPAddress(8, 8, 4, 4)) good = true;
      if (n > 0 && !good) { r.state = 2; snprintf(r.detail, sizeof(r.detail), "forged answer %s", ipStr(a[0]).c_str()); }
      else if (n <= 0) { r.state = 1; strlcpy(r.detail, "blocked (only local DNS allowed)", sizeof(r.detail)); }
      else { r.state = 0; strlcpy(r.detail, "reachable, answers correct", sizeof(r.detail)); } }

    // 5) Captive portal / HTTP tampering.
    msg("TEST 5/5", "captive portal / HTTP", "", WD_CYAN);
    { CheckRow& r = rows[nrows++]; r.name = "Captive / HTTP";
      WiFiClient cl;
      cl.setTimeout(4);
      int code = -1;
      String loc;
      if (cl.connect("connectivitycheck.gstatic.com", 80, 4000)) {
        cl.print("GET /generate_204 HTTP/1.1\r\nHost: connectivitycheck.gstatic.com\r\nConnection: close\r\n\r\n");
        const uint32_t t0 = millis();
        String line;
        while (millis() - t0 < 4000 && (cl.connected() || cl.available())) {
          if (!cl.available()) { delay(5); continue; }
          line = cl.readStringUntil('\n');
          if (code < 0 && line.startsWith("HTTP/")) code = line.substring(9, 12).toInt();
          if (line.startsWith("Location:") || line.startsWith("location:")) loc = line.substring(9);
          if (line == "\r") break;
        }
        cl.stop();
      }
      loc.trim();
      if (code == 204) { r.state = 0; strlcpy(r.detail, "no portal, HTTP untouched", sizeof(r.detail)); }
      else if (code < 0) { r.state = 1; strlcpy(r.detail, "no internet / HTTP blocked", sizeof(r.detail)); }
      else { r.state = 2; snprintf(r.detail, sizeof(r.detail), "HTTP %d %s", code, loc.length() ? loc.c_str() : "rewritten"); } }

    #ifdef HAS_SD
      String p = sdName("dnscheck", "txt");
      if (p.length()) {
        File f = SD.open(p, FILE_WRITE);
        if (f) {
          f.printf("ssid=%s dns=%s gw=%s\n", WiFi.SSID().c_str(), sys.toString().c_str(), WiFi.gatewayIP().toString().c_str());
          for (int i = 0; i < nrows; i++) f.printf("%s: %d %s\n", rows[i].name, rows[i].state, rows[i].detail);
          f.close();
        }
      }
    #endif
    frame("DNS / MITM CHECK", false, "TEST", "CLEAR");
    draw();
  }
}

// ============================================================================
// 12) New Device Alert: ARP-sweeps the /24 and alarms when a new MAC joins
// ============================================================================
namespace {
  struct NetDev { uint8_t mac[6]; uint32_t ip, first, last; bool base; };
  const uint8_t ND_MAX = 96;

  // ARP sweep in small batches (lwIP's ARP table holds only 10 entries).
  int arpSweep(NetDev* d, int n, bool baseline, int& fresh, uint32_t* newest) {
    struct netif* nif = (struct netif*)esp_netif_get_netif_impl(staIf());
    if (!nif) return n;
    const uint32_t me = (uint32_t)WiFi.localIP();
    const uint32_t net = me & (uint32_t)WiFi.subnetMask();
    fresh = 0;
    for (int base = 1; base < 255; base += 6) {
      LOCK_TCPIP_CORE();
      for (int h = base; h < base + 6 && h < 255; h++) {
        ip4_addr_t ip; ip.addr = net | ((uint32_t)h << 24);
        if (ip.addr != me) etharp_request(nif, &ip);
      }
      UNLOCK_TCPIP_CORE();
      delay(140);
      LOCK_TCPIP_CORE();
      for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
        ip4_addr_t* ip; struct netif* ni; struct eth_addr* e;
        if (!etharp_get_entry(i, &ip, &ni, &e)) continue;
        int k = 0;
        for (; k < n; k++) if (!memcmp(d[k].mac, e->addr, 6)) break;
        if (k == n) {
          if (n >= ND_MAX) continue;
          memcpy(d[n].mac, e->addr, 6);
          d[n].first = millis(); d[n].base = baseline;
          if (!baseline) { fresh++; if (newest) *newest = n; }
          n++;
        }
        d[k].ip = ip->addr; d[k].last = millis();
      }
      UNLOCK_TCPIP_CORE();
      uint16_t tx, ty;
      if (display_obj.updateTouch(&tx, &ty, 350) && ty >= 278 && tx < 80) break;   // BACK aborts
    }
    return n;
  }
}

void SharkLab::newDeviceAlert() {
  if (!onLan()) { needLan("NEW DEVICE ALERT"); return; }
  TFT_eSPI& tft = T();
  NetDev* d = (NetDev*)calloc(ND_MAX, sizeof(NetDev));
  if (!d) return;
  int n = 0, page = 0, alerts = 0;
  bool running = false;
  uint32_t last = 0, sweeps = 0, alarmUntil = 0;
  String logp;

  auto draw = [&]() {
    clearBody();
    int nw = 0;
    for (int i = 0; i < n; i++) if (!d[i].base) nw++;
    const bool alarm = millis() < alarmUntil;
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(alarm ? WD_RED : WD_CYAN, TFT_BLACK);
    tft.drawString(alarm ? "NEW DEVICE!" : running ? "WATCHING" : "STOPPED", tft.width() / 2, 62, 4);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString(String("known ") + (n - nw) + "   new " + nw + "   sweeps " + sweeps, 6, 80, 1);
    // New devices first, newest on top; then the baseline.
    int o[ND_MAX], m = 0;
    for (int i = n - 1; i >= 0; i--) if (!d[i].base) o[m++] = i;
    for (int i = 0; i < n; i++) if (d[i].base) o[m++] = i;
    const int per = 7, pages = m ? (m + per - 1) / per : 1;
    rightText(String(page + 1) + "/" + pages, 80, 1);
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= m) break;
      const NetDev& x = d[o[i]];
      const int16_t y = 94 + r * 26;
      const bool gone = millis() - x.last > 180000;
      tft.setTextColor(!x.base ? WD_RED : gone ? WD_DIM : WD_BONE, TFT_BLACK);
      tft.drawString(ipStr(x.ip), 6, y, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      rightText(!x.base ? "NEW" : gone ? "gone" : "", y + 4, 1);
      tft.drawString(macStr(x.mac) + ((x.mac[0] & 0x02) ? "  private MAC" : ""), 6, y + 16, 1);
    }
  };

  frame("NEW DEVICE ALERT", false);
  msg("READY", "learns who is on this WiFi,", "then alarms when someone joins", WD_DIM);
  while (true) {
    int c = control();
    if (c == 0) { free(d); return; }
    if (c == 1 && !running) {
      running = true; n = 0; sweeps = 0; alerts = 0; page = 0; alarmUntil = 0;
      logp = sdName("newdev", "log");
      frame("NEW DEVICE ALERT", true);
      msg("LEARNING", "sweeping the /24 (2 passes)", "", WD_CYAN);
      int f;
      n = arpSweep(d, n, true, f, nullptr);
      n = arpSweep(d, n, true, f, nullptr);
      sweeps = 2;
      last = millis();
      draw();
    }
    if (c == 2 && running) { running = false; frame("NEW DEVICE ALERT", false); draw(); }
    if (c == 3 && n) {
      if (millis() < alarmUntil) alarmUntil = 0;
      else pageTap(page, (n + 6) / 7);
      draw();
    }
    if (running && millis() - last > 30000) {
      if (!onLan()) { msg("WIFI LOST", "paused", "", WD_AMBER); last = millis(); continue; }
      int fresh = 0; uint32_t newest = 0;
      n = arpSweep(d, n, false, fresh, &newest);
      sweeps++;
      last = millis();
      if (fresh) {
        alerts += fresh;
        tellPhone(1, sharkphone::NETWORK, String("New device on your Wi-Fi ") + ipStr(d[newest].ip));
        alarmUntil = millis() + 60000;
        page = 0;
        #ifdef HAS_SD
          if (logp.length()) {
            File f = SD.open(logp, FILE_APPEND);
            if (f) { f.printf("%lu,new,%s,%s\n", (unsigned long)(millis() / 1000), ipStr(d[newest].ip).c_str(),
                              macStr(d[newest].mac).c_str()); f.close(); }
          }
        #endif
      }
      draw();
    }
    delay(20);
  }
}

// ============================================================================
// 13) Shark Guard: every detector at once (WiFi + BLE), one threat feed
// ============================================================================
namespace {
  struct GEvent { uint32_t t; uint8_t lvl; char txt[42]; };   // lvl 0 info 1 warn 2 crit
  const uint8_t GE_MAX = 40;
  GEvent* ge = nullptr;
  uint8_t ge_n = 0, ge_head = 0;

  void gEvent(uint8_t lvl, const String& s, const String& logp) {
    GEvent& e = ge[ge_head];
    e.t = millis(); e.lvl = lvl;
    strlcpy(e.txt, s.c_str(), sizeof(e.txt));
    ge_head = (ge_head + 1) % GE_MAX;
    if (ge_n < GE_MAX) ge_n++;
    #ifdef HAS_SD
      if (logp.length()) {
        File f = SD.open(logp, FILE_APPEND);
        if (f) { f.printf("%lu,%s,%s\n", (unsigned long)(millis() / 1000), lvl == 2 ? "CRIT" : lvl ? "WARN" : "INFO", e.txt); f.close(); }
      }
    #endif
  }

  // WiFi side, filled by the promiscuous callback.
  struct GSsid { uint32_t h; uint8_t open, secure, alerted; uint8_t ob[6]; char name[33]; };
  const uint8_t GS_MAX = 64;
  const uint16_t GB_MAX = 256;
  struct GWifi {
    uint32_t deauth, beacons, newBssid, pwn;
    uint8_t lastDeauthSrc[6]; int8_t deauthRssi;
    uint8_t pwnMac[6];
    uint32_t bssid[GB_MAX]; uint16_t nb;
    GSsid ss[GS_MAX]; uint8_t ns;
    int8_t twin;                                 // index of a new twin to report, -1 none
  };
  GWifi* gw = nullptr;
  portMUX_TYPE gw_mux = portMUX_INITIALIZER_UNLOCKED;

  uint32_t fnv(const uint8_t* p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
  }

  void guardSniff(void* buf, wifi_promiscuous_pkt_type_t type) {
    if (type != WIFI_PKT_MGMT || !gw) return;
    const wifi_promiscuous_pkt_t* p = (const wifi_promiscuous_pkt_t*)buf;
    const uint8_t* f = p->payload;
    const int len = p->rx_ctrl.sig_len;
    if (len < 24) return;
    const uint8_t st = (f[0] >> 4) & 0x0F;
    portENTER_CRITICAL(&gw_mux);
    if (st == 0x0C || st == 0x0A) {              // deauth / disassoc
      gw->deauth++;
      memcpy(gw->lastDeauthSrc, f + 10, 6);
      gw->deauthRssi = p->rx_ctrl.rssi;
    } else if (st == 0x08 && len > 38) {         // beacon
      gw->beacons++;
      const uint8_t* bssid = f + 16;
      static const uint8_t PWN[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0xDE, 0xAD};
      if (!memcmp(f + 10, PWN, 6)) gw->pwn++;
      const uint32_t bh = fnv(bssid, 6);
      bool seen = false;
      for (uint16_t i = 0; i < gw->nb; i++) if (gw->bssid[i] == bh) { seen = true; break; }
      if (!seen && gw->nb < GB_MAX) { gw->bssid[gw->nb++] = bh; gw->newBssid++; }
      const bool priv = f[34] & 0x10;            // capability: privacy bit
      if (f[36] == 0 && f[37] > 0 && f[37] <= 32 && 38 + f[37] <= len) {
        const uint8_t sl = f[37];
        const uint32_t sh = fnv(f + 38, sl);
        int k = 0;
        for (; k < gw->ns; k++) if (gw->ss[k].h == sh) break;
        if (k == gw->ns && gw->ns < GS_MAX) {
          GSsid& s = gw->ss[gw->ns++];
          memset(&s, 0, sizeof(s));
          s.h = sh; memcpy(s.name, f + 38, sl); s.name[sl] = 0;
        }
        if (k < gw->ns) {
          GSsid& s = gw->ss[k];
          if (priv) s.secure = 1; else { s.open = 1; memcpy(s.ob, bssid, 6); }
          if (s.open && s.secure && !s.alerted) { s.alerted = 1; gw->twin = k; }
        }
      }
    }
    portEXIT_CRITICAL(&gw_mux);
  }
}

void SharkLab::sharkGuard(bool now) {
  TFT_eSPI& tft = T();
  ge = (GEvent*)calloc(GE_MAX, sizeof(GEvent));
  gw = (GWifi*)calloc(1, sizeof(GWifi));
  if (!ge || !gw) { free(ge); free(gw); ge = nullptr; gw = nullptr; return; }
  gw->twin = -1;
  ge_n = ge_head = 0;
  bool running = false, ble = false;
  uint8_t threat = 0;                           // 0 clear 1 warn 2 crit
  uint32_t t0 = 0, lastSec = 0, lastHop = 0, lastDraw = 0, warm = 0;
  uint32_t deauthRate = 0, beaconFloodCool = 0, deauthCool = 0, pwnCool = 0, spamCool = 0;
  uint32_t advs = 0;
  bool warmed = false;
  uint8_t hopI = 0;
  const bool lan = onLan();
  String logp;
  const uint8_t CH[] = {1, 6, 11, 36, 2, 7, 12, 40, 3, 8, 13, 44, 4, 9, 48, 5, 10, 149, 153, 157, 161, 165};
  #if defined(HAS_BT)
    Tracker* tk = (Tracker*)calloc(TK_MAX, sizeof(Tracker));
    uint8_t ntk = 0;
    uint32_t spamSeen[SP_N][16]; uint8_t spamN[SP_N] = {0};
    uint32_t spamWin = 0;
  #endif

  auto stopAll = [&]() {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    #if defined(HAS_BT)
      if (ble) bleListenStop();
    #endif
    ble = false;
    #if defined(HAS_BT)
      shark_link_obj.guard_on = false;
    #endif
  };
  auto draw = [&]() {
    clearBody();
    const uint16_t col = threat == 2 ? WD_RED : threat == 1 ? WD_AMBER : WD_CYAN;
    tft.fillRect(0, 46, tft.width(), 26, col);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_BLACK, col);
    tft.drawString(!running ? "GUARD OFF" : threat == 2 ? "THREAT DETECTED" : threat == 1 ? "SUSPICIOUS" : "ALL CLEAR",
                   tft.width() / 2, 59, 4);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    const uint32_t up = running ? (millis() - t0) / 1000 : 0;
    uint8_t ch = 0; wifi_second_chan_t sc; esp_wifi_get_channel(&ch, &sc);
    tft.drawString(String("up ") + up / 60 + "m  ch" + ch + "  deauth/s " + deauthRate + "  APs " + gw->nb, 6, 76, 1);
    tft.drawString(String("BLE ") + (ble ? String(advs) + " adv" : String("off")) +
                   #if defined(HAS_BT)
                   "  trackers " + ntk +
                   #endif
                   "  events " + ge_n + "  tap=ack", 6, 87, 1);
    if (!ge_n) {
      tft.setTextColor(WD_DIM, TFT_BLACK);
      tft.drawString(running ? "watching WiFi + BLE..." : "press START", 6, 120, 2);
      return;
    }
    for (int r = 0; r < 11 && r < ge_n; r++) {
      const GEvent& e = ge[(ge_head + GE_MAX - 1 - r) % GE_MAX];
      const int16_t y = 100 + r * 16;
      const uint32_t ago = (millis() - e.t) / 1000;
      tft.setTextColor(e.lvl == 2 ? WD_RED : e.lvl ? WD_AMBER : WD_GREY, TFT_BLACK);
      String a = ago < 60 ? String(ago) + "s" : String(ago / 60) + "m";
      tft.drawString(a, 6, y, 1);
      clip(e.txt, 34, y, 200, 1);
    }
  };

  frame("SHARK GUARD", false);
  msg("READY", "every detector at once:", "deauth, twins, spam, trackers, pwn", WD_DIM);
  while (true) {
    int c = now ? 1 : control();
    now = false;
    if (c == 0) {
      stopAll();
      #if defined(HAS_BT)
        free(tk);
      #endif
      free(ge); free(gw); ge = nullptr; gw = nullptr;
      return;
    }
    if (c == 1 && !running) {
      memset(gw, 0, sizeof(GWifi)); gw->twin = -1;
      ge_n = ge_head = 0; threat = 0;
      #if defined(HAS_BT)
        ntk = 0; memset(spamN, 0, sizeof(spamN)); spamWin = millis();
      #endif
      logp = sdName("guard", "log");
      if (!lan) { WiFi.mode(WIFI_STA); WiFi.disconnect(); }
      wifi_promiscuous_filter_t flt = {.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT};
      esp_wifi_set_promiscuous_filter(&flt);
      esp_wifi_set_promiscuous_rx_cb(&guardSniff);
      esp_wifi_set_promiscuous(true);
      #if defined(HAS_BT)
        ble = bleListenStart();
      #endif
      #if defined(HAS_BT)
        shark_link_obj.guard_on = true;
      #endif
      running = true; warmed = false; t0 = warm = lastSec = millis();
      frame("SHARK GUARD", true);
      gEvent(0, String("guard on") + (lan ? " (WiFi joined: 1 channel)" : " (hopping 2.4+5GHz)"), logp);
      if (!ble) gEvent(1, "BLE unavailable - WiFi only", logp);
      draw();
    }
    if (c == 2 && running) {
      stopAll(); running = false;
      gEvent(0, "guard stopped", logp);
      frame("SHARK GUARD", false); draw();
    }
    if (c == 3) { threat = 0; draw(); }

    if (running) {
      // Channel hop (stay put while joined to a network).
      if (!lan && millis() - lastHop > 300) {
        lastHop = millis();
        hopI = (hopI + 1) % sizeof(CH);
        esp_wifi_set_channel(CH[hopI], WIFI_SECOND_CHAN_NONE);
      }
      // Once a second: turn counters into events.
      if (millis() - lastSec >= 1000) {
        lastSec = millis();
        uint32_t de, nb, pw; uint8_t src[6]; int8_t dr; int8_t tw; GSsid twin;
        portENTER_CRITICAL(&gw_mux);
        de = gw->deauth; gw->deauth = 0;
        nb = gw->newBssid; if (millis() - warm >= 10000) gw->newBssid = 0;
        pw = gw->pwn; gw->pwn = 0;
        memcpy(src, gw->lastDeauthSrc, 6); dr = gw->deauthRssi;
        tw = gw->twin; if (tw >= 0) { twin = gw->ss[tw]; gw->twin = -1; }
        portEXIT_CRITICAL(&gw_mux);
        deauthRate = de;
        if (de >= (lan ? 10u : 4u) && millis() > deauthCool) {
          deauthCool = millis() + 15000; threat = 2;
          tellPhone(2, sharkphone::ATTACK, "Someone is cutting Wi-Fi connections");
          gEvent(2, String("DEAUTH ATTACK ") + de + "/s from " + macStr(src).substring(9) + " " + dr, logp);
        }
        if (millis() - warm > 10000) {            // after learning the area
          warm = millis();
          if (!warmed) warmed = true;              // first window = learning the area
          else if (nb > 40 && millis() > beaconFloodCool) {
            beaconFloodCool = millis() + 30000; if (threat < 2) threat = 2;
            tellPhone(2, sharkphone::FAKE, "Many made-up Wi-Fi networks");
            gEvent(2, String("BEACON SPAM: ") + nb + " fake APs / 10s", logp);
          }
        }
        if (pw && millis() > pwnCool) { pwnCool = millis() + 60000; if (threat < 1) threat = 1; gEvent(1, "Pwnagotchi nearby", logp); }
        if (tw >= 0) {
          threat = 2;
          tellPhone(2, sharkphone::FAKE, String("Open copy of ") + twin.name);
          gEvent(2, String("EVIL TWIN \"") + twin.name + "\" open copy", logp);
        }
      }
      #if defined(HAS_BT)
        AdvRec r;
        while (ble && advPop(r)) {
          advs++;
          const int s = spamKind(r);
          if (s >= 0) {
            const uint32_t h = fnv(r.addr, 6);
            bool dup = false;
            for (int i = 0; i < spamN[s]; i++) if (spamSeen[s][i] == h) { dup = true; break; }
            if (!dup && spamN[s] < 16) spamSeen[s][spamN[s]++] = h;
          }
          const int k = tk ? trackerKind(r) : -1;
          if (k >= 0) {
            int i = 0;
            for (; i < ntk; i++) if (!memcmp(tk[i].addr, r.addr, 6)) break;
            if (i == ntk) {
              if (ntk >= TK_MAX) continue;
              ntk++;
              memcpy(tk[i].addr, r.addr, 6); tk[i].kind = k; tk[i].first = millis(); tk[i].hits = 0; tk[i].best = 0;
              gEvent(0, String(TK_NAME[k]) + " seen " + r.rssi + "dBm", logp);
            }
            tk[i].last = millis(); tk[i].rssi = r.rssi; tk[i].hits++;
            if (!tk[i].best && tk[i].last - tk[i].first >= 10UL * 60UL * 1000UL) {
              tk[i].best = 1; if (threat < 2) threat = 2;     // best = "follow alert sent"
              tellPhone(2, sharkphone::TRACKER, String("Near you for 10 min: ") + TK_NAME[k]);
              gEvent(2, String("TRACKER FOLLOWING: ") + TK_NAME[k], logp);
            }
          }
        }
        if (ble && millis() - spamWin >= 5000) {
          spamWin = millis();
          for (int s = 0; s < SP_N; s++) {
            if (spamN[s] > 8 && millis() > spamCool) {
              spamCool = millis() + 15000; threat = 2;
              tellPhone(2, sharkphone::SPAM, "Someone sends fake Bluetooth popups");
              gEvent(2, String("BLE SPAM: ") + SP_NAME[s] + " x" + spamN[s], logp);
            }
            spamN[s] = 0;
          }
        }
      #endif
      if (millis() - lastDraw > 1000) { lastDraw = millis(); draw(); }
    }
    delay(10);
  }
}

// ============================================================================
// Safety Check: one button, 30 seconds, a green or a red answer. Only listens.
// ============================================================================
void SharkLab::safetyCheck(bool now) {
#if defined(HAS_BT)
  using sharkphone::Check;
  TFT_eSPI& tft = T();
  Check& ck = shark_link_obj.check;
  const uint32_t ROUND_MS = 30000, LEARN_MS = 18000;
  static const char* const WHAT[6] = {"Wi-Fi attacks", "Fake networks", "Fake popups", "Trackers", "Cameras", "Skimmer radios"};

  auto big = [&](const char* t, const char* sub, uint16_t col) {
    tft.fillRect(8, 52, tft.width() - 16, 56, col);
    tft.setTextDatum(MC_DATUM); tft.setTextColor(TFT_BLACK, col);
    tft.drawString(t, tft.width() / 2, 72, 4);
    tft.drawString(sub, tft.width() / 2, 96, 2);
    tft.setTextDatum(TL_DATUM);
  };
  auto result = [&]() {
    frame("SAFETY CHECK", false);
    const uint8_t w = ck.worst(); const int n = ck.found();
    if (!n && !ck.complete()) big("NOT COMPLETE", "Some things were not checked", WD_AMBER);
    else if (!n) big("ALL CLEAR", "Nothing found around you", WD_CYAN);
    else big(w == 2 ? "WARNING" : "LOOK AT THIS", (String(n) + (n == 1 ? " thing found" : " things found")).c_str(), w == 2 ? WD_RED : WD_AMBER);
    for (int i = 0; i < 6; i++) {
      const sharkphone::Finding& f = ck.f[i];
      const uint16_t col = f.level == 2 ? WD_RED : f.level == 1 ? WD_AMBER : f.level == 9 ? WD_GREY : WD_CYAN;
      const int16_t y = 118 + i * 27;
      tft.fillRect(8, y + 2, 4, 22, col);
      tft.setTextColor(col, TFT_BLACK); tft.drawString(WHAT[i], 20, y, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK); clip(f.text, 20, y + 16, 210, 1);
    }
  };
  // One round. False: stopped with BACK or STOP.
  auto round = [&](bool& leave) -> bool {
    sharkphone::Heard h;
    gw = (GWifi*)calloc(1, sizeof(GWifi));
    if (!gw) return false;
    gw->twin = -1;
    ck.state = Check::RUNNING; ck.left = ROUND_MS / 1000; ck.round++;
    frame("SAFETY CHECK", true);
    msg("CHECKING", "Wi-Fi and Bluetooth around you", "This only listens", WD_CYAN);
    const bool lan = onLan();
    if (!lan) { esp_wifi_set_promiscuous(false); WiFi.mode(WIFI_STA); }
    h.ble = bleListenStart();
    uint8_t seen[24][6]; int nseen = 0;               // trackers and skimmer radios already counted
    uint32_t spam[SP_N][16]; uint8_t nspam[SP_N] = {0};
    const uint8_t CH[] = {1, 6, 11, 36, 2, 7, 12, 40, 3, 8, 13, 44, 4, 9, 48, 5, 10, 149, 153, 157, 161, 165};
    const uint32_t t0 = millis();
    uint32_t hop = 0, sec = t0, win = t0; uint8_t hi = 0; int shown = -1;
    bool looking = WiFi.scanNetworks(true, true) != WIFI_SCAN_FAILED, sniffing = false, learned = false, stopped = false;
    while (millis() - t0 < ROUND_MS) {
      const int c = control();
      if (c == 0 || c == 2) { leave = c == 0; stopped = true; break; }
      if (looking) {                                  // first a look at the names, for cameras
        const int n = WiFi.scanComplete();
        if (n != WIFI_SCAN_RUNNING || millis() - t0 > 14000) {
          for (int i = 0; i < n; i++) {
            const wifi_ap_record_t* r = (const wifi_ap_record_t*)WiFi.getScanInfoByIndex(i);
            if (r && (camOui(r->bssid) || camSsid((const char*)r->ssid))) h.cameras++;
          }
          if (n >= 0) h.wifi = true;
          WiFi.scanDelete(); looking = false;
        }
      } else if (!sniffing) {                         // then listen to everything
        wifi_promiscuous_filter_t flt = {.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT};
        esp_wifi_set_promiscuous_filter(&flt);
        esp_wifi_set_promiscuous_rx_cb(&guardSniff);
        sniffing = esp_wifi_set_promiscuous(true) == ESP_OK;
        if (!sniffing) { h.wifi = false; sniffing = true; }
      } else if (!lan && millis() - hop > 250) {
        hop = millis(); hi = (hi + 1) % sizeof(CH);
        esp_wifi_set_channel(CH[hi], WIFI_SECOND_CHAN_NONE);
      }
      if (millis() - sec >= 1000) {
        sec = millis();
        portENTER_CRITICAL(&gw_mux);
        const uint32_t de = gw->deauth; gw->deauth = 0;
        if (!learned && millis() - t0 > LEARN_MS) { learned = true; gw->newBssid = 0; }
        portEXIT_CRITICAL(&gw_mux);
        h.kicks += de; if (de > h.kicks_peak) h.kicks_peak = de;
      }
      AdvRec r;
      while (h.ble && advPop(r)) {
        const int s = spamKind(r);
        if (s >= 0) {
          const uint32_t a = fnv(r.addr, 6); bool dup = false;
          for (int i = 0; i < nspam[s]; i++) if (spam[s][i] == a) dup = true;
          if (!dup && nspam[s] < 16) spam[s][nspam[s]++] = a;
        }
        const int k = r.rssi >= -72 ? trackerKind(r) : -1;
        uint8_t n = 0; const uint8_t* p = adFind(r, 0x09, n); bool module = false;
        for (const char* m : {"HC-03", "HC-05", "HC-06", "HC-08", "HMSoft", "BT05", "JDY-"}) if (p && n >= strlen(m) && !memcmp(p, m, strlen(m))) module = true;
        if (k < 0 && !module) continue;
        bool dup = false;
        for (int i = 0; i < nseen; i++) if (!memcmp(seen[i], r.addr, 6)) dup = true;
        if (dup || nseen >= 24) continue;
        memcpy(seen[nseen++], r.addr, 6);
        if (module) h.skimmers++;
        else { h.trackers++; strlcpy(h.tracker, TK_NAME[k], sizeof(h.tracker)); }
      }
      if (millis() - win >= 5000) {
        win = millis();
        for (int s = 0; s < SP_N; s++) { if (nspam[s] > h.spam_peak) h.spam_peak = nspam[s]; nspam[s] = 0; }
      }
      const int left = (ROUND_MS - min((uint32_t)(millis() - t0), ROUND_MS) + 999) / 1000;
      if (left != shown) {
        shown = left; ck.left = left;
        tft.drawRect(20, 214, 200, 16, WD_CYAN);
        tft.fillRect(22, 216, 196 * (30 - left) / 30, 12, WD_CYAN);
        tft.setTextDatum(MC_DATUM); tft.setTextColor(WD_CYAN, TFT_BLACK);
        tft.drawString(String("  ") + left + " s  ", tft.width() / 2, 248, 2);
        tft.setTextDatum(TL_DATUM);
      }
      delay(5);
    }
    if (looking) { esp_wifi_scan_stop(); WiFi.scanDelete(); }
    esp_wifi_set_promiscuous(false); esp_wifi_set_promiscuous_rx_cb(nullptr);
    if (h.ble) bleListenStop();
    for (int i = 0; i < gw->ns; i++) if (gw->ss[i].alerted) { h.twins++; strlcpy(h.twin, gw->ss[i].name, sizeof(h.twin)); }
    h.late_names = learned ? gw->newBssid : 0;
    free(gw); gw = nullptr;
    ck.left = 0;
    if (stopped) { ck.state = Check::NONE; return false; }
    ck.judge(h); ck.state = Check::DONE;
    Serial.printf("[CHECK] wifi=%d ble=%d kicks=%lu/%lu late=%lu twins=%d spam=%d trackers=%d cameras=%d skimmers=%d\n", h.wifi, h.ble,
                  (unsigned long)h.kicks, (unsigned long)h.kicks_peak, (unsigned long)h.late_names, h.twins, h.spam_peak, h.trackers, h.cameras, h.skimmers);
    return true;
  };

  auto idleScreen = [&]() {
    frame("SAFETY CHECK", false);
    msg("READY", "30 seconds, only listens", "Press START", WD_CYAN);
  };
  shark_link_obj.checkAgain();
  shark_link_obj.check_open = true;
  if (!now) idleScreen();
  while (true) {
    const int c = now ? 1 : control();
    now = false;
    if (c == 0) break;
    if (c == 1 || shark_link_obj.checkAgain()) {
      bool leave = false;
      if (round(leave)) result(); else if (leave) break; else idleScreen();
    }
    delay(15);
  }
  shark_link_obj.check_open = false;
#endif
}

// ============================================================================
// App Hacking (R158): web/app recon for networks you own or may test.
// Web App Finder picks a target; the other web tools use it (default: the
// gateway). Nothing here writes to a target: requests are plain GETs and
// read-only protocol probes.
// ============================================================================
#include <WiFiClientSecure.h>
#include "mbedtls/x509_crt.h"

namespace {
  struct AppTarget { uint32_t ip; uint16_t port; bool tls; bool set; };
  AppTarget app_tgt = {0, 80, false, false};

  AppTarget appTarget() {
    if (app_tgt.set) return app_tgt;
    return {(uint32_t)WiFi.gatewayIP(), 80, false, false};
  }

  String tgtStr(const AppTarget& t) {
    return String(t.tls ? "https://" : "http://") + ipStr(t.ip) + ":" + t.port;
  }

  bool tlsPort(uint16_t p) { return p == 443 || p == 8443; }

  // BACK pressed during a long scan (non-blocking check).
  bool backTap() {
    uint16_t tx, ty;
    return display_obj.updateTouch(&tx, &ty, 350) && ty >= 278 && tx < 80;
  }

  bool tcpOpen(uint32_t ip, uint16_t port, int32_t ms) {
    WiFiClient c;
    const bool ok = c.connect(IPAddress(ip), port, ms);
    c.stop();
    return ok;
  }

  struct HttpRes { int code = -1; String hdr; String body; };   // hdr is lower case

  // One GET over HTTP or HTTPS (certificate not checked: this is recon).
  bool httpGet(uint32_t ip, uint16_t port, bool tls, const char* path, HttpRes& r,
               size_t max_body = 1024, uint32_t ms = 3000) {
    WiFiClient plain;
    WiFiClientSecure secure;
    NetworkClient* c = &plain;
    if (tls) { secure.setInsecure(); secure.setHandshakeTimeout(5); c = &secure; }
    if (!c->connect(IPAddress(ip), port, (int32_t)ms)) return false;
    c->print(String("GET ") + path + " HTTP/1.0\r\nHost: " + ipStr(ip) +
             "\r\nUser-Agent: Mozilla/5.0 (M5Shark)\r\nAccept: */*\r\nConnection: close\r\n\r\n");
    const uint32_t t0 = millis();
    bool in_body = false;
    String line;
    while ((c->connected() || c->available()) && millis() - t0 < ms) {
      if (!c->available()) { delay(5); continue; }
      if (!in_body) {
        line = c->readStringUntil('\n');
        if (r.code < 0 && line.startsWith("HTTP/")) r.code = line.substring(9, 12).toInt();
        else if (line == "\r" || line.length() == 0) in_body = true;
        else if (r.hdr.length() < 1500) { line.toLowerCase(); r.hdr += line; r.hdr += "\n"; }
      } else {
        while (c->available() && r.body.length() < max_body) r.body += (char)c->read();
        if (r.body.length() >= max_body) break;
      }
    }
    c->stop();
    return r.code > 0;
  }

  // Value of a header (name in lower case, without colon) or "".
  String hval(const String& hdr, const char* name) {
    String key = String("\n") + name + ":";
    String h = String("\n") + hdr;
    int i = h.indexOf(key);
    if (i < 0) return "";
    i += key.length();
    int e = h.indexOf('\n', i);
    String v = h.substring(i, e < 0 ? h.length() : e);
    v.trim();
    return v;
  }

  String htmlTitle(const String& body) {
    String low = body; low.toLowerCase();
    int a = low.indexOf("<title");
    if (a < 0) return "";
    a = low.indexOf('>', a);
    if (a < 0) return "";
    int b = low.indexOf("</title", a);
    String t = body.substring(a + 1, b < 0 ? min((int)body.length(), a + 60) : b);
    t.trim();
    t.replace("\n", " "); t.replace("\r", "");
    return t;
  }

  // Live hosts on the /24 via the ARP sweep (sorted by IP). Returns count.
  int liveHosts(uint32_t* out, int max) {
    NetDev* d = (NetDev*)calloc(ND_MAX, sizeof(NetDev));
    if (!d) return 0;
    int fresh = 0;
    int n = arpSweep(d, 0, true, fresh, nullptr);
    int k = 0;
    const uint32_t gw = (uint32_t)WiFi.gatewayIP();
    bool have_gw = false;
    for (int i = 0; i < n && k < max; i++) if (d[i].ip) { out[k++] = d[i].ip; if (d[i].ip == gw) have_gw = true; }
    if (!have_gw && gw && k < max) out[k++] = gw;
    free(d);
    for (int a = 0; a < k; a++)
      for (int b = a + 1; b < k; b++)
        if (__builtin_bswap32(out[b]) < __builtin_bswap32(out[a])) { uint32_t t = out[a]; out[a] = out[b]; out[b] = t; }
    return k;
  }

  void tgtLine(const AppTarget& t) {
    TFT_eSPI& tft = T();
    tft.fillRect(0, CY0, tft.width(), 14, TFT_BLACK);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    tft.drawString("TARGET", 6, CY0 + 2, 1);
    tft.setTextColor(t.set ? WD_CYAN : WD_AMBER, TFT_BLACK);
    clip(tgtStr(t) + (t.set ? "" : "  (gateway)"), 48, CY0 + 2, 186, 1);
  }

  // Pass / warn / fail rows, like the DNS check (up to 8 rows).
  void drawRows(const char* ok_title, CheckRow* rows, int n, int16_t top) {
    TFT_eSPI& tft = T();
    int fails = 0, warns = 0;
    for (int i = 0; i < n; i++) { if (rows[i].state == 2) fails++; if (rows[i].state == 1) warns++; }
    tft.fillRect(0, top, tft.width(), CY1 - top, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(fails ? WD_RED : warns ? WD_AMBER : WD_CYAN, TFT_BLACK);
    tft.drawString(fails ? "ISSUES FOUND" : warns ? "CHECK WARNINGS" : ok_title, tft.width() / 2, top + 10, 2);
    tft.setTextDatum(TL_DATUM);
    const int16_t step = n > 6 ? 25 : 31;
    for (int i = 0; i < n; i++) {
      const int16_t y = top + 24 + i * step;
      const CheckRow& r = rows[i];
      const uint16_t col = r.state == 2 ? WD_RED : r.state == 1 ? WD_AMBER : r.state == 0 ? WD_CYAN : WD_DIM;
      const char* tag = r.state == 2 ? "FAIL" : r.state == 1 ? "WARN" : r.state == 0 ? "PASS" : "N/A";
      tft.fillRect(6, y + 2, 34, 12, col);
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(TFT_BLACK, col);
      tft.drawString(tag, 23, y + 8, 1);
      tft.setTextDatum(TL_DATUM);
      tft.setTextColor(WD_BONE, TFT_BLACK);
      clip(r.name, 46, y, 188, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      clip(r.detail, 46, y + 15, 188, 1);
    }
  }

  void saveRows(const char* stem, const AppTarget& t, CheckRow* rows, int n) {
    #ifdef HAS_SD
      String p = sdName(stem, "txt");
      if (!p.length()) return;
      File f = SD.open(p, FILE_WRITE);
      if (!f) return;
      f.printf("target=%s ssid=%s\n", tgtStr(t).c_str(), WiFi.SSID().c_str());
      for (int i = 0; i < n; i++) f.printf("%s: %d %s\n", rows[i].name, rows[i].state, rows[i].detail);
      f.close();
    #endif
  }

  // --- Web App Finder ---------------------------------------------------------
  struct AppHit { uint32_t ip; uint16_t port; bool tls; int16_t code; char server[22]; char title[30]; };
  const uint8_t HIT_MAX = 40;
  const uint16_t WEB_PORTS[] = {80, 443, 8080, 8443, 8000, 8888, 3000, 5000, 9000, 81};

  void hitsDraw(AppHit* h, int n, int page) {
    TFT_eSPI& tft = T();
    clearBody();
    const int per = 7, pages = n ? (n + per - 1) / per : 1;
    tft.setTextColor(WD_BONE, TFT_BLACK);
    tft.drawString(String("WEB APPS ") + n + "   page " + (page + 1) + "/" + pages, 6, CY0 + 2, 1);
    tft.setTextColor(WD_GREY, TFT_BLACK);
    rightText("tap = set target", CY0 + 2, 1);
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= n) break;
      const AppHit& a = h[i];
      const int16_t y = CY0 + 16 + r * 31;
      const bool is_t = app_tgt.set && app_tgt.ip == a.ip && app_tgt.port == a.port;
      if (is_t) tft.fillRect(0, y - 2, tft.width(), 30, WD_SURFACE);
      const uint16_t bg = is_t ? WD_SURFACE : TFT_BLACK;
      tft.setTextColor(WD_CYAN, bg);
      tft.drawString(ipStr(a.ip) + ":" + a.port, 6, y, 2);
      tft.setTextColor(a.code >= 400 ? WD_AMBER : WD_BONE, bg);
      T().setTextDatum(TR_DATUM);
      tft.drawString(String(a.tls ? "TLS " : "") + a.code, tft.width() - 6, y + 1, 2);
      T().setTextDatum(TL_DATUM);
      tft.setTextColor(WD_GREY, bg);
      clip(String(a.title[0] ? a.title : "-") + (a.server[0] ? String("  | ") + a.server : String("")),
           6, y + 16, 228, 1);
    }
  }
}

void SharkLab::webAppFinder() {
  if (!onLan()) { needLan("WEB APP FINDER"); return; }
  AppHit* h = (AppHit*)calloc(HIT_MAX, sizeof(AppHit));
  uint32_t* hosts = (uint32_t*)calloc(ND_MAX, sizeof(uint32_t));
  if (!h || !hosts) { free(h); free(hosts); return; }
  int n = 0, page = 0;
  bool have = false;
  frame("WEB APP FINDER", false, "SCAN", "NEXT");
  msg("READY", "finds web apps + APIs on", "this WiFi. Test only what you own", WD_DIM);
  while (true) {
    const int c = control();
    if (c == 0) break;
    if (c == 2 && have) { page = (page + 1) % max(1, (n + 6) / 7); hitsDraw(h, n, page); }
    if (c == 3 && have) {
      const int r = (g_ty - (CY0 + 14)) / 31;
      const int i = page * 7 + r;
      if (r >= 0 && r < 7 && i < n) {
        app_tgt = {h[i].ip, h[i].port, h[i].tls, true};
        hitsDraw(h, n, page);
      }
    }
    if (c != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again and rescan", "", WD_RED); continue; }
    frame("WEB APP FINDER", true, "SCAN", "NEXT");
    msg("SWEEP...", "finding live hosts (ARP)", "", WD_CYAN);
    const int nh = liveHosts(hosts, ND_MAX);
    n = 0; page = 0;
    bool aborted = false;
    for (int k = 0; k < nh && n < HIT_MAX && !aborted; k++) {
      char l2[40];
      snprintf(l2, sizeof(l2), "host %d/%d  %s", k + 1, nh, ipStr(hosts[k]).c_str());
      char l3[24];
      snprintf(l3, sizeof(l3), "%d apps found", n);
      msg("PORTS...", l2, l3, WD_CYAN);
      for (uint16_t p : WEB_PORTS) {
        if (backTap()) { aborted = true; break; }
        if (!tcpOpen(hosts[k], p, 300)) continue;
        AppHit& a = h[n];
        memset(&a, 0, sizeof(a));
        a.ip = hosts[k]; a.port = p; a.tls = tlsPort(p);
        HttpRes r;
        if (!httpGet(a.ip, p, a.tls, "/", r, 2048, 2500) && !a.tls) {
          HttpRes r2;                                  // maybe HTTPS on an odd port
          if (httpGet(a.ip, p, true, "/", r2, 2048, 2500)) { r = r2; a.tls = true; }
        }
        a.code = r.code;
        strlcpy(a.server, hval(r.hdr, "server").c_str(), sizeof(a.server));
        strlcpy(a.title, htmlTitle(r.body).c_str(), sizeof(a.title));
        if (++n >= HIT_MAX) break;
      }
    }
    #ifdef HAS_SD
      String p = sdName("webapps", "csv");
      if (p.length()) {
        File f = SD.open(p, FILE_WRITE);
        if (f) {
          f.println("ip,port,tls,code,server,title");
          for (int i = 0; i < n; i++)
            f.printf("%s,%u,%d,%d,\"%s\",\"%s\"\n", ipStr(h[i].ip).c_str(), h[i].port, h[i].tls,
                     h[i].code, h[i].server, h[i].title);
          f.close();
        }
      }
    #endif
    have = true;
    frame("WEB APP FINDER", false, "SCAN", "NEXT");
    if (n) hitsDraw(h, n, page);
    else msg("NO WEB APPS", "no open web ports found", aborted ? "scan stopped" : "", WD_AMBER);
  }
  free(h); free(hosts);
}

// --- API Exposure Scan --------------------------------------------------------
namespace {
  // sev: 2 = secret leak, 1 = should not be public, 0 = info
  struct ApiPath { const char* path; uint8_t sev; const char* must; const char* what; };
  const ApiPath API_PATHS[] = {
    {"/.env", 2, "=", "env file (secrets)"},
    {"/.git/HEAD", 2, "ref:", "git repo exposed"},
    {"/actuator/env", 2, "propert", "Spring env (secrets)"},
    {"/phpinfo.php", 2, "php version", "phpinfo page"},
    {"/config.json", 2, "{", "config file"},
    {"/backup.zip", 2, "", "backup archive"},
    {"/.DS_Store", 1, "bud1", "Mac folder index"},
    {"/server-status", 1, "server status", "Apache status"},
    {"/actuator/health", 1, "status", "Spring actuator"},
    {"/metrics", 1, "# help", "metrics endpoint"},
    {"/swagger.json", 1, "swagger", "API docs (Swagger)"},
    {"/openapi.json", 1, "openapi", "API docs (OpenAPI)"},
    {"/v2/api-docs", 1, "swagger", "API docs (v2)"},
    {"/graphql", 1, "graphql", "GraphQL endpoint"},
    {"/admin", 1, "", "admin page"},
    {"/robots.txt", 0, "user-agent", "robots.txt"},
  };
  const uint8_t API_N = sizeof(API_PATHS) / sizeof(API_PATHS[0]);

  struct ApiHit { uint8_t idx; int16_t code; int8_t state; };
}

void SharkLab::apiExposure() {
  if (!onLan()) { needLan("API EXPOSURE SCAN"); return; }
  TFT_eSPI& tft = T();
  ApiHit hits[API_N];
  int n = 0;
  bool have = false;
  frame("API EXPOSURE SCAN", false, "SCAN", "CLEAR");
  tgtLine(appTarget());
  msg("READY", "looks for leaked files + APIs", "set a target in Web App Finder", WD_DIM);
  tgtLine(appTarget());

  auto draw = [&]() {
    clearBody();
    tgtLine(appTarget());
    int fails = 0, warns = 0;
    for (int i = 0; i < n; i++) { if (hits[i].state == 2) fails++; if (hits[i].state == 1) warns++; }
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(fails ? WD_RED : warns ? WD_AMBER : WD_CYAN, TFT_BLACK);
    tft.drawString(fails ? "SECRETS EXPOSED" : warns ? "OPEN ENDPOINTS" : "NOTHING EXPOSED", tft.width() / 2, CY0 + 26, 2);
    tft.setTextDatum(TL_DATUM);
    for (int i = 0; i < n && i < 9; i++) {
      const ApiHit& a = hits[i];
      const int16_t y = CY0 + 42 + i * 21;
      const uint16_t col = a.state == 2 ? WD_RED : a.state == 1 ? WD_AMBER : WD_CYAN;
      tft.fillRect(6, y + 2, 26, 11, col);
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(TFT_BLACK, col);
      tft.drawString(String(a.code), 19, y + 8, 1);
      tft.setTextDatum(TL_DATUM);
      tft.setTextColor(WD_BONE, TFT_BLACK);
      clip(API_PATHS[a.idx].path, 38, y, 100, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      clip(API_PATHS[a.idx].what, 140, y + 3, 96, 1);
    }
    if (!n) msg("NOTHING EXPOSED", "none of the 16 paths answered", "with real content", WD_CYAN);
  };

  while (true) {
    const int c = control();
    if (c == 0) return;
    if (c == 2) { n = 0; have = false; frame("API EXPOSURE SCAN", false, "SCAN", "CLEAR"); msg("CLEARED", "", "", WD_AMBER); tgtLine(appTarget()); }
    if (c != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again", "", WD_RED); continue; }
    const AppTarget t = appTarget();
    frame("API EXPOSURE SCAN", true, "SCAN", "CLEAR");
    tgtLine(t);
    // Catch-all check: many web apps answer 200 to every path. Remember what a
    // made-up path returns so those answers are not counted as findings.
    msg("BASELINE...", "random path", "", WD_CYAN);
    tgtLine(t);
    char rnd[32];
    snprintf(rnd, sizeof(rnd), "/shark-%08lx", (unsigned long)esp_random());
    HttpRes base;
    if (!httpGet(t.ip, t.port, t.tls, rnd, base, 2048)) {
      frame("API EXPOSURE SCAN", false, "SCAN", "CLEAR");
      msg("NO ANSWER", tgtStr(t).c_str(), "is a web app running there?", WD_RED);
      tgtLine(t);
      continue;
    }
    const bool catch_all = base.code == 200;
    n = 0;
    for (uint8_t i = 0; i < API_N; i++) {
      if (backTap()) break;
      char l2[40];
      snprintf(l2, sizeof(l2), "%d/%d  %s", i + 1, API_N, API_PATHS[i].path);
      msg("CHECKING...", l2, "", WD_CYAN);
      tgtLine(t);
      HttpRes r;
      if (!httpGet(t.ip, t.port, t.tls, API_PATHS[i].path, r, 1024)) continue;
      String low = r.body; low.toLowerCase();
      const bool content_ok = !API_PATHS[i].must[0] || low.indexOf(API_PATHS[i].must) >= 0;
      bool real = false;
      if (r.code == 200) {
        real = content_ok;
        if (catch_all && real && !API_PATHS[i].must[0])            // no content test:
          real = abs((int)r.body.length() - (int)base.body.length()) > 64;   // must differ
        if (catch_all && real && API_PATHS[i].must[0] && low.indexOf("<html") >= 0 &&
            strcmp(API_PATHS[i].must, "graphql") && strcmp(API_PATHS[i].must, "php version") &&
            strcmp(API_PATHS[i].must, "server status"))
          real = false;                                            // SPA page, not the file
      } else if (r.code == 401 || r.code == 403) {
        real = API_PATHS[i].sev > 0;                               // exists but locked
      } else if ((r.code == 400 || r.code == 405) && !strcmp(API_PATHS[i].path, "/graphql")) {
        real = true;                                               // GraphQL wants POST
      }
      if (!real) continue;
      ApiHit& a = hits[n++];
      a.idx = i; a.code = r.code;
      a.state = (r.code == 401 || r.code == 403) ? 0 : API_PATHS[i].sev;
    }
    #ifdef HAS_SD
      String p = sdName("apiscan", "txt");
      if (p.length()) {
        File f = SD.open(p, FILE_WRITE);
        if (f) {
          f.printf("target=%s catch_all=%d\n", tgtStr(t).c_str(), catch_all);
          for (int i = 0; i < n; i++) f.printf("%d %s %s sev=%d\n", hits[i].code, API_PATHS[hits[i].idx].path,
                                               API_PATHS[hits[i].idx].what, hits[i].state);
          f.close();
        }
      }
    #endif
    have = true;
    frame("API EXPOSURE SCAN", false, "SCAN", "CLEAR");
    draw();
  }
}

// --- Security Headers ---------------------------------------------------------
void SharkLab::headerAudit() {
  if (!onLan()) { needLan("SECURITY HEADERS"); return; }
  CheckRow rows[8];
  int n = 0;
  frame("SECURITY HEADERS", false, "CHECK", "CLEAR");
  msg("READY", "grades the target's HTTP", "security headers + cookies", WD_DIM);
  tgtLine(appTarget());
  while (true) {
    const int c = control();
    if (c == 0) return;
    if (c == 2) { n = 0; frame("SECURITY HEADERS", false, "CHECK", "CLEAR"); msg("CLEARED", "", "", WD_AMBER); tgtLine(appTarget()); }
    if (c != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again", "", WD_RED); continue; }
    const AppTarget t = appTarget();
    frame("SECURITY HEADERS", true, "CHECK", "CLEAR");
    msg("FETCHING...", tgtStr(t).c_str(), "", WD_CYAN);
    tgtLine(t);
    HttpRes r;
    if (!httpGet(t.ip, t.port, t.tls, "/", r, 256)) {
      frame("SECURITY HEADERS", false, "CHECK", "CLEAR");
      msg("NO ANSWER", tgtStr(t).c_str(), "is a web app running there?", WD_RED);
      tgtLine(t);
      continue;
    }
    n = 0;
    auto row = [&](const char* name, int8_t st, const String& d) {
      CheckRow& x = rows[n++]; x.name = name; x.state = st; strlcpy(x.detail, d.c_str(), sizeof(x.detail));
    };
    // Encrypted transport, and HSTS to keep it that way.
    if (!t.tls) row("HTTPS", 1, "plain HTTP: logins sent in clear");
    else {
      const String hs = hval(r.hdr, "strict-transport-security");
      row("HTTPS + HSTS", hs.length() ? 0 : 1, hs.length() ? hs : String("HTTPS without HSTS"));
    }
    const String csp = hval(r.hdr, "content-security-policy");
    row("Content-Security-Policy", csp.length() ? 0 : 1, csp.length() ? csp : String("missing: XSS has no backstop"));
    const String xfo = hval(r.hdr, "x-frame-options");
    const bool fa = csp.indexOf("frame-ancestors") >= 0;
    row("Clickjacking guard", (xfo.length() || fa) ? 0 : 1,
        xfo.length() ? String("X-Frame-Options: ") + xfo : fa ? String("CSP frame-ancestors") : String("page can be framed"));
    const String xcto = hval(r.hdr, "x-content-type-options");
    row("X-Content-Type-Options", xcto.indexOf("nosniff") >= 0 ? 0 : 1, xcto.length() ? xcto : String("missing nosniff"));
    const String server = hval(r.hdr, "server");
    bool ver = false;
    for (char ch : server) if (isdigit((unsigned char)ch)) { ver = true; break; }
    const String pw = hval(r.hdr, "x-powered-by");
    row("Version leak", (ver || pw.length()) ? 1 : 0,
        pw.length() ? String("X-Powered-By: ") + pw : server.length() ? String("Server: ") + server : String("no version shown"));
    // Cookies: every Set-Cookie line.
    int ck = 0, no_http = 0, no_sec = 0;
    String h = String("\n") + r.hdr;
    for (int i = h.indexOf("\nset-cookie:"); i >= 0; i = h.indexOf("\nset-cookie:", i + 1)) {
      int e = h.indexOf('\n', i + 1);
      String line = h.substring(i, e < 0 ? h.length() : e);
      ck++;
      if (line.indexOf("httponly") < 0) no_http++;
      if (t.tls && line.indexOf("secure") < 0) no_sec++;
    }
    if (!ck) row("Cookies", -1, "no cookies set on /");
    else {
      char d[40];
      snprintf(d, sizeof(d), "%d cookies, %d no HttpOnly, %d no Secure", ck, no_http, no_sec);
      row("Cookie flags", (no_http || no_sec) ? 1 : 0, d);
    }
    const String cors = hval(r.hdr, "access-control-allow-origin");
    if (cors.length()) row("CORS", cors == "*" ? 1 : 0, String("allow-origin: ") + cors);
    saveRows("headers", t, rows, n);
    frame("SECURITY HEADERS", false, "CHECK", "CLEAR");
    tgtLine(t);
    drawRows("HEADERS GOOD", rows, n, CY0 + 14);
  }
}

// --- Exposed Services ---------------------------------------------------------
namespace {
  struct SvcPort { uint16_t port; const char* name; };
  const SvcPort SVC_PORTS[] = {
    {5555, "ADB"}, {6379, "Redis"}, {1883, "MQTT"}, {2375, "Docker API"}, {9200, "Elastic"},
    {11211, "memcached"}, {27017, "MongoDB"}, {23, "Telnet"}, {21, "FTP"}, {5900, "VNC"},
    {3306, "MySQL"}, {554, "RTSP"},
  };
  const uint8_t SVC_N = sizeof(SVC_PORTS) / sizeof(SVC_PORTS[0]);

  struct SvcHit { uint32_t ip; uint8_t svc; int8_t state; char detail[28]; };
  const uint8_t SVC_MAX = 30;

  // Sends a probe, returns up to max bytes of reply (empty on silence).
  String probe(uint32_t ip, uint16_t port, const uint8_t* q, size_t qn, size_t max = 96, uint32_t ms = 1500) {
    WiFiClient c;
    if (!c.connect(IPAddress(ip), port, 800)) return "";
    if (qn) c.write(q, qn);
    String out;
    const uint32_t t0 = millis();
    while (millis() - t0 < ms && out.length() < max) {
      while (c.available() && out.length() < max) out += (char)c.read();
      if (out.length() && !c.available()) { delay(30); if (!c.available()) break; }
      delay(5);
    }
    c.stop();
    return out;
  }

  // Read-only check of one open service. state: 2 = open to anyone, 1 = risky,
  // 0 = asks for auth.
  void judge(SvcHit& s) {
    const uint16_t port = SVC_PORTS[s.svc].port;
    String r;
    switch (port) {
      case 5555: s.state = 2; strlcpy(s.detail, "Android debug open: full control", sizeof(s.detail)); return;
      case 6379: {
        r = probe(s.ip, port, (const uint8_t*)"PING\r\n", 6);
        if (r.startsWith("+PONG")) { s.state = 2; strlcpy(s.detail, "no password (PING ok)", sizeof(s.detail)); }
        else { s.state = r.indexOf("NOAUTH") >= 0 ? 0 : 1; strlcpy(s.detail, r.length() ? "needs auth" : "open port", sizeof(s.detail)); }
        return;
      }
      case 1883: {
        const uint8_t conn[] = {0x10, 0x14, 0x00, 0x04, 'M', 'Q', 'T', 'T', 0x04, 0x02, 0x00, 0x3C,
                                0x00, 0x08, 'm', '5', 's', 'h', 'a', 'r', 'k', 'x'};
        r = probe(s.ip, port, conn, sizeof(conn), 8);
        if (r.length() >= 4 && (uint8_t)r[0] == 0x20 && r[3] == 0) { s.state = 2; strlcpy(s.detail, "broker accepts anyone", sizeof(s.detail)); }
        else { s.state = 0; strlcpy(s.detail, "login required", sizeof(s.detail)); }
        return;
      }
      case 2375: case 9200: {
        HttpRes h;
        httpGet(s.ip, port, false, port == 2375 ? "/version" : "/", h, 512, 2000);
        String low = h.body; low.toLowerCase();
        const bool open = h.code == 200 && low.indexOf(port == 2375 ? "apiversion" : "cluster_name") >= 0;
        s.state = open ? 2 : (h.code == 401 ? 0 : 1);
        strlcpy(s.detail, open ? (port == 2375 ? "Docker API: run any container" : "database readable by anyone")
                               : h.code == 401 ? "needs auth" : "open port", sizeof(s.detail));
        return;
      }
      case 11211: {
        r = probe(s.ip, port, (const uint8_t*)"stats\r\n", 7);
        s.state = r.startsWith("STAT") ? 2 : 1;
        strlcpy(s.detail, s.state == 2 ? "cache readable by anyone" : "open port", sizeof(s.detail));
        return;
      }
      case 23: s.state = 1; strlcpy(s.detail, "Telnet: passwords in clear", sizeof(s.detail)); return;
      case 21: {
        r = probe(s.ip, port, nullptr, 0, 40);
        r.replace("\r", ""); r.replace("\n", " ");
        s.state = 1; strlcpy(s.detail, r.length() ? r.c_str() : "FTP: clear-text login", sizeof(s.detail));
        return;
      }
      case 5900: {
        r = probe(s.ip, port, nullptr, 0, 12);
        s.state = 1; strlcpy(s.detail, r.startsWith("RFB") ? "VNC screen sharing" : "open port", sizeof(s.detail));
        return;
      }
      default: s.state = 1; strlcpy(s.detail, "reachable from this WiFi", sizeof(s.detail)); return;
    }
  }

  void svcDraw(SvcHit* h, int n, int page) {
    TFT_eSPI& tft = T();
    clearBody();
    int open = 0;
    for (int i = 0; i < n; i++) if (h[i].state == 2) open++;
    const int per = 7, pages = n ? (n + per - 1) / per : 1;
    tft.setTextColor(open ? WD_RED : WD_BONE, TFT_BLACK);
    tft.drawString(String(n) + " services, " + open + " wide open   " + (page + 1) + "/" + pages, 6, CY0 + 2, 1);
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= n) break;
      const SvcHit& s = h[i];
      const int16_t y = CY0 + 16 + r * 31;
      const uint16_t col = s.state == 2 ? WD_RED : s.state == 1 ? WD_AMBER : WD_CYAN;
      tft.fillRect(6, y + 3, 4, 24, col);
      tft.setTextColor(WD_BONE, TFT_BLACK);
      tft.drawString(ipStr(s.ip) + ":" + SVC_PORTS[s.svc].port, 14, y, 2);
      tft.setTextColor(col, TFT_BLACK);
      rightText(SVC_PORTS[s.svc].name, y + 1, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      clip(s.detail, 14, y + 16, 220, 1);
    }
  }
}

void SharkLab::exposedServices() {
  if (!onLan()) { needLan("EXPOSED SERVICES"); return; }
  SvcHit* h = (SvcHit*)calloc(SVC_MAX, sizeof(SvcHit));
  uint32_t* hosts = (uint32_t*)calloc(ND_MAX, sizeof(uint32_t));
  if (!h || !hosts) { free(h); free(hosts); return; }
  int n = 0, page = 0;
  bool have = false;
  frame("EXPOSED SERVICES", false, "SCAN", "NEXT");
  msg("READY", "ADB, Redis, MQTT, Docker...", "open to anyone on this WiFi?", WD_DIM);
  while (true) {
    const int c = control();
    if (c == 0) break;
    if (c == 2 && have) { page = (page + 1) % max(1, (n + 6) / 7); svcDraw(h, n, page); }
    if (c != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again and rescan", "", WD_RED); continue; }
    frame("EXPOSED SERVICES", true, "SCAN", "NEXT");
    msg("SWEEP...", "finding live hosts (ARP)", "", WD_CYAN);
    const int nh = liveHosts(hosts, ND_MAX);
    n = 0; page = 0;
    bool aborted = false;
    for (int k = 0; k < nh && n < SVC_MAX && !aborted; k++) {
      char l2[40], l3[24];
      snprintf(l2, sizeof(l2), "host %d/%d  %s", k + 1, nh, ipStr(hosts[k]).c_str());
      snprintf(l3, sizeof(l3), "%d services found", n);
      msg("PORTS...", l2, l3, WD_CYAN);
      for (uint8_t s = 0; s < SVC_N && n < SVC_MAX; s++) {
        if (backTap()) { aborted = true; break; }
        if (!tcpOpen(hosts[k], SVC_PORTS[s].port, 300)) continue;
        SvcHit& x = h[n++];
        memset(&x, 0, sizeof(x));
        x.ip = hosts[k]; x.svc = s;
        judge(x);
      }
    }
    // Worst first.
    for (int a = 0; a < n; a++)
      for (int b = a + 1; b < n; b++)
        if (h[b].state > h[a].state) { SvcHit t = h[a]; h[a] = h[b]; h[b] = t; }
    #ifdef HAS_SD
      String p = sdName("services", "csv");
      if (p.length()) {
        File f = SD.open(p, FILE_WRITE);
        if (f) {
          f.println("ip,port,service,state,detail");
          for (int i = 0; i < n; i++)
            f.printf("%s,%u,%s,%d,\"%s\"\n", ipStr(h[i].ip).c_str(), SVC_PORTS[h[i].svc].port,
                     SVC_PORTS[h[i].svc].name, h[i].state, h[i].detail);
          f.close();
        }
      }
    #endif
    have = true;
    frame("EXPOSED SERVICES", false, "SCAN", "NEXT");
    if (n) svcDraw(h, n, page);
    else msg("ALL CLOSED", "none of the 12 risky ports", aborted ? "scan stopped" : "are open on this WiFi", WD_CYAN);
  }
  free(h); free(hosts);
}

// --- TLS Inspector ------------------------------------------------------------
void SharkLab::tlsInspect() {
  if (!onLan()) { needLan("TLS INSPECTOR"); return; }
  CheckRow rows[8];
  int n = 0;
  frame("TLS INSPECTOR", false, "CHECK", "CLEAR");
  msg("READY", "reads the target's HTTPS", "certificate (port 443 if HTTP)", WD_DIM);
  tgtLine(appTarget());
  while (true) {
    const int c = control();
    if (c == 0) return;
    if (c == 2) { n = 0; frame("TLS INSPECTOR", false, "CHECK", "CLEAR"); msg("CLEARED", "", "", WD_AMBER); tgtLine(appTarget()); }
    if (c != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again", "", WD_RED); continue; }
    AppTarget t = appTarget();
    if (!t.tls) { t.port = 443; t.tls = true; }
    frame("TLS INSPECTOR", true, "CHECK", "CLEAR");
    msg("HANDSHAKE...", tgtStr(t).c_str(), "", WD_CYAN);
    tgtLine(t);
    WiFiClientSecure cl;
    cl.setInsecure();
    cl.setHandshakeTimeout(6);
    if (!cl.connect(IPAddress(t.ip), t.port, 6000)) {
      frame("TLS INSPECTOR", false, "CHECK", "CLEAR");
      msg("NO TLS", tgtStr(t).c_str(), "no HTTPS on that port", WD_AMBER);
      tgtLine(t);
      continue;
    }
    const mbedtls_x509_crt* crt = cl.getPeerCertificate();
    n = 0;
    auto row = [&](const char* name, int8_t st, const String& d) {
      CheckRow& x = rows[n++]; x.name = name; x.state = st; strlcpy(x.detail, d.c_str(), sizeof(x.detail));
    };
    if (!crt) row("Certificate", 2, "server sent no certificate");
    else {
      char buf[96];
      mbedtls_x509_dn_gets(buf, sizeof(buf), &crt->subject);
      row("Issued to", -1, buf);
      mbedtls_x509_dn_gets(buf, sizeof(buf), &crt->issuer);
      const bool self = crt->subject_raw.len == crt->issuer_raw.len &&
                        !memcmp(crt->subject_raw.p, crt->issuer_raw.p, crt->subject_raw.len);
      row("Issued by", self ? 1 : 0, self ? String("SELF-SIGNED: ") + buf : String(buf));
      snprintf(buf, sizeof(buf), "%04d-%02d-%02d to %04d-%02d-%02d",
               crt->valid_from.year, crt->valid_from.mon, crt->valid_from.day,
               crt->valid_to.year, crt->valid_to.mon, crt->valid_to.day);
      // Only judge expiry when the clock has been set (NTP or GPS).
      time_t now = time(nullptr);
      struct tm tmv;
      gmtime_r(&now, &tmv);
      int8_t st = -1;
      if (tmv.tm_year + 1900 >= 2025) {
        const int today = (tmv.tm_year + 1900) * 10000 + (tmv.tm_mon + 1) * 100 + tmv.tm_mday;
        const int to = crt->valid_to.year * 10000 + crt->valid_to.mon * 100 + crt->valid_to.day;
        const int from = crt->valid_from.year * 10000 + crt->valid_from.mon * 100 + crt->valid_from.day;
        st = (today > to || today < from) ? 2 : (to - today < 100) ? 1 : 0;   // < ~1 month left
      }
      row(st == 2 ? "EXPIRED / not yet valid" : "Valid", st, buf);
      const size_t bits = mbedtls_pk_get_bitlen(&crt->pk);
      const bool rsa = mbedtls_pk_get_type(&crt->pk) == MBEDTLS_PK_RSA;
      snprintf(buf, sizeof(buf), "%s %u bit", rsa ? "RSA" : "EC", (unsigned)bits);
      row("Key", (rsa && bits < 2048) ? 2 : 0, buf);
      const mbedtls_md_type_t md = crt->MBEDTLS_PRIVATE(sig_md);
      const mbedtls_md_info_t* mi = mbedtls_md_info_from_type(md);
      const bool weak = md == MBEDTLS_MD_SHA1 || md == MBEDTLS_MD_MD5;
      row("Signature hash", weak ? 2 : 0,
          String(mi ? mbedtls_md_get_name(mi) : "unknown") + (weak ? " (broken)" : ""));
    }
    cl.stop();
    saveRows("tls", t, rows, n);
    frame("TLS INSPECTOR", false, "CHECK", "CLEAR");
    tgtLine(t);
    drawRows("CERT LOOKS GOOD", rows, n, CY0 + 14);
  }
}

// --- LAN Camera Finder --------------------------------------------------------
// IP cameras / NVRs on the joined LAN: ONVIF WS-Discovery, RTSP ports and web
// signatures. RTSP DESCRIBE without a password shows whether the video stream
// is open to anyone (read-only: no login is tried).
namespace {
  struct CamHit { uint32_t ip; uint16_t rtsp; uint16_t web; bool onvif; int8_t state; char brand[14]; char name[26]; };
  const uint8_t CAM_MAX = 24;

  const char* camBrand(const String& s0) {
    String s = s0; s.toLowerCase();
    if (s.indexOf("hikvision") >= 0 || s.indexOf("app-webs") >= 0 || s.indexOf("dnvrs-webs") >= 0) return "HIKVISION";
    if (s.indexOf("dahua") >= 0) return "DAHUA";
    if (s.indexOf("reolink") >= 0) return "REOLINK";
    if (s.indexOf("amcrest") >= 0) return "AMCREST";
    if (s.indexOf("axis") >= 0) return "AXIS";
    if (s.indexOf("foscam") >= 0 || s.indexOf("netwave") >= 0) return "FOSCAM";
    if (s.indexOf("uc-httpd") >= 0 || s.indexOf("h264dvr") >= 0 || s.indexOf("xmeye") >= 0) return "XMEYE";
    if (s.indexOf("hipcam") >= 0) return "HIPCAM";
    if (s.indexOf("tapo") >= 0) return "TAPO";
    if (s.indexOf("unifi") >= 0 || s.indexOf("ubnt") >= 0) return "UNIFI";
    if (s.indexOf("ezviz") >= 0) return "EZVIZ";
    if (s.indexOf("ip camera") >= 0 || s.indexOf("ipcam") >= 0 || s.indexOf("webcam") >= 0 ||
        s.indexOf("nvr") >= 0 || s.indexOf("dvr") >= 0 || s.indexOf("netcam") >= 0 ||
        s.indexOf("onvif") >= 0 || s.indexOf("rtsp") >= 0) return "CAMERA";
    return "";
  }

  CamHit* camAdd(CamHit* c, int& n, uint32_t ip) {
    for (int i = 0; i < n; i++) if (c[i].ip == ip) return &c[i];
    if (n >= CAM_MAX) return nullptr;
    CamHit* h = &c[n++];
    memset(h, 0, sizeof(*h));
    h->ip = ip; h->state = -1;
    return h;
  }

  // Text after "<prefix>" up to the next space or '<' (URL-decoded %20).
  String scope(const String& x, const char* prefix) {
    int a = x.indexOf(prefix);
    if (a < 0) return "";
    a += strlen(prefix);
    int b = a;
    while (b < (int)x.length() && x[b] != ' ' && x[b] != '<') b++;
    String v = x.substring(a, b);
    v.replace("%20", " ");
    return v;
  }

  void onvifProbe(CamHit* c, int& n) {
    WiFiUDP u;
    if (!u.begin(37020)) return;
    char msg[700];
    snprintf(msg, sizeof(msg),
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
      "<e:Envelope xmlns:e=\"http://www.w3.org/2003/05/soap-envelope\" "
      "xmlns:w=\"http://schemas.xmlsoap.org/ws/2004/08/addressing\" "
      "xmlns:d=\"http://schemas.xmlsoap.org/ws/2005/04/discovery\" "
      "xmlns:dn=\"http://www.onvif.org/ver10/network/wsdl\"><e:Header>"
      "<w:MessageID>uuid:%08lx-5a7c-4b1e-9d2f-%08lx0000</w:MessageID>"
      "<w:To e:mustUnderstand=\"true\">urn:schemas-xmlsoap-org:ws:2005:04:discovery</w:To>"
      "<w:Action e:mustUnderstand=\"true\">http://schemas.xmlsoap.org/ws/2005/04/discovery/Probe</w:Action>"
      "</e:Header><e:Body><d:Probe><d:Types>dn:NetworkVideoTransmitter</d:Types></d:Probe></e:Body></e:Envelope>",
      (unsigned long)esp_random(), (unsigned long)esp_random());
    char* buf = (char*)malloc(2049);
    if (!buf) { u.stop(); return; }
    const uint32_t t0 = millis();
    uint8_t sent = 0;
    while (millis() - t0 < 3000) {
      if (sent < 2 && millis() - t0 >= sent * 1200u) {
        u.beginPacket(IPAddress(239, 255, 255, 250), 3702);
        u.write((const uint8_t*)msg, strlen(msg));
        u.endPacket();
        sent++;
      }
      if (u.parsePacket() > 0) {
        int len = u.read((uint8_t*)buf, 2048);
        buf[len > 0 ? len : 0] = 0;
        String x(buf);
        CamHit* h = camAdd(c, n, (uint32_t)u.remoteIP());
        if (h) {
          h->onvif = true;
          String nm = scope(x, "onvif://www.onvif.org/name/");
          String hw = scope(x, "onvif://www.onvif.org/hardware/");
          if (nm.length() && !h->name[0]) strlcpy(h->name, nm.c_str(), sizeof(h->name));
          else if (hw.length() && !h->name[0]) strlcpy(h->name, hw.c_str(), sizeof(h->name));
          const char* b = camBrand(nm + " " + hw + " " + scope(x, "onvif://www.onvif.org/MAC/"));
          if (b[0] && !h->brand[0]) strlcpy(h->brand, b, sizeof(h->brand));
        }
      }
      delay(10);
    }
    free(buf);
    u.stop();
  }

  // RTSP DESCRIBE on "/" with no credentials: 200 = stream open, 401 = locked.
  int rtspCheck(uint32_t ip, uint16_t port, String& server) {
    WiFiClient cl;
    if (!cl.connect(IPAddress(ip), port, 800)) return -1;
    cl.print(String("DESCRIBE rtsp://") + ipStr(ip) + ":" + port + "/ RTSP/1.0\r\nCSeq: 2\r\n"
             "Accept: application/sdp\r\nUser-Agent: M5Shark\r\n\r\n");
    int code = -1;
    const uint32_t t0 = millis();
    while ((cl.connected() || cl.available()) && millis() - t0 < 2500) {
      if (!cl.available()) { delay(5); continue; }
      String line = cl.readStringUntil('\n');
      if (code < 0 && line.startsWith("RTSP/")) code = line.substring(9, 12).toInt();
      String low = line; low.toLowerCase();
      if (low.startsWith("server:")) { server = line.substring(7); server.trim(); }
      if (line == "\r") break;
    }
    cl.stop();
    return code;
  }

  void camDraw(CamHit* c, int n, int page) {
    TFT_eSPI& tft = T();
    clearBody();
    int open = 0;
    for (int i = 0; i < n; i++) if (c[i].state == 2) open++;
    const int per = 7, pages = n ? (n + per - 1) / per : 1;
    tft.setTextColor(open ? WD_RED : WD_BONE, TFT_BLACK);
    tft.drawString(String(n) + " cameras, " + open + " stream open   " + (page + 1) + "/" + pages, 6, CY0 + 2, 1);
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= n) break;
      const CamHit& h = c[i];
      const int16_t y = CY0 + 16 + r * 31;
      const uint16_t col = h.state == 2 ? WD_RED : h.state == 0 ? WD_CYAN : WD_AMBER;
      tft.fillRect(6, y + 3, 4, 24, col);
      tft.setTextColor(WD_BONE, TFT_BLACK);
      tft.drawString(ipStr(h.ip), 14, y, 2);
      tft.setTextColor(WD_AMBER, TFT_BLACK);
      rightText(h.brand[0] ? h.brand : "CAMERA", y + 1, 2);
      String d = h.state == 2 ? String("RTSP OPEN, no password") :
                 h.state == 0 ? String("RTSP needs login") :
                 h.rtsp ? String("RTSP ") + h.rtsp : String("no RTSP");
      if (h.onvif) d += "  ONVIF";
      if (h.web) d += String("  web:") + h.web;
      if (h.name[0]) d = String(h.name) + "  " + d;
      tft.setTextColor(WD_GREY, TFT_BLACK);
      clip(d, 14, y + 16, 220, 1);
    }
  }
}

void SharkLab::lanCamFinder() {
  if (!onLan()) { needLan("LAN CAMERA FINDER"); return; }
  CamHit* c = (CamHit*)calloc(CAM_MAX, sizeof(CamHit));
  uint32_t* hosts = (uint32_t*)calloc(ND_MAX, sizeof(uint32_t));
  if (!c || !hosts) { free(c); free(hosts); return; }
  int n = 0, page = 0;
  bool have = false;
  frame("LAN CAMERA FINDER", false, "SCAN", "NEXT");
  msg("READY", "IP cams + NVRs on this WiFi", "ONVIF, RTSP, web signatures", WD_DIM);
  while (true) {
    const int c0 = control();
    if (c0 == 0) break;
    if (c0 == 2 && have) { page = (page + 1) % max(1, (n + 6) / 7); camDraw(c, n, page); }
    if (c0 != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again and rescan", "", WD_RED); continue; }
    frame("LAN CAMERA FINDER", true, "SCAN", "NEXT");
    n = 0; page = 0;
    msg("ONVIF...", "WS-Discovery probe", "", WD_CYAN);
    onvifProbe(c, n);
    msg("SWEEP...", "finding live hosts (ARP)", "", WD_CYAN);
    const int nh = liveHosts(hosts, ND_MAX);
    bool aborted = false;
    const uint16_t RTSP_P[] = {554, 8554};
    const uint16_t WEB_P[] = {80, 8080, 81, 88};
    for (int k = 0; k < nh && !aborted; k++) {
      if (hosts[k] == (uint32_t)WiFi.gatewayIP()) continue;
      char l2[40], l3[24];
      snprintf(l2, sizeof(l2), "host %d/%d  %s", k + 1, nh, ipStr(hosts[k]).c_str());
      snprintf(l3, sizeof(l3), "%d cameras found", n);
      msg("CHECKING...", l2, l3, WD_CYAN);
      uint16_t rtsp = 0, web = 0;
      String sig;
      for (uint16_t p : RTSP_P) {
        if (backTap()) { aborted = true; break; }
        if (tcpOpen(hosts[k], p, 300)) { rtsp = p; break; }
      }
      if (aborted) break;
      for (uint16_t p : WEB_P) {
        if (backTap()) { aborted = true; break; }
        if (!tcpOpen(hosts[k], p, 300)) continue;
        HttpRes r;
        if (httpGet(hosts[k], p, false, "/", r, 1024, 2000)) {
          String s = hval(r.hdr, "server") + " " + htmlTitle(r.body) + " " + r.body.substring(0, 600);
          if (camBrand(s)[0]) { web = p; sig = s; break; }
        }
      }
      CamHit* existing = nullptr;
      for (int i = 0; i < n; i++) if (c[i].ip == hosts[k]) existing = &c[i];
      if (!rtsp && !web && !existing) continue;
      CamHit* h = existing ? existing : camAdd(c, n, hosts[k]);
      if (!h) break;
      h->web = web;
      if (sig.length() && !h->brand[0]) strlcpy(h->brand, camBrand(sig), sizeof(h->brand));
      if (rtsp) {
        h->rtsp = rtsp;
        String srv;
        const int code = rtspCheck(hosts[k], rtsp, srv);
        h->state = code == 200 ? 2 : (code == 401 || code == 403) ? 0 : 1;
        if (srv.length() && !h->brand[0]) strlcpy(h->brand, camBrand(srv)[0] ? camBrand(srv) : "CAMERA", sizeof(h->brand));
      }
    }
    // ONVIF hits that were not in the ARP list still get an RTSP check.
    for (int i = 0; i < n && !aborted; i++) {
      if (c[i].rtsp) continue;
      for (uint16_t p : RTSP_P) if (tcpOpen(c[i].ip, p, 300)) {
        c[i].rtsp = p;
        String srv;
        const int code = rtspCheck(c[i].ip, p, srv);
        c[i].state = code == 200 ? 2 : (code == 401 || code == 403) ? 0 : 1;
        break;
      }
    }
    for (int a = 0; a < n; a++)
      for (int b = a + 1; b < n; b++)
        if (c[b].state > c[a].state) { CamHit t = c[a]; c[a] = c[b]; c[b] = t; }
    #ifdef HAS_SD
      String p = sdName("lancams", "csv");
      if (p.length()) {
        File f = SD.open(p, FILE_WRITE);
        if (f) {
          f.println("ip,brand,name,rtsp_port,rtsp_state,onvif,web_port");
          for (int i = 0; i < n; i++)
            f.printf("%s,%s,\"%s\",%u,%d,%d,%u\n", ipStr(c[i].ip).c_str(), c[i].brand, c[i].name,
                     c[i].rtsp, c[i].state, c[i].onvif, c[i].web);
          f.close();
        }
      }
    #endif
    have = true;
    frame("LAN CAMERA FINDER", false, "SCAN", "NEXT");
    if (n) camDraw(c, n, page);
    else msg("NO CAMERAS", "no ONVIF / RTSP / cam web UI", aborted ? "scan stopped" : "on this WiFi", WD_CYAN);
  }
  free(c); free(hosts);
}

// --- Router / UPnP Audit ------------------------------------------------------
// Reads the router's UPnP gateway service: external IP and the port forwards
// that apps on the LAN opened by themselves. Also checks risky admin ports on
// the gateway. Only Get* SOAP calls are sent: nothing is changed.
namespace {
  struct PortMap { uint16_t ext, in; char proto[4]; uint32_t client; char desc[22]; };
  const uint8_t MAP_MAX = 24;

  String httpRaw(const String& host, uint16_t port, const String& req, size_t cap = 16384, uint32_t ms = 3000) {
    WiFiClient cl;
    if (!cl.connect(host.c_str(), port, 1500)) return "";
    cl.print(req);
    String out;
    out.reserve(2048);
    const uint32_t t0 = millis();
    while ((cl.connected() || cl.available()) && millis() - t0 < ms && out.length() < cap) {
      while (cl.available() && out.length() < cap) out += (char)cl.read();
      delay(5);
    }
    cl.stop();
    return out;
  }

  struct Igd { String host; uint16_t port = 0; String ctrl; String svc; };

  bool findIgd(Igd& g) {
    WiFiUDP u;
    if (!u.begin(1902)) return false;
    const char* ms = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\n"
                     "MX: 2\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n";
    String loc;
    char buf[640];
    const uint32_t t0 = millis();
    uint8_t sent = 0;
    while (millis() - t0 < 3000 && !loc.length()) {
      if (sent < 2 && millis() - t0 >= sent * 1000u) {
        u.beginPacket(IPAddress(239, 255, 255, 250), 1900);
        u.write((const uint8_t*)ms, strlen(ms));
        u.endPacket();
        sent++;
      }
      if (u.parsePacket() > 0) {
        int n = u.read((uint8_t*)buf, sizeof(buf) - 1);
        buf[n > 0 ? n : 0] = 0;
        loc = header(String(buf), "\nlocation:");
      }
      delay(10);
    }
    u.stop();
    if (!loc.startsWith("http://")) return false;
    String rest = loc.substring(7);
    int slash = rest.indexOf('/');
    String hp = slash < 0 ? rest : rest.substring(0, slash);
    String path = slash < 0 ? "/" : rest.substring(slash);
    int colon = hp.indexOf(':');
    g.host = colon < 0 ? hp : hp.substring(0, colon);
    g.port = colon < 0 ? 80 : hp.substring(colon + 1).toInt();
    String x = httpRaw(g.host, g.port, String("GET ") + path + " HTTP/1.0\r\nHost: " + hp + "\r\nConnection: close\r\n\r\n");
    const char* SVC[] = {"urn:schemas-upnp-org:service:WANIPConnection:2",
                         "urn:schemas-upnp-org:service:WANIPConnection:1",
                         "urn:schemas-upnp-org:service:WANPPPConnection:1"};
    for (const char* s : SVC) {
      int i = x.indexOf(String(">") + s + "<");
      if (i < 0) continue;
      String tail = x.substring(i);
      String ctrl = xmlTag(tail, "controlURL");
      if (!ctrl.length()) continue;
      if (ctrl.startsWith("http://")) { int sl = ctrl.indexOf('/', 7); ctrl = sl < 0 ? "/" : ctrl.substring(sl); }
      if (!ctrl.startsWith("/")) ctrl = "/" + ctrl;
      g.ctrl = ctrl; g.svc = s;
      return true;
    }
    g.ctrl = "";
    return true;    // UPnP answers but no WAN service found
  }

  String soap(const Igd& g, const char* action, const String& args) {
    String body = String("<?xml version=\"1.0\"?><s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                         "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:") + action +
                  " xmlns:u=\"" + g.svc + "\">" + args + "</u:" + action + "></s:Body></s:Envelope>";
    String req = String("POST ") + g.ctrl + " HTTP/1.0\r\nHost: " + g.host + ":" + g.port +
                 "\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + g.svc + "#" + action +
                 "\"\r\nContent-Length: " + body.length() + "\r\nConnection: close\r\n\r\n" + body;
    String r = httpRaw(g.host, g.port, req, 4096, 2500);
    return r.startsWith("HTTP/1.1 200") || r.startsWith("HTTP/1.0 200") ? r : String("");
  }

  void mapsDraw(PortMap* m, int n, int page) {
    TFT_eSPI& tft = T();
    clearBody();
    const int per = 8, pages = n ? (n + per - 1) / per : 1;
    tft.setTextColor(n ? WD_AMBER : WD_BONE, TFT_BLACK);
    tft.drawString(String("PORT FORWARDS ") + n + "   page " + (page + 1) + "/" + pages, 6, CY0 + 2, 1);
    if (!n) { msg("NO FORWARDS", "no app opened router ports", "via UPnP", WD_CYAN); return; }
    for (int r = 0; r < per; r++) {
      const int i = page * per + r;
      if (i >= n) break;
      const PortMap& p = m[i];
      const int16_t y = CY0 + 16 + r * 27;
      tft.setTextColor(WD_RED, TFT_BLACK);
      tft.drawString(String(p.proto) + " " + p.ext, 6, y, 2);
      tft.setTextColor(WD_CYAN, TFT_BLACK);
      rightText(String("-> ") + ipStr(p.client) + ":" + p.in, y + 1, 2);
      tft.setTextColor(WD_GREY, TFT_BLACK);
      clip(p.desc[0] ? p.desc : "(no name)", 6, y + 15, 228, 1);
    }
  }
}

void SharkLab::routerAudit() {
  if (!onLan()) { needLan("ROUTER / UPNP AUDIT"); return; }
  CheckRow rows[8];
  PortMap* maps = (PortMap*)calloc(MAP_MAX, sizeof(PortMap));
  if (!maps) return;
  int n = 0, nm = 0, page = 0;
  bool have = false, showMaps = false;
  const AppTarget gwT = {(uint32_t)WiFi.gatewayIP(), 80, false, false};
  frame("ROUTER / UPNP AUDIT", false, "CHECK", "MAPS");
  msg("READY", "UPnP port forwards, WAN IP", "+ risky admin ports on router", WD_DIM);
  while (true) {
    const int c = control();
    if (c == 0) break;
    if ((c == 2 || c == 3) && have) {
      if (c == 2) { showMaps = !showMaps; page = 0; }
      else if (showMaps) pageTap(page, (nm + 7) / 8);
      if (showMaps) mapsDraw(maps, nm, page);
      else drawRows("ROUTER LOOKS OK", rows, n, CY0);
      continue;
    }
    if (c != 1) { delay(20); continue; }
    if (!onLan()) { msg("WIFI LOST", "join again", "", WD_RED); continue; }
    frame("ROUTER / UPNP AUDIT", true, "CHECK", "MAPS");
    n = 0; nm = 0; showMaps = false;
    auto row = [&](const char* name, int8_t st, const String& d) {
      if (n >= 8) return;
      CheckRow& x = rows[n++]; x.name = name; x.state = st; strlcpy(x.detail, d.c_str(), sizeof(x.detail));
    };
    msg("UPNP...", "looking for the gateway service", "", WD_CYAN);
    Igd g;
    const bool upnp = findIgd(g);
    if (!upnp) row("UPnP gateway", 0, "UPnP is off (good)");
    else if (!g.ctrl.length()) row("UPnP gateway", 1, String("on at ") + g.host + ", no WAN service");
    else {
      row("UPnP gateway", 1, "ON: any LAN app can open ports");
      msg("UPNP...", "reading WAN IP + port forwards", "", WD_CYAN);
      String r = soap(g, "GetExternalIPAddress", "");
      String ext = xmlTag(r, "NewExternalIPAddress");
      bool cgnat = false;
      if (ext.length()) {
        IPAddress e; e.fromString(ext);
        cgnat = e[0] == 10 || (e[0] == 100 && (e[1] & 0xC0) == 64) || (e[0] == 192 && e[1] == 168) ||
                (e[0] == 172 && (e[1] & 0xF0) == 16);
      }
      row("WAN IP", -1, ext.length() ? ext + (cgnat ? "  (private / CGNAT)" : "") : String("not shared"));
      for (int i = 0; i < 64 && nm < MAP_MAX; i++) {
        if (backTap()) break;
        r = soap(g, "GetGenericPortMappingEntry", String("<NewPortMappingIndex>") + i + "</NewPortMappingIndex>");
        if (!r.length()) break;
        PortMap& p = maps[nm++];
        memset(&p, 0, sizeof(p));
        p.ext = xmlTag(r, "NewExternalPort").toInt();
        p.in = xmlTag(r, "NewInternalPort").toInt();
        strlcpy(p.proto, xmlTag(r, "NewProtocol").c_str(), sizeof(p.proto));
        IPAddress ci; ci.fromString(xmlTag(r, "NewInternalClient"));
        p.client = (uint32_t)ci;
        strlcpy(p.desc, xmlTag(r, "NewPortMappingDescription").c_str(), sizeof(p.desc));
      }
      char d[40];
      snprintf(d, sizeof(d), nm ? "%d open to internet (tap MAPS)" : "none open", nm);
      row("UPnP port forwards", nm ? 2 : 0, d);
    }
    msg("PORTS...", "router admin services", "", WD_CYAN);
    const uint32_t gw = gwT.ip;
    if (tcpOpen(gw, 23, 600)) row("Telnet on router", 2, "port 23 open: clear-text admin");
    if (tcpOpen(gw, 21, 600)) row("FTP on router", 1, "port 21 open: clear-text logins");
    const bool h80 = tcpOpen(gw, 80, 600), h443 = tcpOpen(gw, 443, 600);
    if (h80 || h443) {
      HttpRes r;
      String title, server;
      if (h80 && httpGet(gw, 80, false, "/", r, 1024, 2500)) { title = htmlTitle(r.body); server = hval(r.hdr, "server"); }
      const String who = title.length() ? title : server.length() ? server : String("admin page");
      row("Admin page", h443 ? 0 : 1, String(h443 ? "HTTPS: " : "HTTP only: ") + who);
    }
    if (tcpOpen(gw, 53, 600)) row("DNS on router", -1, "port 53 (normal for home routers)");
    #ifdef HAS_SD
      String sp = sdName("router", "txt");
      if (sp.length()) {
        File f = SD.open(sp, FILE_WRITE);
        if (f) {
          f.printf("gateway=%s ssid=%s\n", ipStr(gw).c_str(), WiFi.SSID().c_str());
          for (int i = 0; i < n; i++) f.printf("%s: %d %s\n", rows[i].name, rows[i].state, rows[i].detail);
          for (int i = 0; i < nm; i++)
            f.printf("map %s %u -> %s:%u \"%s\"\n", maps[i].proto, maps[i].ext, ipStr(maps[i].client).c_str(),
                     maps[i].in, maps[i].desc);
          f.close();
        }
      }
    #endif
    have = true;
    frame("ROUTER / UPNP AUDIT", false, "CHECK", "MAPS");
    drawRows("ROUTER LOOKS OK", rows, n, CY0);
  }
  free(maps);
}

#endif
