#pragma once

#include <Arduino.h>
#include "configs.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8)

// Shark Lab (R156): extra recon + defense tools for the ESP32-C5.
// Every tool is a self-contained blocking screen with BACK / START / STOP keys,
// like the Prank suite. Each one releases the radio it used before returning.
//
//   zigbeeSniffer()  802.15.4 (Zigbee / Thread / Matter) sniffer, ch 11-26,
//                    network list, per-channel activity, PCAP to SD
//   lanDiscovery()   mDNS + SSDP/UPnP + NetBIOS discovery on the joined LAN
//   wifiAudit()      per-network config audit (open, WEP, TKIP, WPS, WPA2-only)
//   rogueDhcp()      DHCP DISCOVER probe: counts DHCP servers, flags rogues
//   arpGuard()       watches gateway MAC + DNS for ARP-spoof / MITM changes
//   gattExplorer()   BLE GATT browser: services, characteristics, read values
//                    (read-only: never writes to the target)

class SharkLab {
  public:
    void zigbeeSniffer();
    void lanDiscovery();
    void wifiAudit();
    void rogueDhcp();
    void arpGuard();
    #if defined(HAS_BT)
      void gattExplorer();
    #endif
};

extern SharkLab shark_lab_obj;

#endif
