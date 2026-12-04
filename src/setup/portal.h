#pragma once
#include <stdint.h>
#include "../core/setup_rules.h"

class WebServer;

// The setup page's HTTP endpoints (first-time-setup D5). Thin glue: parsing and
// validation live in core/setup_rules (native-tested); this file only moves
// bytes between the WebServer, the settings blob and setup mode.
namespace portal {

struct Net { char ssid[33]; int8_t rssi; bool open; };   // one cached scan result

struct Context {
  const Net* nets;          // scan cache, strongest first
  const int* netCount;
  bool firstTime;           // "first" vs "settings" in /cfg.json
  void (*requestRescan)();  // POST /scan: setup mode re-scans after the reply has left
  void (*onActivity)();          // a page request (/, /cfg.json, /save, /scan, /ping): settings-mode timeout
  void (*onSaved)(bool check);   // after a valid save was written and answered: check = run the Wi-Fi check (may be null)
};

// GET / (gzipped page from flash), GET /cfg.json (never the password),
// POST /save, POST /scan, GET /ping, and the captive 302 for everything else.
void begin(WebServer& server, const Context& ctx);

#ifdef DEBUG_KEYS
void debugDryRun();         // parse a good and a bad form through the /save path, no write
#endif

}  // namespace portal
