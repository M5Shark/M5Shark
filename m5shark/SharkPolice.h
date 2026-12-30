#pragma once

#include <Arduino.h>
#include "configs.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8)

// Police Detector: listens (never transmits) for Bluetooth and Wi-Fi from
// makers of police equipment, and warns about speed cameras from a list on the
// SD card. It cannot receive radar or laser guns.
//
//   /police/cameras.csv   lat,lon,km/h   (tools/speed_cameras makes one)
//   /police/my-spots.csv  same format, added to with the MARK key
//
//   SharkPoliceCore.h  matching and maths (also tested on a computer)
//   SharkPoliceView.h  the drawing
//   SharkPolice.cpp    radio, GPS, SD card, touch
class SharkPolice {
  public:
    void run();   // blocking, returns on BACK
};

extern SharkPolice shark_police_obj;

#endif
