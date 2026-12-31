![M5SHARK](m5shark-r150-readme-banner.gif)

# M5SHARK R160

[![Buy M5SHARK](https://img.shields.io/badge/Buy-M5SHARK-blue?style=for-the-badge&logo=shopify)](https://m5shark.com/products/m5shark-marauder-v8)

![Version](https://img.shields.io/badge/version-R160-blue) ![Chip](https://img.shields.io/badge/chip-ESP32--C5-orange) ![Radios](https://img.shields.io/badge/radios-WiFi%205GHz%20%7C%20BLE%20%7C%20802.15.4-teal) ![MCP](https://img.shields.io/badge/AI--Control-61%20MCP%20Tools-purple) ![License](https://img.shields.io/badge/license-GPL--3.0-lightgrey)

M5SHARK is a hand-held wireless security tool built on the ESP32-C5. It runs the SHARK firmware: a touch-screen terminal UI with four themes, more than 100 tools for Wi-Fi, Bluetooth, Zigbee/Thread, GPS, local networks and apps, and full control from an AI assistant over USB.

> **Get the device:** [m5shark.com/products/m5shark-marauder-v8](https://m5shark.com/products/m5shark-marauder-v8)

![Overview](assets/01-overview.png)

## What's new in R160

- **Apps.** Small apps from the SD card: games, tools and fun. They run in a closed box without files, internet, Bluetooth or attacks. Get them with the iPhone app, or copy them into the folder `APPS`. Fun → Apps.
- **Twelve apps to start with**: Reef Run, Tower, Bricks, Merge, Mines, Trip, Best Spot, Focus, Passwords, Dice, Life and Mirror.
- **Make your own** in one text file: [how it works](docs/apps/README.md).

## What was new in R159

- **Wardriving fixed.** A second drive at the same place counted 0 networks and 0 Bluetooth devices, because the list of the last drive was never cleared ([#4](https://github.com/M5Shark/M5Shark/issues/4)). Big tables also moved to the extra memory, so Wi-Fi and Bluetooth have more room to run together.
- **New menu.** All tools are sorted into eight groups on one page: WiFi, Bluetooth, Network, Protect, Detectors, GPS, Fun and Device. 15 double entries are gone. Every tool has its own icon.
- **Safety Check.** One button, 30 seconds, one answer: Wi-Fi attacks, fake networks, fake popups, trackers, cameras and skimmer radios. It only listens.
- **WiFi Sensing.** Notices movement and breathing from Wi-Fi signal changes. Still in development.
- **Police Detector.** Lists body cameras, plate cameras and similar gear that sends over Wi-Fi or Bluetooth, and speed cameras from a list on the SD card. It cannot hear radar or laser guns. Such warnings are not allowed in every country, so check your local law first.
- **New start.** A skull made of digits, then the M5 SHARK logo. The menu is there after about 7 seconds. A touch skips the skull.
- **New shark pet**, the same one in all four themes.
- **Ready for the M5Shark iPhone app** over Bluetooth, with a 6-digit code the first time (Device → Phone App). The app is not in the App Store yet. Attacks can only be started on the device itself.

## Contents

- [Hardware](#hardware)
- [Main menu](#main-menu)
- [WiFi Sensing (in development)](#wifi-sensing-in-development)
- [App Hacking](#app-hacking)
- [Shark Lab](#shark-lab)
- [Cyber Defense](#cyber-defense)
- [Wi-Fi](#wi-fi)
- [Bluetooth](#bluetooth)
- [GPS](#gps)
- [BadUSB over BLE](#badusb-over-ble)
- [Card Control and Chameleon Ultra](#card-control-and-chameleon-ultra)
- [Operator Profile and themes](#operator-profile-and-themes)
- [Prank and Games](#prank-and-games)
- [Web Control](#web-control)
- [Flashing](#flashing)
- [Serial CLI](#serial-cli)
- [AI control (MCP)](#ai-control-mcp)
- [Building from source](#building-from-source)
- [Project layout](#project-layout)
- [Troubleshooting](#troubleshooting)
- [Version history](#version-history)
- [Legal](#legal)

![divider](assets/10-ascii-divider.gif)

## Hardware

![Hardware](assets/02-hardware.png)

| Part | Details |
|---|---|
| MCU | ESP32-C5 (RISC-V) |
| Radios | Wi-Fi 6 on 2.4 and 5 GHz, Bluetooth 5 LE (NimBLE), IEEE 802.15.4 (Zigbee / Thread) |
| Flash | 8 MB, custom layout: two 3.6 MB OTA app slots and 1.1 MB SPIFFS |
| RAM | PSRAM enabled |
| Display | 240×320 ILI9341, resistive touch, 40 MHz SPI |
| GPS | UART module with external antenna (u.FL / SMA) |
| Storage | microSD (FAT32) |
| Power | Battery with IP5306 power management (I²C) |
| USB | CH340 serial bridge for flashing and the console |

**3D-printable case:** the STL files are in [`hardware/m5shark-v8-3d-case-stl.rar`](hardware/m5shark-v8-3d-case-stl.rar).

![divider](assets/10-ascii-divider.gif)

## Main menu

The home screen is one page with eight groups.

| Tile | What's inside |
|---|---|
| **WiFi** | Find Networks (Scan AP, Fox Hunt, Wardrive Log…), Traffic, WiFi Radar, WiFi Sensing, Connect (Join WiFi…), Targets, Attacks |
| **Bluetooth** | Sniffer, BLE Radar, Fox Hunt, BLE Spectrum, GATT Explorer, BadUSB Tools, Bluetooth Attacks, Chameleon Ultra, Zigbee/Thread Sniff |
| **Network** | Tools for the Wi-Fi you joined: LAN Discovery, scans, Exposed Services, Router/UPnP Audit, Rogue DHCP Check, Web App Finder, API Exposure Scan, Security Headers, TLS Inspector |
| **Protect** | Warns when something attacks you: Safety Check, SHARK GUARD, Deauth Guard, Evil Twin Watch, New Device Alert, WiFi Audit, ARP Guard, DNS/MITM Check… |
| **Detectors** | Finds devices around you: Police Detector, Drone RID, plate cameras, hidden and LAN cameras, card skimmers, trackers |
| **GPS** | GPS data, tracker, navigation radar, compass, speedometer |
| **Fun** | Apps, Games, Wi-Fi and Bluetooth pranks |
| **Device** | Phone App, Web Control, Operator Profile, Files (Card Control, Update Firmware…), Brightness, Theme, Settings, Safety, Device Info, Reboot |

**Coming from R158?** The old groups Cyber Defense, Shark Lab and App Hacking are gone from the menu. Their tools are now in Protect, Detectors, Network, WiFi and Bluetooth.

![divider](assets/10-ascii-divider.gif)

## WiFi Sensing (in development)

Main menu → WiFi → **WiFi Sensing**. Uses Wi-Fi CSI (channel state information) to notice people without a camera. A body in the room changes how the router's signal arrives, and the ESP32-C5 measures that on 52 subcarriers, about 20 times a second. If you are not on Wi-Fi yet, a network picker opens first.

![WiFi Sensing views, drawn from simulated signals](assets/wifi-sensing-views.png)

*Screens drawn by the firmware's own code from simulated signals.*

| View | What it shows |
|---|---|
| **WiFi Body** | A 3D figure that stands, shifts or walks with the motion detected, as MESH, SKELETON or POINTS. The floor ripples with the live signal. |
| **Breathing** | Breaths per minute (6 to 36) when one person sits still, after about 25 seconds. 3D shows the rhythm on every subcarrier. |
| **3D Waves** | The change on all 52 subcarriers over the last 3 seconds as a moving 3D surface. |
| **3D Heatmap** | The same surface, solid and coloured by how strong the change is. |
| **3D Subcarriers** | Strength of the subcarriers now against their average, as 3D columns. |

Drag any 3D view to turn it. All but WiFi Body also have a **FLAT** version.

**Signal analysis** under the wave views:

| Value | Meaning |
|---|---|
| **MOVING FOR / QUIET FOR** | How long the current state has lasted |
| **CHANGE** | SLOW, MEDIUM or FAST: how different each measurement is from the one before. This is not a speed in m/s. |
| **SPREAD** | Share of the 52 subcarriers being disturbed |
| **TOP TONE** | The subcarrier that changes most |

**How to use it:** put the device down with the area between it and the router clear, and let it learn the room for 10 seconds. **RELEARN** starts that again, **VIEW** switches screens.

**What it can't do:** with one antenna it can't tell where someone is, how many people there are, their speed or their real pose. The figure shows the *kind* of motion only. Someone who keeps very still can be missed, and pets, fans and doors count as movement. The breathing rate is an estimate, not a medical reading.

Nothing is saved or sent. Use it only in your own space, with the people there knowing about it.

The signal maths can be tested on a computer with [`tools/wifi_sense_test/run.sh`](tools/wifi_sense_test/run.sh).

![divider](assets/10-ascii-divider.gif)

## App Hacking

Main menu → **Network** (LAN Camera Finder is in **Detectors**). Join a Wi-Fi network first (WiFi → Connect → Join WiFi).

These tools are for **networks, apps and devices you own or are allowed to test**. Every tool only reads: requests are plain GETs and harmless protocol checks, no logins are tried and nothing is changed. Every tool saves its results to the SD card under `/lab/`. A long scan can be stopped with BACK.

**Web App Finder** picks the **target**. The other web tools (API Exposure, Security Headers, TLS Inspector) test that target, or your router if none is picked.

| Tool | What it does | SD log |
|---|---|---|
| **Web App Finder** | Finds every live host on the /24, then checks 10 web ports (80, 443, 8080, 8443, 8000, 8888, 3000, 5000, 9000, 81). Shows each app's status code, `Server` header and page title, and detects HTTPS on unusual ports. Tap a row to make it the target. | `webapps_N.csv` |
| **API Exposure Scan** | Checks the target for 16 commonly leaked files and endpoints: `.env`, `.git/HEAD`, Spring `actuator/env` and `health`, `phpinfo.php`, `config.json`, `backup.zip`, `.DS_Store`, `server-status`, `/metrics`, Swagger / OpenAPI docs, `/graphql`, `/admin` and `robots.txt`. A random path is fetched first, so apps that answer every URL with the same page don't cause false alarms. Results are split into **secret leak**, **should not be public** and **info**. | `apiscan_N.txt` |
| **Security Headers** | Pass / warn / fail for HTTPS and HSTS, Content-Security-Policy, clickjacking protection (X-Frame-Options or CSP frame-ancestors), `nosniff`, version leaks (`Server` / `X-Powered-By`), cookie `HttpOnly` / `Secure` flags and CORS `*`. | `headers_N.txt` |
| **Exposed Services** | Looks across the whole LAN for 12 risky services: ADB 5555, Redis, MQTT, Docker API, Elasticsearch, memcached, MongoDB, Telnet, FTP, VNC, MySQL and RTSP. Each open one gets a read-only check, such as Redis `PING`, an MQTT anonymous connect, Docker `/version` or memcached `stats`, to show whether it is **open to anyone** or asks for a login. The worst ones are listed first. | `services_N.csv` |
| **TLS Inspector** | Reads the target's HTTPS certificate: who it's for, who issued it, self-signed, validity dates (expired or nearly expired, once the clock is set), key type and size, and a weak SHA-1 / MD5 signature. | `tls_N.txt` |
| **LAN Camera Finder** | Finds IP cameras and video recorders three ways: ONVIF WS-Discovery, RTSP ports 554 / 8554, and the camera's web page. Names the brand when it can tell (Hikvision, Dahua, Reolink, Amcrest, Axis, Foscam, XMEye, Hipcam, Tapo, UniFi, EZVIZ). Then it asks each camera for its stream without a password: **RTSP OPEN, no password** in red means anyone on the Wi-Fi can watch it. | `lancams_N.csv` |
| **Router/UPnP Audit** | Says whether the router lets devices open ports on their own (UPnP), and reads your internet IP (flags a private or CGNAT address). Lists every port forward apps opened (tap **MAPS**), and flags Telnet or FTP on the router or an admin page that only uses HTTP. Only UPnP `Get…` calls are sent. | `router_N.txt` |

![divider](assets/10-ascii-divider.gif)

## Shark Lab

Recon and defense tools for the ESP32-C5, in the menu under **Protect**, **Detectors**, **Network** and **Bluetooth**. Each one is a full screen with BACK / START / STOP keys and saves to `/lab/`.

| Tool | What it does |
|---|---|
| **SHARK GUARD (all-in-1)** | Runs every detector at the same time: deauth attacks, beacon spam, evil twins and Pwnagotchi on Wi-Fi, and BLE popup spam and trackers following you. Shows one threat banner (ALL CLEAR / SUSPICIOUS / THREAT DETECTED) with a live event feed. It hops 2.4 + 5 GHz, or stays on your channel when Wi-Fi is joined. Log: `guard_N.log`. |
| **Zigbee/Thread Sniff** | Uses the C5's 802.15.4 radio. Hops channels 11–26 (tap to lock one) and lists each PAN with its type (Zigbee or Thread, with the Thread network name), frames, devices and RSSI. Writes a Wireshark PCAP (`zb_N.pcap`, linktype 230). |
| **LAN Discovery** | Finds devices with mDNS (17 service types), SSDP/UPnP (reads names and models) and a NetBIOS sweep. Tags routers, printers, Chromecast, AirPlay, HomeKit, cameras, smart TVs, NAS and Windows PCs. Log: `lan_N.csv`. |
| **WiFi Audit** | Grades every nearby network CRIT / HIGH / WARN / OK: open, WEP, WPA1, TKIP, WPS, WPA2-only, and notes WPA3 / transition / OWE. Log: `audit_N.csv`. |
| **Rogue DHCP Check** | Sends DHCPDISCOVER and alarms when more than one DHCP server answers or the gateway doesn't match. |
| **ARP Guard** | Learns the gateway MAC and DNS server, then alarms on a change or when another IP uses the gateway's MAC (ARP spoof / MITM). Log: `arp_N.log`. |
| **BLE GATT Explorer** | Connects to a chosen BLE device and lists its services and characteristics, reading name, maker, model, firmware and battery. It never writes to the target. |
| **Evil Twin Watch** | Groups networks by name and flags open clones of secured networks, copies with different security or a different router maker, while letting real mesh systems pass. Log: `twin_N.log`. |
| **Hidden Cam Finder** | Over the air (no Wi-Fi join needed): finds camera hotspots by maker MAC and name, and devices that keep uploading like a streaming camera. Tap a suspect for a hot/cold signal meter. Log: `cams_N.csv`. |
| **DNS/MITM Check** | Five tests: forged DNS answers, fake-domain redirects, DNS interception, public DNS blocked or forged, and captive portal / HTTP rewriting. Log: `dnscheck_N.txt`. |
| **New Device Alert** | ARP-sweeps the /24 every 30 s and alarms when a new MAC joins. It also marks devices that left and phones using a private MAC. Log: `newdev_N.log`. |
| **Tracker Watch** | AirTag (lost mode), Find My accessories, SmartTag, Tile, Chipolo and Google Find Hub tags. Warns when one stays near you for 10+ minutes and has a hot/cold finder. |
| **BLE Spam Detect** | Counts senders of Apple, Samsung, Google Fast Pair and Windows Swift Pair popups, and raises a flood alarm with the loudest sender. Log: `blespam_N.log`. |

![divider](assets/10-ascii-divider.gif)

## Cyber Defense

Passive monitors that watch the air around you, in the menu under **Protect**, **Detectors** and **WiFi**:

- **RuView CSI**: Wi-Fi channel-state view of a chosen network
- **Drone RID Detector**: Remote ID broadcasts from drones
- **Deauth Guard** / **Deauth Alarm**: detect deauthentication attacks
- **Pineapple Watch** / **MultiSSID Watch** / **Evil Twin Scan**: rogue access point detection
- **WiFi Followers** (was Tracker Monitor) / **Tracker Detect**: devices and trackers that stay near you
- **Card Skimmer**: Bluetooth card-skimmer signatures
- **AP + Client Map**: which devices talk to which access point
- **WiFi Spectrum** / **BLE Spectrum** / **Packet Rate** / **Channel Summary**: live activity graphs
- **Handshake Watch**: WPA handshakes on the air
- **PCAP Logger**: capture to SD for Wireshark
- **Wardrive Log** and **Session Report**: summary of everything seen in the session

![divider](assets/10-ascii-divider.gif)

## Wi-Fi

![Wireless](assets/03-wireless.png)

- **Scan AP**: active dual-band survey (2.4 + 5 GHz, hidden networks) with SSID, channel and band, security, RSSI bar and OPEN flagged. Tap to select targets.
- **Join WiFi**: connect to a network (needed for App Hacking, LAN and DNS tools).
- **Wardrive**: WiGLE-format CSV (Wi-Fi + BLE rows). Works before a GPS fix (0 coordinates until lock), with a TAG POI marker and SURVEY LOG dashboard.
- **MAC Monitor**: top-talker tracking for Wi-Fi and BLE devices.
- **Sniffers**: beacon, probe, EAPOL / PMKID, deauth and raw capture to PCAP on SD.
- **Packet Monitor** and **Channel Analyzer**: per-type graphs, busy-channel ranking.
- **SSID Generator**: 10–2000 names, presets, touch keyboard, feeds beacon spam / probe flood / evil portal.
- **Attacks** (authorized targets only): beacon spam, probe flood, auth rush, deauth, CSA, evil portal.

![divider](assets/10-ascii-divider.gif)

## Bluetooth

- **Sniffers**: FindMy, Flipper Zero, Flock cameras, Meta Ray-Ban, card skimmers, Bluetooth Analyzer, Fox Hunt.
- **BLE attacks** (authorized testing only): Sour Apple, Apple Juice, Swift Pair, Samsung, Google, Flipper, Spam All, Spoof AirTag, with MAC rotation.
- **BLE crash guard**: if BLE init ever crashes, the next boot locks BLE out. It recovers by itself after 5 clean boots.

![divider](assets/10-ascii-divider.gif)

## GPS

![Signal Flow](assets/09-signal-flow.gif)

- **GPS Data**: fix status (READY / NO FIX / NO ANT), live SIGNALS and BEST dB meter, position panel, antenna-open warning.
- **GPX Tracker**: one track point per second while there is a fix.
- **Navigation radar** and automatic coordinates in wardrive logs.

![divider](assets/10-ascii-divider.gif)

## BadUSB over BLE

The device pairs as a Bluetooth keyboard. There are eight tools:
- SD payload picker for Ducky scripts
- Type text
- Self-test
- Windows recon
- Windows Wi-Fi keys
- Linux recon
- Bash reverse shell with your own settings
- Lock target

Modifier combos such as `CTRL-ALT t` and `GUI SHIFT s` work.

![divider](assets/10-ascii-divider.gif)

## Card Control and Chameleon Ultra

Full Bluetooth link to a Chameleon Ultra, with auto-connect and auto-reconnect over the Nordic UART Service.
- **Dashboard:** version, mode, battery and active slot. You can switch mode and slots (1–8).
- **Read:** READ HF (ISO14443-A UID / ATQA / SAK) and READ LF (EM4100).
- **Emulate:** EMULATE HF / LF on the active slot.

![divider](assets/10-ascii-divider.gif)

## Operator Profile and themes

![Themes](assets/07-themes.png)

- **Four themes:**
  - **Matrix** (green phosphor, default)
  - **Watch Dogs** (hacker green on black)
  - **Cyber 2077** (yellow neon)
  - **Spider** (red and blue)

  The theme is saved across reboots, and the splash art matches it.
- **Operator Profile:** an animated shark pet with 12 moods (idle, swim, curious, happy, sleep, scan, alert, hungry, sad, grumpy, affection, level up). It is the same shark in every theme, with a different background, and you earn XP, levels and ranks as you use the tools.

![divider](assets/10-ascii-divider.gif)

## Prank and Games

- **Wi-Fi pranks**:
  - Funny Hotspot
  - SSID Rotator
  - Guest Counter
  - Prank / Meme / Custom Portal
  - Monkey WiFi
- **Bluetooth pranks**:
  - BLE Name Broadcast and Rotator
  - BLE Advertiser and Beacon
  - BLE Radar and Hunt
  - Shark Hunt (Beacon and Seeker)
- **Games**: built-in games on the touch screen. New games can be made and installed through MCP.

![divider](assets/10-ascii-divider.gif)

## Web Control

A browser dashboard served over the device's own access point. It has:
- Live scan results and attack control
- SD file manager
- Evil Portal HTML management
- Wardrive log download
- Wallpaper upload

![divider](assets/10-ascii-divider.gif)

## Flashing

![Flashing](assets/05-flashing.png)

### Windows (flash kit)

Download a flash kit from [Releases](https://github.com/M5Shark/M5Shark/releases), extract it, then:

```powershell
cd <extracted folder>
powershell -ExecutionPolicy Bypass -File ".\flash-full-fast.ps1" -Port COM6
```

Replace `COM6` with your device's port (Device Manager → Ports).

### Mac / Linux (esptool)

```bash
esptool --chip esp32c5 --port /dev/cu.usbserial-XXXX --baud 460800 write-flash -z \
  0x2000 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 m5shark.bin
```

### Flashing tips

- If it won't connect, **hold BOOT, tap RESET, release BOOT after 2 seconds**, then try again.
- If the write cuts out, lower the speed (`--baud 115200`, or `-Baud 460800` on the Windows kit) and run it again.
- After **"WRITE COMPLETED"** / "Hash of data verified", **press RESET**.

### SD card update (no computer, R138 and later)

Copy `update.bin` to the root of the SD card, then go to Device → Files → Update Firmware and pick the file (R158 and older: Card Control → Update Firmware). A progress bar shows the write.

> **Coming from R137 or older?** R138 changed the partition table. Do one full USB flash first; SD updates work after that.

![divider](assets/10-ascii-divider.gif)

## Serial CLI

![Serial CLI](assets/06-serial-cli.png)

Open any serial terminal at **115200 baud**:

```
help                                  full command list
scanall                               scan access points and stations
wardrive                              start wardrive
sniffbt                               Bluetooth scan
sniffbt -t airtag/flipper/flock/meta  targeted passive sniffs
blespam -t sourapple/all              BLE advertising attacks
gpsdata                               GPS fix, satellites, antenna, position
nmea                                  raw NMEA stream
stopscan                              stop the running tool
reboot                                restart
```

![divider](assets/10-ascii-divider.gif)

## AI control (MCP)

Control the whole device from Claude, ChatGPT or any MCP-capable assistant over the USB cable. The server in [`mcp-server/`](mcp-server/) has **61 tools** and finds the port by itself.

```bash
pip install pyserial mcp
```

Add it to your assistant's MCP config (for Claude Desktop, `claude_desktop_config.json`):

```json
{
  "mcpServers": {
    "m5shark": {
      "command": "python",
      "args": ["/path/to/M5Shark/mcp-server/m5shark_mcp.py"]
    }
  }
}
```

| Category | Tools |
|---|---|
| Connection | connect, disconnect, status, send_command, help, version |
| Wi-Fi scan | scan_ap, sniff_beacon, sniff_probe, sniff_deauth, sniff_pmkid, sniff_raw, packet_monitor, channel_analyzer, set_channel |
| Wi-Fi attacks | beacon_spam, deauth_flood, auth_rush, evil_portal |
| SSID and targets | ssid_add, ssid_generate, ssid_list, ssid_clear, ssid_select, list_aps, select_ap, list_stations, select_station |
| Bluetooth | ble_scan, ble_scan_airtag, ble_scan_flipper, ble_scan_flock, ble_scan_meta, ble_scan_skimmers, ble_spam, ble_spoof_airtag, ble_stop |
| GPS and wardrive | gps_data, gps_nmea, gps_tracker, gps_poi, wardrive_start, stop_scan, list_sd, read_file |
| BadUSB | badusb_run, badusb_type |
| Games | game_list, game_create, game_play, game_delete |
| System and settings | battery, heap, reboot, set_theme, set_led, set_brightness, settings_save, settings_load, settings_list, factory_reset |

See [`mcp-server/README.md`](mcp-server/README.md) for details.

**Example prompts**

```
Connect to my M5SHARK and give me a full status report
```
```
Scan for nearby Wi-Fi networks and rank the open ones by signal strength
```
```
Start wardriving, stop after 30 seconds and show me what was logged
```
```
Are there any AirTags, Flipper Zeros or card skimmers near me?
```
```
Do a full site survey (Wi-Fi, Bluetooth, GPS, channels) and give me a threat report
```
```
Make me a new game and install it on the device
```
```
Switch the theme to Cyber 2077 and set brightness to 5
```

![divider](assets/10-ascii-divider.gif)

## Building from source

![Building](assets/building-from-source.png)

**Windows**

```powershell
powershell -ExecutionPolicy Bypass -File build-shark-v8.ps1
```

**Mac**

```bash
./build-shark-v8-mac.sh
```

The Mac script runs [`tools/tft_espi_c5/patch_tft_espi_c5.py`](tools/tft_espi_c5/) before compiling. Stock TFT_eSPI 2.5.x doesn't support the ESP32-C5, which gives a blank or white screen or a hang at `[BOOT] 02 display init`. The patch:
- Sends the C5 down TFT_eSPI's ESP32-C3 SPI driver.
- Adds the SPI_UPDATE latch the C5 needs before each transfer.
- Installs the pin map from `tools/tft_espi_c5/User_Setup.h`.

It is safe to run more than once.

Toolchain:
- **Board core:** Arduino ESP32 core 3.3.4 (ESP-IDF 5.5.1), isolated config in `arduino-cli-esp32-3.3.4.yaml`
- **Bluetooth:** NimBLE-Arduino 2.5.1
- **Display:** TFT_eSPI 2.5.33, ILI9341 at 40 MHz. Pins: MISO 2, MOSI 7, SCLK 6, CS 23, DC 24, BL 8, TOUCH_CS 9.
- **Partitions:** custom `shark_8mb` layout (`m5shark/partitions.csv`)

The build writes `m5shark.ino.bin` (also used as the SD `update.bin`), the bootloader and the partition table, and checks that the image fits the 3.6 MB OTA slot.

![divider](assets/10-ascii-divider.gif)

## Project layout

![Architecture](assets/architecture.png)

```
m5shark/
├── m5shark.ino            setup / loop, boot trace, splash
├── configs.h              pin map, display geometry, feature flags, version
├── MenuFunctions.cpp/.h   menu system, tile grid, dashboards, touch
├── SharkLab.cpp/.h        Safety Check, Shark Lab and App Hacking tools
├── SharkSense.cpp/.h      WiFi Sensing (SharkSenseCore.h = maths, SharkSenseView.h = screens)
├── SharkMenuMap.h         where every tool is in the menu
├── SharkLink.cpp/.h       Bluetooth link for the iPhone app
├── SharkPolice.cpp/.h     Police Detector
├── SharkApps.cpp/.h       apps from the SD card (SharkAppsCore.h = the closed box)
├── src/lua/               Lua 5.5, the language of the apps (MIT licence)
├── WiFiScan.cpp/.h        Wi-Fi scanning, sniffers, attacks, wardrive
├── SharkTheme.cpp/.h      4-theme engine (saved in NVS)
├── SharkProfileSprites.h  shark pet and profile sprites (packed 2-bit)
├── SharkUI.cpp/.h         boot splash and idle wallpaper
├── SharkWeb.cpp/.h        Web Control access point and dashboard
├── SharkPrank.cpp/.h      Wi-Fi and BLE prank suite
├── SharkGames.cpp/.h      games
├── SharkChameleon.cpp/.h  Chameleon Ultra BLE remote
├── BadUsb.cpp/.h          BLE BadUSB suite and Ducky engine
├── SharkIceNav.cpp/.h     GPS navigation radar
├── Display.cpp/.h         display and touch primitives
├── CommandLine.cpp/.h     serial CLI
├── GpsInterface.cpp/.h    GPS UART and signal meter
└── SDInterface.cpp/.h     SD card and firmware update
mcp-server/                AI control server (61 tools)
tools/tft_espi_c5/         TFT_eSPI patch for the ESP32-C5
tools/apps/                simulator, tests and packer for the apps
hardware/                  3D-printable case
docs/apps/                 the apps and how to make one
docs/                      web page with a working device screen and a browser installer
```

![divider](assets/10-ascii-divider.gif)

## Troubleshooting

![Troubleshooting](assets/troubleshooting.png)

| Symptom | Cause | Fix |
|---|---|---|
| Blank or white screen after a self-built flash | TFT_eSPI not patched for the C5 | Build with `build-shark-v8-mac.sh`, or run `tools/tft_espi_c5/patch_tft_espi_c5.py` on your TFT_eSPI |
| Hangs at `[BOOT] 02 display init` | Partly patched TFT_eSPI | Run the patch script again and rebuild |
| App Hacking / LAN tools say NOT ON WIFI | Not joined to a network | WiFi → Connect → Join WiFi |
| A web tool says NO ANSWER | No web app on the target | Pick a target in Web App Finder |
| TLS Inspector shows no expiry verdict | Device clock not set | Join Wi-Fi with internet (NTP) or get a GPS fix |
| BLUETOOTH LOCKED notice | BLE init crashed once and the guard engaged | Recovers by itself after 5 clean boots |
| Flash won't connect | Auto-reset missed the bootloader | Hold BOOT, tap RESET, release after 2 s |
| Write stops halfway | USB dropout | Run the same command again, or lower the baud |
| Screen dark right after flashing | Chip waiting for reset | Press RESET once |
| GPS stays NO FIX / NO ANT | Antenna open or no sky view | Reseat the antenna; watch BEST dB outdoors |
| Wardrive logs 0,0 coordinates | No GPS fix yet (by design) | Coordinates fill in after lock |

![divider](assets/10-ascii-divider.gif)

## Version history

![Version History](assets/version-history.png)

- **R160**: Apps from the SD card, twelve to start with.
- **R159**: Wardriving fixed (second drive counted 0). Menu in eight groups, an icon for every tool, Safety Check, WiFi Sensing, Police Detector, new start, new shark pet, Bluetooth link for the iPhone app.
- **R158**: App Hacking menu (Web App Finder, API Exposure Scan, Security Headers, Exposed Services, TLS Inspector, LAN Camera Finder, Router/UPnP Audit). Pet sprites packed to 2-bit (688 KB freed). Mac build auto-patches TFT_eSPI for the C5.
- **R157**: Shark Guard all-in-one monitor; Evil Twin Watch, Hidden Cam Finder, DNS/MITM Check, New Device Alert, Tracker Watch, BLE Spam Detect.
- **R156**: Shark Lab: Zigbee/Thread sniffer, LAN Discovery, WiFi Audit, Rogue DHCP, ARP Guard, BLE GATT Explorer.
- **R155**: Games menu no longer blinks.
- **R154**: Stability fixes (BLE spam null pointer, snake game).
- **R153**: Games and AI game creation over MCP.
- **R151**: MCP USB control from AI assistants.
- **R144–R151**: Chameleon Ultra remote (auto-connect, emulation).
- **R143**: Matrix green default theme.
- **R142**: Scan AP active survey.
- **R141**: GPS BEST dB signal meter.
- **R138**: GPS Tracker and bigger 3.6 MB OTA slots.
- **R134**: 40 MHz display (twice as fast).
- **R132**: No legacy UI flash on any tool.
- **R129**: SSID Generator.
- **R128**: MAC Monitor dashboard.
- **R126**: Wardrive works without a GPS fix.
- **R122**: Wardrive dashboard.
- **R120–R121**: BadUSB suite.
- **R119**: Splash boot-loop fixed (BLE crash guard).

![divider](assets/10-ascii-divider.gif)

## Legal

![Legal](assets/legal.png)

Licensed under GPL-3.0. See [LICENSE](LICENSE).

**Authorized testing only.** Use this firmware only on networks, devices, apps and systems you own or have explicit written permission to test. The App Hacking tools only read, but scanning other people's networks can still be illegal where you live. You are responsible for following the laws where you use it.

![Footer](assets/08-footer.png)

[Get M5SHARK](https://m5shark.com/products/m5shark-marauder-v8)
