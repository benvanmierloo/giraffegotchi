#include "setup_mode.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <lvgl.h>
#include "src/libs/qrcode/qrcodegen.h"   // LVGL's bundled encoder (LV_USE_QRCODE)
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_mac.h>
#include <esp_system.h>
#include <time.h>
#include "care_config.h"
#include "../core/text.h"
#include "../io/settings.h"
#include "../render/draw.h"
#include "portal.h"
#include "grownups.h"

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

enum class Screen : uint8_t { Language, Wait, Join, OpenPage, Message, Failed };
Screen   s_screen = Screen::Wait;
bool     s_nextTapped = false;
bool     s_askLanguage = false;
lv_obj_t* s_root = nullptr;
lv_obj_t* s_confirm = nullptr;       // the Later confirm over the join screen (child of s_root)

// D6: after a valid Save the reply must leave before the AP goes down.
enum class Phase : uint8_t { Portal, Checking, Failed };
Phase    s_phase = Phase::Portal;
uint32_t s_saveAt = 0;               // tear down + check (or restart) at this millis(); 0 = none
bool     s_saveCheck = false;

// D13: settings mode returns to the pet after 10 min with no page request, touch
// or BOOT press; first-time setup never times out. Both dim the backlight after 2 min.
#ifndef SETTINGS_IDLE_MS
#define SETTINGS_IDLE_MS (10UL * 60 * 1000)
#endif
uint32_t s_idleLimit = SETTINGS_IDLE_MS;
const uint32_t DIM_AFTER_MS = 2UL * 60 * 1000;
uint32_t s_lastActivity = 0;
bool     s_dimmed = false;
bool     s_touchDown = false;

void activity() {
  s_lastActivity = millis();
  if (s_dimmed) { s_dimmed = false; if (s_hw.backlight) s_hw.backlight(255); }
}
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
  // DNS = the device, offered over DHCP: without it the phone's connectivity check never
  // reaches the captive DNS (no "sign in to network"). Leases from .2.
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0), IPAddress(192, 168, 4, 2), AP_IP);
  const bool ok = WiFi.softAP(s_apName, s_apPass, 1, 0, 2);
  Serial.printf("[setup] AP %s pw %s: %s\n", s_apName, s_apPass, ok ? "up" : "FAILED");
  // DHCP option 114 (RFC 8910): Android 11+ / iOS 14+ learn the page address on join and offer
  // "sign in to network", which opens over this Wi-Fi. Typed into Chrome, 192.168.4.1 goes out
  // over mobile data instead (the AP has no internet) and loads forever.
  if (ok) Serial.printf("[setup] DHCP captive portal URI: %s\n", WiFi.AP.enableDhcpCaptivePortal() ? "on" : "FAILED");
  logHeap("ap");
  return ok;
}

void onSaved(bool check);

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
  ctx.onActivity = activity;
  ctx.onSaved = onSaved;                                  // D6: the Wi-Fi check
  portal::begin(*s_server, ctx);
  s_server->begin();
  logHeap("server");
}

// --- screens ---
lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font = &fredoka_14,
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
  lv_obj_t* l = label(b, text);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(l, w - 10);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_center(l);
  return b;
}

lv_obj_t* newScreen(Screen s) {
  if (s_root) lv_obj_delete(s_root);
  s_confirm = nullptr;
  s_root = draw::obj(lv_screen_active(), 0, 0, SCR_W, SCR_H);
  lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_root, draw::col(BG), 0);
  lv_obj_t* t = label(s_root, "ImagiGotchi", &fredoka_14, ACCENT);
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

// The QR is drawn, not an image: lv_qrcode makes a 1-bit (I1) canvas, and this build draws
// neither I1 nor the 32-bit image it would decode to (lv_conf.h; 140x140x4 = 78 KB anyway),
// so the widget showed nothing. LVGL's encoder fills one small static buffer (one QR on
// screen at a time) and a custom draw paints white + black runs of whole-pixel modules.
constexpr int QR_BOX = 140, QR_MAXVER = 6;   // 41 modules: the Wi-Fi join text needs version 3-4
uint8_t s_qr[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAXVER)];
uint8_t s_qrTmp[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAXVER)];
bool s_qrOk = false;

void drawQr(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a;
  lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
  draw::fillRect(dc, a.x1, a.y1, QR_BOX, QR_BOX, 0xFFFF);
  if (!s_qrOk) return;
  const int n = qrcodegen_getSize(s_qr);
  const int px = QR_BOX / (n + 4);                       // whole pixels per module; the white box leaves >= 2 modules round it
  const int x0 = a.x1 + (QR_BOX - n * px) / 2, y0 = a.y1 + (QR_BOX - n * px) / 2;
  for (int y = 0; y < n; y++) {
    if (!draw::visible(dc, x0, y0 + y * px, n * px, px)) continue;
    for (int x = 0; x < n;) {
      if (!qrcodegen_getModule(s_qr, x, y)) { x++; continue; }
      int run = 1;
      while (x + run < n && qrcodegen_getModule(s_qr, x + run, y)) run++;
      draw::fillRect(dc, x0 + x * px, y0 + y * px, run * px, px, 0x0000);
      x += run;
    }
  }
}

