#include "setup_mode.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <lvgl.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_mac.h>
#include <esp_system.h>
#include "care_config.h"
#include "../core/text.h"
#include "../io/settings.h"
#include "../render/draw.h"
#include "portal.h"

// Setup mode has the whole heap to itself (no pose/ball buffers, no scene), so
// its screens are rebuilt on each step (like the picker), not created once.
namespace setupmode {
namespace {

const uint32_t INTENT_SETTINGS = 0x5E771965, INTENT_FIRST = 0x5E77F125;
RTC_NOINIT_ATTR uint32_t s_intent;

const int SCR_W = 320, SCR_H = 240;
const uint16_t BG = 0x10A2, BTN = 0x3186, BTN_ON = 0x2B5F, ACCENT = 0xFFE0;
const IPAddress AP_IP(192, 168, 4, 1);
const char* PAGE_URL = "http://192.168.4.1/";

using Net = portal::Net;
const int MAX_NETS = 16;
Net* s_nets = nullptr;          // MAX_NETS, allocated in run(): no static RAM on a normal boot
int s_netCount = 0;

Hooks s_hw;
bool s_firstTime = false;
char s_apName[20];
char s_apPass[9];
WebServer* s_server = nullptr;   // built only in setup mode: a normal boot pays nothing
DNSServer* s_dns = nullptr;
uint32_t   s_rescanAt = 0;           // POST /scan: re-scan once the reply has left (0 = none)

enum class Screen : uint8_t { Language, Wait, Join, OpenPage };
Screen   s_screen = Screen::Wait;
bool     s_nextTapped = false;
lv_obj_t* s_root = nullptr;
lv_obj_t* s_btnNl = nullptr;
lv_obj_t* s_btnEn = nullptr;
lv_obj_t* s_nextLbl = nullptr;

void logHeap(const char* tag) {
  Serial.printf("[heap] setup %s: free=%u largest8bit=%u minfree=%u\n", tag, (unsigned)ESP.getFreeHeap(),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned)ESP.getMinFreeHeap());
}

// --- scan cache (D4): SSID + RSSI + open, deduplicated, strongest first ---
void collectScan(int n) {
  s_netCount = 0;
  for (int i = 0; i < n; i++) {
    const String ssid = WiFi.SSID(i);
    if (ssid.isEmpty() || ssid.length() > 32) continue;   // hidden networks are typed on the page
    const int8_t rssi = (int8_t)WiFi.RSSI(i);
    const bool open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    int at = -1;
    for (int j = 0; j < s_netCount; j++) if (ssid == s_nets[j].ssid) { at = j; break; }
    if (at >= 0) { if (rssi > s_nets[at].rssi) { s_nets[at].rssi = rssi; s_nets[at].open = open; } continue; }
    if (s_netCount < MAX_NETS) at = s_netCount++;
    else {                                                // full: replace the weakest if stronger
      int weakest = 0;
      for (int j = 1; j < s_netCount; j++) if (s_nets[j].rssi < s_nets[weakest].rssi) weakest = j;
      if (rssi <= s_nets[weakest].rssi) continue;
      at = weakest;
    }
    strlcpy(s_nets[at].ssid, ssid.c_str(), sizeof(s_nets[at].ssid));
    s_nets[at].rssi = rssi;
    s_nets[at].open = open;
  }
  for (int i = 1; i < s_netCount; i++)                    // insertion sort, strongest first
    for (int j = i; j > 0 && s_nets[j].rssi > s_nets[j - 1].rssi; j--) { const Net t = s_nets[j]; s_nets[j] = s_nets[j - 1]; s_nets[j - 1] = t; }
  WiFi.scanDelete();
  Serial.printf("[setup] scan: %d networks (%d raw)\n", s_netCount, n);
}

void rescan() {   // D4: re-scan in AP+STA (may briefly drop a phone), then back to AP only
  WiFi.mode(WIFI_AP_STA);
  collectScan(WiFi.scanNetworks(false));
  WiFi.mode(WIFI_AP);
  Serial.printf("[setup] AP after rescan: %s stations=%d\n", WiFi.softAPSSID().c_str(), WiFi.softAPgetStationNum());
  logHeap("rescan");
}

// --- access point (D4): ImagiGotchi-XXXX, WPA2, fresh random password, 2 clients ---
void makeApIdentity() {
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
  snprintf(s_apName, sizeof(s_apName), "ImagiGotchi-%02X%02X", mac[4], mac[5]);
  static const char ALPHA[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnpqrstuvwxyz23456789";   // no 0/O/1/l/I
  for (int i = 0; i < 8; i++) s_apPass[i] = ALPHA[esp_random() % (sizeof(ALPHA) - 1)];
  s_apPass[8] = 0;
}

bool startAp() {
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  const bool ok = WiFi.softAP(s_apName, s_apPass, 1, 0, 2);
  Serial.printf("[setup] AP %s pw %s: %s\n", s_apName, s_apPass, ok ? "up" : "FAILED");
  logHeap("ap");
  return ok;
}

void startServer() {
  s_dns = new DNSServer();
  s_dns->setErrorReplyCode(DNSReplyCode::NoError);
  s_dns->start(53, "*", AP_IP);                           // every name -> the device (captive)
  s_server = new WebServer(80);
  portal::Context ctx;
  ctx.nets = s_nets;
  ctx.netCount = &s_netCount;
  ctx.firstTime = s_firstTime;
  ctx.requestRescan = [] { s_rescanAt = millis() + 300; if (!s_rescanAt) s_rescanAt = 1; };
  ctx.onSaved = nullptr;                                  // group 4: the Wi-Fi check
  portal::begin(*s_server, ctx);
  s_server->begin();
  logHeap("server");
}

// --- screens ---
lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font = &lv_font_montserrat_14,
                uint16_t color = 0xFFFF) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, draw::col(color), 0);
  return l;
}

lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, const char* text, lv_event_cb_t cb, void* ud) {
  lv_obj_t* b = draw::obj(parent, x, y, w, h);
  lv_obj_set_flag(b, LV_OBJ_FLAG_CLICKABLE, true);
  lv_obj_set_style_radius(b, 8, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(b, draw::col(BTN), 0);
  lv_obj_set_style_border_color(b, draw::col(0xFFFF), 0);
  lv_obj_set_style_border_width(b, 0, 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
  lv_obj_center(label(b, text));
  return b;
}

lv_obj_t* newScreen(Screen s) {
  if (s_root) lv_obj_delete(s_root);
  s_root = draw::obj(lv_screen_active(), 0, 0, SCR_W, SCR_H);
  lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_root, draw::col(BG), 0);
  lv_obj_t* t = label(s_root, "ImagiGotchi", &lv_font_montserrat_14, ACCENT);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 8);
  s_screen = s;
  return s_root;
}

void showLangChoice() {
  const bool en = language() == Lang::EN;
  lv_obj_set_style_border_width(s_btnNl, en ? 0 : 3, 0);
  lv_obj_set_style_bg_color(s_btnNl, draw::col(en ? BTN : BTN_ON), 0);
  lv_obj_set_style_border_width(s_btnEn, en ? 3 : 0, 0);
  lv_obj_set_style_bg_color(s_btnEn, draw::col(en ? BTN_ON : BTN), 0);
  lv_label_set_text(s_nextLbl, tr(TextId::SetupNext));
}

void chooseLang(Lang l) {
  setLanguage(l);
  showLangChoice();
  Serial.printf("[setup] language %s\n", l == Lang::EN ? "EN" : "NL");
}

void onLang(lv_event_t* e) { chooseLang((Lang)(intptr_t)lv_event_get_user_data(e)); }
void onNext(lv_event_t*) { s_nextTapped = true; }

// D12: the only screen before a language is known; each name in its own language.
void buildLanguageScreen() {
  lv_obj_t* r = newScreen(Screen::Language);
  s_btnNl = button(r, 60, 50, 200, 48, "Nederlands", onLang, (void*)(intptr_t)Lang::NL);
  s_btnEn = button(r, 60, 110, 200, 48, "English", onLang, (void*)(intptr_t)Lang::EN);
  lv_obj_t* next = button(r, 110, 182, 100, 42, "", onNext, nullptr);
  s_nextLbl = lv_obj_get_child(next, 0);
  showLangChoice();
}

void buildWaitScreen() {
  lv_obj_t* r = newScreen(Screen::Wait);
  lv_obj_center(label(r, tr(TextId::SetupWait)));
}

lv_obj_t* qr(lv_obj_t* parent, const char* data) {
  lv_obj_t* q = lv_qrcode_create(parent);
  lv_qrcode_set_size(q, 140);
  lv_qrcode_set_dark_color(q, draw::col(0x0000));
  lv_qrcode_set_light_color(q, draw::col(0xFFFF));
  lv_qrcode_set_quiet_zone(q, true);
  if (lv_qrcode_update(q, data, strlen(data)) != LV_RESULT_OK) Serial.println("[setup] QR encode FAILED");
  lv_obj_set_pos(q, 10, 40);
  return q;
}

lv_obj_t* column(lv_obj_t* parent) {
  lv_obj_t* c = draw::obj(parent, 160, 36, 152, 196);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(c, 4, 0);
  return c;
}

lv_obj_t* wrapped(lv_obj_t* parent, const char* text, const lv_font_t* font = &lv_font_montserrat_12,
                  uint16_t color = 0xFFFF) {
  lv_obj_t* l = label(parent, text, font, color);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(l, 152);
  return l;
}

// D1 step 2: the Wi-Fi join QR, the name + password in text, 3 numbered steps.
void buildJoinScreen() {
  lv_obj_t* r = newScreen(Screen::Join);
  char join[96];
  snprintf(join, sizeof(join), "WIFI:T:WPA;S:%s;P:%s;;", s_apName, s_apPass);
  qr(r, join);
  lv_obj_t* c = column(r);
  wrapped(c, tr(TextId::SetupJoin1));
  wrapped(c, tr(TextId::SetupJoin2));
  wrapped(c, s_apName, &lv_font_montserrat_14, ACCENT);
  wrapped(c, tr(TextId::SetupPassword));
  wrapped(c, s_apPass, &lv_font_montserrat_14, ACCENT);
  wrapped(c, tr(TextId::SetupJoin3));
  Serial.println("[setup] screen: join");
}

