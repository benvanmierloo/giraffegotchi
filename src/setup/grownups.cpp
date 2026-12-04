#include "grownups.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <lvgl.h>
#include "../core/setup_rules.h"
#include "../core/text.h"
#include "../render/draw.h"

namespace grownups {
namespace {

const int BOOT_PIN = 0;
const uint32_t DEBOUNCE_MS = 50;
const uint32_t ERASE_HOLD_MS = 3000;     // the on-screen erase button must be held this long
const uint32_t ERASE_IDLE_MS = 30000;    // no touch on the erase screen -> it closes, nothing erased
const int SCR_W = 320, SCR_H = 240;
const uint16_t PANEL = 0x2104, BTN = 0x4208, RED = 0xC000;

Hooks s_hooks = {nullptr, nullptr};
bool s_begun = false;

// BOOT level, debounced
bool     s_virtual = false;               // DEBUG_KEYS 'T'
bool     s_candidate = false, s_stable = false;
uint32_t s_candAt = 0;
setup_rules::BootHold s_hold;

// overlays (exist only while open)
lv_obj_t* s_hint = nullptr;
lv_obj_t* s_hintCount = nullptr;
int       s_hintShown = -1;               // the countdown number on screen
lv_obj_t* s_confirm = nullptr;
lv_obj_t* s_erase = nullptr;
lv_obj_t* s_eraseBar = nullptr;
uint32_t  s_eraseHoldAt = 0;              // erase button pressed at (0 = not held)
uint32_t  s_eraseIdleAt = 0;              // last touch on the erase screen
bool      s_eraseHeld = false;

lv_obj_t* panel(uint16_t bg) {             // full-screen, absorbs taps on whatever is below
  lv_obj_t* p = draw::obj(lv_layer_top(), 0, 0, SCR_W, SCR_H);
  lv_obj_set_flag(p, LV_OBJ_FLAG_CLICKABLE, true);
  lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(p, draw::col(bg), 0);
  return p;
}

lv_obj_t* text(lv_obj_t* parent, const char* t, int w, const lv_font_t* f = &lv_font_montserrat_14) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, t);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, draw::col(0xFFFF), 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_width(l, w);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}

lv_obj_t* button(lv_obj_t* parent, int x, int y, int w, int h, uint16_t bg, const char* t) {
  lv_obj_t* b = draw::obj(parent, x, y, w, h);
  lv_obj_set_flag(b, LV_OBJ_FLAG_CLICKABLE, true);
  lv_obj_set_style_radius(b, 8, 0);
  lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(b, draw::col(bg), 0);
  lv_obj_center(text(b, t, w - 10));
  return b;
}

