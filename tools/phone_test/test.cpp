// What the phone may start, the warnings it gets, and the verdicts of the Safety Check.
#include "../../m5shark/SharkPhoneCore.h"
#include "../../m5shark/SharkMenuMap.h"
#include <string>
using namespace sharkphone;
static int bad = 0;
static void ok(const char* n, bool v) { printf("%s %s\n", v ? "ok  " : "FAIL", n); bad += !v; }
int main() {
  ok("attacks only on the device", deviceOnly("Attacks") && deviceOnly("Bluetooth Attacks ") && deviceOnly("BadUSB Tools"));
  ok("looking and protecting are free", !deviceOnly("Protect") && !deviceOnly("Deauth Guard") && !deviceOnly("") && !deviceOnly("Attack"));
  for (auto d : DEVICE_ONLY) { bool there = false; for (auto& r : sharkmenu::SHARK_MENU_MAP) if (r.to && !strcmp(r.rename ? r.rename : r.name, d)) there = true; ok((std::string("is a tile: ") + d).c_str(), there); }

  Alerts a; char b[2400];
  a.json(b, sizeof(b), 5, 0, 100); ok("no warnings", !strcmp(b, "{\"boot\":5,\"last\":0,\"alerts\":[]}") && !a.fresh);
  ok("first", a.add(2, FAKE, "Open copy of \"Caf\xc3\xa9\\\"", 1000) && a.fresh);
  a.json(b, sizeof(b), 5, 0, 4000); ok("names are made safe", !strcmp(b, "{\"boot\":5,\"last\":1,\"alerts\":[{\"id\":1,\"level\":2,\"kind\":\"fake\",\"text\":\"Open copy of \\\"Caf??\\\\\\\"\",\"ago\":3}]}"));
  ok("not twice in ten minutes", !a.add(2, FAKE, "Open copy of \"Caf\xc3\xa9\\\"", 500000) && a.add(2, FAKE, "Open copy of \"Caf\xc3\xa9\\\"", 601000) && a.last == 2);
  const std::string lng(200, 'x'); ok("long text", a.add(1, CAMERA, lng.c_str(), 1) && !a.add(1, CAMERA, lng.c_str(), 2) && strlen(a.a[2].text) == 43);
  for (int i = 0; i < 40; i++) { snprintf(b, sizeof(b), "w%d", i); a.add(1, NETWORK, b, i); }
  size_t n = a.json(b, sizeof(b), 4000000000u, 0, 100); std::string s = b;
  ok("keeps the newest twelve, oldest first", a.last == 43 && s.find("\"w28\"") < s.find("\"w39\"") && s.find("\"w27\"") == std::string::npos && s.back() == '}' && n == s.size());
  a.json(b, sizeof(b), 5, 42, 100); s = b; ok("only the new ones", s.find("\"w39\"") != std::string::npos && s.find("\"w38\"") == std::string::npos);
  for (int i = 0; i < 12; i++) { for (int k = 0; k < 43; k++) b[k] = '"'; b[41] = 'a' + i; b[43] = 0; a.add(2, SKIMMER, b, 9); }
  n = a.json(b, sizeof(b), 4000000000u, 0, 4000000000u); ok("the worst case fits", n < sizeof(b) - 1 && b[n - 1] == '}');

  Check c; c.json(b, sizeof(b)); ok("never ran", !strcmp(b, "{\"state\":0,\"left\":0,\"round\":0,\"items\":[]}"));
  Heard h; h.wifi = h.ble = true; c.state = Check::DONE; c.judge(h); ok("quiet place", c.worst() == 0 && c.found() == 0 && c.complete());
  h.kicks = 5; h.kicks_peak = 3; h.late_names = 30; h.spam_peak = 4; c.judge(h); ok("a little is normal", c.worst() == 0);
  h.trackers = 1; strcpy(h.tracker, "Samsung SmartTag"); c.judge(h); ok("one tracker: look at it", c.worst() == 1 && c.f[3].level == 1 && !strcmp(c.f[3].text, "Samsung SmartTag close to you"));
  h.kicks = 200; h.kicks_peak = 20; h.twins = 1; strcpy(h.twin, "12345678901234567890123456789012"); h.cameras = 2; h.skimmers = 1; h.spam_peak = 9; c.judge(h);
  ok("everything at once", c.worst() == 2 && c.found() == 6 && c.f[0].level == 2 && c.f[1].level == 2 && c.f[4].level == 1);
  n = c.json(b, sizeof(b)); ok("fits", n < 900 && b[n - 1] == '}');
  h.ble = false; c.judge(h); ok("Bluetooth off is said, never green", c.f[3].level == 9 && !strcmp(c.f[3].text, "Could not check") && !c.complete() && c.worst() == 2);
  printf(bad ? "%d FAILED\n" : "ALL PASSED\n", bad); return bad != 0;
}