lv_obj_t* qr(lv_obj_t* parent, const char* data) {
  s_qrOk = qrcodegen_encodeText(data, s_qrTmp, s_qr, qrcodegen_Ecc_MEDIUM, 1, QR_MAXVER,
                                qrcodegen_Mask_AUTO, true);
  if (!s_qrOk) Serial.println("[setup] QR encode FAILED");
  else Serial.printf("[setup] QR %d modules\n", qrcodegen_getSize(s_qr));
  return draw::obj(parent, 10, 40, QR_BOX, QR_BOX, drawQr);
}

lv_obj_t* column(lv_obj_t* parent) {
  lv_obj_t* c = draw::obj(parent, 160, 36, 152, 196);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(c, 4, 0);
  return c;
}

lv_obj_t* wrapped(lv_obj_t* parent, const char* text, const lv_font_t* font = &fredoka_12,
                  uint16_t color = 0xFFFF) {
  lv_obj_t* l = label(parent, text, font, color);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(l, 152);
  return l;
}

[[noreturn]] void later();
void closeConfirm() { if (s_confirm) { lv_obj_delete(s_confirm); s_confirm = nullptr; Serial.println("[setup] confirm closed"); } }
void onLaterYes(lv_event_t*) { later(); }
void onConfirmCancel(lv_event_t*) { closeConfirm(); }

// D1: "Later" (first-time setup only) asks first, over the current screen.
void openLaterConfirm() {
  if (s_confirm || !s_firstTime) return;
  s_confirm = draw::obj(s_root, 0, 0, SCR_W, SCR_H);
  lv_obj_set_flag(s_confirm, LV_OBJ_FLAG_CLICKABLE, true);   // absorbs taps on the screen below
  lv_obj_set_style_bg_opa(s_confirm, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_confirm, draw::col(BG), 0);
  lv_obj_t* t = label(s_confirm, tr(TextId::SetupLaterAsk));
  lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(t, 280);
  lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 40);
  button(s_confirm, 40, 170, 110, 44, tr(TextId::SetupYes), onLaterYes, nullptr);
  button(s_confirm, 170, 170, 110, 44, tr(TextId::SetupCancel), onConfirmCancel, nullptr);
  Serial.println("[setup] screen: later confirm");
}
void onLater(lv_event_t*) { openLaterConfirm(); }

void onBack(lv_event_t*) { Serial.println("[setup] back to my pet"); restartInto(Intent::None); }

// Under the QR: "Later" in first-time setup, "Back to my pet" in settings mode (D13).
void cornerButton(lv_obj_t* r) {
  if (s_firstTime) button(r, 30, 192, 100, 38, tr(TextId::SetupLater), onLater, nullptr);
  else button(r, 10, 190, 140, 44, tr(TextId::SetupBack), onBack, nullptr);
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
  wrapped(c, s_apName, &fredoka_14, ACCENT);
  wrapped(c, tr(TextId::SetupPassword));
  wrapped(c, s_apPass, &fredoka_14, ACCENT);
  wrapped(c, tr(TextId::SetupJoin3));
  cornerButton(r);
  Serial.println("[setup] screen: join");
}

// D1 step 3: a phone joined -> the page's address and a URL QR.
void buildOpenPageScreen() {
  lv_obj_t* r = newScreen(Screen::OpenPage);
  qr(r, PAGE_URL);
  lv_obj_t* c = column(r);
  wrapped(c, tr(TextId::SetupOpenPage), &fredoka_14);
  wrapped(c, "192.168.4.1", &fredoka_14, ACCENT);
  wrapped(c, tr(TextId::SetupDataHint));
  cornerButton(r);
  Serial.println("[setup] screen: open page");
}

// The backlight comes on once, after the first frame is drawn (power-saving D8): displayBegin()
// leaves it at 0 and TFT_eSPI no longer touches it. Called after every lv_timer_handler().
bool s_lit = false;
void lightAfterFirstFrame() {
  if (s_lit) return;
  s_lit = true;
  lv_refr_now(nullptr);
  if (s_hw.backlight) s_hw.backlight(s_dimmed ? 28 : 255);
}

// Pump LVGL (and the servers once they exist) for a while: keeps screens drawn
// during blocking steps.
void pump(uint32_t ms) {
  const uint32_t t0 = millis();
  do { lv_timer_handler(); lightAfterFirstFrame(); delay(5); } while (millis() - t0 < ms);
}

