#pragma once
// Where every tool lives. MenuFunctions::organizeMenus() applies this table once
// at start, tools/menu_test checks it against the source, and the phone app's
// extractor reads it too. One row per line:
//   {menu it goes to, menu that built it, "name there", "new name" or nullptr}
// M_NONE as the first column drops a second copy of a tool that is already listed.
// M_NEW as the second column is a tile that opens a group (see SHARK_GROUPS).
#include <stdint.h>

namespace sharkmenu {

enum Id : uint8_t {
  M_NONE, M_NEW,
  // built by RunSetup
  M_MAIN, M_WIFI, M_BT, M_GPS, M_DEVICE, M_PRANK, M_BT_PRANK, M_SENSE, M_SERVICES,
  // built by RunSetup, emptied here
  M_DEFENSE, M_LAB, M_APPHACK, M_WIFI_SNIFF, M_WIFI_GENERAL, M_BT_SNIFF,
  // groups that exist only here
  M_PROTECT, M_DETECT, M_NETWORK, M_FIND, M_TRAFFIC, M_CONNECT, M_TARGETS, M_FILES, M_SAFETY,
  M_COUNT
};

struct Row { Id to, from; const char* name; const char* rename; };

static const Row SHARK_MENU_MAP[] = {
  // Main menu: one page
  {M_MAIN, M_MAIN, "WiFi", nullptr},
  {M_MAIN, M_MAIN, "Bluetooth", nullptr},
  {M_MAIN, M_NEW, "Network", nullptr},
  {M_MAIN, M_NEW, "Protect", nullptr},
  {M_MAIN, M_NEW, "Detectors", nullptr},
  {M_MAIN, M_MAIN, "GPS", nullptr},
  {M_MAIN, M_MAIN, "Prank", "Fun"},
  {M_MAIN, M_MAIN, "Device", nullptr},

  // WiFi
  {M_WIFI, M_NEW, "Find Networks", nullptr},
  {M_WIFI, M_NEW, "Traffic", nullptr},
  {M_WIFI, M_DEFENSE, "WiFi Radar", nullptr},
  {M_WIFI, M_MAIN, "WiFi Sensing", nullptr},
  {M_WIFI, M_NEW, "Connect", nullptr},
  {M_WIFI, M_NEW, "Targets", nullptr},
  {M_WIFI, M_WIFI, "Attacks", nullptr},

  {M_FIND, M_WIFI_GENERAL, "Scan AP", nullptr},
  {M_FIND, M_WIFI_SNIFF, "Beacon Sniff", nullptr},
  {M_FIND, M_WIFI_SNIFF, "Probe Request Sniff", nullptr},
  {M_FIND, M_DEFENSE, "AP + Client Map", nullptr},
  {M_FIND, M_WIFI_SNIFF, "Fox Hunt", nullptr},
  {M_FIND, M_DEFENSE, "Wardrive Log", nullptr},
  {M_FIND, M_WIFI_GENERAL, "Upload Wardrive Logs", nullptr},

  {M_TRAFFIC, M_DEFENSE, "WiFi Spectrum", nullptr},
  {M_TRAFFIC, M_DEFENSE, "Channel Summary", nullptr},
  {M_TRAFFIC, M_DEFENSE, "Packet Rate", nullptr},
  {M_TRAFFIC, M_WIFI_SNIFF, "Packet Monitor", nullptr},
  {M_TRAFFIC, M_DEFENSE, "PCAP Logger", nullptr},
  {M_TRAFFIC, M_WIFI_SNIFF, "SAE Commit", nullptr},

  {M_SENSE, M_DEFENSE, "RuView CSI", nullptr},
  {M_SENSE, M_SENSE, "WiFi Body", nullptr},
  {M_SENSE, M_SENSE, "Breathing", nullptr},
  {M_SENSE, M_SENSE, "3D Waves", nullptr},
  {M_SENSE, M_SENSE, "3D Heatmap", nullptr},
  {M_SENSE, M_SENSE, "3D Subcarriers", nullptr},

  {M_CONNECT, M_WIFI_GENERAL, "Join WiFi", nullptr},
  {M_CONNECT, M_WIFI_GENERAL, "Join Saved WiFi", nullptr},
  {M_CONNECT, M_WIFI_GENERAL, "Start AP", nullptr},
  {M_CONNECT, M_WIFI_GENERAL, "Host AP Info", nullptr},
  {M_CONNECT, M_WIFI_GENERAL, "Set MACs", nullptr},
  {M_CONNECT, M_WIFI_GENERAL, "Shutdown WiFi", nullptr},

  {M_TARGETS, M_WIFI_GENERAL, "Select APs", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "View AP Info", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "Select Stations", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "Select probe SSIDs", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "Add SSIDs", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "Generate SSIDs", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "Select EP HTML File", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "Clear APs", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "Clear Stations", nullptr},
  {M_TARGETS, M_WIFI_GENERAL, "Clear SSIDs", nullptr},

  // Bluetooth
  {M_BT, M_BT_SNIFF, "Bluetooth Sniffer", nullptr},
  {M_BT, M_BT_PRANK, "BLE Radar", nullptr},
  {M_BT, M_BT_SNIFF, "Fox Hunt", nullptr},
  {M_BT, M_DEFENSE, "BLE Spectrum", nullptr},
  {M_BT, M_LAB, "BLE GATT Explorer", nullptr},
  {M_BT, M_MAIN, "BadUSB Tools", nullptr},
  {M_BT, M_BT, "Bluetooth Attacks", nullptr},
  {M_BT, M_DEVICE, "Chameleon Ultra", nullptr},
  {M_BT, M_LAB, "Zigbee/Thread Sniff", nullptr},

  // Network: the Wi-Fi you are joined to
  {M_NETWORK, M_LAB, "LAN Discovery", nullptr},
  {M_NETWORK, M_SERVICES, "Ping Scan", nullptr},
  {M_NETWORK, M_SERVICES, "ARP Scan", nullptr},
  {M_NETWORK, M_SERVICES, "Port Scan All", nullptr},
  {M_NETWORK, M_NEW, "Service Scans", nullptr},
  {M_NETWORK, M_APPHACK, "Exposed Services", nullptr},
  {M_NETWORK, M_APPHACK, "Router/UPnP Audit", nullptr},
  {M_NETWORK, M_LAB, "Rogue DHCP Check", nullptr},
  {M_NETWORK, M_APPHACK, "Web App Finder", nullptr},
  {M_NETWORK, M_APPHACK, "API Exposure Scan", nullptr},
  {M_NETWORK, M_APPHACK, "Security Headers", nullptr},
  {M_NETWORK, M_APPHACK, "TLS Inspector", nullptr},

  {M_SERVICES, M_SERVICES, "HTTP Scan", nullptr},
  {M_SERVICES, M_SERVICES, "HTTPS Scan", nullptr},
  {M_SERVICES, M_SERVICES, "SSH Scan", nullptr},
  {M_SERVICES, M_SERVICES, "Telnet Scan", nullptr},
  {M_SERVICES, M_SERVICES, "FTP Scan", nullptr},
  {M_SERVICES, M_SERVICES, "SMB Scan", nullptr},
  {M_SERVICES, M_SERVICES, "DNS Scan", nullptr},
  {M_SERVICES, M_SERVICES, "SMTP Scan", nullptr},
  {M_SERVICES, M_SERVICES, "RDP Scan", nullptr},
  {M_SERVICES, M_SERVICES, "VNC Scan", nullptr},
  {M_SERVICES, M_SERVICES, "MQTT Scan", nullptr},
  {M_SERVICES, M_SERVICES, "MQTT TLS Scan", nullptr},
  {M_SERVICES, M_SERVICES, "MySQL Scan", nullptr},
  {M_SERVICES, M_SERVICES, "Postgres Scan", nullptr},
  {M_SERVICES, M_SERVICES, "Redis Scan", nullptr},

  // Protect: warns when something attacks you
  {M_PROTECT, M_LAB, "Safety Check", nullptr},
  {M_PROTECT, M_LAB, "SHARK GUARD (all-in-1)", nullptr},
  {M_PROTECT, M_DEFENSE, "Deauth Guard", nullptr},
  {M_PROTECT, M_DEFENSE, "Deauth Alarm", nullptr},
  {M_PROTECT, M_LAB, "Evil Twin Watch", nullptr},
  {M_PROTECT, M_DEFENSE, "Evil Twin Scan", nullptr},
  {M_PROTECT, M_LAB, "New Device Alert", nullptr},
  {M_PROTECT, M_LAB, "WiFi Audit", nullptr},
  {M_PROTECT, M_DEFENSE, "Handshake Watch", nullptr},
  {M_PROTECT, M_LAB, "ARP Guard", nullptr},
  {M_PROTECT, M_LAB, "DNS/MITM Check", nullptr},
  {M_PROTECT, M_LAB, "BLE Spam Detect", nullptr},
  {M_PROTECT, M_DEFENSE, "Pineapple Watch", nullptr},
  {M_PROTECT, M_DEFENSE, "MultiSSID Watch", nullptr},
  {M_PROTECT, M_WIFI_SNIFF, "Detect Pwnagotchi", "Pwnagotchi Watch"},

  // Detectors: finds devices around you
  {M_DETECT, M_MAIN, "Police Detector", nullptr},
  {M_DETECT, M_DEFENSE, "Drone RID Detector", nullptr},
  {M_DETECT, M_BT_SNIFF, "Flock Sniff", "Plate Cameras"},
  {M_DETECT, M_LAB, "Hidden Cam Finder", nullptr},
  {M_DETECT, M_APPHACK, "LAN Camera Finder", nullptr},
  {M_DETECT, M_DEFENSE, "Card Skimmer", nullptr},
  {M_DETECT, M_DEFENSE, "Tracker Detect", nullptr},
  {M_DETECT, M_LAB, "Tracker Watch", nullptr},
  {M_DETECT, M_DEFENSE, "Tracker Monitor", "WiFi Followers"},
  {M_DETECT, M_BT_SNIFF, "FindMy Sniff", "Tag Sniffer"},
  {M_DETECT, M_BT_SNIFF, "Meta Detect", "Smart Glasses"},
  {M_DETECT, M_BT_SNIFF, "Flipper Sniff", "Gadget Finder"},

  // GPS
  {M_GPS, M_GPS, "GPS Data", nullptr},
  {M_GPS, M_GPS, "GPS Radar", nullptr},
  {M_GPS, M_GPS, "Satellite Info", nullptr},
  {M_GPS, M_GPS, "IceNav", nullptr},
  {M_GPS, M_GPS, "Speedometer", nullptr},
  {M_GPS, M_GPS, "Compass", nullptr},
  {M_GPS, M_GPS, "GPS Clock", nullptr},
  {M_GPS, M_GPS, "Nav Compass", nullptr},
  {M_GPS, M_GPS, "Waypoint", nullptr},
  {M_GPS, M_GPS, "Add WPT", nullptr},
  {M_GPS, M_GPS, "GPS POI", nullptr},
  {M_GPS, M_GPS, "GPS Tracker", nullptr},
  {M_GPS, M_GPS, "Sensor Radar", nullptr},
  {M_GPS, M_GPS, "NMEA Stream", nullptr},

  // Fun
  {M_PRANK, M_MAIN, "Apps", nullptr},
  {M_PRANK, M_MAIN, "Games", nullptr},
  {M_PRANK, M_PRANK, "WiFi Pranks", nullptr},
  {M_PRANK, M_PRANK, "Bluetooth Pranks", nullptr},
  {M_BT_PRANK, M_BT_PRANK, "BLE Name Broadcast", nullptr},
  {M_BT_PRANK, M_BT_PRANK, "BLE Name Rotator", nullptr},
  {M_BT_PRANK, M_BT_PRANK, "BLE Advertiser", nullptr},
  {M_BT_PRANK, M_BT_PRANK, "BLE Beacon", nullptr},
  {M_BT_PRANK, M_BT_PRANK, "BLE Hunt", nullptr},
  {M_BT_PRANK, M_BT_PRANK, "Shark Hunt: Beacon", nullptr},
  {M_BT_PRANK, M_BT_PRANK, "Shark Hunt: Seeker", nullptr},

  // Device
  {M_DEVICE, M_DEVICE, "Phone App", nullptr},
  {M_DEVICE, M_DEFENSE, "Web Control", nullptr},
  {M_DEVICE, M_MAIN, "Operator Profile", nullptr},
  {M_DEVICE, M_NEW, "Files", nullptr},
  {M_DEVICE, M_DEVICE, "Brightness", nullptr},
  {M_DEVICE, M_DEVICE, "Theme", nullptr},
  {M_DEVICE, M_DEVICE, "Settings", nullptr},
  {M_DEVICE, M_NEW, "Safety", nullptr},
  {M_DEVICE, M_DEVICE, "Stop Web Control", nullptr},
  {M_DEVICE, M_DEVICE, "Device Info", nullptr},
  {M_DEVICE, M_MAIN, "Reboot", nullptr},

  {M_FILES, M_MAIN, "Card Control", nullptr},
  {M_FILES, M_DEVICE, "Save/Load Files", nullptr},
  {M_FILES, M_DEFENSE, "Session Report", nullptr},
  {M_FILES, M_DEVICE, "Update Firmware", nullptr},
  {M_FILES, M_DEVICE, "Delete SD Files", nullptr},

  {M_SAFETY, M_DEFENSE, "Attack PIN", nullptr},
  {M_SAFETY, M_DEFENSE, "Attack Cap", nullptr},
  {M_SAFETY, M_DEFENSE, "IQ Family Watch", nullptr},

  // Old group tiles that have nothing left in them
  {M_NONE, M_MAIN, "Cyber Defense", nullptr},
  {M_NONE, M_MAIN, "Shark Lab", nullptr},
  {M_NONE, M_MAIN, "App Hacking", nullptr},
  {M_NONE, M_WIFI, "Sniffers", nullptr},
  {M_NONE, M_WIFI, "Scanners", nullptr},
  {M_NONE, M_WIFI, "General", nullptr},
  {M_NONE, M_BT, "Sniffers", nullptr},

  // Second copies: these start exactly the same scan as a tool above
  {M_NONE, M_WIFI_SNIFF, "Deauth Sniff", nullptr},          // Deauth Guard
  {M_NONE, M_WIFI_SNIFF, "Packet Count", nullptr},          // Packet Rate
  {M_NONE, M_WIFI_SNIFF, "EAPOL/PMKID Scan", nullptr},      // Handshake Watch
  {M_NONE, M_WIFI_SNIFF, "Channel Analyzer", nullptr},      // WiFi Spectrum
  {M_NONE, M_WIFI_SNIFF, "Channel Summary", nullptr},       // Channel Summary
  {M_NONE, M_WIFI_SNIFF, "Raw Capture", nullptr},           // PCAP Logger
  {M_NONE, M_WIFI_SNIFF, "Detect Pineapple", nullptr},      // Pineapple Watch
  {M_NONE, M_WIFI_SNIFF, "Detect MultiSSID", nullptr},      // MultiSSID Watch
  {M_NONE, M_WIFI_SNIFF, "Scan AP/STA", nullptr},           // AP + Client Map
  {M_NONE, M_WIFI_SNIFF, "MAC Monitor", nullptr},           // WiFi Followers
  {M_NONE, M_WIFI_SNIFF, "Wardrive", nullptr},              // Wardrive Log
  {M_NONE, M_BT_SNIFF, "FindMy Monitor", nullptr},          // Tracker Detect
  {M_NONE, M_BT_SNIFF, "Detect Card Skimmers", nullptr},    // Card Skimmer
  {M_NONE, M_BT_SNIFF, "Bluetooth Analyzer", nullptr},      // BLE Spectrum
  {M_NONE, M_DEVICE, "BadUSB Tools", nullptr},              // BadUSB Tools
};
static const uint16_t SHARK_MENU_ROWS = sizeof(SHARK_MENU_MAP) / sizeof(SHARK_MENU_MAP[0]);

// The menu a group tile opens, and the one its Back tile returns to.
struct Group { Id id, parent; const char* name; };
static const Group SHARK_GROUPS[] = {
  {M_NETWORK, M_MAIN, "Network"},
  {M_PROTECT, M_MAIN, "Protect"},
  {M_DETECT, M_MAIN, "Detectors"},
  {M_FIND, M_WIFI, "Find Networks"},
  {M_TRAFFIC, M_WIFI, "Traffic"},
  {M_SENSE, M_WIFI, "WiFi Sensing"},
  {M_CONNECT, M_WIFI, "Connect"},
  {M_TARGETS, M_WIFI, "Targets"},
  {M_SERVICES, M_NETWORK, "Service Scans"},
  {M_FILES, M_DEVICE, "Files"},
  {M_SAFETY, M_DEVICE, "Safety"},
};

// Menus that lost everything, and where a tool that still returns to one goes
// when it was not opened from a tile.
static const Row SHARK_EMPTIED[] = {
  {M_PROTECT, M_DEFENSE, "Cyber Defense", nullptr},
  {M_PROTECT, M_LAB, "Shark Lab", nullptr},
  {M_NETWORK, M_APPHACK, "App Hacking", nullptr},
  {M_TRAFFIC, M_WIFI_SNIFF, "WiFi Sniffers", nullptr},
  {M_CONNECT, M_WIFI_GENERAL, "WiFi General", nullptr},
  {M_BT, M_BT_SNIFF, "Bluetooth Sniffers", nullptr},
};

// "WiFi " in the text table and "WiFi" here are the same name.
inline bool same(const char* a, const char* b) {
  while (*a && *a == *b) a++, b++;
  while (*a == ' ') a++;
  while (*b == ' ') b++;
  return !*a && !*b;
}

// A tool ends with "go back to the menu that built me". `home` turns that into
// the menu it was opened from. Menus that were emptied keep it until the next
// tool starts, because their pickers go back later; the others only while the
// tool's own function runs, or they could not be opened any more.
struct Homes {
  uint8_t home[M_COUNT] = {};
  static bool emptied(uint8_t id) { return id >= M_DEFENSE && id <= M_BT_SNIFF; }
  void start(uint8_t built, uint8_t shown) { if (built && shown && built != shown) home[built] = shown; }
  void end(uint8_t built) { if (!emptied(built)) home[built] = 0; }
};

// Moves the nodes. `list(id)` is a menu's current list (null: not there),
// `fresh(id)` gives it an empty one, `add` puts a node or a new group tile in.
// Returns how many nodes no row names; those are kept in Device.
template <class List, class Fresh, class AddNode, class AddGroup, class Drop>
int organize(List list, Fresh fresh, AddNode add, AddGroup group, Drop drop) {
  decltype(list(0)) old[M_COUNT] = {};
  for (uint8_t i = M_MAIN; i < M_COUNT; i++) { old[i] = list(i); fresh(i, old[i] != nullptr); }
  for (const Row& r : SHARK_MENU_MAP) {
    if (r.from == M_NEW) { group(r.to, r.name); continue; }
    if (!old[r.from]) continue;
    for (int i = 0; i < old[r.from]->size(); i++) {
      if (!same(old[r.from]->get(i).name.c_str(), r.name)) continue;
      auto node = old[r.from]->remove(i);
      if (r.to != M_NONE) add(r.to, r.from, node, r.rename);
      break;
    }
  }
  int left = 0;
  for (uint8_t i = M_MAIN; i < M_COUNT; i++) {
    if (!old[i]) continue;
    while (old[i]->size()) {
      auto node = old[i]->remove(0);
      if (same(node.name.c_str(), "Back")) continue;
      left++; add(M_DEVICE, i, node, nullptr);
    }
    drop(old[i]);
  }
  return left;
}

}  // namespace sharkmenu
