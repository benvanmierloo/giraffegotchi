// Power-saving hardware spike (openspec change power-saving, tasks 1.2 / 1.3).
// THROWAWAY: never part of src/. Serial-driven; see README.md for the commands and
// drive.py for the unattended host driver. Every line the spike prints starts "[spike]".
#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <WiFi.h>
#include <sys/time.h>
#include <time.h>
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "soc/gpio_struct.h"

#define SPIKE_BUILD "power-sleep spike v1 " __DATE__ " " __TIME__

static const int PIN_BL = 21;                 // backlight (LEDC PWM in the firmware)
static const int PIN_BOOT = 0;                // BOOT button (and the auto-reset circuit's IO0)
static const int PIN_TIRQ = 36;               // XPT2046 PENIRQ
static const int LED_PINS[3] = {4, 16, 17};   // RGB LED, active low

#define XPT2046_MOSI 32
#define XPT2046_MISO 39
#define XPT2046_CLK 25
#define XPT2046_CS 33

TFT_eSPI tft;
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen ts(XPT2046_CS, PIN_TIRQ);

// --- restart marker (RTC_NOINIT: survives esp_restart, garbage after power-on) ---
static const uint32_t MARK_MAGIC = 0x5ED1EEF5;
enum MarkReason : uint32_t { MARK_NTP = 1, MARK_QUIET = 2, MARK_CHAIN = 3 };
struct Marker {
  uint32_t magic;
  uint32_t reason;
  int64_t utcUs;      // gettimeofday at the restart call
  int64_t timerUs;    // esp_timer at the restart call (uptime of the old boot)
};
RTC_NOINIT_ATTR static Marker g_mark;
RTC_NOINIT_ATTR static uint32_t g_bootMagic, g_bootCount;

static bool s_quietBoot = false;
static bool s_ledcAttached = false;

// ------------------------------------------------------------------ helpers
static int64_t utcUs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (int64_t)tv.tv_sec * 1000000LL + tv.tv_usec;
}

static const char* resetName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "POWERON";
    case ESP_RST_EXT: return "EXT";
    case ESP_RST_SW: return "SW(esp_restart)";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    default: return "OTHER";
  }
}

static const char* causeName(esp_sleep_wakeup_cause_t c) {
  switch (c) {
    case ESP_SLEEP_WAKEUP_TIMER: return "timer";
    case ESP_SLEEP_WAKEUP_GPIO: return "gpio";
    case ESP_SLEEP_WAKEUP_EXT0: return "ext0";
    case ESP_SLEEP_WAKEUP_EXT1: return "ext1";
    case ESP_SLEEP_WAKEUP_UNDEFINED: return "undefined";
    default: return "other";
  }
}

static void backlight(uint8_t duty) {
  if (!s_ledcAttached) {
    ledcAttach(PIN_BL, 5000, 8);
    s_ledcAttached = true;
  }
  ledcWrite(PIN_BL, duty);
  Serial.printf("[spike] backlight %u (ledc)\n", duty);
}

// D5 fallback: detach LEDC and drive the pin low as a plain GPIO.
static void backlightDetachLow() {
  if (s_ledcAttached) {
    ledcWrite(PIN_BL, 0);
    ledcDetach(PIN_BL);
    s_ledcAttached = false;
  }
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, LOW);
  Serial.println("[spike] backlight 0 (ledc detached, GPIO21 driven low)");
}

static void panelSleep() {
  tft.writecommand(0x28);   // DISPOFF
  tft.writecommand(0x10);   // SLPIN
  delay(5);
}
static void panelWake() {
  tft.writecommand(0x11);   // SLPOUT
  delay(120);
  tft.writecommand(0x29);   // DISPON
}

static void screenText(const char* l1, const char* l2 = "", uint16_t bg = TFT_NAVY) {
  tft.fillScreen(bg);
  tft.setTextColor(TFT_WHITE, bg);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(l1, 160, 100, 4);
  tft.drawString(l2, 160, 140, 2);
}

static void dumpPin(int pin, const char* tag) {
  Serial.printf("[spike] reg gpio%d %-22s int_type=%u int_ena=0x%02x wakeup_enable=%u level=%d\n", pin, tag,
                (unsigned)GPIO.pin[pin].int_type, (unsigned)GPIO.pin[pin].int_ena,
                (unsigned)GPIO.pin[pin].wakeup_enable, gpio_get_level((gpio_num_t)pin));
}