void logHeap(const char* tag) {
  Serial.printf("[heap] grownups %s: free=%u largest8bit=%u\n", tag, (unsigned)ESP.getFreeHeap(),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
}

// --- the hint (non-modal: the pet keeps running under it) ---
void closeHint() {
  if (!s_hint) return;
  lv_obj_delete(s_hint);
  s_hint = s_hintCount = nullptr;
  s_hintShown = -1;
}

void openHint() {
  if (s_hint || s_confirm || s_erase) return;
  s_hint = draw::obj(lv_layer_top(), 20, 8, SCR_W - 40, 58);
  lv_obj_set_style_radius(s_hint, 8, 0);
  lv_obj_set_style_bg_opa(s_hint, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(s_hint, draw::col(PANEL), 0);
  lv_obj_t* a = text(s_hint, tr(TextId::BootHintSettings), SCR_W - 50);
  lv_obj_align(a, LV_ALIGN_TOP_MID, 0, 6);
  s_hintCount = text(s_hint, "", SCR_W - 50, &lv_font_montserrat_12);
  lv_obj_align(s_hintCount, LV_ALIGN_TOP_MID, 0, 30);
  Serial.println("[boot] hint shown");
}

void updateHint(uint32_t now) {
  if (!s_hintCount) return;
  const uint32_t held = now - s_hold.since;
  const int left = held >= setup_rules::BOOT_ERASE_MS ? 0 : (int)((setup_rules::BOOT_ERASE_MS - held + 999) / 1000);
  if (left == s_hintShown) return;
  s_hintShown = left;
  char b[64];
  snprintf(b, sizeof(b), "%s (%d)", tr(TextId::BootHintErase), left);
  lv_label_set_text(s_hintCount, b);
}

// --- the settings confirm ---
void closeConfirm() {
  if (!s_confirm) return;
  lv_obj_delete_async(s_confirm);           // async: may be closed from one of its own buttons
  s_confirm = nullptr;
  Serial.println("[boot] settings confirm closed");
}

void confirmOpen() {
  Serial.println("[boot] settings confirm: open");
  if (s_hooks.openSettings) s_hooks.openSettings();   // restarts
  closeConfirm();
}
void onConfirmOpen(lv_event_t*) { confirmOpen(); }
void onConfirmCancel(lv_event_t*) { closeConfirm(); }

// --- the erase screen ---
void closeErase(const char* why) {
  if (!s_erase) return;
  lv_obj_delete_async(s_erase);
  s_erase = s_eraseBar = nullptr;
  s_eraseHoldAt = 0;
  s_eraseHeld = false;
  Serial.printf("[boot] erase screen closed (%s): nothing erased\n", why);
}

void onEraseHold(lv_event_t* e) {
  const lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_PRESSED) { s_eraseHeld = true; s_eraseHoldAt = millis(); if (!s_eraseHoldAt) s_eraseHoldAt = 1; }
  else { s_eraseHeld = false; s_eraseHoldAt = 0; if (s_eraseBar) lv_bar_set_value(s_eraseBar, 0, LV_ANIM_OFF); }
}
void onEraseCancel(lv_event_t*) { closeErase("cancel"); }

void openErase(uint32_t now) {
  closeHint();
  closeConfirm();
  if (s_erase) return;
  s_erase = panel(PANEL);
  lv_obj_t* t = text(s_erase, tr(TextId::EraseTitle), SCR_W - 40);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 18);
  lv_obj_t* i = text(s_erase, tr(TextId::EraseInfo), SCR_W - 40, &lv_font_montserrat_12);
  lv_obj_align(i, LV_ALIGN_TOP_MID, 0, 44);
  lv_obj_t* hold = button(s_erase, 40, 76, SCR_W - 80, 70, RED, tr(TextId::EraseHold));
  lv_obj_add_event_cb(hold, onEraseHold, LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(hold, onEraseHold, LV_EVENT_RELEASED, nullptr);
  lv_obj_add_event_cb(hold, onEraseHold, LV_EVENT_PRESS_LOST, nullptr);
  // D13 asks for a filling ring; LV_USE_ARC is off, so a bar under the button fills instead.
  s_eraseBar = lv_bar_create(s_erase);
  lv_obj_set_pos(s_eraseBar, 40, 152);
  lv_obj_set_size(s_eraseBar, SCR_W - 80, 10);
  lv_bar_set_range(s_eraseBar, 0, ERASE_HOLD_MS);
  lv_bar_set_value(s_eraseBar, 0, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(s_eraseBar, draw::col(BTN), LV_PART_MAIN);
  lv_obj_set_style_bg_color(s_eraseBar, draw::col(RED), LV_PART_INDICATOR);
  lv_obj_t* c = button(s_erase, 100, 178, 120, 44, BTN, tr(TextId::SetupCancel));
  lv_obj_add_event_cb(c, onEraseCancel, LV_EVENT_CLICKED, nullptr);
  s_eraseIdleAt = now;
  s_eraseHoldAt = 0;
  s_eraseHeld = false;
  Serial.println("[boot] erase screen");
  logHeap("erase screen");
}

void tickErase(uint32_t now, bool touchDown) {
  if (!s_erase) return;
  if (touchDown) s_eraseIdleAt = now;
  if (s_eraseHoldAt) {
    const uint32_t held = now - s_eraseHoldAt;
    lv_bar_set_value(s_eraseBar, held > ERASE_HOLD_MS ? ERASE_HOLD_MS : held, LV_ANIM_OFF);
    if (held >= ERASE_HOLD_MS) {
      s_eraseHoldAt = 0;
      Serial.println("[boot] erase confirmed (3 s hold)");
      if (s_hooks.erase) s_hooks.erase();   // does not return
      closeErase("no erase hook");
      return;
    }
  }
  if (!s_eraseHeld && now - s_eraseIdleAt >= ERASE_IDLE_MS) closeErase("30 s idle");
}

}  // namespace

void begin(const Hooks& h) {
  s_hooks = h;
  pinMode(BOOT_PIN, INPUT_PULLUP);
  s_begun = true;
  Serial.printf("[boot] BOOT button (GPIO0) level at start: %s\n", digitalRead(BOOT_PIN) == LOW ? "LOW (held?)" : "high");
}

void poll(uint32_t now, bool touchDown) {
  if (!s_begun) return;
  const bool level = digitalRead(BOOT_PIN) == LOW || s_virtual;
  if (level != s_candidate) { s_candidate = level; s_candAt = now; }
  if (s_stable != s_candidate && now - s_candAt >= DEBOUNCE_MS) s_stable = s_candidate;

  switch (setup_rules::bootHoldStep(s_hold, s_stable, now)) {
    case setup_rules::BootAct::Hint:     openHint(); break;
    case setup_rules::BootAct::Settings:
      closeHint();
      Serial.printf("[boot] released after %u ms\n", (unsigned)(now - s_hold.since));
      if (s_hooks.openSettings) openSettingsConfirm();
      else Serial.println("[boot] settings: already in setup mode");
      break;
    case setup_rules::BootAct::Erase:    openErase(now); break;
    case setup_rules::BootAct::Cancel:   closeHint(); break;
    case setup_rules::BootAct::None:     break;
  }
  if (s_hint && s_hold.down) updateHint(now);
  tickErase(now, touchDown);
}

bool modal() { return s_confirm || s_erase; }
bool buttonDown() { return s_stable; }

void openSettingsConfirm() {
  if (s_confirm || s_erase || !s_hooks.openSettings) return;
  closeHint();
  s_confirm = panel(PANEL);
  lv_obj_t* t = text(s_confirm, tr(TextId::GrownupsAsk), SCR_W - 60);
  lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 50);
  lv_obj_t* o = button(s_confirm, 40, 160, 110, 48, BTN, tr(TextId::GrownupsOpen));
  lv_obj_add_event_cb(o, onConfirmOpen, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* c = button(s_confirm, 170, 160, 110, 48, BTN, tr(TextId::SetupCancel));
  lv_obj_add_event_cb(c, onConfirmCancel, LV_EVENT_CLICKED, nullptr);
  Serial.println("[boot] settings confirm");
  logHeap("settings confirm");
}

#ifdef DEBUG_KEYS
bool debugKey(int c) {
  if (c == 'T') { s_virtual = !s_virtual; Serial.printf("[boot] DEBUG_KEYS T: virtual BOOT %s\n", s_virtual ? "down" : "up"); return true; }
  if (c == 'Y' && s_confirm) { confirmOpen(); return true; }
  if (c == 'E' && s_erase) { s_eraseHeld = true; s_eraseHoldAt = millis() - ERASE_HOLD_MS - 1; return true; }   // the 3 s hold, done
  if (c == 'C' && (s_confirm || s_erase)) { if (s_erase) closeErase("cancel"); else closeConfirm(); return true; }
  return false;
}
#endif

}  // namespace grownups