// A centred message: line, accent line (e.g. the network), optional small line.
lv_obj_t* buildMessage(const char* l1, const char* accent = nullptr, const char* l3 = nullptr,
                       Screen kind = Screen::Message) {
  lv_obj_t* r = newScreen(kind);
  lv_obj_t* c = draw::obj(r, 20, 40, SCR_W - 40, 130);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(c, 6, 0);
  const char* lines[3] = {l1, accent, l3};
  for (int i = 0; i < 3; i++) {
    if (!lines[i]) continue;
    lv_obj_t* l = label(c, lines[i], i == 2 ? &fredoka_12 : &fredoka_14, i == 1 ? ACCENT : 0xFFFF);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(l, SCR_W - 40);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  }
  return r;
}

void stopPortal() {
  if (s_dns) { s_dns->stop(); delete s_dns; s_dns = nullptr; }
  if (s_server) { s_server->stop(); delete s_server; s_server = nullptr; }
  WiFi.softAPdisconnect(true);
  logHeap("portal stopped");
}

// D6 step 5: "Fix Wi-Fi" reopens setup (first time: the NVS flag does it; settings:
// the boot intent). "Continue without Wi-Fi" completes the settings as saved.
[[noreturn]] void fixWifi() {
  Serial.println("[setup] fix Wi-Fi");
  restartInto(settings::complete() ? Intent::Settings : Intent::None);
}
[[noreturn]] void continueOffline() {
  settings::setComplete(true);
  Serial.println("[setup] continue without Wi-Fi");
  restartInto(Intent::None);
}
void onFix(lv_event_t*) { fixWifi(); }
void onOffline(lv_event_t*) { continueOffline(); }

// D6 steps 2-5: the AP is gone; join the home Wi-Fi in STA mode (15 s), sync the
// time with the saved rule (8 s), then restart into the pet or offer the choices.
// Takes the credentials as arguments, so a debug key can check a wrong password
// without storing it.
void runCheck(const char* ssid, const char* pass, const char* tz) {
  s_phase = Phase::Checking;
  buildMessage(tr(TextId::SetupJoining), ssid);
  pump(50);
  stopPortal();
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);
  Serial.println("[setup] check: joining ...");
  const uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) pump(100);
  const bool joined = WiFi.status() == WL_CONNECTED;
  bool synced = false;
  struct tm ti = {};
  if (joined) {
    Serial.printf("[setup] check: joined after %u ms, syncing NTP\n", (unsigned)(millis() - t0));
    logHeap("check joined");
    configTzTime(tz && *tz ? tz : setup_rules::BRUSSELS_TZ, "pool.ntp.org", "time.nist.gov");
    const uint32_t t1 = millis();
    while (!(synced = getLocalTime(&ti, 10)) && millis() - t1 < 8000) pump(200);
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  if (joined) {
    // The network works: that is what the check is for. The time is shown when NTP answered.
    char when[24] = "";
    if (synced) snprintf(when, sizeof(when), "%s %02d:%02d", tr(TextId::SetupTimeIs), ti.tm_hour, ti.tm_min);
    Serial.printf("[setup] check: OK, time %s\n", synced ? when : "unknown");
    buildMessage(tr(TextId::SetupConnected), synced ? when : nullptr);
    settings::setComplete(true);
    pump(3000);
    restartInto(Intent::None);
  }
  Serial.printf("[setup] check: FAILED (status %d)\n", (int)WiFi.status());
  lv_obj_t* r = buildMessage(tr(TextId::SetupFailed), ssid, tr(TextId::SetupFailHint), Screen::Failed);
  button(r, 10, 178, 145, 52, tr(TextId::SetupFix), onFix, nullptr);
  button(r, 165, 178, 145, 52, tr(TextId::SetupOffline), onOffline, nullptr);
  s_phase = Phase::Failed;
  logHeap("check failed");
}

// portal::Context::onSaved: runs inside handleClient(), so only latch it; the loop
// tears the portal down once the reply has left (~1 s).
void onSaved(bool check) {
  s_saveCheck = check;
  s_saveAt = millis() + 1000;
  if (!s_saveAt) s_saveAt = 1;
}

void finishSave() {
  const setup_rules::SetupValues& v = settings::values();
  if (s_saveCheck) { runCheck(v.ssid, v.pass, v.tzPosix); return; }
  stopPortal();
  buildMessage(tr(TextId::SetupSaved));
  pump(1500);
  restartInto(Intent::None);
}