// Arm the light-sleep wake sources of design D6. guard36: disable the touch pin's CPU interrupt
// first, so gpio_wakeup_enable's LOW_LEVEL type cannot storm the library's ISR.
static void armWake(uint32_t timerMs, bool guard36, bool arm0 = true) {
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  if (guard36) gpio_intr_disable((gpio_num_t)PIN_TIRQ);
  gpio_wakeup_enable((gpio_num_t)PIN_TIRQ, GPIO_INTR_LOW_LEVEL);
  if (arm0) gpio_wakeup_enable((gpio_num_t)PIN_BOOT, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  if (timerMs) esp_sleep_enable_timer_wakeup((uint64_t)timerMs * 1000ULL);
}

// After the wake: restore the library's FALLING interrupt on GPIO36 (gpio_wakeup_disable does NOT
// restore the type; it only clears wakeup_enable).
static void disarmWake() {
  gpio_wakeup_disable((gpio_num_t)PIN_TIRQ);
  gpio_wakeup_disable((gpio_num_t)PIN_BOOT);
  gpio_set_intr_type((gpio_num_t)PIN_BOOT, GPIO_INTR_DISABLE);
  gpio_set_intr_type((gpio_num_t)PIN_TIRQ, GPIO_INTR_NEGEDGE);
  gpio_intr_enable((gpio_num_t)PIN_TIRQ);
}

struct SleepResult {
  esp_sleep_wakeup_cause_t cause;
  esp_err_t err;
  uint32_t ms0, ms1;
  int64_t t0, t1, u0, u1;
  int lvl36, lvl0;   // read right after the wake, before anything else
};

static SleepResult lightSleep() {
  SleepResult r;
  Serial.flush();
  r.ms0 = millis();
  r.t0 = esp_timer_get_time();
  r.u0 = utcUs();
  r.err = esp_light_sleep_start();
  r.lvl36 = gpio_get_level((gpio_num_t)PIN_TIRQ);
  r.lvl0 = gpio_get_level((gpio_num_t)PIN_BOOT);
  r.ms1 = millis();
  r.t1 = esp_timer_get_time();
  r.u1 = utcUs();
  r.cause = esp_sleep_get_wakeup_cause();
  return r;
}

static void printSleep(const char* tag, int n, const SleepResult& r) {
  Serial.printf("[spike] %s #%d wake=%s err=%d millis %lu->%lu (+%lu ms) esp_timer +%lld us utc +%lld us "
                "io36=%d io0=%d up=%lu\n",
                tag, n, causeName(r.cause), (int)r.err, (unsigned long)r.ms0, (unsigned long)r.ms1,
                (unsigned long)(r.ms1 - r.ms0), (long long)(r.t1 - r.t0), (long long)(r.u1 - r.u0), r.lvl36,
                r.lvl0, (unsigned long)r.ms1);
}

static void prepDark(bool detachBl) {
  ts.touched();   // as the firmware's per-frame poll does: leaves isrWake false when nothing touches
  if (detachBl) backlightDetachLow();
  else backlight(0);
  panelSleep();
}
static void leaveDark(const char* l1, const char* l2) {
  panelWake();
  screenText(l1, l2);   // draw first, light after (D5)
  if (!s_ledcAttached) Serial.println("[spike] re-attaching LEDC");
  backlight(255);
}

static bool waitKey(uint32_t ms, char want) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    while (Serial.available()) {
      if (Serial.read() == want) return true;
    }
    delay(5);
  }
  return false;
}

// ------------------------------------------------------------------ 'p' pin monitor (DTR mapping)
static volatile uint32_t s_io0Edges = 0;
static void IRAM_ATTR io0EdgeIsr() { s_io0Edges++; }

