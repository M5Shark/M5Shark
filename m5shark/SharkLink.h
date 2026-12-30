#pragma once
#include <Arduino.h>
#include "configs.h"
#include "SharkPhoneCore.h"

#if defined(HAS_SCREEN) && defined(MARAUDER_V8) && defined(HAS_BT)

// The M5Shark iPhone app's Bluetooth link. While the device is on its menus it
// can be found as "M5Shark". The first time, it shows a 6-digit code to type on
// the phone; without that, nothing can be read or controlled. Tools that only
// listen to Bluetooth share it with the phone. Tools that send with it or
// connect to something pause the link, and it comes back by itself.
class SharkLink {
  public:
    void tick();                 // main task, every menu loop
    void poll();                 // every touch check, so tools with their own loop answer too
    bool takeBack();             // such a loop asks: did the phone press Back?
    bool touched(uint16_t* x, uint16_t* y);   // the phone's finger on the live screen
    void suspend();              // a tool needs Bluetooth for itself
    bool live();                 // the link is up, leave its advertising alone
    void screen();               // Device > Phone App
    void setOn(bool on);
    bool isOn();
    bool connected();            // a paired phone is on
    bool pairing();              // a code must be on screen now
    bool bringingUp() const { return own_init; }

    // Attacks start on the device only (SharkPhoneCore.h).
    bool fromPhone() const { return from_phone; }          // who pressed last
    void deviceTouch() { from_phone = false; }
    void phonePressed() { from_phone = true; }
    void lock(bool on) { locked_ = on; }                   // the phone sees and touches nothing meanwhile
    bool locked() const { return locked_; }

    // A detector found something: tell the phone. Any task may call it.
    void alert(uint8_t level, uint8_t kind, const char* text);
    sharkphone::Check check;                               // the last Safety Check
    volatile bool guard_on = false;                        // SHARK GUARD is watching
    volatile bool check_open = false;                      // its screen is showing
    bool checkAgain() { const bool b = check_again; check_again = false; return b; }

  private:
    bool start();
    void advertise();
    void drop();
    void drawCode(uint32_t code);
    void handle(bool in_tool);
    void keepFindable();
    void updating();
    void ping();
    volatile bool from_phone = false, locked_ = false, check_again = false;
    bool redraw = false;
    bool own_init = false;
};

extern SharkLink shark_link_obj;

#endif
