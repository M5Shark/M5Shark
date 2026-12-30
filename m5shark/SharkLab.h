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
//
// R157:
//   evilTwin()       same SSID from APs with different security / vendor
//   trackerWatch()   AirTag / SmartTag / Tile / Chipolo / Google trackers that
//                    stay near you for 10+ min, with a hot/cold finder
//   bleSpamDetect()  BLE popup-spam flood alarm (Apple/Samsung/Google/Windows)
//   camFinder()      camera hotspots + stations streaming uploads, with tracking
//   dnsCheck()       DNS forgery, NXDOMAIN redirect, port-53 intercept, portal
//   newDeviceAlert() ARP-sweeps the /24 and alarms when a new MAC joins
//   sharkGuard()     all detectors at once (deauth, beacon spam, evil twin,
//                    pwnagotchi, BLE spam, trackers) in one threat feed
//
// R158 App Hacking (recon for networks you own or may test; read-only):
//   webAppFinder()   web apps on the /24 (server, title); tap one = target
//   apiExposure()    leaked files / open APIs on the target (.env, .git,
//                    Swagger, actuator, phpinfo...), catch-all aware
//   headerAudit()    HTTPS/HSTS, CSP, clickjacking, nosniff, version leaks,
//                    cookie flags, CORS on the target
//   exposedServices() ADB, Redis, MQTT, Docker, Elastic, memcached... open to
//                    anyone on the LAN, with harmless protocol probes
//   tlsInspect()     target certificate: subject, issuer, self-signed,
//                    validity, key size, signature hash
//   lanCamFinder()   IP cameras / NVRs: ONVIF discovery, RTSP + web brand
//                    signatures, flags RTSP streams open without a password
//   routerAudit()    UPnP gateway: WAN IP + port forwards apps opened, and
//                    Telnet / FTP / HTTP-only admin on the router

class SharkLab {
  public:
    void zigbeeSniffer();
    void lanDiscovery();
    void wifiAudit();
    void rogueDhcp();
    void arpGuard();
    void evilTwin();
    void camFinder();
    void dnsCheck();
    void newDeviceAlert();
    void sharkGuard(bool now = false);
    void safetyCheck(bool now = false);   // now: start at once (the phone asked)
    void webAppFinder();
    void apiExposure();
    void headerAudit();
    void exposedServices();
    void tlsInspect();
    void lanCamFinder();
    void routerAudit();
    #if defined(HAS_BT)
      void gattExplorer();
      void trackerWatch();
      void bleSpamDetect();
    #endif
};

extern SharkLab shark_lab_obj;

#endif