// D1 step 3: a phone joined -> the page's address and a URL QR.
void buildOpenPageScreen() {
  lv_obj_t* r = newScreen(Screen::OpenPage);
  qr(r, PAGE_URL);
  lv_obj_t* c = column(r);
  wrapped(c, tr(TextId::SetupOpenPage), &lv_font_montserrat_14);
  wrapped(c, "192.168.4.1", &lv_font_montserrat_14, ACCENT);
  Serial.println("[setup] screen: open page");
}

// Pump LVGL (and the servers once they exist) for a while: keeps screens drawn
// during blocking steps.
void pump(uint32_t ms) {
  const uint32_t t0 = millis();
  do { lv_timer_handler(); delay(5); } while (millis() - t0 < ms);
}

void touchRead(lv_indev_t*, lv_indev_data_t* d) {
  static int x = 0, y = 0;
  const bool down = s_hw.touchPoint(x, y);
  d->point.x = x;
  d->point.y = y;
  d->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void pollStations() {
  static uint32_t next = 0;
  const uint32_t now = millis();
  if (now < next) return;
  next = now + 500;
  const int n = WiFi.softAPgetStationNum();
  if (s_screen == Screen::Join && n > 0) { Serial.printf("[setup] phone joined (%d)\n", n); buildOpenPageScreen(); logHeap("phone joined"); }
  else if (s_screen == Screen::OpenPage && n == 0) { Serial.println("[setup] no phone"); buildJoinScreen(); }
}

void serialKeys() {
#ifdef DEBUG_KEYS
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == 'h') logHeap("probe");
    else if (c == 'E' && s_screen == Screen::Language) chooseLang(Lang::EN);
    else if (c == 'N' && s_screen == Screen::Language) chooseLang(Lang::NL);
    else if (c == 'n' && s_screen == Screen::Language) s_nextTapped = true;
    else if (c == 'r' && s_server) rescan();
    else if (c == 'z' && s_server) portal::debugDryRun();
    else if (c == 'q') { Serial.println("[setup] DEBUG_KEYS q: restart"); Serial.flush(); esp_restart(); }
  }
#endif
}

// AP + DNS + web server, then the join screen.
void openPortal() {
  buildWaitScreen();
  pump(30);
  int n;
  while ((n = WiFi.scanComplete()) == WIFI_SCAN_RUNNING) pump(50);
  collectScan(n > 0 ? n : 0);
  logHeap("scan");
  if (!startAp()) { pump(500); esp_restart(); }   // nothing to offer without the AP: try again
  startServer();
  buildJoinScreen();
  logHeap("join screen");
}

}  // namespace

Intent takeBootIntent() {
  const uint32_t v = s_intent;
  s_intent = 0;
  if (esp_reset_reason() != ESP_RST_SW) return Intent::None;   // power-on / EN / panic: never trusted
  if (v == INTENT_SETTINGS) return Intent::Settings;
  if (v == INTENT_FIRST) return Intent::FirstTime;
  return Intent::None;
}

void restartInto(Intent i) {
  s_intent = i == Intent::Settings ? INTENT_SETTINGS : i == Intent::FirstTime ? INTENT_FIRST : 0;
  Serial.printf("[setup] restart into %s\n", i == Intent::Settings ? "settings" : i == Intent::FirstTime ? "first-time setup" : "the pet");
  Serial.flush();
  esp_restart();
}

void run(const Hooks& hw, bool firstTime) {
  s_hw = hw;
  s_nets = new Net[MAX_NETS];
  s_firstTime = firstTime;
  Serial.printf("[setup] mode: %s\n", firstTime ? "first-time setup" : "settings");
  setLanguage(settings::language() == UI_LANG_EN ? Lang::EN : Lang::NL);
  logHeap("boot");

  // Wi-Fi before LVGL (as in the normal boot): the scan runs in STA mode, before
  // the AP (D4), asynchronously so the first screen shows at once.
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  makeApIdentity();                       // after the radio is on: esp_random() is then truly random
  WiFi.scanNetworks(true);
  logHeap("wifi sta");

  s_hw.displayBegin();
  s_hw.touchBegin();
  lv_indev_t* indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchRead);
  lv_timer_set_period(lv_indev_get_read_timer(indev), 10);

  if (firstTime) {
    buildLanguageScreen();
    logHeap("screen");
    while (!s_nextTapped) { serialKeys(); pump(5); }
    Serial.printf("[setup] language chosen: %s\n", language() == Lang::EN ? "EN" : "NL");
  } else {
    logHeap("screen");
  }
  openPortal();

  for (;;) {
    s_dns->processNextRequest();
    s_server->handleClient();
    pollStations();
    if (s_rescanAt && (int32_t)(millis() - s_rescanAt) >= 0) { s_rescanAt = 0; rescan(); }
    serialKeys();
    lv_timer_handler();
    delay(5);
  }
}

}  // namespace setupmode