void touchRead(lv_indev_t*, lv_indev_data_t* d) {
  static int x = 0, y = 0;
  const bool down = s_hw.touchPoint(x, y);
  s_touchDown = down;
  if (down) activity();
  d->point.x = x;
  d->point.y = y;
  d->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void pollStations() {
  static uint32_t next = 0;
  const uint32_t now = millis();
  if ((int32_t)(now - next) < 0) return;
  next = now + 500;
  const int n = WiFi.softAPgetStationNum();
  if (s_phase != Phase::Portal) return;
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
    // D6 check without a phone: c = the stored network (as after a Save), x = a wrong
    // password (RAM only, nothing stored); then f = Fix Wi-Fi, o = Continue without Wi-Fi.
    else if (c == 'c' && s_phase == Phase::Portal && s_server) { const auto& v = settings::values(); runCheck(v.ssid, v.pass, v.tzPosix); }
    else if (c == 'x' && s_phase == Phase::Portal && s_server) { const auto& v = settings::values(); runCheck(v.ssid, "not-the-password-0", v.tzPosix); }
    else if (c == 'f' && s_phase == Phase::Failed) fixWifi();
    else if (c == 'o' && s_phase == Phase::Failed) continueOffline();
    else if (c == 'l' && s_phase == Phase::Portal && s_server) openLaterConfirm();
    else if (c == 'y' && s_confirm) later();
    else if (c == 'C' && s_confirm) closeConfirm();
    else if (grownups::debugKey(c)) {}        // T virtual BOOT, C cancel the erase screen
    else if (c == 'b' && !s_firstTime) { Serial.println("[setup] DEBUG_KEYS b: back to my pet"); restartInto(Intent::None); }
    else if (c == 'i') { s_idleLimit = 60000; Serial.println("[setup] DEBUG_KEYS i: settings timeout 60 s"); }
    // D14 without a phone: as a settings-mode Save of the unchanged values with holiday
    // mode ticked (flag set, no Wi-Fi check, restart into the pet).
    else if (c == 'Z' && !s_firstTime && s_phase == Phase::Portal && s_server) {
      settings::setHolidayPending(true);
      Serial.println("[setup] DEBUG_KEYS Z: saved with holiday mode");
      onSaved(false);
    }
    else if (c == 'u') { settings::setComplete(false); Serial.println("[setup] DEBUG_KEYS u: complete cleared"); Serial.flush(); esp_restart(); }
    else if (c == 'X') { settings::forget(); Serial.flush(); esp_restart(); }
    else if (c == 'q') { Serial.println("[setup] DEBUG_KEYS q: restart"); Serial.flush(); esp_restart(); }
  }
#endif
}

// Called every loop pass: BOOT button, backlight dim, settings-mode timeout.
void housekeeping() {
  grownups::poll(millis(), s_touchDown);
  if (grownups::buttonDown()) activity();
  const uint32_t now = millis();                  // after activity(): never older than s_lastActivity
  if (!s_dimmed && now - s_lastActivity >= DIM_AFTER_MS) {
    s_dimmed = true;
    if (s_hw.backlight) s_hw.backlight(28);
    Serial.println("[setup] idle 2 min: backlight dimmed");
  }
  if (!s_firstTime && s_phase == Phase::Portal && !s_saveAt && now - s_lastActivity >= s_idleLimit) {
    Serial.printf("[setup] settings mode idle %lu s: back to the pet, nothing changed\n", (unsigned long)(s_idleLimit / 1000));
    restartInto(Intent::None);
  }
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

// D1/4.2: Later = complete with the compiled defaults, no Wi-Fi, the chosen language.
void later() {
  setup_rules::SetupValues v = setup_rules::emptyValues();
  v.lang = language() == Lang::EN ? UI_LANG_EN : UI_LANG_NL;
  settings::save(v);
  settings::setComplete(true);
  Serial.println("[setup] later: completed with the defaults, no Wi-Fi");
  restartInto(Intent::None);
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

void run(const Hooks& hw, bool firstTime, bool askLanguage) {
  s_hw = hw;
  s_askLanguage = firstTime && askLanguage;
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

  grownups::begin({nullptr, settings::factoryReset});      // BOOT: hint + erase screen; settings release = nothing here
  activity();
  if (s_askLanguage) {
    buildLanguageScreen();
    logHeap("screen");
    while (!s_nextTapped) { serialKeys(); housekeeping(); pump(5); }
    Serial.printf("[setup] language chosen: %s\n", language() == Lang::EN ? "EN" : "NL");
  } else {
    logHeap("screen");
  }
  openPortal();

  for (;;) {
    if (s_dns) s_dns->processNextRequest();
    if (s_server) s_server->handleClient();
    pollStations();
    if (s_rescanAt && (int32_t)(millis() - s_rescanAt) >= 0) { s_rescanAt = 0; if (s_phase == Phase::Portal) rescan(); }
    if (s_saveAt && (int32_t)(millis() - s_saveAt) >= 0) { s_saveAt = 0; finishSave(); }
    serialKeys();
    housekeeping();
    lv_timer_handler();
    lightAfterFirstFrame();
    delay(5);
  }
}

}  // namespace setupmode