static void cmdPins(uint32_t seconds) {
  Serial.printf("[spike] pins: monitoring io0/io36 for %lu s (prints on change)\n", (unsigned long)seconds);
  s_io0Edges = 0;
  attachInterrupt(PIN_BOOT, io0EdgeIsr, CHANGE);
  int last0 = -1, last36 = -1;
  uint32_t lastEdges = 0, t0 = millis(), lows = 0, samples = 0;
  while (millis() - t0 < seconds * 1000) {
    int a = digitalRead(PIN_BOOT), b = digitalRead(PIN_TIRQ);
    samples++;
    if (!a) lows++;
    uint32_t e = s_io0Edges;
    if (a != last0 || b != last36 || e != lastEdges) {
      Serial.printf("[spike] pins t=%lu io0=%d io36=%d io0_edges=%lu\n", (unsigned long)(millis() - t0), a, b,
                    (unsigned long)e);
      last0 = a;
      last36 = b;
      lastEdges = e;
    }
    delay(10);
  }
  detachInterrupt(PIN_BOOT);
  Serial.printf("[spike] pins done: io0 low in %lu/%lu samples, io0 edges %lu\n", (unsigned long)lows,
                (unsigned long)samples, (unsigned long)s_io0Edges);
}

// ------------------------------------------------------------------ 'g' GPIO0 proxy for the touch ISR
// GPIO0 stands in for GPIO36: same digital GPIO matrix, same gpio_wakeup_enable path, both RTC pads.
// A FALLING ISR is attached exactly as XPT2046_Touchscreen::begin() does for PENIRQ. The host
// (drive.py) pulls IO0 low through the auto-reset transistor (DTR) while the chip sleeps and holds it.
static volatile uint32_t s_proxyHits = 0;
static volatile bool s_proxyStorm = false;
static const uint32_t STORM_LIMIT = 20000;
static void IRAM_ATTR proxyIsr() {
  if (++s_proxyHits >= STORM_LIMIT && !s_proxyStorm) {
    s_proxyStorm = true;
    GPIO.pin[PIN_BOOT].int_type = 0;   // self-protection: stop a level-interrupt storm
  }
}

