#pragma once

#include <Arduino.h>
#include "configs.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8)

// Wi-Fi Sensing: notices movement and breathing from the way people disturb
// the signal between the router and this device (Wi-Fi CSI). Needs a joined
// network: it pings the router 20 times a second and measures the replies.
// Nothing is saved or sent anywhere.
//
//   SharkSenseCore.h  the maths (also tested on a computer)
//   SharkSenseView.h  the drawing
//   SharkSense.cpp    radio, touch and screen
class SharkSense {
  public:
    void run(uint8_t view);   // sense::View; blocking, returns on BACK
    bool trafficStart();      // ping the router steadily (also used by RuView)
    void trafficStop();
};

extern SharkSense shark_sense_obj;

#endif
