#pragma once
// The Apps page: small apps from /APPS on the SD card (SharkAppsCore.h is the box
// they run in, docs/apps says how to write one).
#include <Arduino.h>

class SharkApps {
  public:
    void menu();                                       // the list, until Back
    bool run(const String& id);                        // one app, until it ends. false: it isn't there
    // for the phone app
    String json();                                     // {"api":1,"card":true,"apps":[{"id","name","v","api","size"}]}
    bool remove(const String& id);                     // with what it kept
    static bool goodFile(const String& name);          // reef-run.lua
    static bool looksRight(const String& path, const String& name);
};
extern SharkApps shark_apps_obj;