static void cmdProxy(int variant) {
  const bool guarded = variant == 2;
  Serial.printf("[spike] proxy g%d (%s): FALLING ISR on io0, wake LOW_LEVEL, timer 20 s\n", variant,
                guarded ? "guarded: intr_disable before sleep, restore NEGEDGE + intr_enable after"
                        : "naive: ISR left enabled");
  attachInterrupt(PIN_BOOT, proxyIsr, FALLING);
  s_proxyHits = 0;
  s_proxyStorm = false;
  dumpPin(PIN_BOOT, "attached FALLING");
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  if (guarded) gpio_intr_disable((gpio_num_t)PIN_BOOT);
  gpio_wakeup_enable((gpio_num_t)PIN_BOOT, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  esp_sleep_enable_timer_wakeup(20ULL * 1000000ULL);
  dumpPin(PIN_BOOT, "armed");
  Serial.println("[spike] proxy sleeping");
  SleepResult r = lightSleep();
  const uint32_t hitsAtWake = s_proxyHits;   // the ISR may already have run between wake and here
  printSleep("proxy", variant, r);
  Serial.printf("[spike] proxy hits right after wake=%lu storm=%d\n", (unsigned long)hitsAtWake, (int)s_proxyStorm);
  dumpPin(PIN_BOOT, "after wake");
  gpio_wakeup_disable((gpio_num_t)PIN_BOOT);
  dumpPin(PIN_BOOT, "after wakeup_disable");
  if (!s_proxyStorm) gpio_set_intr_type((gpio_num_t)PIN_BOOT, GPIO_INTR_NEGEDGE);
  if (guarded) gpio_intr_enable((gpio_num_t)PIN_BOOT);
  delay(1);
  const uint32_t hitsAfterRestore = s_proxyHits;
  dumpPin(PIN_BOOT, "after restore");
  Serial.printf("[spike] proxy hits after restore=%lu (an ISR here = a latched edge/level was delivered)\n",
                (unsigned long)hitsAfterRestore);
  // "Finger held": the host keeps IO0 low for a while. Show the loop is alive and count ISR hits.
  uint32_t loops = 0, lowSamples = 0, t0 = millis();
  while (millis() - t0 < 1500) {
    loops++;
    if (!digitalRead(PIN_BOOT)) lowSamples++;
    delay(1);
  }
  Serial.printf("[spike] proxy held-phase 1500 ms: loops=%lu io0_low_samples=%lu hits_total=%lu storm=%d\n",
                (unsigned long)loops, (unsigned long)lowSamples, (unsigned long)s_proxyHits, (int)s_proxyStorm);
  detachInterrupt(PIN_BOOT);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  Serial.printf("[spike] proxy g%d done\n", variant);
}

// ------------------------------------------------------------------ touch confirm (the group-4 recipe)
struct TouchConfirm {
  bool libFlagBefore;   // ts.isrWake as the library left it
  bool asIs;            // the first ts.touched() WITHOUT help
  bool forced;          // ts.isrWake = true; ts.touched()
  int z, x, y;
};
static TouchConfirm confirmTouch() {
  TouchConfirm c;
  c.libFlagBefore = ts.isrWake;
  c.asIs = ts.touched();
  if (!c.asIs) {
    ts.isrWake = true;   // public member; the edge happened while the ISR was disabled
    c.forced = ts.touched();
  } else {
    c.forced = true;
  }
  TS_Point p = ts.getPoint();
  c.z = p.z;
  c.x = p.x;
  c.y = p.y;
  return c;
}

// ------------------------------------------------------------------ 't' / 'T' timer cycles
static void cmdTimerCycles() {
  Serial.println("[spike] timer cycles: GPIO36 (guarded) + GPIO0 + timer armed, panel asleep, backlight 0");
  dumpPin(PIN_TIRQ, "idle (lib FALLING)");
  // What gpio_wakeup_enable does to the library's interrupt WITHOUT the guard (no sleep, no finger):
  gpio_wakeup_enable((gpio_num_t)PIN_TIRQ, GPIO_INTR_LOW_LEVEL);
  dumpPin(PIN_TIRQ, "naive wakeup_enable");
  gpio_wakeup_disable((gpio_num_t)PIN_TIRQ);
  dumpPin(PIN_TIRQ, "naive wakeup_disable");
  gpio_set_intr_type((gpio_num_t)PIN_TIRQ, GPIO_INTR_NEGEDGE);
  dumpPin(PIN_TIRQ, "restored NEGEDGE");
  prepDark(false);
  const uint32_t lens[] = {2000, 5000, 10000, 20000};
  int n = 0;
  for (uint32_t ms : lens) {
    n++;
    armWake(ms, true);
    if (n == 1) dumpPin(PIN_TIRQ, "guarded armed");
    Serial.printf("[spike] timer sleeping #%d for %lu ms\n", n, (unsigned long)ms);
    SleepResult r = lightSleep();
    if (n == 1) dumpPin(PIN_TIRQ, "guarded after wake");
    disarmWake();
    if (n == 1) dumpPin(PIN_TIRQ, "guarded restored");
    printSleep("timer", n, r);
    const long err = (long)(r.ms1 - r.ms0) - (long)ms;
    Serial.printf("[spike] timer #%d millis jump error vs requested: %ld ms; isrWake=%d\n", n, err, (int)ts.isrWake);
  }
  leaveDark("timer cycles done", "");
  Serial.println("[spike] timer cycles done");
}

static void cmdLongSleep(uint32_t seconds) {
  Serial.printf("[spike] long sleep %lu s (host measures the wall time between these two lines)\n",
                (unsigned long)seconds);
  prepDark(false);
  armWake(seconds * 1000, true);
  Serial.println("[spike] long sleeping");
  SleepResult r = lightSleep();
  disarmWake();
  printSleep("long", 1, r);
  leaveDark("long sleep done", "");
}

// ------------------------------------------------------------------ 'w' / 'W' touch-wake loop (human)
static void cmdTouchLoop(bool detachBl) {
  Serial.printf("[spike] touch-wake loop (%s): dark, tap to wake, BOOT to wake, timer 30 s; 'q' after a timer "
                "wake quits\n",
                detachBl ? "W: LEDC detached + GPIO21 low" : "w: LEDC duty 0");
  uint32_t nTouch = 0, nBoot = 0, nTimer = 0, nUnconf = 0, nAsIs = 0;
  for (int n = 1;; n++) {
    prepDark(detachBl);
    armWake(30000, true);
    Serial.printf("[spike] loop sleeping #%d\n", n);
    SleepResult r = lightSleep();
    disarmWake();
    printSleep("loop", n, r);
    if (r.cause == ESP_SLEEP_WAKEUP_TIMER) {
      nTimer++;
      Serial.printf("[spike] loop stats touch=%lu (as-is %lu) boot=%lu timer=%lu unconfirmed=%lu\n",
                    (unsigned long)nTouch, (unsigned long)nAsIs, (unsigned long)nBoot, (unsigned long)nTimer,
                    (unsigned long)nUnconf);
      if (waitKey(1500, 'q')) break;
      continue;
    }
    TouchConfirm c = confirmTouch();   // BEFORE the 120 ms panel wake
    const bool boot = r.lvl0 == 0 || digitalRead(PIN_BOOT) == 0;
    Serial.printf("[spike] loop confirm: lib_isrWake_before=%d first_touched_as_is=%d forced=%d z=%d x=%d y=%d "
                  "io36_at_wake=%d boot=%d\n",
                  (int)c.libFlagBefore, (int)c.asIs, (int)c.forced, c.z, c.x, c.y, r.lvl36, (int)boot);
    char l2[64];
    if (c.forced) {
      nTouch++;
      if (c.asIs) nAsIs++;
      snprintf(l2, sizeof l2, "touch wakes %lu  boot %lu  unconfirmed %lu", (unsigned long)nTouch,
               (unsigned long)nBoot, (unsigned long)nUnconf);
      leaveDark("TOUCH", l2);
      // Finger held: the loop must stay alive (no level-interrupt storm) and keep reading the press.
      uint32_t loops = 0, pressed = 0, t0 = millis(), relSince = 0;
      while (millis() - t0 < 5000) {
        loops++;
        const bool down = ts.touched();
        if (down) {
          pressed++;
          relSince = 0;
        } else if (!relSince) {
          relSince = millis();
        } else if (millis() - relSince >= 100) {
          break;   // released >= 100 ms (the D6 swallow rule)
        }
        delay(5);
      }
      Serial.printf("[spike] loop held-phase: %lu ms loops=%lu pressed_reads=%lu (alive = no storm)\n",
                    (unsigned long)(millis() - t0), (unsigned long)loops, (unsigned long)pressed);
    } else if (boot) {
      nBoot++;
      snprintf(l2, sizeof l2, "touch wakes %lu  boot %lu  unconfirmed %lu", (unsigned long)nTouch,
               (unsigned long)nBoot, (unsigned long)nUnconf);
      leaveDark("BOOT", l2);
      while (digitalRead(PIN_BOOT) == 0) delay(5);
    } else {
      nUnconf++;
      Serial.printf("[spike] loop UNCONFIRMED gpio wake (silent) count=%lu\n", (unsigned long)nUnconf);
      continue;   // stays dark
    }
    Serial.printf("[spike] loop stats touch=%lu (as-is %lu) boot=%lu timer=%lu unconfirmed=%lu\n",
                  (unsigned long)nTouch, (unsigned long)nAsIs, (unsigned long)nBoot, (unsigned long)nTimer,
                  (unsigned long)nUnconf);
    if (waitKey(2000, 'q')) break;
  }
  leaveDark("loop ended", "");
  Serial.println("[spike] touch-wake loop ended");
}

// ------------------------------------------------------------------ 'h' awake touch poll
static void cmdTouchPoll(uint32_t seconds) {
  Serial.printf("[spike] touch poll %lu s (awake; prints on change)\n", (unsigned long)seconds);
  int last = -1;
  uint32_t t0 = millis();
  while (millis() - t0 < seconds * 1000) {
    const bool d = ts.touched();
    if ((int)d != last) {
      TS_Point p = ts.getPoint();
      Serial.printf("[spike] touch %s z=%d x=%d y=%d io36=%d isrWake=%d\n", d ? "DOWN" : "up", p.z, p.x, p.y,
                    digitalRead(PIN_TIRQ), (int)ts.isrWake);
      last = d;
    }
    delay(10);
  }
  Serial.println("[spike] touch poll done");
}

// ------------------------------------------------------------------ 'n' NTP + restart
static void restartWith(MarkReason reason) {
  g_mark.magic = MARK_MAGIC;
  g_mark.reason = reason;
  g_mark.utcUs = utcUs();
  g_mark.timerUs = esp_timer_get_time();
  Serial.printf("[spike] restart now reason=%lu utc=%lld.%06lld uptime_us=%lld\n", (unsigned long)reason,
                (long long)(g_mark.utcUs / 1000000), (long long)(g_mark.utcUs % 1000000), (long long)g_mark.timerUs);
  Serial.flush();
  esp_restart();
}

static void cmdNtp() {
#if defined(SPIKE_WIFI_SSID) && defined(SPIKE_WIFI_PW)
  Serial.println("[spike] ntp: joining the .env network (name not printed) ...");
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(SPIKE_WIFI_SSID, SPIKE_WIFI_PW);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(200);
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[spike] ntp: WiFi connect FAILED");
    WiFi.mode(WIFI_OFF);
    return;
  }
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  t0 = millis();
  while (time(nullptr) < 1700000000 && millis() - t0 < 15000) delay(100);
  const time_t now = time(nullptr);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  if (now < 1700000000) {
    Serial.println("[spike] ntp: sync FAILED");
    return;
  }
  Serial.printf("[spike] ntp: synced utc=%lld (WiFi off)\n", (long long)now);
  delay(1000);   // let the clock run a little after the sync
  restartWith(MARK_NTP);
#else
  Serial.println("[spike] ntp: no SPIKE_WIFI_SSID/SPIKE_WIFI_PW (no .env at the repo root)");
#endif
}

// ------------------------------------------------------------------ 'd' deep sleep (meter comparison)
static void cmdDeep(uint32_t seconds) {
  Serial.printf("[spike] deep sleep %lu s: backlight held low, panel asleep, wake on touch (ext0 io36) or timer\n",
                (unsigned long)seconds);
  panelSleep();
  backlightDetachLow();
  gpio_hold_en((gpio_num_t)PIN_BL);
  for (int p : LED_PINS) gpio_hold_en((gpio_num_t)p);
  digitalWrite(TFT_CS, HIGH);
  gpio_hold_en((gpio_num_t)TFT_CS);
  gpio_hold_en((gpio_num_t)XPT2046_CS);
  gpio_deep_sleep_hold_en();
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_TIRQ, 0);
  esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
  Serial.flush();
  esp_deep_sleep_start();
}

// ------------------------------------------------------------------ menu
static void menu() {
  Serial.println(
      "[spike] menu: p pins 20s | g1 proxy naive | g2 proxy guarded | t timer cycles | T/L long sleep 60/300s |\n"
      "[spike]       n NTP + restart (time across esp_restart) | v print time | w touch-wake loop (LEDC 0) |\n"
      "[spike]       W touch-wake loop (LEDC detached, pin low) | h touch poll 15s | d deep sleep 60s |\n"
      "[spike]       r quiet restart (backlight stays 0 for 10 s) | b bright idle | k dark idle (awake) | ? menu\n"
      "[spike] no key for 20 s after boot -> starts w (touch-wake loop)");
}

static void printTime(const char* tag) {
  const int64_t u = utcUs();
  Serial.printf("[spike] %s utc=%lld.%06lld uptime_ms=%lu\n", tag, (long long)(u / 1000000), (long long)(u % 1000000),
                (unsigned long)millis());
}

void setup() {
  pinMode(PIN_BL, OUTPUT);   // D8: backlight ownership, the very first statement
  digitalWrite(PIN_BL, LOW);
  const int64_t blLowUs = esp_timer_get_time();
  gpio_hold_dis((gpio_num_t)PIN_BL);   // a deep-sleep hold would otherwise keep the pad frozen
  for (int p : LED_PINS) gpio_hold_dis((gpio_num_t)p);
  gpio_hold_dis((gpio_num_t)TFT_CS);
  gpio_hold_dis((gpio_num_t)XPT2046_CS);
  gpio_deep_sleep_hold_dis();

  Serial.begin(115200);
  if (g_bootMagic != MARK_MAGIC) {
    g_bootMagic = MARK_MAGIC;
    g_bootCount = 0;
  }
  g_bootCount++;
  const esp_reset_reason_t rr = esp_reset_reason();
  Serial.printf("\n[spike] build %s\n", SPIKE_BUILD);
  Serial.printf("[spike] boot #%lu reset=%s wake_cause=%s gpio21_low_at_us=%lld (first statement of setup)\n",
                (unsigned long)g_bootCount, resetName(rr), causeName(esp_sleep_get_wakeup_cause()),
                (long long)blLowUs);

  // Time across the restart: read the clock BEFORE anything else (no WiFi on this boot).
  const int64_t nowUs = utcUs();
  const int64_t upUs = esp_timer_get_time();
  printTime("boot time");
  if (g_mark.magic == MARK_MAGIC) {
    const Marker m = g_mark;
    g_mark.magic = 0;
    const int64_t dUs = nowUs - m.utcUs;
    Serial.printf("[spike] time-across-restart reason=%lu before=%lld.%06lld after=%lld.%06lld delta_ms=%lld "
                  "(new uptime at read %lld us; old uptime %lld us) reset=%s plausible=%d\n",
                  (unsigned long)m.reason, (long long)(m.utcUs / 1000000), (long long)(m.utcUs % 1000000),
                  (long long)(nowUs / 1000000), (long long)(nowUs % 1000000), (long long)(dUs / 1000),
                  (long long)upUs, (long long)m.timerUs, resetName(rr),
                  (int)(nowUs / 1000000 > 1700000000 && nowUs >= m.utcUs));
    if (m.reason == MARK_QUIET) s_quietBoot = true;
    if (m.reason == MARK_NTP) {
      Serial.println("[spike] chaining a second restart WITHOUT NTP (does the time keep across two?)");
      delay(500);
      restartWith(MARK_CHAIN);
    }
  }

  for (int p : LED_PINS) {
    pinMode(p, OUTPUT);
    digitalWrite(p, HIGH);   // RGB LED off (active low)
  }
  Serial.println("[spike] RGB LED pins 4/16/17 driven high (off)");

  tft.init();
  tft.setRotation(1);
  screenText("power-sleep spike", s_quietBoot ? "quiet boot: backlight stays 0 for 10 s" : "see serial menu");
  touchSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  ts.begin(touchSPI);
  ts.setRotation(1);
  dumpPin(PIN_TIRQ, "after ts.begin");
  Serial.printf("[spike] first ts.touched()=%d (clears the library's initial isrWake=true) isrWake=%d\n",
                (int)ts.touched(), (int)ts.isrWake);

  if (s_quietBoot) {
    backlight(0);
    Serial.println("[spike] quiet boot: backlight 0 held 10 s (dark-room glow check)");
    delay(10000);
  }
  backlight(255);   // the one lighting point, after the first frame (D8)
  menu();
}

static void handle(char c) {
  switch (c) {
    case 'p': cmdPins(20); break;
    case 'g': {
      uint32_t t0 = millis();
      while (!Serial.available() && millis() - t0 < 1000) delay(1);
      const int v = Serial.available() ? Serial.read() - '0' : 1;
      cmdProxy(v == 2 ? 2 : 1);
      break;
    }
    case 't': cmdTimerCycles(); break;
    case 'T': cmdLongSleep(60); break;
    case 'L': cmdLongSleep(300); break;
    case 'n': cmdNtp(); break;
    case 'v': printTime("now"); break;
    case 'w': cmdTouchLoop(false); break;
    case 'W': cmdTouchLoop(true); break;
    case 'h': cmdTouchPoll(15); break;
    case 'd': cmdDeep(60); break;
    case 'r': restartWith(MARK_QUIET); break;
    case 'b': backlight(255); Serial.println("[spike] bright idle (awake, backlight 255)"); break;
    case 'k': prepDark(false); Serial.println("[spike] dark idle (awake, panel asleep, backlight 0); b to light"); break;
    case '?': menu(); break;
    default: break;
  }
}

void loop() {
  static bool anyKey = false;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n' || c == '\r' || c == ' ') continue;
    anyKey = true;
    handle(c);
  }
  if (!anyKey && millis() > 20000) {
    anyKey = true;
    Serial.println("[spike] no key: starting the touch-wake loop (w)");
    cmdTouchLoop(false);
  }
  delay(5);
}
