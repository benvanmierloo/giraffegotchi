#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <WiFi.h>
#include <time.h>
#include <lvgl.h>
#include <esp_heap_caps.h>   // heap_caps_get_largest_free_block (heap logs)
#include "pet.h"
#include "ui.h"
#include "io/save.h"
#include "io/play_save.h"
#include "anim/engine.h"
#include "anim/pet_view.h"
#include "render/display.h"
#include "render/frame_prof.h"
#include "ui/namepad.h"
#include "rig/face_icon.h"   // picker tiles: each species' face from its parts
#include "core/care.h"
#include "core/power.h"
#include "core/setup_rules.h"
#include "care_config.h"
#include "io/settings.h"
#include "setup/setup_mode.h"
#include "setup/grownups.h"
#include "ui/theme.h"
#include "ui/actionbar.h"
#include "ui/icons.h"
#include "ui/hud.h"
#include "ui/fx.h"
#include "ui/decor.h"
#include "ui/egg.h"
#include "ui/gift.h"
#include "ui/bath.h"
#include "ui/bedtime.h"
#include "ui/playmenu.h"
#include "ui/gameshell.h"
#include "ui/catchgame.h"
#include "ui/memorygame.h"
#include "ui/pethit.h"
#include "core/play.h"
#include "play/tuning.h"
#include <esp_random.h>
#include <esp_sleep.h>     // light sleep (power-saving D5/D6)
#include <driver/gpio.h>
#include <esp_sntp.h>      // sntp_get_sync_status: a real NTP answer, not just a plausible kept clock
#include <esp_timer.h>     // esp_timer_get_time: the drift measure's monotonic clock
#include <sys/time.h>

// Developer seed values, injected from .env by tools/load_env.py (SEED_*; none in env:gift)
// and read only by devSeed() (first-time-setup D16). The running firmware reads settings::.
// Fallbacks: no network, Brussels time and sky.
#ifndef SEED_WIFI_SSID
#define SEED_WIFI_SSID ""
#endif
#ifndef SEED_WIFI_PW
#define SEED_WIFI_PW ""
#endif
#ifndef SEED_TZ
#define SEED_TZ "CET-1CEST,M3.5.0,M10.5.0/3"   // Europe/Brussels w/ DST
#endif
#ifndef SEED_LAT
#define SEED_LAT 50.85f
#endif
#ifndef SEED_LON
#define SEED_LON 4.35f
#endif

// TEMP: cycle all sky phases every few seconds, ignoring the real clock, so the
// day/night look can be verified without waiting for dusk. Set to 0 (then
// reflash) for normal time-driven behaviour.
#define DAYNIGHT_DEMO 0
#define DAYNIGHT_DEMO_MS 300   // ~29 s per simulated day at +15 min/step

// CYD resistive touch (XPT2046) on its own SPI bus
#define XPT2046_IRQ  36
#define XPT2046_MOSI 32
#define XPT2046_MISO 39
#define XPT2046_CLK  25
#define XPT2046_CS   33

// Raw touch calibration — per-unit tunable (raw XPT2046 values run ~200..3800).
static const int TS_MINX = 200, TS_MAXX = 3700;
static const int TS_MINY = 240, TS_MAXY = 3800;
static const int SCR_W = 320, SCR_H = 240;

TFT_eSPI tft = TFT_eSPI();
SPIClass touchSPI(VSPI);
XPT2046_Touchscreen ts(XPT2046_CS, XPT2046_IRQ);

Pet pet;
anim::Engine engine;   // data-driven animation engine (owns the emotion-base pose floor, AD-5/AD-12)

// The parts arena: ONE block made first thing at boot (least fragmented heap)
// and never reallocated. The pet rig copies the active species' everyday
// (RAM-tier) parts into it on every attach; tools/cut_parts.py fails a species
// whose RAM tier exceeds it. All pose writes go through pet_view.
static const size_t ARENA_BYTES = 72000;
static uint8_t*  s_arena = nullptr;
static bool      s_wasHome = true;   // last frame's presence == Home (pet visible)

extern "C" void lv_image_cache_drop(const void* src);   // not in LVGL 9.6's public headers

// The kick ball rotates every frame, so it draws from RAM: the active species'
// const ball (src/art/<sp>_props.c) is copied into this fixed buffer when a kick
// starts. Allocated once at boot; a kick never allocates.
static const int    BALL_PX = 80;                       // ball image size (the cut tool's [[prop]] ball)
static const size_t BALL_BYTES = BALL_PX * BALL_PX * 3; // RGB565A8: 19,200 B
static uint8_t*       s_ballBuf = nullptr;
static lv_image_dsc_t s_ballDsc = {};
static lv_obj_t*      s_ballImg = nullptr;
static bool           s_ballOk = false;

uint32_t lastTick = 0;
uint8_t  lastStats[4] = {255, 255, 255, 255};  // force first meter update
uint8_t  lastPoop = 255;                        // force first poop update

// LVGL assert (e.g. a draw-time malloc failure): log the heap, then reboot —
// a restart (state is saved every few seconds) beats a frozen screen. Marked as a crash in the power
// record, so inside the night it boots dark like a panic (power-saving D8).
static void powerRecMarkCrash();
extern "C" void lvAssertHook(void) {
  powerRecMarkCrash();
  Serial.printf("[lv-assert] free=%u largest8bit=%u minfree=%u — restarting\n", (unsigned)ESP.getFreeHeap(),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned)ESP.getMinFreeHeap());
  Serial.flush();
  esp_restart();
}

static void logHeap(const char* tag) {
  Serial.printf("[heap] %s: free=%u largest8bit=%u minfree=%u\n", tag, (unsigned)ESP.getFreeHeap(),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), (unsigned)ESP.getMinFreeHeap());
}

// Eating animation state (the food/glass objects live in anim/engine).
static const uint32_t EAT_TOTAL = EAT_DROP_MS + EAT_BITE_MS * EAT_BITES;  // consts from engine.h
EatAnim eat;

// Repaint the pet for the given emotion (through pet_view: decode or the rig).
static void updateGiraffe(Emotion e) { engine.forcePose(e); }

// Full scene repaint after a day/night phase flip (controls are separate objects).
static bool s_pickerOpen = false;

// --- counted books (books-tricks-wishes D2/D3) ---
// A BOOK tap records one pending read (only when none is pending, so a read counts at most once);
// it is judged when Pet's Reading ends. A swap and opening the picker drop it. The per-slot gap
// stamp is RAM only: after a reboot the first book counts at once.
struct PendingRead { bool pending = false; bool startedOk = false; bool ignoreGap = false; int8_t slot = -1; };
static PendingRead s_read;
static const int BOOK_SLOTS = 8;                // the registry's fixed capacity (as the save blobs)
static uint32_t s_lastBookMs[BOOK_SLOTS] = {};
static uint8_t  s_haveBook = 0;                 // bit per slot: s_lastBookMs is valid

// --- interaction mode (play-and-games D2) ---
// One mode at a time. Entering a mode first exits the current one; a species swap forces Normal;
// the picker opens only in Normal. Catch and Memory are "game modes": the care clock is frozen
// (D5) by advancing lastTick without feeding pet.update. The per-mode enter/exit hooks (bath
// sponge, blanket, menu, games) are added by their own groups inside modeExit/modeEnter.
enum class Mode : uint8_t { Normal, Bath, Bedtime, Menu, Catch, Memory };
static Mode s_mode = Mode::Normal;
static bool inGameMode() { return s_mode == Mode::Catch || s_mode == Mode::Memory; }
static Rect petBox() { return Rect{(int16_t)spriteX(), (int16_t)spriteY(), (int16_t)spriteW(), (int16_t)spriteH()}; }
#ifdef DEBUG_KEYS
static bool s_dbgMemSolve = false;   // DEBUG_KEYS 'j': solve the memory board (all pairs) on the next loop
#endif
static uint32_t s_modeIdleAt = 0;    // last touch in Bedtime / Menu / a game: the idle timeouts count from here
static bool     s_cdDown = false;       // a touch that started on the pet is down
static bool     s_cdSession = false;    // a rub session is open (down, or lifted inside the bridge)
static void onMenuChoice(playmenu::Choice c);
static void gameStart(Mode m);
static void gameFinish(Mode m);
static void modeExit(Mode m) {   // hide the mode's objects, restore the scene (filled in by groups 3-7)
  if (m == Mode::Bath) { bath::stop(); actionbar::setLatched(ui::BTN_CLEAN, false); }
  if (m == Mode::Bedtime) { bedtime::close(); actionbar::setLatched(ui::BTN_CTX, false); }
  if (m == Mode::Menu) playmenu::close();
  if (m == Mode::Catch || m == Mode::Memory) {   // the game shell: bring the care controls and the scenery back (D5)
    gameFinish(m);                               // stop the game, count the play, show the result
    gameshell::show(false);
    ui::setScenery(true);
    actionbar::setVisible(true);
    hud::setVisible(true);
    lastTick = millis();                         // decay resumes from here: nothing is charged retroactively
  }
}
static void modeEnter(Mode m) {  // show the mode's objects
  s_modeIdleAt = millis();
  if (m == Mode::Bath) {
    bath::start(millis(), petBox());
    actionbar::setLatched(ui::BTN_CLEAN, true);
    fx::say(&icon_soap, tr(TextId::PlayScrub));
  }
  if (m == Mode::Bedtime) {
    bedtime::open(millis(), petBox());
    actionbar::setLatched(ui::BTN_CTX, true);
  }
  if (m == Mode::Menu) playmenu::open(onMenuChoice);
  if (m == Mode::Catch || m == Mode::Memory) {   // the game shell (D5): the whole screen, the care clock frozen in loop()
    s_cdDown = s_cdSession = false;
    hud::setVisible(false);
    actionbar::setVisible(false);
    ui::setScenery(false);
    gameshell::show(true);
    gameStart(m);
    gameshell::raise();                          // the close control stays in front of the game's objects
  }
}
static void setMode(Mode m) {
  if (m == s_mode) return;
  modeExit(s_mode);
  s_mode = m;
  modeEnter(m);
  Serial.printf("[play] mode %u\n", (unsigned)m);
}
static void repaintScene() { ui::repaint(); }

// --- day/night cycle ---
static bool     s_timeSynced = false;
static int      s_lastYday   = -1;
static int      s_riseMin    = 6 * 60, s_setMin = 18 * 60;
static SkyPhase s_dayPhase   = PHASE_DAY;
// The ONE care schedule (school/bedtime/birthday/holidays). Compiled defaults from
// include/care_config.h; setup() replaces it with settings::schedule() at boot.
static care::Schedule s_schedule = care::defaultSchedule();

// --- the nightly time check's record and the dark boots (power-saving D8) ---
// RTC_NOINIT: survives esp_restart() (SW_CPU_RESET) and a panic reset, together with time() (spike 1.3);
// an EN reset or a power-up (POWERON) loses both, so the magic is only trusted after another reset.
// Written fresh at every boot: reason cleared, the last sync / last check / clock-retry count carried forward.
struct PowerBootRec {
  uint32_t magic;
  uint32_t reason;         // POWER_REC_TIME_CHECK: the restart was the nightly time check
  int64_t  utcBefore;      // time() just before that restart (a kept clock must not be older)
  int64_t  lastSyncUtc;    // the last real NTP sync on this chip (0 = none): the drift's "over H h", and
                           // the proof that a kept clock was once synced
  int64_t  lastCheckUtc;   // the last nightly check (0 = none): the once-a-night latch (care::timeCheckUtc)
  uint32_t clockRetries;   // clock retries made since power-on (the backoff; 0 again after a real sync)
  uint32_t untouchedMs;    // POWER_REC_CLOCK_RETRY: how long the pet was untouched (the offline nap goes on)
};
static const uint32_t POWER_REC_MAGIC       = 0x50574232;   // "PWB2" (PWB1 had no clock-retry fields)
static const uint32_t POWER_REC_TIME_CHECK  = 1;
static const uint32_t POWER_REC_CRASH       = 2;            // a software restart after an LVGL assert
static const uint32_t POWER_REC_CLOCK_RETRY = 3;            // the clock-unknown retry (a quiet restart to ask NTP again)
RTC_NOINIT_ATTR static PowerBootRec s_powerRec;
static void powerRecMarkCrash() { s_powerRec.reason = POWER_REC_CRASH; }   // (the magic is set at every boot)
enum class DarkBoot : uint8_t { None, TimeCheck, NightReset, ClockRetry };
static bool     s_swCrash     = false;            // this boot follows an LVGL-assert restart (ESP_RST_SW)
static DarkBoot s_darkBoot    = DarkBoot::None;   // this boot starts with the screen dark
static bool     s_recKept     = false;            // the record survived the reset (a software / panic reset)
static int64_t  s_utcBefore   = 0;
static int64_t  s_lastSyncUtc = 0;
static int64_t  s_lastCheckUtc = 0;
static uint32_t s_clockRetries = 0;               // clock retries made since power-on (record)
static bool     s_retryBoot    = false;           // this boot is a clock retry (its dark state may be skipped by POWER_NO_SLEEP)
static uint32_t s_retryUntouchedMs = 0;           // the untouched time carried over the retry restart

// First thing in setup(): read and re-arm the record.
static void takePowerRec() {
  const esp_reset_reason_t rr = esp_reset_reason();
  s_recKept = s_powerRec.magic == POWER_REC_MAGIC && rr != ESP_RST_POWERON;
  if (s_recKept) {
    s_lastSyncUtc  = s_powerRec.lastSyncUtc;
    s_lastCheckUtc = s_powerRec.lastCheckUtc;
    s_clockRetries = s_powerRec.clockRetries;
    if (rr == ESP_RST_SW && s_powerRec.reason == POWER_REC_TIME_CHECK) {
      s_darkBoot  = DarkBoot::TimeCheck;
      s_utcBefore = s_powerRec.utcBefore;
    }
    if (rr == ESP_RST_SW && s_powerRec.reason == POWER_REC_CLOCK_RETRY) {
      s_darkBoot  = DarkBoot::ClockRetry;
      s_retryBoot = true;
      s_retryUntouchedMs = s_powerRec.untouchedMs;
    }
    s_swCrash = rr == ESP_RST_SW && s_powerRec.reason == POWER_REC_CRASH;
  }
  s_powerRec = {POWER_REC_MAGIC, 0, 0, s_lastSyncUtc, s_lastCheckUtc, s_clockRetries, 0};
  Serial.printf("[power] boot: reset reason %d, record %s%s\n", (int)rr, s_recKept ? "kept" : "new",
                s_darkBoot == DarkBoot::TimeCheck ? ", nightly time check"
                : s_darkBoot == DarkBoot::ClockRetry ? ", clock retry" : "");
}

// One-shot clock set from the stored settings (first-time-setup 4.3): join the
// stored network (8 s cap lit, 10 s on a quiet boot), NTP-sync with the stored POSIX TZ, then drop WiFi —
// the ESP32 RTC keeps time after. Non-fatal; no network or a failure -> the
// clock-unknown rules, never setup mode or an error screen.
// After a software / panic reset the clock kept running (power-saving D8). It is waited out with a real
// NTP answer (sntp sync status: getLocalTime() alone would return at once on the kept clock, before NTP
// replies), the drift against it is logged, and when the sync fails a kept clock that this chip once
// synced (record) and that is not older than the restart counts as known: the nightly check without
// network keeps school and night.
static void syncTime() {
  const setup_rules::SetupValues& v = settings::values();
  const char* tz = settings::posixTz()[0] ? settings::posixTz() : setup_rules::BRUSSELS_TZ;
  setenv("TZ", tz, 1);           // also for a kept clock without a join: local time in the stored zone
  tzset();
  struct timeval kept0;
  gettimeofday(&kept0, nullptr);
  const int64_t mono0 = esp_timer_get_time();
  const bool keptOk = s_recKept && s_lastSyncUtc && kept0.tv_sec >= care::CATCHUP_MIN_VALID_UTC &&
                      kept0.tv_sec >= s_lastSyncUtc && kept0.tv_sec >= s_utcBefore;
  bool synced = false;
  bool join = v.ssid[0] != 0;
  if (!join) Serial.println("[daynight] no network stored: clock unknown");
#ifdef POWER_TEST_NTP_FAIL
  if (join && (s_darkBoot == DarkBoot::TimeCheck || s_darkBoot == DarkBoot::ClockRetry)) {   // developer only: the router-off stand-in
    Serial.println("[daynight] POWER_TEST_NTP_FAIL: join skipped (router-off stand-in)");
    join = false;
  }
#endif
  // A lit boot (power-on) shows a black screen while this runs, so it waits less: Wi-Fi 8 s + NTP 4 s
  // at most (was 10 + 8). A failure is not final: the clock retry asks again later, dark. The quiet
  // boots (nightly check, clock retry) keep the long waits: nobody is looking at them.
  const bool quiet = s_darkBoot == DarkBoot::TimeCheck || s_darkBoot == DarkBoot::ClockRetry;
  const uint32_t joinMs = quiet ? 10000 : 8000, ntpMs = quiet ? 8000 : 4000;
  if (join) {
    Serial.printf("[daynight] connecting to WiFi '%s' (tz %s) ...\n", v.ssid, tz);
    WiFi.persistent(false);        // the driver keeps no copy of the credentials (D15)
    WiFi.mode(WIFI_STA);
    WiFi.begin(v.ssid, v.pass);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < joinMs) delay(100);
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("[daynight] WiFi connected (%s), syncing NTP ...\n",
                    WiFi.localIP().toString().c_str());
      logHeap("wifi connected");
      configTzTime(tz, "pool.ntp.org", "time.nist.gov");
      const uint32_t t1 = millis();
      while (!(synced = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) && millis() - t1 < ntpMs) delay(20);
    } else {
      Serial.println("[daynight] WiFi connect FAILED");
    }
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }
  struct timeval now;
  gettimeofday(&now, nullptr);
  struct tm ti;
  localtime_r(&now.tv_sec, &ti);
  if (synced) {
    s_timeSynced = true;
    Serial.printf("[daynight] time = %04d-%02d-%02d %02d:%02d:%02d local\n",
                  ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
                  ti.tm_hour, ti.tm_min, ti.tm_sec);
    if (keptOk) {   // the kept clock vs NTP: (kept0 + elapsed) - now; + = the kept clock ran fast
      const int64_t keptUs = (int64_t)kept0.tv_sec * 1000000LL + kept0.tv_usec + (esp_timer_get_time() - mono0);
      const int64_t nowUs  = (int64_t)now.tv_sec * 1000000LL + now.tv_usec;
      Serial.printf("[power] clock drift %+.1f s over %.1f h\n", (double)(keptUs - nowUs) / 1e6,
                    (double)(now.tv_sec - s_lastSyncUtc) / 3600.0);
    }
    s_lastSyncUtc = now.tv_sec;
    s_powerRec.lastSyncUtc = s_lastSyncUtc;
    s_clockRetries = 0;                           // a real answer: the retry backoff starts over
    s_powerRec.clockRetries = 0;
  } else if (keptOk) {
    s_timeSynced = true;
    Serial.printf("[daynight] time sync failed: keeping the clock (%02d:%02d:%02d local, last sync %.1f h ago)\n",
                  ti.tm_hour, ti.tm_min, ti.tm_sec, (double)(now.tv_sec - s_lastSyncUtc) / 3600.0);
  } else {
    Serial.println("[daynight] time sync failed — staying in daytime");
  }
}

// UTC offset in minutes (DST included), derived by diffing local vs GMT for
// the current instant — this core's struct tm has no tm_gmtoff.
static int tzOffsetMinutes() {
  time_t now = time(nullptr);
  struct tm lt, gt;
  localtime_r(&now, &lt);
  gmtime_r(&now, &gt);
  int dayDiff = (lt.tm_year != gt.tm_year) ? (lt.tm_year > gt.tm_year ? 1 : -1)
                                           : (lt.tm_yday - gt.tm_yday);
  return dayDiff * 1440 + (lt.tm_hour * 60 + lt.tm_min) - (gt.tm_hour * 60 + gt.tm_min);
}

static const char* PHASE_NAME[8] = {
  "NIGHT", "DAWN", "SUNRISE", "MORNING", "DAY", "AFTERNOON", "SUNSET", "DUSK"};

#ifdef DEBUG_KEYS
static int s_dbgNight  = -1;  // DEBUG_KEYS: -1 follow the clock, 0 force day ('D'), 1 force night
static int s_dbgSchool = -1;  // DEBUG_KEYS: -1 follow the clock, 1 force school ('S' toggles 1/0)
static int s_dbgMin    = -1;  // DEBUG_KEYS 'M': -1 the real minute of day, else this one (10:00)
static int s_dbgDate   = -1;  // DEBUG_KEYS 'J': -1 the real date, else an index into DBG_DATES (the last = the birthday)
static const int DBG_DATES[][2] = {{1, 10}, {2, 5}, {4, 10}, {7, 4}, {10, 30}, {12, 24}, {1, 1}};
#endif

// Feed the wall-clock school window to the pet (D5). Without a known clock there
// is no school (D7). DEBUG_KEYS overrides win either way.
static int64_t lifeUtc();   // life clock (UTC 0 = unknown; LIFE_DEMO ignores the calendar), defined with lifeRefreshAll
static int lifeTz();
static void feedSchool(bool synced, uint32_t ymd, int wday, int nowMin) {
  bool school = synced && care::inSchool(s_schedule, ymd, wday, nowMin);
#ifdef DEBUG_KEYS
  if (s_dbgSchool >= 0) school = s_dbgSchool == 1;
#endif
  // Hatch day is a home day (hatch-and-grow D11b): no school for an egg, while naming is
  // pending, or for a baby on day 1 (applied after the debug override: an egg is never hidden).
  const life::LifeRec& lr = save::lifeRec(activeSpeciesIndex());
  if (school && life::schoolExempt(lr, life::currentDay(lr, lifeUtc(), lifeTz())))
    school = false;
  pet.setSchool(school);
}

// Feed the configured bedtime..wake window to the pet (D6). Without a known
// clock there is no night (D7: the offline nap replaces it). DEBUG_KEYS wins.
static void feedNight(bool synced, int nowMin) {
#ifdef DEBUG_KEYS
  if (s_dbgNight >= 0) { pet.setNight(s_dbgNight == 1); return; }
#endif
  if (synced) pet.setNight(care::inNight(s_schedule, nowMin));
}

// Recompute the phase from the clock; on a change restyle + repaint the scene.
static void updateDayNight(bool force) {
  if (!s_timeSynced) {
    feedSchool(false, 0, 0, 0);
    feedNight(false, 0);
    if (force) { setSkyPhase(PHASE_DAY); setCelestial(288, 52, true); }
    return;
  }
  struct tm ti;
  if (!getLocalTime(&ti, 50)) return;
  if (ti.tm_yday != s_lastYday) {            // new day → recompute sun times
    solarTimes(ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
               settings::lat(), settings::lon(), tzOffsetMinutes(), s_riseMin, s_setMin);
    s_lastYday = ti.tm_yday;
  }
  // Seasons / special days / birthday (candy-redesign D9): only with a known clock,
  // so an offline boot shows no decoration. Applied when the date changes.
  {
    static int s_decorKey = -1;
    int dm = ti.tm_mon + 1, dd = ti.tm_mday;
#ifdef DEBUG_KEYS
    if (s_dbgDate >= 0) {
      const int n = (int)(sizeof(DBG_DATES) / sizeof(DBG_DATES[0]));
      if (s_dbgDate < n) { dm = DBG_DATES[s_dbgDate][0]; dd = DBG_DATES[s_dbgDate][1]; }
      else { const char* nm; int bm, bd; if (decor::birthdayInfo(bm, bd, nm)) { dm = bm; dd = bd; } }
    }
#endif
    if (dm * 100 + dd != s_decorKey) { s_decorKey = dm * 100 + dd; decor::setDate(dm, dd); }
  }
  int nowMin = ti.tm_hour * 60 + ti.tm_min;
#ifdef DEBUG_KEYS
  if (s_dbgMin >= 0) nowMin = s_dbgMin;   // school/night only; the sky keeps the real time below
#endif

  // The pet's night is the configured bedtime..wake (not the sky's sunset).
  feedNight(true, nowMin);
  feedSchool(true, (uint32_t)(ti.tm_year + 1900) * 10000 + (ti.tm_mon + 1) * 100 + ti.tm_mday, ti.tm_wday, nowMin);

  const int skyMin = ti.tm_hour * 60 + ti.tm_min;
  int cx, cy; bool isSun;
  celestialPos(skyMin, s_riseMin, s_setMin, cx, cy, isSun);
  setCelestial(cx, cy, isSun);

  const SkyPhase p = skyPhaseFor(skyMin, s_riseMin, s_setMin);
  if (force || p != s_dayPhase) {
    Serial.printf("[daynight] now=%02d:%02d  sunrise=%02d:%02d sunset=%02d:%02d  phase=%s\n",
                  ti.tm_hour, ti.tm_min, s_riseMin / 60, s_riseMin % 60,
                  s_setMin / 60, s_setMin % 60, PHASE_NAME[p]);
    s_dayPhase = p;
    setSkyPhase(p);   // restyles + invalidates the scene
  }
}

// One-line care-state trace ([care]) for serial captures and the DEBUG_KEYS 'i' key.
static const char* PRESENCE_NAME[3] = {"home", "school", "grandma"};
static const char* EMO_NAME[] = {"happy", "hungry", "sad", "excited", "sleepy", "sick", "reading",
                                 "thirsty", "bored", "dirty", "grumpy"};
static void logCare(const char* tag) {
  const CareState c = pet.state();
  Serial.printf("[care] %s H%u T%u F%u C%u poop%u weight%u sick%u away%u cares%u zero%um sick%um "
                "night%u tucked%u missed%u at=%s emo=%s\n",
                tag, c.hunger, c.thirst, c.fun, c.hygiene, c.poop, c.weight, c.sick, c.away, c.sickCares,
                c.zeroMin, c.sickMin, pet.night(), c.tucked, c.missedBedtime,
                PRESENCE_NAME[(int)pet.presence()], EMO_NAME[(int)pet.emotion()]);
}

// The emotion the pet SHOWS: its own, or (DEBUG_KEYS 'e') a forced one to check
// every expression on the board. Care logic always uses pet.emotion().
#ifdef DEBUG_KEYS
static int s_dbgEmotion = -1;   // -1 = the pet's own; 'e' cycles 0..Grumpy, then back to -1
static bool s_dbgAway = false;  // 'a': hide the pet as if away (pet_view::setVisible)
#endif
// rub / tap state (the cuddle block further down: onPetEdge)
static play::TravelMeter s_cuddle;
static int      s_cdBeats = 0;          // awake beats this session (a sleeping pet's hearts do not count)
static uint32_t s_cdRelMs = 0;
static int      s_cdRelX = 0, s_cdRelY = 0;

static uint32_t s_happyUntil = 0;       // a cuddle lifts the mood to Happy until then (millis; 0 = off)
// power-saving D3: Dozing/Dimmed/Dark stage on a shown pet. It shows nothing: the pet keeps its real
// mood (only real sleep looks asleep); it only joins petAsleep(). Pet is never told.
static bool s_dozing = false;
static Emotion shownEmotion() {
#ifdef DEBUG_KEYS
  if (s_dbgEmotion >= 0) return (Emotion)s_dbgEmotion;
#endif
  // A cuddle lifts the mood to Happy for a moment (play-and-games 2.2), unless something bigger shows.
  if (s_happyUntil) {
    const Emotion e = pet.emotion();
    if (e != Emotion::Sick && e != Emotion::Sleepy && e != Emotion::Reading && e != Emotion::Excited) return Emotion::Happy;
    return e;
  }
  return pet.emotion();
}

// Boot catch-up (D8): the active pet lives through the time it was off, weighted
// by night/school and capped (care::catchUpWorldMs), then floored (Pet::catchUp).
// Persisted at once (fresh last-seen), so a quick reset can't re-apply the gap.
static uint32_t s_nappedUntil = 0;   // millis() until which "I napped..." shows (0 = off)
static void runCatchUp(int64_t lastSeenUtc, const char* tag) {
  if (!s_timeSynced) {
    Serial.printf("[care] catch-up %s: skipped (clock unknown)\n", tag);
    if (save::lastSeen() != 0) save::writeNow(pet);   // forget a stale last-seen now (no double-count later)
    return;
  }
  if (pet.presence() == Presence::Grandma) {
    Serial.printf("[care] catch-up %s: skipped (at grandma's)\n", tag);
    save::writeNow(pet);
    return;
  }
  const int64_t nowUtc = (int64_t)time(nullptr);
  const uint32_t worldMs = care::catchUpWorldMs(s_schedule, lastSeenUtc, nowUtc, tzOffsetMinutes());
  const bool valid = lastSeenUtc >= care::CATCHUP_MIN_VALID_UTC && lastSeenUtc < nowUtc;
  const int64_t gapS = valid ? nowUtc - lastSeenUtc : 0;
  pet.catchUp(worldMs);
  Serial.printf("[care] catch-up %s: last-seen %lld gap %llds -> world %lus\n", tag, (long long)lastSeenUtc,
                (long long)gapS, (unsigned long)(worldMs / 1000));
  if (gapS * 1000 >= (int64_t)care::CATCHUP_MSG_MIN_MS) {
    s_nappedUntil = millis() + care::CATCHUP_MSG_SHOW_MS;
    if (s_nappedUntil == 0) s_nappedUntil = 1;
    Serial.println("[care] napped message");
  }
  logCare("caught up");
  save::writeNow(pet);
}

// Life (hatch-and-grow D3/D5): recompute every hatched animal's stage from the clock
// (UTC epoch 0 = clock unknown -> the powered-on-minutes fallback). Raising a stage
// leaves a party pending (stage > celebrated); stages never go backwards.
// LIFE_DEMO (4.2): a day lasts 3 minutes. The calendar is ignored (UTC 0 = clock unknown), so
// the powered-on-minutes fallback runs the days; each real minute counts as 480 awake minutes.
#ifdef LIFE_DEMO
static const int LIFE_DEMO_MIN_PER_MIN = 1440 / 3;
static int64_t lifeUtc() { return 0; }
#else
static int64_t lifeUtc() { return s_timeSynced ? (int64_t)time(nullptr) : 0; }
#endif
static int lifeTz() { return lifeUtc() ? tzOffsetMinutes() : 0; }
static void updateAgeSlot();   // the top bar's age text (group 5)

// Stage care (hatch-and-grow D13): the ACTIVE animal's need rate follows its real stage. Called at boot
// (before the catch-up), on a swap, after a stage rise and at hatch. An egg / unstarted animal is x1.
static void applyNeedRate() {
  const life::LifeRec& r = save::lifeRec(activeSpeciesIndex());
  const uint16_t q8 = r.kind == (uint8_t)life::Kind::Hatched ? life::needRateQ8((life::Stage)r.stage) : 256;
  if (pet.stageRateQ8() != q8) Serial.printf("[life] need rate x%u/256\n", (unsigned)q8);
  pet.setStageRateQ8(q8);
}

static void lifeRefreshAll(const char* tag) {
  const int64_t nowUtc = lifeUtc();
  const int tz = lifeTz();
  for (int i = 0; i < speciesCount(); i++) {
    life::LifeRec& r = save::lifeRec(i);
    if (r.kind != (uint8_t)life::Kind::Hatched) continue;
    const uint8_t was = r.stage;
    const uint32_t epoch = r.hatchEpoch;
    life::refresh(r, nowUtc, tz);
    if (r.stage != was || r.hatchEpoch != epoch) save::markLifeDirty();   // a stage rose, or the clock was adopted
    if (r.stage != was)
      Serial.printf("[life] stage %s %s: %u -> %u (day %lu, party %s)\n", tag, speciesAt(i).name, was, r.stage,
                    (unsigned long)life::currentDay(r, nowUtc, tz), life::partyPending(r) ? "pending" : "no");
  }
  applyNeedRate();   // a stage may have risen for the active animal
}

// Once a minute: every hatched animal's powered-on minutes (the no-clock fallback), then the stage.
// `minutes` = whole minutes since the last count: 1 on a lit screen, the whole gap after a dark sleep
// (power-saving D7: the device is powered on while dark, so dark minutes count), 0 = only refresh
// the stage and the age (every dark wake pass, so a relit screen shows them current).
static void lifeMinuteTick(uint32_t minutes) {
#ifdef LIFE_DEMO
  minutes *= LIFE_DEMO_MIN_PER_MIN;
#endif
  for (int i = 0; minutes && i < speciesCount(); i++) {
    life::LifeRec& r = save::lifeRec(i);
    if (r.kind == (uint8_t)life::Kind::Hatched) {
      for (uint32_t k = 0; k < minutes && r.awakeMin < 0xFFFF; k++) life::tickAwake(r);   // saturating
      save::markLifeDirty();
    }
  }
  lifeRefreshAll("minute");
  updateAgeSlot();
}

static void startEat(uint32_t now, int kind) {
  eat.kind = kind;
  const Emotion e = shownEmotion();     // Excited after feed/drink
  if (e != engine.emotion()) updateGiraffe(e);
  eat.active = true;
  eat.start = now;
}

// Sleep + thought-bubble STATE + scheduling (the objects live in anim/engine).
SleepAnim slp;
static void startSleep(uint32_t now) { slp.active = true; slp.start = now; Serial.println("[sleep] start"); }
static void stopSleep() { slp.active = false; Serial.println("[sleep] stop"); }

// The thought bubble (books-tricks-wishes D8): a wish while a need is below 40, else a daydream while Happy.
static const uint32_t BUBBLE_ON_MS = 3800;     // each bubble shows this long
static const uint32_t WISH_GAP_MS  = 12000;    // quiet gap after a bubble before the next wish
static const uint32_t DREAM_GAP_MS = 20000;    // ... before the next daydream
BubbleAnim s_bubble;

// Play animations rotate through a list on each PLAY press. Butterfly & bubbles
// are universal; the KITE and KICK are SIGNATURE CAPABILITY HOOKS (AD-12/FR6) —
// they only cycle + run when the active descriptor declares CAP_KITE / CAP_KICK.
enum PlayKind { PLAY_BUTTERFLY, PLAY_BUBBLES, PLAY_KITE, PLAY_KICK, PLAY_KINDS };
static const uint32_t PLAY_MS[PLAY_KINDS] = {2200, 2400, 2600, 2400};

static bool playKindSupported(int kind) {
  if (kind == PLAY_KITE) return activeSpecies().caps & CAP_KITE;
  if (kind == PLAY_KICK) return activeSpecies().caps & CAP_KICK;
  return true;   // butterfly, bubbles — universal
}

static void reloadBall();
struct PlayAnim {
  bool active = false;
  uint32_t start = 0;
  int kind = 0;
  int nbx = -999, nby = -999;      // this frame's kick-ball centre
};
PlayAnim play_;
static int s_playKind = 0;         // advances each press so play varies
static int s_kickPose = -1;        // which pose is in the pose buffer (-1 none, 0 normal, 1 kick1, 2 kick2)

static void startPlay(uint32_t now) {
  int k = s_playKind;
  for (int i = 0; i < PLAY_KINDS && !playKindSupported(k); i++) k = (k + 1) % PLAY_KINDS;
  play_.kind  = k;
  s_playKind  = (k + 1) % PLAY_KINDS;
  play_.active = true;
  play_.start  = now;
  play_.nbx = play_.nby = -999;
  s_kickPose = -1;
  if (k == PLAY_KICK) reloadBall();   // the active species' ball into the RAM buffer
}

static void tickPlay(uint32_t now) {                  // expiry
  if (now - play_.start >= PLAY_MS[play_.kind]) play_.active = false;
}

// Kite: swoops side-to-side in the open upper-left sky at a fixed height (y32),
// clear of the meters above and the clouds below. A custom-draw object.
static const int KITE_Y = 32;
static lv_obj_t* s_kite = nullptr;
static int s_kiteTail = 0;
static void kiteDraw(lv_event_t* e) {
  DrawCtx dc = draw::ctx(e);
  lv_area_t a; lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
  drawKite(dc, a.x1 + 7, a.y1 + 6, s_kiteTail);
}
static void showKite(bool on, uint32_t t) {
  if (on) {
    const int x = 56 + (int)(20.0f * sinf(t / 360.0f));     // swoop x 36..76
    lv_obj_set_pos(s_kite, x - 7, KITE_Y - 6);
    const int tail = (int)(t / 200);
    if ((tail & 1) != (s_kiteTail & 1)) lv_obj_invalidate(s_kite);
    s_kiteTail = tail;
  }
  draw::show(s_kite, on);
}

// Kick (play kind #4): a beach ball rolls in from the right and the pet volleys
// it up-and-right. The kick poses go through the pose writer (the kick "owns" the
// pet while active); the ball is one rotating lv_image in front of everything.
static const int      KICK_BALL_R    = BALL_PX / 2;
static const int      KICK_CONTACT_X = 195;            // ball rest x (at the kicking foot)
static const int      KICK_REST_Y    = 150;            // ball center on the ground (190 - r)
static const uint32_t KICK_ROLL_END  = 600;            // ball has rolled in by here
static const uint32_t KICK_LAUNCH    = 1150;           // leg extends / ball launches

static void setKickPose(int pose) {
  if (pose == s_kickPose) return;
  pet_view::showSpecial(pose == 2 ? pet_view::Special::Kick2
                        : pose == 1 ? pet_view::Special::Kick1 : pet_view::Special::None,
                        shownEmotion());
  s_kickPose = pose;
}

static int kickPose(uint32_t t) {
  if (t < KICK_LAUNCH - 150) return 0;   // roll-in + the delay (normal pose)
  if (t < KICK_LAUNCH)       return 1;   // windup cock
  if (t < KICK_LAUNCH + 200) return 2;   // extend (ball launches at KICK_LAUNCH)
  if (t < KICK_LAUNCH + 400) return 1;   // recover
  return 0;                              // settle (ball flying off)
}

static void kickBallPos(uint32_t t, uint32_t T, int& bx, int& by) {
  if (t < KICK_ROLL_END) {                               // roll in along the ground
    const float p = (float)t / KICK_ROLL_END;
    bx = 305 + (int)((KICK_CONTACT_X - 305) * p);
    by = KICK_REST_Y;
  } else if (t < KICK_LAUNCH) {                           // rest at the foot
    bx = KICK_CONTACT_X; by = KICK_REST_Y;
  } else {                                                // volleyed up-and-right
    const float tt = (float)(t - KICK_LAUNCH) / (T - KICK_LAUNCH);
    bx = KICK_CONTACT_X + (int)(155.0f * tt);
    by = KICK_REST_Y - (int)(230.0f * tt) + (int)(120.0f * tt * tt);
  }
}

// Ball spins with horizontal travel so it looks like it's rolling.
static int kickBallAngle(int bx) { return (bx - 305) * 3; }

static void showBall(bool on) {
  on = on && s_ballOk && play_.nbx > -900;
  if (on) {
    lv_obj_set_pos(s_ballImg, play_.nbx - KICK_BALL_R, play_.nby - KICK_BALL_R);
    lv_image_set_rotation(s_ballImg, kickBallAngle(play_.nbx) * 10);   // 0.1° units
    pet_view::lookAt(play_.nbx, play_.nby, pet_view::LOOK_PROP);       // rig: eyes on the ball
  }
  draw::show(s_ballImg, on);
}

// Kick tick: expiry, the kick pose (sole pose writer while kicking), ball position.
static void tickKick(uint32_t now) {
  const uint32_t t = now - play_.start, T = PLAY_MS[PLAY_KICK];
  if (t >= T) {                              // done: restore the pet
    play_.active = false;
    play_.nbx = play_.nby = -999;
    s_kickPose = -1;
    updateGiraffe(shownEmotion());
    return;
  }
  setKickPose(kickPose(t));
  kickBallPos(t, T, play_.nbx, play_.nby);
}

// The pet's head for the speech bubble + particles (design D7): the rig's live
// head anchor, or the descriptor's "by the head" point (halfW 0) for a sprite animal.
static bool headForFx(int& x, int& y, int& halfW) {
  if (petHeadAnchor(x, y, halfW)) return true;
  const SpeciesAnchors& a = activeSpecies().anchors;
  x = a.sleepX0; y = a.sleepY0; halfW = 0;
  return pet_view::visible();
}

// Clean animation: sparkles twinkle over each poop slot as it is swept away
// (fx twinkles, fired by rewardFor); this only keeps the timing + the rig's gaze.
static const int POOP_PX[Pet::MAX_POOP] = {48, 48, 264, 264};
static const int POOP_PY[Pet::MAX_POOP] = {162, 186, 162, 186};
static const uint32_t CLEAN_MS = 600;
struct CleanAnim { bool active = false; uint32_t start = 0; uint8_t n = 0; };
CleanAnim cln;

static void startClean(uint32_t now, uint8_t n) { cln.active = true; cln.start = now; cln.n = n; }

static void tickClean(uint32_t now) {
  if (now - cln.start >= CLEAN_MS) cln.active = false;
  if (cln.active && cln.n) pet_view::lookAt(POOP_PX[0], POOP_PY[0], pet_view::LOOK_PROP);   // rig: watch the sweep
}

// The care reward (design D8): FEED/DRINK burst hearts at the mouth, PLAY bursts
// stars above the head, CLEAN twinkles over each swept poop (n = how many). Called
// from onButton and from the DEBUG_KEYS care keys, which bypass it.
enum class Reward : uint8_t { Feed, Drink, Play, Clean };
static void rewardFor(Reward r, uint8_t poops = 0) {
  switch (r) {
    case Reward::Feed:
    case Reward::Drink: {
      const SpeciesAnchors a = pet_view::anchors();
      fx::burst(fx::Particle::Heart, a.mouthX, a.mouthY - 6, 4, 36);
      break;
    }
    case Reward::Play: {
      int hx, hy, hw;
      headForFx(hx, hy, hw);
      fx::burst(fx::Particle::Star, hx, hy + 12, 4, 60);
      break;
    }
    case Reward::Clean:
      for (uint8_t i = 0; i < poops && i < Pet::MAX_POOP; i++)
        fx::burst(fx::Particle::Spark, POOP_PX[i], POOP_PY[i], poops > 2 ? 1 : 2, 16);
      break;
  }
}

// --- backlight + idle chain (power-saving D2-D4, D9) ---
// power::Idle (core) decides the stage; main applies it: doze = s_dozing (no look), dim = backlight 28 +
// LVGL refresh 200 ms + loop delay 20 ms. Every backlight write logs "[power] backlight N".
static const uint8_t  BL_FULL      = 255;
static const uint8_t  BL_DIM       = 28;       // ~11% — visibly dim, not off
static const uint32_t REFR_FULL_MS = 33, REFR_DIM_MS = 200;
static const uint32_t LOOP_FULL_MS = 5,  LOOP_DIM_MS = 20;
// (the build flag is POWER_NO_SLEEP, not NO_SLEEP: ESP-IDF's rtc.h has an enum constant NO_SLEEP, so -DNO_SLEEP breaks the build)
#ifdef POWER_NO_SLEEP
static const bool kNoSleep = true;             // developer build: the chain stops at Dimmed
#else
static const bool kNoSleep = false;            // Dark = panel asleep + ESP32 light sleep (D5)
#endif
static uint32_t s_lastInteract = 0;           // the clock-unknown nap (NAP_AFTER_MS) counts from here
static power::Idle s_idle;
static bool     s_dimmed       = false;       // the dim stage is applied (backlight, refresh rate, loop delay)
static uint32_t s_loopDelay    = LOOP_FULL_MS;
static bool     s_nameHeld     = false;       // the naming keypad was closed by the idle chain: reopen on activity

static bool     s_lightsOutPending = false;   // dim once the BED tap's finger lifts
static bool     s_dark         = false;       // Dark is applied: panel asleep, backlight 0; loop() light-sleeps at its top
static bool     s_swallowTouch = false;       // the tap that woke a dark screen: LVGL sees RELEASED until a raw release (D6)

// The ONE backlight writer (D8): logs every write, so "no flash at boot" and "never lit at night"
// are checkable on the serial log. Lit only after a fresh frame (setup() end, leaveDark()).
static void backlight(uint8_t level) {
  Serial.printf("[power] backlight %u\n", (unsigned)level);
  ledcWrite(TFT_BL, level);                   // core 3+: ledc is pin-addressed
}
static void powerStep();                      // defined with the other power code, before touchRead
static void powerApply(power::Result r);
// Lights out at tuck-in (D6): the idle machine jumps to Dimmed (and goes dark after LIGHTS_OUT_DARK_MS in
// group 4); the next touch re-brightens via powerActivity().
static void lightsOut() {
  s_lightsOutPending = false;
  s_idle.lightsOut(millis());
  powerStep();
  Serial.println("[care] lights out");
}

// --- clock-unknown fallback (D7): nap after NAP_AFTER_MS untouched, wake on touch ---
#ifdef DEBUG_OFFLINE
static const uint32_t NAP_AFTER_MS = 20000;               // dev build: nap quickly to verify the fallback
#else
static const uint32_t NAP_AFTER_MS = care::NO_CLOCK_NAP_MS;
#endif

// --- runtime species swap (AD-13) ---
static int s_pendingSwap = -1;   // latched swap request (registry index); applied atop loop()

// Copy the ACTIVE species' const ball into the fixed RAM buffer. No ball art
// (or one that doesn't fit) -> no ball; the kick still plays.
static void reloadBall() {
  const lv_image_dsc_t* b = static_cast<const lv_image_dsc_t*>(activeSpecies().ball);
  s_ballOk = s_ballBuf && b && b->data && b->data_size <= BALL_BYTES;
  if (s_ballOk) {
    lv_image_cache_drop(&s_ballDsc);   // the buffer is rewritten: drop LVGL's cache, re-set the src
    memcpy(s_ballBuf, b->data, b->data_size);
    s_ballDsc = *b;
    s_ballDsc.data = s_ballBuf;
    lv_image_set_src(s_ballImg, &s_ballDsc);
  }
  Serial.printf("[ball] %s: %s\n", activeSpecies().name, s_ballOk ? "ok" : "none");
}

// --- the egg (hatch-and-grow D6) ---
// While the active animal is an Egg the egg screen replaces the pet, the controls and the
// meters; needs are frozen (pet.update is skipped in loop()) and the catch-up is skipped.
static bool     s_eggOn = false;        // the egg screen is up
static uint8_t  s_eggTaps = 0;          // presses since the last eggStep
static uint32_t s_eggRem = 0;           // eggStep's passive-warmth remainder (runtime only)
static uint32_t s_eggLast = 0;          // last eggStep time
static uint8_t  s_eggSavedW = 0;        // warmth at the last "dirty" mark
static const uint32_t EGG_STEP_MS = 250;   // one eggStep per EGG_TAP_GAP_MS: taps are counted at most that often

static life::LifeRec& activeLife() { return save::lifeRec(activeSpeciesIndex()); }

// Style from care (D10): one counter per care kind, capped per hour (mash-proof). Runtime-only caps,
// one per species slot. Counts only for a hatched baby/kid/teen (life::noteCare checks).
// Games (play-and-games 6-7): call careNote(life::CareKind::Play) when a round counted.
static const int CARE_SLOTS = 8;
static life::CareCap s_careCap[CARE_SLOTS];
static void careNote(life::CareKind k) {
  const int i = activeSpeciesIndex();
  if (i < 0 || i >= CARE_SLOTS || s_eggOn) return;
  if (life::noteCare(save::lifeRec(i), s_careCap[i], k, millis())) {
    save::markLifeDirty();
    const life::LifeRec& r = save::lifeRec(i);
    Serial.printf("[life] care %u -> sparkly %u sporty %u sleepy %u foodie %u\n", (unsigned)k, r.counters[0], r.counters[1],
                  r.counters[2], r.counters[3]);
  }
}

// Babies nap (D13): awake time counts only while the pet is up at home in the daytime; any touch or care
// action resets it and ends a nap. LIFE_DEMO shortens both periods 30x (a demo day is 3 min).
#ifdef LIFE_DEMO
static const uint32_t NAP_SCALE_DIV = 30;
#else
static const uint32_t NAP_SCALE_DIV = 1;
#endif
static uint32_t s_napAwakeMs = 0;   // awake ms toward the next nap
static uint32_t s_napEndMs   = 0;   // millis() when the running stage nap ends (0 = none)
static void wakeFromStageNap(const char* why) {
  s_napAwakeMs = 0;
  if (pet.stageNapping()) { pet.setStageNap(false); s_napEndMs = 0; Serial.printf("[life] nap over (%s)\n", why); }
}

// The favourite idle flourish of a grown-up (D10); s_dbgStyle (debug key 'r') overrides the style.
static int s_dbgStyle = -1;
static uint32_t s_nextFlourish = 0;
#ifdef LIFE_DEMO
static const uint32_t FLOURISH_EVERY_MS = 30000;
#else
static const uint32_t FLOURISH_EVERY_MS = 4 * 60000;
#endif

// The top bar's name slot: the child's given name once the pet is named, else the species' default.
static void refreshHudName() {
  const life::LifeRec& r = activeLife();
  hud::setName(life::named(r) ? r.name : activeSpecies().displayName);
}

// --- the naming keypad (hatch-and-grow D12) ---
// Opens for a hatched animal that has no name yet: ~2.3 s after hatching (the hatch banner plays on the
// baby first), at boot and after a swap (a power cut while naming, or a first-time pick). It is modal,
// like the picker: the scene is hidden and loop() returns early. It reopens until the name is saved.
static uint32_t s_nameAt = 0;                    // 0 = nothing pending; else the time the keypad may open
static const uint32_t NAME_AFTER_HATCH_MS = 2300, NAME_AFTER_BOOT_MS = 600;

static void scheduleNaming(uint32_t now, uint32_t delayMs) {
  const life::LifeRec& r = activeLife();
  if (r.kind != (uint8_t)life::Kind::Hatched || life::named(r)) return;
  s_nameAt = now + delayMs;
  if (!s_nameAt) s_nameAt = 1;
}

static void onNamed(const char* name) {
  life::LifeRec& r = activeLife();
  life::setName(r, name);
  save::markLifeDirty();
  save::writeLifeNow();
  refreshHudName();
  namepad::close();
  draw::show(ui::sceneRoot(), true);
  ui::repaint();
  Serial.printf("[life] named %s: %s\n", activeSpecies().name, r.name);
  logHeap("naming closed");
}

static void openNaming() {
  s_nameAt = 0;
  draw::show(ui::sceneRoot(), false);            // the scene is hidden while the keypad covers it
  namepad::open(activeSpecies().displayName, onNamed);   // pre-filled with the animal's default name
  logHeap("naming open");
}

static float s_bodyScale = 1.f;   // the pet's drawn size (life stage), for the catch zone (play D6)

// The rig's proportions for the active animal's CELEBRATED stage (the party tweens to the
// real stage later); an egg / unstarted animal is drawn at 1.0 (and hidden anyway).
static void applyStageProfile(uint32_t now) {
  const life::LifeRec& r = activeLife();
  const life::StageProfile p = life::stageProfile(r.kind == (uint8_t)life::Kind::Hatched ? (life::Stage)r.celebrated
                                                                                        : life::Stage::Egg);
  s_bodyScale = p.body;
  pet_view::setProportions(p.body, p.head, p.eyeBoost, 0, now);
  gift::wear(r.kind == (uint8_t)life::Kind::Hatched ? life::wornGift(r.gifts) : 0, now, false);
  updateAgeSlot();
}

// The top bar's age slot: "dag N" for a hatched animal, empty for an egg. No stage word: next to
// the name it does not fit the bar ("volwassen - dag 12" was clipped); the stage shows in its size.
static void updateAgeSlot() {
  const life::LifeRec& r = activeLife();
  if (r.kind != (uint8_t)life::Kind::Hatched) { hud::setAge(""); return; }
  char buf[24];
  snprintf(buf, sizeof(buf), tr(TextId::AgeFmt), (unsigned long)life::currentDay(r, lifeUtc(), lifeTz()));
  hud::setAge(buf);
}

// --- the growing-up party (hatch-and-grow D7) ---
// Gate: stage > celebrated, home, awake, nothing else going on, and a touch. Until it plays the
// rig stays at the celebrated stage's size (needs already follow the real stage). Sequence from
// the loop clock: confetti + banner, then the 600 ms size tween, then the gift pops on and the
// record is committed (celebrated = stage, gift bits for every skipped stage, saved). A power cut
// before the commit replays the whole party after boot.
struct Party { bool active = false; uint32_t t0 = 0; uint8_t phase = 0; uint8_t target = 0; };
static Party s_party;
static const uint32_t PARTY_TWEEN_AT = 500, PARTY_TWEEN_MS = 600, PARTY_GIFT_AT = 1200;
static bool headForFx(int& x, int& y, int& halfW);

static void startParty(uint32_t now) {
  life::LifeRec& r = activeLife();
  s_party = {true, now, 0, r.stage};
  static const TextId GREW[] = {TextId::GrewKid, TextId::GrewKid, TextId::GrewKid, TextId::GrewTeen, TextId::GrewAdult};
  char buf[48];
  snprintf(buf, sizeof(buf), tr(GREW[r.stage > 4 ? 4 : r.stage]), life::named(r) ? r.name : activeSpecies().displayName);
  int hx = 160, hy = 90, hw = 0;
  headForFx(hx, hy, hw);
  fx::burst(fx::Particle::Star, hx, hy, 6, 50);
  fx::burst(fx::Particle::Spark, hx, hy, 6, 60);
  fx::burst(fx::Particle::Heart, hx, hy + 20, 4, 50);
  fx::banner(buf, fx::Burst::Stars);
  Serial.printf("[life] party start: %s stage %u -> %u\n", activeSpecies().name, r.celebrated, r.stage);
}

static void tickParty(uint32_t now) {
  const uint32_t t = now - s_party.t0;
  life::LifeRec& r = activeLife();
  if (s_party.phase == 0 && t >= PARTY_TWEEN_AT) {
    s_party.phase = 1;
    const life::StageProfile p = life::stageProfile((life::Stage)s_party.target);
    s_bodyScale = p.body;
    pet_view::setProportions(p.body, p.head, p.eyeBoost, PARTY_TWEEN_MS, now);
  }
  if (s_party.phase == 1 && t >= PARTY_GIFT_AT) {
    const uint8_t earned = life::giftsEarned(r.celebrated, s_party.target, r.style);
    r.gifts |= earned;
    r.celebrated = s_party.target;
    s_party.active = false;
    gift::wear(life::wornGift(r.gifts), now, true);
    updateAgeSlot();
    save::markLifeDirty();
    save::writeLifeNow();
    Serial.printf("[life] party done: %s celebrated %u, gifts 0x%02X (+0x%02X)\n", activeSpecies().name, r.celebrated,
                  r.gifts, earned);
  }
}

static void onEggPress(lv_event_t*) {
  if (s_eggTaps < 255) s_eggTaps++;
  egg::wobble(millis());
}

static void enterEggScreen(uint32_t now) {
  s_eggOn = true;
  s_eggTaps = 0;
  s_eggRem = 0;
  s_eggLast = now;
  const life::LifeRec& r = activeLife();
  s_eggSavedW = r.warmth;
  eat.active = play_.active = cln.active = slp.active = s_bubble.active = false;
  fx::clear();
  gift::wear(0, now, false);
  updateAgeSlot();
  pet_view::setVisible(false);
  actionbar::setVisible(false);
  hud::setVisible(false);
  egg::setGround(GROUND_COLOR);
  egg::show(activeSpecies().egg, life::crackLevel(r.warmth));
  Serial.printf("[life] egg screen: %s warmth %u cracks %u\n", activeSpecies().name, r.warmth, life::crackLevel(r.warmth));
}

static void leaveEggScreen() {
  s_eggOn = false;
  egg::hide();
  actionbar::setVisible(true);
  hud::setVisible(true);
}

// Make the screen match the ACTIVE record: Unstarted becomes an Egg the first time the animal is
// active; an Egg shows the egg screen; a Hatched animal shows the pet at its stage's proportions.
static void syncEggScreen(uint32_t now) {
  life::LifeRec& r = activeLife();
  if (r.kind == (uint8_t)life::Kind::Unstarted) {
    life::clear(r, life::Kind::Egg);
    save::markLifeDirty();
    Serial.printf("[life] egg started: %s\n", activeSpecies().name);
  }
  if (r.kind == (uint8_t)life::Kind::Egg) {
    if (!s_eggOn) enterEggScreen(now);
    return;
  }
  if (s_eggOn) leaveEggScreen();
  applyStageProfile(now);
}

// The egg is full: burst open. Needs start full, the rig shows at baby proportions at once,
// and the record becomes a Hatched baby on day 1 (naming comes next, group 3).
static void hatchNow(uint32_t now) {
  life::LifeRec& r = activeLife();
  life::hatch(r, lifeUtc());
  pet.load(100, 100, 100, 100, 0);                 // a fresh baby: full needs, no poop
  applyNeedRate();                                 // babies' needs fall x1.5
  leaveEggScreen();
  s_wasHome = pet.presence() == Presence::Home;
  pet_view::setVisible(s_wasHome);
  applyStageProfile(now);
  engine.forcePose(shownEmotion());
  engine.enterIdle(now);
  lastStats[0] = lastStats[1] = lastStats[2] = lastStats[3] = 255;   // meters + poop refresh this frame
  lastPoop = 255;
  fx::burst(fx::Particle::Star, egg::CX, egg::CY, 6, 46);
  fx::burst(fx::Particle::Spark, egg::CX, egg::CY, 6, 56);
  fx::banner(tr(TextId::Hatched), fx::Burst::Stars);
  scheduleNaming(now, NAME_AFTER_HATCH_MS);        // the keypad opens once the baby has had its moment
  save::markDirty();
  save::markLifeDirty();
  save::writeNow(pet);
  save::writeLifeNow();
  Serial.printf("[life] hatched %s epoch %lu\n", activeSpecies().name, (unsigned long)r.hatchEpoch);
}

// One egg frame: warmth from time and taps, cracks, save progress, hatch at 100.
static void eggTick(uint32_t now) {
  egg::tick(now);
  egg::setGround(GROUND_COLOR);
  const int32_t sinceStep = (int32_t)(now - s_eggLast);   // signed: a swap sets s_eggLast from a millis() a few ms AFTER this frame's `now`
  if (sinceStep < (int32_t)EGG_STEP_MS) return;           // (unsigned, that wrapped to ~4e9 ms and hatched a fresh egg at once)
  const uint32_t el = (uint32_t)sinceStep;
  s_eggLast = now;
  const uint8_t taps = s_eggTaps;
  s_eggTaps = 0;
  life::LifeRec& r = activeLife();
  const uint8_t crackBefore = life::crackLevel(r.warmth);
  const bool full = life::eggStep(r, s_eggRem, el, taps);
  const uint8_t crack = life::crackLevel(r.warmth);
  if (crack != crackBefore) {
    egg::setCracks(crack);
    egg::wobble(now);
    Serial.printf("[life] egg cracks %u (warmth %u)\n", crack, r.warmth);
  }
  // Save progress: on each crack and every ~5 points (the throttled save::tick does the write).
  if (crack != crackBefore || r.warmth >= s_eggSavedW + 5 || full) {
    s_eggSavedW = r.warmth;
    save::markLifeDirty();
  }
  if (full) hatchNow(now);
}

// Apply a latched species swap as ONE atomic sequence (AD-13). Only ever called
// from the top of loop(), never inline mid-frame, so no frame straddles two
// species. Nothing big is (re)allocated.
static void applySpeciesSwap(int idx) {
  if (idx < 0 || idx >= speciesCount() || idx == activeSpeciesIndex()) return;

  setMode(Mode::Normal);                // a swap always leaves any mode first (D2)
  s_read = PendingRead();               // a read started on the old animal never counts (books D3)

  // 1. cancel every in-flight animation + reset pose ownership (a pending party stays pending)
  s_party.active = false;
  eat.active = play_.active = cln.active = slp.active = s_bubble.active = false;
  play_.nbx = play_.nby = -999;
  s_kickPose = -1;

  // 2. keep the CURRENT animal's care state and switch species
  save::captureActive(pet);
  setActiveSpecies(idx);

  // 3. the NEW animal's own care state, parts and anim state
  save::loadActive(pet);
  applyNeedRate();                    // the new animal's stage rate
  s_napAwakeMs = 0; pet.setStageNap(false);
  anim::onSpeciesChanged();
  showBall(false); showKite(false, 0);
  fx::clear();                        // nothing of the old animal's bursts / bubble / banner lingers
  s_ballOk = false;                   // reloaded for the new species when a kick starts
  pet_view::onSpeciesChanged();       // place; attach the rig (copies the parts into the arena)
  engine.forcePose(shownEmotion());
  engine.enterIdle(millis());
  s_wasHome = pet.presence() == Presence::Home;   // an animal loaded at grandma's stays hidden
  pet_view::setVisible(s_wasHome);

  // 4. the NEW biome's palette at the current phase, then repaint the world
  setSkyPhase(currentSkyPhase());
  ui::onSpeciesChanged();
  refreshHudName();
  pethit::setBox(spriteX(), spriteY(), spriteW(), spriteH());
  s_cdDown = s_cdSession = false; s_cdBeats = 0; s_happyUntil = 0;
  lastStats[0] = lastStats[1] = lastStats[2] = lastStats[3] = 255;   // meters + poop refresh this frame
  lastPoop = 255;
  syncEggScreen(millis());            // an unstarted animal becomes its own egg; a hatched one shows at its stage
  s_nameAt = 0;
  scheduleNaming(millis(), NAME_AFTER_BOOT_MS);   // hatched but unnamed (a power cut mid-naming): ask again
  save::writeNow(pet);
  save::writeLifeNow();
  Serial.printf("[swap] now %s\n", activeSpecies().name);
  logHeap("swap");
}

// --- animal picker (long-press BOOK) ---
// A full-screen panel on lv_layer_top(): 4-column grid of tiles (face + name),
// back button. Each face is the species' head, ears/crest, pupils and smile
// drawn straight from its part set in flash, scaled to fit (rig/face_icon): no
// decode, no pixel buffer, and the parts arena is never touched. While it's up
// the scene is hidden.
static const uint32_t LONG_PRESS_MS = 800;   // BOOK held this long -> open the picker
static const uint32_t BOOK_GRACE    = 160;   // bridge brief touch flicker at the panel edge
static uint32_t s_pressStart   = 0;
static uint32_t s_bookLastSeen = 0;
static bool     s_bookHolding  = false;
static bool     s_longFired    = false;

static const int PK_COLS = 4, PK_PAGE = 8;   // two rows of tiles per page; "more" pages beyond
static const int PK_TW = 72, PK_TH = 80, PK_GAP = 5, PK_ICON = 64, PK_EGG_H = 54;

static lv_obj_t* s_pk = nullptr;             // panel (exists only while open)
static lv_obj_t* s_pkBody;                   // title + grid + bottom row (hidden during "swapping...")
static lv_obj_t* s_pkTile[PK_PAGE];
static lv_obj_t* s_pkFace[PK_PAGE];          // the tile's face container (rebuilt per page)
static lv_obj_t* s_pkName[PK_PAGE];
static lv_obj_t* s_pkMore;
static lv_obj_t* s_pkSwapping;
static const uint32_t GEAR_HOLD_MS = 3000;   // grown-ups' gear: only a 3 s hold opens the confirm (D13)
static const uint32_t GEAR_HINT_MS = 3000;   // a tap shows "hold for 3 s" in the title this long
static uint32_t s_gearAt = 0;                // gear pressed at (0 = not held)
static uint32_t s_gearUpAt = 0;              // finger left the gear at (0 = still on it); BOOK_GRACE bridges flicker
static uint32_t s_gearHintUntil = 0;         // the title shows the gear hint until then (0 = title as usual)
static lv_obj_t* s_pkTitle;
static int s_pkPage = 0;
// The egg confirm (inside s_pk, so it is built and deleted with the picker): an unhatched animal's tap
// asks first, because its egg screen hides the controls (no BOOK, no picker) until the egg hatches.
static lv_obj_t* s_pkAsk;                    // egg + question + Yes / back (hidden until asked)
static lv_obj_t* s_pkAskEgg = nullptr;       // the asked animal's egg (rebuilt per question)
static int s_pkAskIdx = -1;                  // the animal being asked about (-1 = none)
static uint32_t s_pkAskAt = 0;               // millis() the question appeared: a quick double tap must not say yes
static const uint32_t PK_ASK_GUARD_MS = 600;

static int pickerPages() { return (speciesCount() + PK_PAGE - 1) / PK_PAGE; }

static void pickerFill(int page) {
  s_pkPage = page;
  const int active = activeSpeciesIndex();
  for (int slot = 0; slot < PK_PAGE; slot++) {
    const int i = page * PK_PAGE + slot;
    if (i >= speciesCount()) { draw::show(s_pkTile[slot], false); continue; }
    const Species& s = speciesAt(i);
    const life::LifeRec& lr = save::lifeRec(i);
    const bool hatched = lr.kind == (uint8_t)life::Kind::Hatched;
    draw::show(s_pkTile[slot], true);
    // The given name for the pet once it has one, else the animal's default; an unhatched animal shows its egg.
    lv_label_set_text(s_pkName[slot], hatched && life::named(lr) ? lr.name : s.displayName);
    lv_obj_set_style_border_width(s_pkTile[slot], i == active ? 3 : 0, 0);   // pink ring on the current animal
    if (s_pkFace[slot]) lv_obj_delete(s_pkFace[slot]);
    if (!s.parts) {                       // no parts rig: a dimmed sleeping egg, not pickable
      s_pkFace[slot] = egg::drawIcon(s_pkTile[slot], &s.egg, PK_EGG_H);
      lv_obj_set_style_opa(s_pkFace[slot], LV_OPA_40, 0);
    } else if (hatched) {
      s_pkFace[slot] = buildFaceIcon(s_pkTile[slot], s.parts, PK_ICON);
    } else {                              // Unstarted / Egg: a small egg in its own look
      s_pkFace[slot] = egg::drawIcon(s_pkTile[slot], &s.egg, PK_EGG_H);
    }
    if (s_pkFace[slot]) lv_obj_align(s_pkFace[slot], LV_ALIGN_TOP_MID, 0, hatched && s.parts ? 2 : 2 + (PK_ICON - PK_EGG_H) / 2);
  }
  draw::show(s_pkMore, pickerPages() > 1);
}

static void buildPicker();
static void openPicker() {
  if (s_mode != Mode::Normal) return;   // the picker opens only in Normal (D2)
  buildPicker();                        // built on open, deleted on close: ~11 KB only while up
  s_pickerOpen = true;
  s_read = PendingRead();               // the BOOK press that held into the picker never counts (books D3)
  s_bookHolding = false;
  draw::show(ui::sceneRoot(), false);   // the scene is hidden while the picker covers it
  draw::show(s_pkBody, true);
  draw::show(s_pkSwapping, false);
  pickerFill(0);
  draw::show(s_pk, true);
  logHeap("picker open");
}

static void hidePicker() {
  if (s_pk) lv_obj_delete_async(s_pk);  // async: may be called from one of its own events
  s_pk = nullptr;
  s_pkAskEgg = nullptr;                 // (deleted with the panel)
  s_pkAskIdx = -1;
  s_gearAt = 0;
  s_gearUpAt = 0;
  s_gearHintUntil = 0;
  draw::show(ui::sceneRoot(), true);
  ui::repaint();
  s_pickerOpen = false;
}

static void closePicker() {
  hidePicker();
  logHeap("picker closed");
}

static void onPickerTile(lv_event_t* e) {
  const int i = s_pkPage * PK_PAGE + (int)(intptr_t)lv_event_get_user_data(e);
  if (i >= speciesCount()) return;
  if (!speciesAt(i).parts) return;       // no parts rig: a sleeping egg, it ignores taps
  if (i == activeSpeciesIndex()) { closePicker(); return; }   // current -> no change
  if (save::lifeRec(i).kind != (uint8_t)life::Kind::Hatched) {   // an egg: ask first (no way back until it hatches)
    s_pkAskIdx = i;
    s_gearAt = s_gearUpAt = 0;
    if (s_pkAskEgg) lv_obj_delete(s_pkAskEgg);
    s_pkAskEgg = egg::drawIcon(s_pkAsk, &speciesAt(i).egg, 72);
    if (s_pkAskEgg) lv_obj_move_to_index(s_pkAskEgg, 0);   // the egg above the question
    draw::show(s_pkBody, false);
    draw::show(s_pkAsk, true);
    s_pkAskAt = millis();
    Serial.printf("[swap] egg confirm: %s\n", speciesAt(i).name);
    return;
  }
  draw::show(s_pkBody, false);           // transient "swapping..." beat (UX-DR4)
  draw::show(s_pkSwapping, true);
  s_pendingSwap = i;                     // rendered (lv_refr_now) + applied atop the next loop()
}
static void onPickerAskYes(lv_event_t*) {
  if (s_pkAskIdx < 0) return;
  if (millis() - s_pkAskAt < PK_ASK_GUARD_MS) return;   // the tile's tap (or a flicker) landing on Yes: ignore
  draw::show(s_pkAsk, false);
  draw::show(s_pkSwapping, true);
  s_pendingSwap = s_pkAskIdx;            // as a tile tap: rendered + applied atop the next loop()
  s_pkAskIdx = -1;
}
static void onPickerAskBack(lv_event_t*) {   // no: back to the tiles, nothing changed
  s_pkAskIdx = -1;
  draw::show(s_pkAsk, false);
  draw::show(s_pkBody, true);
}
static void onPickerBack(lv_event_t*) { closePicker(); }
static void onPickerMore(lv_event_t*) { pickerFill((s_pkPage + 1) % pickerPages()); }
// Press stamps the hold; release / press-lost only marks the finger up. loop() times both: a
// re-press within BOOK_GRACE continues the same hold (the panel flickers), else it was a tap.
static void onPickerGear(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
    if (!s_gearAt || !s_gearUpAt) { s_gearAt = millis(); if (!s_gearAt) s_gearAt = 1; }
    s_gearUpAt = 0;
  } else if (s_gearAt) {
    s_gearUpAt = millis(); if (!s_gearUpAt) s_gearUpAt = 1;
  }
}

// Picker controls take their look from theme::picker* (candy-redesign 1.4).
static lv_obj_t* pickerButton(lv_obj_t* parent, int w, int h, lv_style_t* style) {
  lv_obj_t* b = draw::obj(parent, 0, 0, w, h);
  lv_obj_add_style(b, style, 0);
  lv_obj_set_flag(b, LV_OBJ_FLAG_CLICKABLE, true);
  lv_obj_set_style_border_color(b, theme::col(theme::PINK_DEEP), 0);
  lv_obj_set_style_border_width(b, 0, 0);
  return b;
}
static lv_obj_t* label(lv_obj_t* parent, const char* text) {
  lv_obj_t* l = lv_label_create(parent);
  lv_label_set_text(l, text);   // colour + font inherit from the panel / tile / button style
  return l;
}

static void buildPicker() {
  s_pk = draw::obj(lv_layer_top(), 0, 0, SCR_W, SCR_H);
  lv_obj_set_flag(s_pk, LV_OBJ_FLAG_CLICKABLE, true);   // absorbs taps: nothing reaches the care buttons
  lv_obj_add_style(s_pk, &theme::pickerPanel, 0);

  // Body: title, grid, bottom row — a centred flex column, so the layout adapts
  // to the number of tiles on the page.
  s_pkBody = draw::obj(s_pk, 0, 0, SCR_W, SCR_H);
  lv_obj_set_flex_flow(s_pkBody, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(s_pkBody, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(s_pkBody, PK_GAP, 0);
  s_pkTitle = label(s_pkBody, tr(TextId::PickChoose));

  lv_obj_t* grid = draw::obj(s_pkBody, 0, 0, PK_COLS * PK_TW + (PK_COLS - 1) * PK_GAP, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_row(grid, PK_GAP, 0);
  lv_obj_set_style_pad_column(grid, PK_GAP, 0);
  for (int slot = 0; slot < PK_PAGE; slot++) {
    lv_obj_t* t = pickerButton(grid, PK_TW, PK_TH, &theme::pickerTile);
    lv_obj_add_event_cb(t, onPickerTile, LV_EVENT_PRESSED, (void*)(intptr_t)slot);
    s_pkFace[slot] = nullptr;           // pickerFill builds it
    s_pkName[slot] = label(t, "");
    lv_obj_set_width(s_pkName[slot], PK_TW - 4);   // an 8-letter name stays inside its tile
    lv_label_set_long_mode(s_pkName[slot], LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_align(s_pkName[slot], LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_pkName[slot], LV_ALIGN_BOTTOM_MID, 0, -1);
    s_pkTile[slot] = t;
  }

  lv_obj_t* row = draw::obj(s_pkBody, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, 10, 0);
  lv_obj_t* back = pickerButton(row, 120, 34, &theme::pickerButton);
  lv_obj_add_event_cb(back, onPickerBack, LV_EVENT_PRESSED, nullptr);
  lv_obj_center(label(back, tr(TextId::PickBack)));
  s_pkMore = pickerButton(row, 80, 34, &theme::pickerButton);
  lv_obj_add_event_cb(s_pkMore, onPickerMore, LV_EVENT_PRESSED, nullptr);
  lv_obj_center(label(s_pkMore, tr(TextId::PickMore)));
  lv_obj_t* gear = pickerButton(row, 44, 34, &theme::pickerButton);   // grown-ups' settings (3 s hold)
  lv_obj_add_event_cb(gear, onPickerGear, LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(gear, onPickerGear, LV_EVENT_RELEASED, nullptr);
  lv_obj_add_event_cb(gear, onPickerGear, LV_EVENT_PRESS_LOST, nullptr);
  lv_obj_t* gearImg = lv_image_create(gear);   // Fredoka has no LV_SYMBOL glyphs: a drawn gear icon
  lv_image_set_src(gearImg, &icon_gear);
  lv_obj_center(gearImg);
  lv_obj_set_flag(gearImg, LV_OBJ_FLAG_CLICKABLE, false);

  // The egg confirm: egg (added when asked), question, Yes / back. Hidden until an egg's tile is tapped.
  s_pkAsk = draw::obj(s_pk, 0, 0, SCR_W, SCR_H);
  lv_obj_set_flex_flow(s_pkAsk, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(s_pkAsk, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(s_pkAsk, 12, 0);
  lv_obj_t* ask = label(s_pkAsk, tr(TextId::PickEggAsk));
  lv_obj_set_width(ask, SCR_W - 40);
  lv_label_set_long_mode(ask, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_align(ask, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t* askRow = draw::obj(s_pkAsk, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(askRow, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(askRow, 16, 0);
  lv_obj_t* yes = pickerButton(askRow, 120, 34, &theme::pickerButton);
  lv_obj_add_event_cb(yes, onPickerAskYes, LV_EVENT_CLICKED, nullptr);   // CLICKED: the tile's press can't fall through
  lv_obj_center(label(yes, tr(TextId::PickEggYes)));
  lv_obj_t* no = pickerButton(askRow, 120, 34, &theme::pickerButton);
  lv_obj_add_event_cb(no, onPickerAskBack, LV_EVENT_CLICKED, nullptr);
  lv_obj_center(label(no, tr(TextId::PickBack)));
  draw::show(s_pkAsk, false);
  s_pkAskEgg = nullptr;
  s_pkAskIdx = -1;

  s_pkSwapping = label(s_pk, tr(TextId::PickSwapping));
  lv_obj_center(s_pkSwapping);
}

// --- context button (D10): HOME / MEDS / BED / SNACK, chosen from core state each frame ---
enum class Ctx : uint8_t { Snack, Meds, Home, Bed };
static Ctx s_ctx = Ctx::Snack;

static Ctx wantedCtx() {
  if (pet.presence() != Presence::Home) return Ctx::Home;
  if (pet.sick()) return Ctx::Meds;
  if (pet.night() && !pet.tucked()) return Ctx::Bed;
  return Ctx::Snack;
}

static void applyContext() {
  const Ctx want = wantedCtx();
  static int ctxShown = -1, statusShown = -1;   // touch the objects only on a change (no per-frame relayout)
  if ((int)want != ctxShown) {
    ctxShown = (int)want;
    switch (want) {
      case Ctx::Snack: actionbar::setIcon(ui::BTN_CTX, &icon_treat);    break;
      case Ctx::Meds:  actionbar::setIcon(ui::BTN_CTX, &icon_medicine); break;
      case Ctx::Home:  actionbar::setIcon(ui::BTN_CTX, &icon_house);    break;
      case Ctx::Bed:   actionbar::setIcon(ui::BTN_CTX, &icon_moon);     break;
    }
  }
  s_ctx = want;
  const Presence at = pet.presence();
  if (s_nappedUntil && (int32_t)(millis() - s_nappedUntil) >= 0) s_nappedUntil = 0;
  const TextId status = at == Presence::Grandma ? TextId::MsgGrandma
                      : at == Presence::School  ? TextId::MsgSchool
                      : s_nappedUntil           ? TextId::MsgNapped
                                                : TextId::Count;
  if ((int)status != statusShown) { statusShown = (int)status; ui::setStatus(status); }
}

static void doContext(uint32_t now) {
  switch (s_ctx) {
    case Ctx::Snack:
      pet.snack(); startEat(now, (int)Consume::Snack);
      if (pet.presence() == Presence::Home) careNote(life::CareKind::Snack);
      break;
    case Ctx::Meds:  pet.medicine(); break;
    case Ctx::Home:  pet.callHome(); logCare("home"); break;
    case Ctx::Bed:                       // tuck in; the screen dims once the finger lifts
      pet.tuckIn();
      if (pet.tucked()) s_lightsOutPending = true;
      if (pet.tucked() && !pet.state().missedBedtime) careNote(life::CareKind::TuckIn);
      logCare("tuck-in");
      break;
  }
}

static bool s_touchDown = false;
static int  s_tx = 0, s_ty = 0;

// --- idle chain: inputs and effects (power-saving D2-D4, D9) ---
// Activity = a touch (also on a dozing / dimmed screen: the touch still acts), a care action (those are
// touches), a BOOT press. It is called BEFORE the touch is handled (touchRead runs ahead of the widget
// events), so a FEED on a dozing pet feeds it. millis() is read fresh here: the machine's clock is
// wrap-safe only forwards, and loop()'s `now` can be older than a touch inside lv_timer_handler.
static bool petShownNow() { return pet.presence() == Presence::Home && !s_eggOn && pet_view::visible(); }

// Something is going on (D9): the idle reference is held until it ends.
static bool powerBusy() {
  return s_mode != Mode::Normal || eat.active || s_party.active || s_touchDown || play_.active;
  // (the egg's hatch sequence has no separate state: the egg screen is petShown=false and its taps are touches)
}

static void powerSetDim(bool dim) {
  if (dim == s_dimmed) return;
  s_dimmed = dim;
  if (!s_dark) backlight(dim ? BL_DIM : BL_FULL);   // dark: leaveDark() lights it, after a fresh frame
  lv_timer_set_period(lv_display_get_refr_timer(lv_display_get_default()), dim ? REFR_DIM_MS : REFR_FULL_MS);
  s_loopDelay = dim ? LOOP_DIM_MS : LOOP_FULL_MS;
}

// The idle chain would doze with a modal open: close it like Back (D9).
static void powerCancelModals() {
  if (s_pickerOpen) { Serial.println("[power] picker closed (idle)"); closePicker(); }
  if (namepad::isOpen()) {
    Serial.println("[power] naming closed (idle, stays pending)");
    namepad::close();
    draw::show(ui::sceneRoot(), true);
    ui::repaint();
    s_nameAt = 0;
    s_nameHeld = true;                  // reopens (scheduleNaming) once the child is back; naming stays pending
  }
}

static void powerApply(power::Result r) {
  using power::Stage;
  // No pose change on any stage (the doze is not a look): the dimmed and the relit pet show the same mood.
  s_dozing = (r.stage == Stage::Dozing || r.stage == Stage::Dimmed || r.stage == Stage::Dark) && petShownNow();
  if (r.changed) {
    static const char* const NAMES[] = {"awake", "doze", "dim", "dark"};
    Serial.printf("[power] %s\n", NAMES[(int)r.stage]);
    if (r.stage != Stage::Awake && (s_pickerOpen || namepad::isOpen())) powerCancelModals();
  }
  // Dark itself is applied at the top of loop() (powerDarkPoint): this only latches the stage, because
  // it also runs from touchRead inside lv_timer_handler.
  powerSetDim(r.stage == Stage::Dimmed || r.stage == Stage::Dark);
  if (s_nameHeld && r.stage == Stage::Awake) { s_nameHeld = false; scheduleNaming(millis(), NAME_AFTER_BOOT_MS); }
}

static void powerStep() {
  powerApply(s_idle.update(millis(), powerBusy(), petShownNow(), kNoSleep));
}

static void powerActivity() {
  const uint32_t now = millis();
  s_lastInteract = now;
  s_idle.activity(now);
  powerStep();
}

// --- touch: LVGL pointer input over the XPT2046 (D6) ---
// Raw pressed/released state, no debounce (distinct press edges). Wake-on-tap happens here, so the tap still reaches the
// widget under the finger.

// Raw XPT2046 read mapped to screen pixels (shared with setup mode via its Hooks).
static bool touchPoint(int& x, int& y) {
  if (!ts.touched()) return false;
  const TS_Point p = ts.getPoint();
  if (p.z <= 0) return false;   // ignore ghost / zero-pressure reads
  x = constrain(map(p.x, TS_MINX, TS_MAXX, 0, SCR_W), 0, SCR_W - 1);
  y = constrain(map(p.y, TS_MINY, TS_MAXY, 0, SCR_H), 0, SCR_H - 1);
  return true;
}

// --- going dark and waking (power-saving D5, D6) ---
// ONE dark point: powerDarkPoint() at the very top of loop(). There no LVGL flush is in progress, and the
// same pass then charges the gap at the normal pet.update(now - lastTick) line (D7: one care path).
//   stage Dark, not applied  -> enterDark(): save, Serial.flush, backlight 0, panel sleep
//   stage Dark               -> darkSleep(): arm GPIO36/GPIO0 (+ timer), light sleep, classify the wake
//   lit wake                 -> s_idle activity / litWake: the pass runs dark (gap charged, flags refreshed,
//                               nothing rendered), the next loop top runs leaveDark()
//   silent wake              -> the pass runs dark, the next loop top sleeps again
//   stage not Dark, applied  -> leaveDark(): refresh the whole screen, DISPON, then backlight
// While dark nothing is rendered (lvglPass) and touchRead does not run.
enum class DarkWake : uint8_t { Touch, Boot, Timer, Unconfirmed };
static const char* const DARK_WAKE_NAME[] = {"touch", "boot", "timer", "unconfirmed"};
static const uint32_t SWALLOW_RELEASE_MS = 100;   // D6: the waking tap ends after a raw release this long
static uint32_t s_swallowUpAt   = 0;              // raw release seen at (0 = finger still down)
static uint32_t s_darkSleeps    = 0;              // light sleeps since boot (the log's #)
static uint32_t s_unconfirmed   = 0;              // GPIO wakes nobody confirmed (spurious / sub-threshold touch)
static uint32_t s_unconfLogAt   = 0;

// --- care across dark (power-saving D7) ---
// The device never sleeps across a moment that changes the world clock: the timer wakes it 1 s after
// the earliest one, the wake pass charges the gap (chargeCare, <= 60 s steps) under the flags that held
// for all of it, THEN refreshes the flags (refreshCareFlags). A flip found there is a schedule edge;
// the wake-time, bedtime and school-end edges light the screen (lightForEdge), every other wake goes
// dark again. Which edge it was is read from the flags after the wake, never from the armed timer.
static const uint32_t CARE_STEP_MS = 60000;           // <= 60 s steps: threshold timers start at the right minute
static bool s_wakePass = false;                       // this loop pass follows a dark wake: refresh flags + life now

// A baby's/kid's stage nap counts awake time in the dark too (D7: the nap start and end are dark moments).
// Same conditions as lifeBehaviourTick's counter, read BEFORE the flags refresh (they held for the gap).
static bool napCountsInDark() {
  const life::LifeRec& r = activeLife();
  if (r.kind != (uint8_t)life::Kind::Hatched || !life::napPolicy((life::Stage)r.stage).awakeMin) return false;
  return s_timeSynced && !s_eggOn && pet.presence() == Presence::Home && !pet.night() && !pet.schoolWindow() &&
         !pet.napping() && !pet.nightSleeping() && !pet.sick() && !pet.stageNapping();
}
static uint32_t napAwakeTargetMs() {
  return life::napPolicy((life::Stage)activeLife().stage).awakeMin * 60000u / NAP_SCALE_DIV;
}

// The care clock up to `now`: Pet::update in <= 60 s steps (a 6 h gap replays like 1 s steps, test_pet;
// sick onset at most one step early). Main's own world-clock moments that fall in a dark gap are applied
// here too, so the timer that woke for them is always consumed (never re-armed at 1 Hz):
// the offline nap (clock unknown) and, in the dark, the stage nap's awake count, start and end.
static void chargeCare(uint32_t now) {
  const uint32_t gap = now - lastTick;
  lastTick = now;
  if (s_eggOn || inGameMode()) return;   // an egg's needs are frozen (hatch-and-grow); a game freezes the care clock (play D5)
  const bool countNap = s_dark && napCountsInDark();
  for (uint32_t left = gap; ; ) {
    const uint32_t step = left > CARE_STEP_MS ? CARE_STEP_MS : left;
    pet.update(step);
    left -= step;
    if (!left) break;
  }
  if (s_dark) {
    if (pet.stageNapping() && s_napEndMs && (int32_t)(now - s_napEndMs) >= 0) wakeFromStageNap("done, dark");
    else if (countNap) {
      s_napAwakeMs += gap;
      if (s_napAwakeMs >= napAwakeTargetMs()) {
        const uint32_t late = s_napAwakeMs - napAwakeTargetMs();     // (<= the 1 s timer margin)
        const life::NapPolicy np = life::napPolicy((life::Stage)activeLife().stage);
        pet.setStageNap(true);
        s_napEndMs = now + np.napMin * 60000u / NAP_SCALE_DIV - late;
        if (s_napEndMs == 0) s_napEndMs = 1;
        Serial.printf("[life] nap start (%u min, dark)\n", (unsigned)np.napMin);
      }
    }
  }
  // Clock unknown: no night window, so nap after NAP_AFTER_MS untouched (D7).
  if (!s_timeSynced && !pet.napping() && now - s_lastInteract >= NAP_AFTER_MS) {
    pet.setNap(true);
    logCare("offline nap");
  }
}

// Refresh the night/school flags from the clock. ONLY after chargeCare charged the time up to now
// (the invariant: charge the gap, then refresh the flags). Logs a flip as a schedule edge and returns
// true for the edges that light the screen (D7, 5.2): the wake time, bedtime (tuck-in cue, unless
// already tucked in) and the end of school. School start is silent.
static bool refreshCareFlags() {
  const bool wasNight = pet.night(), wasSchool = pet.schoolWindow();
  updateDayNight(false);
  bool lights = false;
  if (pet.night() != wasNight) {
    const bool bed = pet.night();
    const bool l = !bed || !pet.state().tucked;
    lights |= l;
    logCare(bed ? "night start" : "night end");
    Serial.printf("[power] edge %s (%s)\n", bed ? "bedtime" : "wake", l ? "lights" : "dark");
  }
  if (pet.schoolWindow() != wasSchool) {
    const bool start = pet.schoolWindow();
    lights |= !start;
    logCare(start ? "school start" : "school end");
    Serial.printf("[power] edge %s (%s)\n", start ? "school start" : "school end", start ? "dark" : "lights");
  }
  return lights;
}

// A lighting edge while the chain is past Awake (dozing, dimmed or dark): the schedule wakes the screen
// and the chain starts over (power-saving "The schedule wakes the screen"). Dark: SLPOUT now, the next
// loop top relights after a fresh frame (leaveDark).
static void lightForEdge(uint32_t now) {
  if (s_idle.stage() == power::Stage::Awake) return;
  s_idle.litWake(now);
  if (s_dark) display::wake();
  powerStep();
}

// --- the nightly time check (power-saving D8) ---
// Once a night, at TIME_CHECK_MIN, while dark with a known clock: save, write the record, esp_restart();
// the quiet boot re-syncs the clock over Wi-Fi with the screen dark (Wi-Fi only works before LVGL). Lit
// at that moment: postponed to the next dark moment before the wake time, else skipped that night.
// ONE function decides (care::timeCheckUtc, with the RTC latch s_lastCheckUtc): the dark point consumes
// a due check, the dark timer only arms a future one.
static int64_t timeCheckAt(int64_t nowUtc) {   // 0 = none (clock unknown, no network to ask, no night)
  if (!s_timeSynced || !settings::values().ssid[0]) return 0;
  return care::timeCheckUtc(s_schedule, TIME_CHECK_MIN, nowUtc, tzOffsetMinutes(), s_lastCheckUtc);
}
static bool timeCheckDue() {
  const int64_t now = (int64_t)time(nullptr);
  const int64_t t = timeCheckAt(now);
  return t && t <= now;
}
[[noreturn]] static void timeCheckRestart() {
  const int64_t now = (int64_t)time(nullptr);
  logCare("time check");                          // compare with the quiet boot's: no need may change
  save::markDirty();                              // a fresh last-seen: the boot catch-up sees seconds
  save::flushIfDirty(millis(), pet);
  play_save::flushIfDirty();
  s_powerRec = {POWER_REC_MAGIC, POWER_REC_TIME_CHECK, now, s_lastSyncUtc, now};
  Serial.printf("[power] time check: restart (last sync %.1f h ago)\n",
                s_lastSyncUtc ? (double)(now - s_lastSyncUtc) / 3600.0 : -1.0);
  Serial.flush();
  esp_restart();
}
// Once a minute (and on wake passes): log a check that waits for a lit screen, and one skipped at the wake time.
static void timeCheckPoll() {
  static int64_t s_postponed = 0;
  const int64_t now = (int64_t)time(nullptr);
  const int64_t t = timeCheckAt(now);
  if (t && t <= now) {
    if (s_postponed != t && s_idle.stage() != power::Stage::Dark) {
      s_postponed = t;
      Serial.println("[power] time check: postponed (screen lit)");
    }
  } else if (s_postponed) {
    s_postponed = 0;
    Serial.println("[power] time check: skipped tonight (lit until the wake time)");
  }
}

// --- the clock retry (a failed boot-time Wi-Fi/NTP with no kept clock) ---
// Wi-Fi only works before LVGL, so asking NTP again means the same quiet restart as the nightly check:
// only while dark (nobody is playing: Dark means idle), in Normal mode, with a network stored. The
// boot it makes stays dark. Backoff 1 h, 2 h, 4 h, then every 8 h after each boot (care::clockRetryDelayMs,
// the count in the RTC record; a power-on or a real sync starts it over), so it can never loop. The
// untouched time crosses the restart, so the offline nap (clock unknown) goes on instead of starting over.
// ONE predicate arms the dark timer and consumes it (an overdue offer it would not consume = a 1 Hz loop).
#ifdef POWER_TEST_CLOCK_RETRY_MS   // developer only: -DPOWER_TEST_CLOCK_RETRY_MS=60000 = a 1 min first retry (then 2, 4, 8 ...)
static const uint32_t CLOCK_RETRY_FIRST = POWER_TEST_CLOCK_RETRY_MS;
#else
static const uint32_t CLOCK_RETRY_FIRST = care::CLOCK_RETRY_FIRST_MS;
#endif
static uint32_t s_clockRetryAt = 0;   // millis() the next retry may run (0 = none: clock known, no network, offline build)
static void armClockRetry() {
  if (s_timeSynced || !settings::values().ssid[0]) return;
  const uint32_t d = care::clockRetryDelayMs(s_clockRetries, CLOCK_RETRY_FIRST);
  s_clockRetryAt = millis() + d;
  if (!s_clockRetryAt) s_clockRetryAt = 1;
  Serial.printf("[daynight] clock unknown: retry #%lu in %lu min (dark, quiet restart)\n",
                (unsigned long)s_clockRetries + 1, (unsigned long)(d / 60000));
}
static bool clockRetryArmed() {
  return s_clockRetryAt && !s_timeSynced && settings::values().ssid[0] && s_mode == Mode::Normal;
}
static bool clockRetryDue() { return clockRetryArmed() && (int32_t)(millis() - s_clockRetryAt) >= 0; }
[[noreturn]] static void clockRetryRestart() {
  logCare("clock retry");
  save::markDirty();                              // (last-seen stays 0: the clock is unknown)
  save::markLifeDirty();                          // egg warmth gathered in the dark is kept
  save::flushIfDirty(millis(), pet);
  play_save::flushIfDirty();
  uint32_t untouched = millis() - s_lastInteract;
  if (untouched > NAP_AFTER_MS) untouched = NAP_AFTER_MS;   // enough to nap again at once; keeps int32 maths sane
  const uint32_t n = s_clockRetries < 0xFFFF ? s_clockRetries + 1 : s_clockRetries;   // counted BEFORE the join
  s_powerRec = {POWER_REC_MAGIC, POWER_REC_CLOCK_RETRY, 0, s_lastSyncUtc, s_lastCheckUtc, n, untouched};
  Serial.printf("[power] clock retry #%lu: restart (untouched %lu min)\n", (unsigned long)n, (unsigned long)(untouched / 60000));
  Serial.flush();
  esp_restart();
}

// The timer wake for the next dark sleep: the earliest moment that changes the world clock, + 1 s.
// Each candidate is guarded like the code that consumes it (chargeCare / refreshCareFlags), so an
// overdue one is applied on the next pass instead of re-arming. Recomputed from time() and the current
// UTC offset before every sleep. The nightly time check (TIME_CHECK_MIN) is one more.
enum class DarkTimer : uint8_t { None, Edge, OfflineNap, NapStart, NapEnd, TimeCheck, ClockRetry, Test };
static const char* const DARK_TIMER_NAME[] = {"none", "edge", "offline nap", "nap start", "nap end", "time check", "clock retry", "test"};
static const uint64_t DARK_TIMER_MARGIN_US = 1000000ULL;   // 1 s past the moment: never wake just before it
static uint64_t darkTimerUs(DarkTimer& why) {
  uint64_t best = 0;
  why = DarkTimer::None;
  auto offer = [&](int64_t us, DarkTimer w) {
    if (us < 0) us = 0;                                     // overdue: wake at once (+ the margin), it applies then
    const uint64_t t = (uint64_t)us + DARK_TIMER_MARGIN_US; // never 0 (0 would mean "no timer": sleep across it)
    if (!best || t < best) { best = t; why = w; }
  };
  const uint32_t now = millis();
  if (s_timeSynced) {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    const int64_t edge = care::nextEdgeUtc(s_schedule, (int64_t)tv.tv_sec, tzOffsetMinutes());
    if (edge) offer((edge - (int64_t)tv.tv_sec) * 1000000LL - (int64_t)tv.tv_usec, DarkTimer::Edge);
    // A due check never gets here (powerDarkPoint restarts instead of sleeping): only a future one.
    const int64_t check = timeCheckAt((int64_t)tv.tv_sec);
    if (check > (int64_t)tv.tv_sec) offer((check - (int64_t)tv.tv_sec) * 1000000LL - (int64_t)tv.tv_usec, DarkTimer::TimeCheck);
  } else if (!pet.napping() && !s_eggOn) {
    offer((int64_t)(int32_t)(s_lastInteract + NAP_AFTER_MS - now) * 1000LL, DarkTimer::OfflineNap);
  }
  if (clockRetryArmed()) offer((int64_t)(int32_t)(s_clockRetryAt - now) * 1000LL, DarkTimer::ClockRetry);   // also while napping
  if (pet.stageNapping() && s_napEndMs) offer((int64_t)(int32_t)(s_napEndMs - now) * 1000LL, DarkTimer::NapEnd);
  else if (napCountsInDark()) offer(((int64_t)napAwakeTargetMs() - (int64_t)s_napAwakeMs) * 1000LL, DarkTimer::NapStart);
#ifdef POWER_TEST_TIMER_MS
  // Developer only: a silent timer wake at least every N ms, so the dark path is checkable unattended.
  offer((int64_t)POWER_TEST_TIMER_MS * 1000LL - (int64_t)DARK_TIMER_MARGIN_US, DarkTimer::Test);
#endif
  return best;
}

static void enterDark() {
  save::markDirty();                  // D5 step 1: always save at the first dark entry...
  save::flushIfDirty(millis(), pet);  // ...(also the life blob when dirty); clears the flag for the re-entries
  play_save::flushIfDirty();
  backlight(0);                       // LEDC duty 0: the pad stays low through light sleep
  display::sleep();                   // waits for a flush in progress, DISPOFF + SLPIN
  s_dark = true;
  logHeap("dark");
}

// Arm, sleep, disarm, classify (the spike's recipe, measurements.md section 5):
// - A bare gpio_wakeup_enable(36, LOW_LEVEL) turns the touch library's FALLING ISR into a level
//   interrupt: a finger still down at the wake storms it (20 001 ISR calls measured). So the pin's
//   CPU interrupt is disabled first, and NEGEDGE + the interrupt are restored after the wake.
// - The edge that woke the chip is lost (the ISR was off), so the library's isrWake is false and
//   ts.touched() would not even read the chip: force isrWake = true, then one pressure read. If
//   nobody touches, the library clears the flag itself. Done BEFORE the panel wake.
// - A wake pin already low at entry makes esp_light_sleep_start return ESP_ERR_SLEEP_REJECT with
//   cause UNDEFINED: that runs the same confirm, or a resting finger would loop enter -> reject.
static DarkWake darkSleep() {
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  gpio_intr_disable((gpio_num_t)XPT2046_IRQ);
  gpio_intr_disable(GPIO_NUM_0);                      // (BOOT has no ISR: grownups reads its level)
  gpio_wakeup_enable((gpio_num_t)XPT2046_IRQ, GPIO_INTR_LOW_LEVEL);
  gpio_wakeup_enable(GPIO_NUM_0, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  DarkTimer why;
  const uint64_t timerUs = darkTimerUs(why);
  if (timerUs) esp_sleep_enable_timer_wakeup(timerUs);
  {                                                   // log the timer when it changes (not every unconfirmed lap)
    static DarkTimer s_loggedWhy = DarkTimer::None;
    static uint32_t s_loggedAt = 0;                   // millis() the logged timer fires at
    const uint32_t at = millis() + (uint32_t)(timerUs / 1000ULL);
    if (why != s_loggedWhy || (int32_t)(at - s_loggedAt) > 2000 || (int32_t)(s_loggedAt - at) > 2000) {
      s_loggedWhy = why;
      s_loggedAt = at;
      if (why == DarkTimer::None) Serial.println("[power] timer none (touch / BOOT only)");
      else Serial.printf("[power] timer %llus (%s)\n", (unsigned long long)(timerUs / 1000000ULL), DARK_TIMER_NAME[(int)why]);
    }
  }
  s_darkSleeps++;
  Serial.flush();                                    // D5 step 2: the UART stops in light sleep
  const uint32_t t0 = millis();
  const esp_err_t err = esp_light_sleep_start();
  const int io0 = gpio_get_level(GPIO_NUM_0);
  const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  gpio_wakeup_disable((gpio_num_t)XPT2046_IRQ);
  gpio_wakeup_disable(GPIO_NUM_0);
  gpio_set_intr_type(GPIO_NUM_0, GPIO_INTR_DISABLE);
  gpio_set_intr_type((gpio_num_t)XPT2046_IRQ, GPIO_INTR_NEGEDGE);   // wakeup_disable does not restore it
  gpio_intr_enable((gpio_num_t)XPT2046_IRQ);
  const uint32_t gap = millis() - t0;               // millis() (esp_timer) is corrected across light sleep

  DarkWake w;
  if (err == ESP_OK && cause == ESP_SLEEP_WAKEUP_TIMER) {
    w = DarkWake::Timer;
  } else {                                          // GPIO, or a rejected sleep (a pin already low)
    ts.isrWake = true;                              // public member: the waking edge was not delivered
    if (ts.touched()) w = DarkWake::Touch;
    else if (io0 == 0 || digitalRead(0) == LOW) w = DarkWake::Boot;
    else w = DarkWake::Unconfirmed;
  }
  if (w == DarkWake::Unconfirmed) {
    s_unconfirmed++;
    // A sub-threshold press holding PENIRQ low rejects every sleep: log at most once a second.
    if (s_unconfirmed == 1 || millis() - s_unconfLogAt >= 1000) {
      s_unconfLogAt = millis();
      Serial.printf("[power] wake unconfirmed gap=%lums heap=%u count=%lu%s\n", (unsigned long)gap,
                    (unsigned)ESP.getFreeHeap(), (unsigned long)s_unconfirmed, err != ESP_OK ? " (sleep rejected)" : "");
    }
  } else {
    Serial.printf("[power] wake %s gap=%lums heap=%u sleep#%lu%s\n", DARK_WAKE_NAME[(int)w], (unsigned long)gap,
                  (unsigned)ESP.getFreeHeap(), (unsigned long)s_darkSleeps, err != ESP_OK ? " (sleep rejected)" : "");
  }
  return w;
}

// The top of loop() (see above). Returns after a wake, lit or silent.
static void powerDarkPoint() {
  if (s_idle.stage() == power::Stage::Dark) {
    if (!s_dark) {
      // The flags must be fresh before the timer is armed: the 60 s throttle may still hold an edge
      // crossed in the last minute (dark at 20:00:05, refreshed at 19:59:10 = a night charged as day).
      const uint32_t t = millis();
      chargeCare(t);                                // charge, THEN refresh (D7)
#if !DAYNIGHT_DEMO
      if (refreshCareFlags()) { lightForEdge(t); return; }   // a lighting edge just passed: start over, lit
#endif
      enterDark();
    } else {
      save::flushIfDirty(millis(), pet);            // D7 "save, then sleep" on every silent re-entry, when dirty
      play_save::flushIfDirty();
    }
    if (timeCheckDue()) timeCheckRestart();         // D8: dark, clock known, due tonight: the quiet restart
    if (clockRetryDue()) clockRetryRestart();       // dark, clock unknown, network stored: ask NTP again (quiet restart)
    const DarkWake w = darkSleep();
    s_wakePass = true;                              // the pass below charges the gap, then refreshes flags + life
    const uint32_t now = millis();
    bool lit = false;
    switch (w) {
      case DarkWake::Touch:                         // only a wake from Dark swallows (Dozing/Dimmed taps act)
        s_swallowTouch = true;
        s_swallowUpAt = 0;
        s_lastInteract = now;
        s_idle.activity(now);
        lit = true;
        break;
      case DarkWake::Boot:                          // grownups::poll sees the press (hint / 3 s hold) from here
        s_lastInteract = now;
        s_idle.activity(now);
        lit = true;
        break;
      case DarkWake::Timer:                         // silent here: the pass decides from the flags (refreshCareFlags)
        break;
      case DarkWake::Unconfirmed:                   // silent (D6): the pass charges the gap, then dark again
        break;
    }
    if (lit) display::wake();                       // SLPOUT now: its 120 ms settle overlaps the dark pass
  } else if (s_dark) {
    const uint32_t t0 = millis();
    s_dark = false;
    display::wake();                                // (no-op when the wake above already sent SLPOUT)
    lv_obj_invalidate(lv_screen_active());          // the panel still holds the pre-sleep frame
    lv_refr_now(nullptr);                           // draw the current scene first...
    display::on();                                  // ...DISPON once the panel has settled...
    backlight(s_dimmed ? BL_DIM : BL_FULL);         // ...and only then light it (no stale-frame flash)
    Serial.printf("[power] lit in %lums\n", (unsigned long)(millis() - t0));
  }
}

// lv_timer_handler, except while dark: nothing is rendered to a sleeping panel and touchRead does
// not run (the pass after a wake only charges the gap; leaveDark refreshes the whole screen).
static void lvglPass() {
  if (!s_dark) lv_timer_handler();
}

static void touchRead(lv_indev_t*, lv_indev_data_t* d) {
  if (s_swallowTouch) {                 // the tap that woke a dark screen (D6): only wakes, never acts
    int x, y;
    const uint32_t now = millis();
    if (touchPoint(x, y)) {
      s_swallowUpAt = 0;
      powerActivity();                  // a resting finger keeps the screen lit, as any finger does
    } else if (!s_swallowUpAt) {
      s_swallowUpAt = now ? now : 1;
    } else if (now - s_swallowUpAt >= SWALLOW_RELEASE_MS) {
      s_swallowTouch = false;
      Serial.println("[power] wake tap released");
    }
    s_touchDown = false;                // BOOK hold, bath, games, pethit, party: none of them see it
    d->point.x = s_tx;
    d->point.y = s_ty;
    d->state = LV_INDEV_STATE_RELEASED;
    return;
  }
  s_touchDown = touchPoint(s_tx, s_ty);
  if (s_touchDown) {
    powerActivity();
    if (pet.napping()) { pet.setNap(false); Serial.println("[care] nap over (touch)"); }
    wakeFromStageNap("touch");
  }
  if (!s_touchDown && s_lightsOutPending) lightsOut();   // BED tap released: lights out
  d->point.x = s_tx;
  d->point.y = s_ty;
  d->state = s_touchDown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

// --- rub to cuddle, tap to hop (play-and-games D1, groups 2.x) ---
// pethit forwards the pet-box touch edges; one TravelMeter classifies them. A re-press within
// BRIDGE_MS / BRIDGE_PX of a release continues the same session (resistive contact drops), so a
// session is only scored once the finger has stayed up past the bridge.
static bool petAsleep() { return pet.napping() || pet.nightSleeping() || s_dozing; }
// Cuddles, taps and the bath work only while the pet is at home and nothing modal covers it.
static bool canTouchPet() {
  return pet.presence() == Presence::Home && !s_eggOn && !s_pickerOpen && s_mode == Mode::Normal && pet_view::visible();
}

static uint8_t s_freshTricks = 0;   // tricks the last addPlayPoint() just taught (cleared by announceTricks)

// Tricks (play-and-games 8.2): inGameMode() here is a game being exited (gameFinish); taps run in Normal only. Never sick, asleep, eating, hidden or in a game (the rig refuses a
// trick while a game steers the feet). `which` < 0 picks a random known trick; false = nothing ran.
static bool performTrick(uint32_t now, int which = -1) {
  if (petAsleep() || pet.sick() || eat.active || play_.active || !(s_mode == Mode::Normal || inGameMode()) || pet.presence() != Presence::Home) return false;
  play::Trick t;
  if (which >= 0) t = (play::Trick)which;
  else if (!play::pickTrick(play_save::rec(activeSpeciesIndex()).tricks, esp_random(), t)) return false;
  const bool ok = pet_view::trick(t, now);
  if (ok) Serial.printf("[play] trick %s\n", play::trickName(t));
  return ok;
}

// The "<name> learned ..." banner of each trick, indexed by play::Trick (its bit is 1 << index).
static const TextId TRICK_LEARNED[] = {TextId::TrickFlip, TextId::TrickDance, TextId::TrickWink, TextId::TrickBow,
                                       TextId::TrickPeekaboo, TextId::TrickWiggle, TextId::TrickJump};
static_assert(sizeof(TRICK_LEARNED) / sizeof(TRICK_LEARNED[0]) == play::TRICK_COUNT, "one banner per Trick");

// Banner + one performance for a freshly learned trick (the highest new bit wins when several are new).
static void announceTricks(uint32_t now) {
  const uint8_t f = s_freshTricks;
  s_freshTricks = 0;
  int t = play::TRICK_COUNT - 1;
  while (t >= 0 && !(f & play::trickBit((play::Trick)t))) t--;
  if (t < 0) return;
  char b[48];
  const life::LifeRec& lr = activeLife();
  snprintf(b, sizeof(b), tr(TRICK_LEARNED[t]), life::named(lr) ? lr.name : activeSpecies().displayName);
  fx::banner(b, fx::Burst::Stars);
  if (pet_view::onRig()) performTrick(now, t);
}

// One play point for the active animal; tricks learned at 3 / 7 points are recorded (and saved at once).
static play_save::Rec& addPlayPoint() {
  play_save::Rec& r = play_save::rec(activeSpeciesIndex());
  const int before = r.points;
  r.points = play::addPoint(r.points);
  const uint8_t fresh = play::newTricks(before, r.points);
  play_save::markDirty();
  if (fresh) { r.tricks |= fresh; s_freshTricks |= fresh; play_save::writeNow(); }
  return r;
}

// The BOOK tap (books D2/D3): eligibility is sampled BEFORE the read and the nap wake (a sleeping or
// already reading pet does not start a counted book). `debug` (key R) counts with the gap ignored.
static void startRead(bool debug) {
  if (!s_read.pending) {
    const bool ok = activeLife().kind == (uint8_t)life::Kind::Hatched && pet.presence() == Presence::Home &&
                    pet_view::visible() && !petAsleep() && pet.emotion() != Emotion::Reading;
    s_read.pending   = true;
    s_read.startedOk = ok || debug;
    s_read.ignoreGap = debug;
    s_read.slot      = (int8_t)activeSpeciesIndex();
  }
  pet.read();
  wakeFromStageNap("care");
  careNote(life::CareKind::Read);
}

// The end of a pending read (Pet's Reading is over): count it, stamp the slot's gap, spark at the
// head and announce a trick the book taught (performed only if a trick may start; it stays learned).
static void finishRead(uint32_t now) {
  const PendingRead rd = s_read;
  s_read = PendingRead();
  const int slot = activeSpeciesIndex();
  const bool stillOk = rd.slot == slot && pet.presence() == Presence::Home && !s_pickerOpen && pet_view::visible();
  const bool have = slot < BOOK_SLOTS && (s_haveBook & (1u << slot)) && !rd.ignoreGap;
  if (slot >= BOOK_SLOTS || !play::bookCounts(rd.startedOk, stillOk, now - s_lastBookMs[slot], have)) return;
  s_lastBookMs[slot] = now;
  s_haveBook |= (uint8_t)(1u << slot);
  play_save::Rec& r = play_save::rec(slot);
  const int before = r.books;
  if (r.books < 255) r.books++;
  const uint8_t fresh = play::newBookTricks(before, r.books) & (uint8_t)~r.tricks;
  play_save::markDirty();
  if (fresh) { r.tricks |= fresh; s_freshTricks |= fresh; play_save::writeNow(); }
  int hx, hy, hw;
  if (headForFx(hx, hy, hw)) fx::burst(fx::Particle::Spark, hx, hy, 6, 50);
  Serial.printf("[play] %s book n=%u tricks=%u\n", activeSpecies().name, (unsigned)r.books, (unsigned)r.tricks);
  if (s_freshTricks) announceTricks(now);
}

static void creditCuddleSession() {
  if (s_cdBeats >= play_tune::CUDDLE_SESSION_BEATS) {
    const play_save::Rec& r = addPlayPoint();
    announceTricks(millis());
    Serial.printf("[play] %s cuddle x%d -> pts=%u tricks=%u\n", activeSpecies().name, s_cdBeats, (unsigned)r.points, (unsigned)r.tricks);
  }
  s_cdSession = false;
  s_cdBeats = 0;
}

static void onPetEdge(pethit::Edge edge, int x, int y) {
  const uint32_t now = millis();
  if (!canTouchPet()) return;
  if (edge == pethit::PRESS) {
    if (s_cdSession && play::bridges(s_cdRelMs, s_cdRelX, s_cdRelY, now, x, y)) {
      s_cuddle.sample(x, y, now);               // the same touch after a contact drop
    } else {
      if (s_cdSession) creditCuddleSession();
      s_cuddle.begin(x, y, now);
      s_cdSession = true;
      s_cdBeats = 0;
    }
    s_cdDown = true;
  } else if (edge == pethit::PRESSING) {
    if (!s_cdDown) return;
    if (s_cuddle.sample(x, y, now)) {           // a beat (paced, jitter-filtered)
      if (petAsleep()) {
        fx::burst(fx::Particle::Heart, x, y - 8, 1, 8);   // a sleeping pet gets a heart only: no needs, no waking
      } else {
        pet.addFun(play_tune::CUDDLE_FUN);
        if (s_cdBeats == 0) fx::say(&icon_need_fun_16, tr(TextId::PlayHihi));
        s_cdBeats++;
        fx::burst(fx::Particle::Heart, x, y - 8, 1, 8);
        s_happyUntil = now + 1500;
      }
    }
  } else {   // RELEASE
    if (!s_cdDown) return;
    s_cdDown = false;
    s_cdRelMs = now; s_cdRelX = x; s_cdRelY = y;
    if (s_cuddle.end(now)) {
      s_cdSession = false;
      if (!petAsleep() && !pet.sick() && !eat.active && !play_.active && !pet_view::tricking()) {
        if (!performTrick(now)) pet_view::hop(now);   // a tap: a random learned trick, else a small hop
      }
    }
  }
}

// Babies' naps and a grown-up's favourite flourish (hatch-and-grow D13, D10). Once per frame.
static void lifeBehaviourTick(uint32_t now, bool home) {
  static uint32_t last = 0;
  const uint32_t dt = (last && !s_dark) ? now - last : 0;   // a dark gap's awake time is accrued by chargeCare (power-saving D7)
  last = now;
  const life::LifeRec& r = activeLife();
  const bool hatched = r.kind == (uint8_t)life::Kind::Hatched;
  const bool idleScene = s_mode == Mode::Normal && !eat.active && !play_.active && !cln.active && !slp.active &&
                         !s_bubble.active && !s_party.active && !s_pickerOpen && !namepad::isOpen() && !s_eggOn;

  // ---- naps: awake time counts while the pet is up, at home, in the daytime, with a known clock ----
  if (s_napEndMs && !pet.stageNapping()) { s_napEndMs = 0; s_napAwakeMs = 0; }   // a care action ended it (Pet::careHook)
  if (pet.emotion() == Emotion::Excited || s_touchDown || pet.night()) s_napAwakeMs = 0;
  const life::NapPolicy np = hatched ? life::napPolicy((life::Stage)r.stage) : life::NapPolicy{0, 0};
  if (pet.stageNapping()) {
    if (!home || pet.night() || pet.schoolWindow() || (int32_t)(now - s_napEndMs) >= 0) wakeFromStageNap("done");
  } else if (np.awakeMin && home && idleScene && !pet.night() && !pet.schoolWindow() && !pet.napping() &&
             !pet.nightSleeping() && !pet.sick() && s_timeSynced) {
    s_napAwakeMs += dt;
    if (s_napAwakeMs >= np.awakeMin * 60000u / NAP_SCALE_DIV) {
      pet.setStageNap(true);
      s_napEndMs = now + np.napMin * 60000u / NAP_SCALE_DIV;
      if (s_napEndMs == 0) s_napEndMs = 1;
      Serial.printf("[life] nap start (%u min)\n", (unsigned)np.napMin);
    }
  } else if (!np.awakeMin) {
    s_napAwakeMs = 0;
  }

  // ---- favourite flourish: a grown-up, home, Happy, awake, about every 4 minutes ----
  life::Style style = hatched && r.stage == (uint8_t)life::Stage::Grown ? (life::Style)r.style : life::Style::None;
#ifdef DEBUG_KEYS
  if (s_dbgStyle >= 0) style = (life::Style)(s_dbgStyle + 1);
#endif
  if (style == life::Style::None || !home || !idleScene || pet.emotion() != Emotion::Happy || pet.stageNapping() ||
      pet.nightSleeping() || fx::speaking() || !pet_view::visible()) {
    return;
  }
  if (s_nextFlourish == 0) { s_nextFlourish = now + FLOURISH_EVERY_MS; return; }
  if ((int32_t)(now - s_nextFlourish) < 0) return;
  s_nextFlourish = now + FLOURISH_EVERY_MS;
  int hx = 160, hy = 90, hw = 0;
  headForFx(hx, hy, hw);
  switch (style) {
    case life::Style::Sparkly:    fx::burst(fx::Particle::Spark, hx, hy + 8, 6, 44); break;
    case life::Style::Sporty:     pet_view::hop(now); break;
    case life::Style::Sleepyhead: fx::say(&icon_moon); break;      // a yawn: a drowsy bubble (no new body art)
    case life::Style::Foodie:     fx::say(&icon_treat); break;     // thinking of a snack
    default: break;
  }
  Serial.printf("[life] flourish style %u\n", (unsigned)style);
}

static const char* const WISH_NAME[] = {"none", "food", "drink", "play", "clean", "medicine"};   // indexed by Wish

// Once per frame (D8): a wish first (3.8 s on, the next wish 12 s after it hides), else while Happy the
// next daydream (the next one 20 s after). Only on the plain home screen with a hatched, awake pet and
// nothing else going on; a pause, a changed or granted wish, or a mood change hides it at once.
// Returns the picture to show (nullptr = none).
static const void* bubbleTick(uint32_t now) {
  BubbleAnim& b = s_bubble;
  const Emotion e = shownEmotion();
  const bool allowed = activeLife().kind == (uint8_t)life::Kind::Hatched && petShownNow() &&
                       !slp.active && !pet.napping() && !pet.stageNapping() && !pet.nightSleeping() &&
                       !eat.active && !play_.active && !cln.active && s_mode == Mode::Normal && !s_party.active &&
                       !s_pickerOpen && !namepad::isOpen() && !pet_view::tricking() && e != Emotion::Reading;
  const Wish w = pet.wish();
  if (b.active) {
    const char* why = !allowed ? "paused" : w != b.what ? "wish changed"
                    : (b.what == Wish::None && e != Emotion::Happy) ? "mood" : nullptr;
    if (why || now - b.start >= BUBBLE_ON_MS) {
      if (why) Serial.printf("[bubble] hide (%s)\n", why);
      b.active = false;
      b.next = now + WISH_GAP_MS;
    }
  }
  const Species& sp = activeSpecies();
  if (!b.active && allowed && (int32_t)(now - b.next) >= 0) {
    if (w != Wish::None) {
      if (anim::wishPicture(w)) {
        b.active = true; b.start = now; b.what = w; b.next = now + BUBBLE_ON_MS + WISH_GAP_MS;   // (a hide moves it)
        Serial.printf("[bubble] wish %s\n", WISH_NAME[(int)w]);
      }
    } else if (e == Emotion::Happy && sp.dreamN > 0 && (int32_t)(now - b.next) >= (int32_t)(DREAM_GAP_MS - WISH_GAP_MS)) {
      b.dream = (b.dream + 1) % sp.dreamN;
      b.active = true; b.start = now; b.what = Wish::None; b.next = now + BUBBLE_ON_MS + WISH_GAP_MS;
      Serial.printf("[bubble] dream %d\n", b.dream);
    }
  }
  if (!b.active) return nullptr;
  if (b.what != Wish::None) return anim::wishPicture(b.what);
  return b.dream < sp.dreamN ? sp.dreams[b.dream] : nullptr;
}

// Once per frame: score a finished session after the bridge time; recover from a lost RELEASE.
static void cuddleTick(uint32_t now) {
  if (s_cdDown && !s_touchDown) onPetEdge(pethit::RELEASE, s_cdRelX, s_cdRelY);   // pethit hid mid-touch: no release edge came
  if (s_cdSession && !s_cdDown && now - s_cdRelMs > play_tune::BRIDGE_MS) creditCuddleSession();
  if (s_happyUntil && (int32_t)(now - s_happyUntil) >= 0) s_happyUntil = 0;
  pethit::enable(canTouchPet());
}

// The action bar (candy-redesign D5): one entry per round button, in order. Later
// changes edit this table (context slot, extra actions); ids are ui::Btn.
static const ActionDef ACTIONS[] = {
  {ui::BTN_FEED,  &icon_bowl, theme::MINT},
  {ui::BTN_DRINK, &icon_drop, theme::SKY_CANDY},
  {ui::BTN_PLAY,  &icon_ball, theme::PLAY_PINK},
  {ui::BTN_CLEAN, &icon_soap, theme::LAVENDER},
  {ui::BTN_CTX,   &icon_treat, theme::PEACH},   // context slot: icon follows applyContext()
  {ui::BTN_BOOK,  &icon_book, theme::SUN},
};

// The play menu's choices (mini-games "Play menu"). Quick play is the old PLAY: the next short
// animation + one play. Catch / Memory open their game shell (groups 6-7 fill them in).
static void onMenuChoice(playmenu::Choice c) {
  using playmenu::Choice;
  const bool ok = pet.presence() == Presence::Home && !s_eggOn && !pet.nightSleeping();
  if (c == Choice::Close || !ok) { setMode(Mode::Normal); return; }
  if (c == Choice::Quick) {
    const uint32_t now = millis();
    setMode(Mode::Normal);
    pet.play(); startPlay(now); rewardFor(Reward::Play);
    careNote(life::CareKind::Play);
    return;
  }
  setMode(c == Choice::Catch ? Mode::Catch : Mode::Memory);
}
// Hook (groups 6-7): a game round that counted calls careNote(life::CareKind::Play) before this.
static void onGameClose() { setMode(Mode::Normal); }

// --- the two games (play-and-games groups 6-7) ---
static void petFeetHook(bool on, int x, int y) { pet_view::setFeetOverride(on, x, y); }
static bool petMouthHook(int& mx, int& my, int& hw) {
  if (!pet_view::visible()) return false;
  const SpeciesAnchors a = pet_view::anchors();
  int hx, hy, half;
  mx = a.mouthX; my = a.mouthY;
  hw = petHeadAnchor(hx, hy, half) ? half : 36;
  return true;
}
static void petMouthOpenHook() { pet_view::mouthCue(pet_view::Mouth::Open); }

static void gameStart(Mode m) {
  const uint32_t now = millis();
  logHeap(m == Mode::Catch ? "catch start" : "memory start");
  if (m == Mode::Catch) {
    int fw = 0, fh = 0;
    const lv_image_dsc_t* food = anim::foodImage(&fw, &fh);
    if (!food) Serial.printf("[play] %s has no food art: catch drops stars only\n", activeSpecies().name);
    static const catch_game::PetHooks hooks = {petFeetHook, petMouthHook, petMouthOpenHook};
    catch_game::start(now, hooks, food, fw, fh, (int)(s_bodyScale * 256.f + 0.5f), esp_random());
  } else {
    const PartSet* sets[8];
    int n = 0;
    for (int i = 0; i < speciesCount() && n < 8; i++)
      if (speciesAt(i).parts) sets[n++] = speciesAt(i).parts;
    memory_game::start(lv_screen_active(), sets, n, now, esp_random());
    draw::show(ui::sceneRoot(), false);   // the board covers the scene: skip drawing it (restored in gameFinish)
  }
}

static void gameFinish(Mode m) {
  const uint32_t now = millis();
  int n;
  bool full = false;
  if (m == Mode::Catch) { n = catch_game::count(); catch_game::stop(); }
  else {
    n = memory_game::pairsFound();
    full = memory_game::complete();
    memory_game::stop();
    draw::show(ui::sceneRoot(), true);
    ui::repaint();
  }
  logHeap(m == Mode::Catch ? "catch end" : "memory end");
  if (n <= 0) {                                   // nothing caught / found: no play, no failure
    Serial.printf("[play] %s: nothing -> no play\n", m == Mode::Catch ? "catch" : "memory");
    fx::say(&icon_ball, tr(TextId::PlayTryAgain));
    return;
  }
  pet.play();                                     // Fun up, weight burn (care rules)
  careNote(life::CareKind::Play);                 // a counted round feeds the style (hatch-and-grow 6.1)
  s_happyUntil = now + 1500;
  play_save::Rec& r = addPlayPoint();
  char b[48];
  if (m == Mode::Catch) {
    const bool best = play::updateBest(r.bestCatch, n);
    if (best) play_save::writeNow();
    snprintf(b, sizeof(b), tr(TextId::PlayCaught), n);
    if (best) {
      const size_t l = strlen(b);
      snprintf(b + l, sizeof(b) - l, " %s", tr(TextId::PlayNewBest));
    }
    fx::banner(b, fx::Burst::Stars);
    Serial.printf("[play] catch %d%s -> pts=%u best=%u\n", n, best ? " (new best)" : "", (unsigned)r.points, (unsigned)r.bestCatch);
  } else {
    if (full) fx::banner(tr(TextId::PlayAllPairs), fx::Burst::Hearts);
    else { const SpeciesAnchors a = pet_view::anchors(); fx::burst(fx::Particle::Heart, a.mouthX, a.mouthY - 6, 2, 30); }
    Serial.printf("[play] memory %d pair(s)%s -> pts=%u\n", n, full ? " (all)" : "", (unsigned)r.points);
  }
  if (s_freshTricks) announceTricks(now);                          // the new trick, performed once
  else performTrick(now);                                          // else a known one, if any (D9: a happy pet shows off)
}

// The bedtime lamp: lays the blanket if needed (bedtime did), tucks the pet in, lights out after the tap lifts.
static void onLamp() {
  pet.tuckIn();
  if (pet.tucked()) s_lightsOutPending = true;
  if (pet.tucked() && !pet.state().missedBedtime) careNote(life::CareKind::TuckIn);   // within the bedtime hour
  logCare("tuck-in");
  setMode(Mode::Normal);                                      // closes bedtime ...
  bedtime::showSleeping(pet.tucked() && pet.nightSleeping(), petBox());   // ... the blanket stays on the sleeping pet
}

// One handler for all six buttons (LV_EVENT_PRESSED = the press edge): care
// actions and the BOOK read. All of them rest while the pet is away.
static void onButton(lv_event_t* e) {
  const int b = (int)(intptr_t)lv_event_get_user_data(e);
  const uint32_t now = millis();
  if (s_pickerOpen) return;
  if (b == ui::BTN_CTX && s_ctx == Ctx::Bed) {         // the tuck-in control opens bedtime; pressing it again closes it (D4)
    setMode(s_mode == Mode::Bedtime ? Mode::Normal : Mode::Bedtime);
    return;
  }
  if (b != ui::BTN_CLEAN) setMode(Mode::Normal);      // any other button ends a bath first, then acts (D2)
  if (b == ui::BTN_CTX) { doContext(now); return; }   // HOME works while away; the others rest
  if (pet.presence() != Presence::Home) return;       // BOOK hold -> picker still works (loop)
  switch (b) {
    case ui::BTN_BOOK:  startRead(false); return;     // instant on press, like the others; counted when it ends (books D3)
    case ui::BTN_FEED:  wakeFromStageNap("care"); pet.meal();  startEat(now, (int)Consume::Food); rewardFor(Reward::Feed); break;
    case ui::BTN_DRINK: wakeFromStageNap("care"); pet.drink(); startEat(now, (int)Consume::Water); rewardFor(Reward::Drink); break;
    case ui::BTN_PLAY:                                // the play menu (mini-games); a sleeping pet only answers sleepily
      if (s_eggOn) break;
      if (pet.nightSleeping()) fx::say(&icon_moon, tr(TextId::PlaySleeping));
      else setMode(Mode::Menu);
      break;
    case ui::BTN_CLEAN: setMode(s_mode == Mode::Bath ? Mode::Normal : Mode::Bath); break;   // the sponge bath (D3); CLEAN again ends it
  }
}

// Grown-ups' settings confirm -> Open (picker gear or BOOT, D13): persist the pet,
// then restart into settings mode. Leaving settings mode restarts into the pet.
static void openSettingsFromPet() {
  save::writeNow(pet);
  setupmode::restartInto(setupmode::Intent::Settings);
}

// Display + touch bring-up, shared by the pet boot and setup mode (setupmode::Hooks).
static void displayBegin() {
  tft.init();                    // no TFT_BACKLIGHT_ON: init() leaves GPIO21 alone (power-saving D8)
  tft.setRotation(1);            // landscape 320x240, upright (the only orientation)
  ledcAttach(TFT_BL, 5000, 8);
  backlight(0);                  // stays dark: lit only after the first frame (setup() end / setup mode)
  display::begin(tft);
}
static void touchBegin() {
  touchSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
  ts.begin(touchSPI);
  ts.setRotation(1);
}

// Developer seed (first-time-setup D16): with SETUP_SKIP=1
// in .env and no stored settings, write the .env network/timezone/location as
// complete settings, so a dev board boots straight into the pet.
static void devSeed() {
#if defined(SETUP_SKIP) && SETUP_SKIP
  if (settings::present()) return;
  setup_rules::SetupValues v = setup_rules::emptyValues();
  strlcpy(v.ssid, SEED_WIFI_SSID, sizeof(v.ssid));
  strlcpy(v.pass, SEED_WIFI_PW, sizeof(v.pass));
  strlcpy(v.tzPosix, SEED_TZ, sizeof(v.tzPosix));
  v.lat100 = (int16_t)lroundf((float)SEED_LAT * 100.0f);
  v.lon100 = (int16_t)lroundf((float)SEED_LON * 100.0f);
  v.lang = UI_DEFAULT_LANG;
#ifdef SEED_LANG
  v.lang = (SEED_LANG[0] == 'e' || SEED_LANG[0] == 'E') ? UI_LANG_EN : UI_LANG_NL;
#endif
#ifdef SEED_CHILD_NAME
  strlcpy(v.childName, SEED_CHILD_NAME, sizeof(v.childName));
#endif
#ifdef SEED_BIRTHDAY      // "YYYY-MM-DD"
  { unsigned y = 0, m = 0, d = 0;
    if (sscanf(SEED_BIRTHDAY, "%u-%u-%u", &y, &m, &d) == 3) { v.birthYear = y; v.birthMonth = m; v.birthDay = d; } }
#endif
  if (settings::save(v) && settings::setSeeded(true) && settings::setComplete(true))
    Serial.println("[setup] settings: seeded from .env (SETUP_SKIP)");
#endif
}

// Which boots start with the screen dark (power-saving D8, "The screen never lights by itself at night"):
// the nightly time check (record), and an unexpected reset (panic, watchdog, brownout, an LVGL assert) inside the night
// window by the clock (synced, or kept: syncTime ran first). Power-on and settings restarts light.
static void decideDarkBoot() {
  const esp_reset_reason_t rr = esp_reset_reason();
  if (s_darkBoot == DarkBoot::None && s_timeSynced &&
      (s_swCrash || rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT ||
       rr == ESP_RST_BROWNOUT)) {
    const time_t t = time(nullptr);
    struct tm lt;
    localtime_r(&t, &lt);
    if (care::inNight(s_schedule, lt.tm_hour * 60 + lt.tm_min)) s_darkBoot = DarkBoot::NightReset;
  }
  if (s_darkBoot != DarkBoot::None && kNoSleep) {   // a POWER_NO_SLEEP build cannot stay dark: boot lit
    Serial.println("[power] dark boot skipped (POWER_NO_SLEEP)");
    s_darkBoot = DarkBoot::None;
  }
  if (s_darkBoot != DarkBoot::None)
    Serial.printf("[power] dark boot (%s, reset reason %d): the backlight stays 0\n",
                  s_darkBoot == DarkBoot::TimeCheck ? "time check"
                  : s_darkBoot == DarkBoot::ClockRetry ? "clock retry" : "reset at night", (int)rr);
}

void setup() {
  // Backlight off FIRST (power-saving D8): nothing lights the panel before a frame is drawn. The
  // bootloader's ~0.3 s before this is out of firmware reach (GPIO21 floats there).
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, LOW);
  static const uint8_t RGB_LED[] = {4, 16, 17};   // the CYD's RGB LED, active low: off for good
  for (uint8_t p : RGB_LED) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }
  Serial.begin(115200);
  logHeap("boot");
  takePowerRec();                      // the nightly time check's record (before anything restarts again)

  // Boot gate (first-time-setup D2), before anything heavy: no completed settings
  // or a request to open settings -> setup mode, which never builds the pet and
  // always leaves by restart.
  settings::begin();
  devSeed();
  setLanguage(settings::language() == UI_LANG_EN ? Lang::EN : Lang::NL);   // before any label is built (D12)
  Serial.printf("[setup] language %s\n", language() == Lang::EN ? "EN" : "NL");
  s_schedule = settings::schedule();   // stored school/bed/holiday values over the compiled defaults
#ifdef SCHEDULE_FROM_BUILD
  {   // developer only: the -DCARE_* times win over the stored ones (shift the schedule without the portal)
    const care::Schedule d = care::defaultSchedule();
    s_schedule.schoolDays = d.schoolDays;
    s_schedule.schoolStartMin = d.schoolStartMin;
    s_schedule.schoolEndMin = d.schoolEndMin;
    s_schedule.bedtimeMin = d.bedtimeMin;
    s_schedule.wakeMin = d.wakeMin;
    Serial.println("[care] SCHEDULE_FROM_BUILD: the build's CARE_* times override the settings");
  }
#endif
  const setupmode::Intent intent = setupmode::takeBootIntent();
  if (!settings::complete() || intent != setupmode::Intent::None) {
    static const setupmode::Hooks hw = {displayBegin, touchBegin, touchPoint, backlight};
    const bool firstTime = !settings::complete() || intent == setupmode::Intent::FirstTime;
    setupmode::run(hw, firstTime, !settings::present() || intent == setupmode::Intent::FirstTime);
  }

  // Parts arena FIRST, while the heap is least fragmented: one 72,000 B block.
  s_arena = static_cast<uint8_t*>(malloc(ARENA_BYTES));
  if (!s_arena) Serial.println("[arena] !!! parts arena malloc FAILED — every part draws from flash");
  s_ballBuf = static_cast<uint8_t*>(malloc(BALL_BYTES));
  logHeap("arena + ball");


  // WiFi + NTP BEFORE LVGL: the WiFi driver needs ~55 KB of heap while it's up,
  // and it's only used this once (then switched off). Built after LVGL's object
  // tree, the driver failed to init its rx buffers.
#ifdef DEBUG_OFFLINE
  Serial.println("[daynight] DEBUG_OFFLINE: WiFi/NTP skipped (clock unknown)");
#else
  syncTime();             // one-shot NTP clock set (non-fatal)
  armClockRetry();        // failed with no kept clock: ask again later, dark (quiet restart)
#endif
  logHeap("wifi off");
  decideDarkBoot();       // after syncTime: the night is read from the (synced or kept) clock

  displayBegin();
  logHeap("lvgl display");

  // Persisted state (NVS): save::restore sets the ACTIVE species.
  save::begin();
  save::setClockKnown(s_timeSynced);   // every write stamps last-seen (0 while the clock is unknown)
  save::restore(pet);   // v2 (or a one-time v1 migration); a v1 dead=1 migrates to away
  const uint32_t lastSeenAtBoot = save::lastSeen();
  // Life records (own NVS key "life"): load, then reconcile the clock and recompute stages
  // BEFORE the catch-up below (which uses the stage's need rate). The catch-up is skipped while
  // the active record is not hatched (task 2.3).
  save::restoreLife(pet);
  lifeRefreshAll("boot");              // also sets the stage need rate (applyNeedRate), before the catch-up
  play_save::begin();   // own NVS key "play": points, tricks, best catch per animal (play-and-games D8)
  Serial.printf("[play] tr: %s | %s\n", tr(TextId::PlayCaught), tr(TextId::TrickFlip));   // 1.4 check: Dutch by default
  Serial.printf("[life] active %s kind%u stage%u rate%u\n", activeSpecies().name,
                save::lifeRec(activeSpeciesIndex()).kind, save::lifeRec(activeSpeciesIndex()).stage,
                life::needRateQ8((life::Stage)save::lifeRec(activeSpeciesIndex()).stage));
  // Holiday mode (first-time-setup D14): saved in settings mode, applied once to the
  // active pet, before the catch-up (which then skips it: at grandma's). Persist the
  // pet first, then clear the flag, so a power cut can't lose the trip.
  // An egg has no use for it: the option clears without effect (hatch-and-grow).
  if (settings::holidayPending()) {
    if (save::lifeRec(activeSpeciesIndex()).kind == (uint8_t)life::Kind::Hatched) {
      CareState c = pet.state();
      c.away = true;
      pet.restore(c);
      save::writeNow(pet);
      Serial.println("[setup] holiday mode: the pet went to grandma's");
    } else {
      Serial.println("[setup] holiday mode: ignored (the animal is still an egg)");
    }
    settings::setHolidayPending(false);
  }

  // Object tree, back to front: scene, pet, foreground, controls; picker on top.
  lv_obj_t* scr = lv_screen_active();
  theme::init();                        // shared styles + fonts, before any control is built
  ui::buildScene(scr);
  logHeap("scene objects");
  pet_view::begin(ui::sceneRoot(), s_arena, s_arena ? ARENA_BYTES : 0);   // rig objects after the scene
  pet_view::onSpeciesChanged();                          // place; attach the rig (parts into the arena)
  logHeap("rig attached");
  gift::setHeadAnchor(petHeadAnchor);
  gift::build(ui::sceneRoot());        // the worn gift: on the pet, behind every foreground effect (daydream, food, Z's, toys)
  anim::buildForeground(ui::sceneRoot());
  s_ballImg = lv_image_create(ui::sceneRoot());
  lv_image_set_pivot(s_ballImg, BALL_PX / 2, BALL_PX / 2);
  draw::show(s_ballImg, false);
  s_kite = draw::obj(ui::sceneRoot(), 0, 0, 14, 17, kiteDraw);
  draw::show(s_kite, false);
  fx::seed(esp_random());
  fx::setHeadAnchor(headForFx);
  fx::build(ui::sceneRoot());          // particle pool + speech bubble, in front of the pet
  pethit::build(ui::sceneRoot(), onPetEdge);   // the pet touch layer: above the pet + effects, below every control (D1)
  pethit::setBox(spriteX(), spriteY(), spriteW(), spriteH());
  logHeap("foreground objects");
  ui::buildControls(scr);
  hud::build(scr);                     // top bar: name, age, badge, heart meters
  refreshHudName();
  logHeap("controls");
  actionbar::build(scr, ACTIONS, sizeof(ACTIONS) / sizeof(ACTIONS[0]), onButton);
  bath::build(scr);                    // sponge + progress bar + bubbles (hidden): over the controls, under the egg screen
  bedtime::build(scr, onLamp);         // blanket + lamp (hidden): beside the bath objects
  catch_game::build(scr);              // the five falling items (hidden): under the game close control
  gameshell::build(scr, onGameClose);  // the game close control + placeholder title (hidden)
  egg::build(scr);                     // egg screen overlay (hidden): over the controls, under the banner
  lv_obj_add_event_cb(egg::overlay(), onEggPress, LV_EVENT_PRESSED, nullptr);
  fx::buildBanner(scr);                // after the action bar: the banner draws over the buttons
  applyContext();
  logHeap("objects built");

  touchBegin();
  lv_indev_t* indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchRead);
  lv_timer_set_period(lv_indev_get_read_timer(indev), 10);   // ~100 Hz, like the old polling
  grownups::begin({openSettingsFromPet, settings::factoryReset});   // BOOT button; 3 s erase hold = factory reset (D15)

  updateDayNight(true);   // starting phase (scene exists now) before the first paint
  // A boot inside the night is not a bedtime and not a care action: the pet is asleep at once (no
  // fresh wake window that would decay a need or show it awake; the quiet restart changes no need).
  if (pet.night()) { pet.sleepNow(); Serial.println("[care] boot at night: asleep at once"); }
  if (save::lifeRec(activeSpeciesIndex()).kind == (uint8_t)life::Kind::Hatched)
    runCatchUp(lastSeenAtBoot, "boot"); // after restore + the first night/school flags (D8)
  else
    Serial.println("[care] catch-up skipped: the animal is still an egg (needs are frozen)");
  applyContext();

  engine.start(millis());
  engine.forcePose(shownEmotion());
  s_wasHome = pet.presence() == Presence::Home;
  pet_view::setVisible(s_wasHome);
  syncEggScreen(millis());   // an egg: the egg screen replaces the pet; a hatched pet: its stage's proportions
  scheduleNaming(millis(), NAME_AFTER_BOOT_MS);   // hatched but unnamed (a power cut mid-naming): ask again

  ui::setPoops(pet.poopCount());
  {
    const uint8_t v[4] = {pet.hunger(), pet.thirst(), pet.fun(), pet.hygiene()};
    hud::setNeeds(v, Pet::LOW_THRESHOLD);
  }
  lastStats[0] = pet.hunger(); lastStats[1] = pet.thirst();
  lastStats[2] = pet.fun();    lastStats[3] = pet.hygiene();
  lastPoop = pet.poopCount();
  lastTick = millis();
  s_lastInteract = lastTick;
  if (s_retryBoot && !s_timeSynced) {  // the retry failed again: the pet was untouched this long (the offline nap goes on)
    s_lastInteract = lastTick - s_retryUntouchedMs;
    if (s_retryUntouchedMs >= NAP_AFTER_MS) { pet.setNap(true); logCare("offline nap (after the clock retry)"); }
  }
  s_idle.reset(lastTick);
  Serial.printf("[care] school days=0x%02X %u-%u  night %u-%u (min)\n", s_schedule.schoolDays,
                s_schedule.schoolStartMin, s_schedule.schoolEndMin, s_schedule.bedtimeMin, s_schedule.wakeMin);
  {   // D11 accessors, as other features read them (the name is shown only by the candy font)
    uint8_t bm = 0, bd = 0;
    const bool bday = settings::birthday(bm, bd);
    Serial.printf("[setup] child name '%s', birthday %s %u/%u, language %s\n", settings::childName(),
                  bday ? "set" : "none", (unsigned)bd, (unsigned)bm, settings::language() == UI_LANG_EN ? "EN" : "NL");
  }
  logHeap("setup done");               // before the first frame: comparable with the earlier runs
  if (s_darkBoot != DarkBoot::None) {  // D8: no frame, no backlight; the panel sleeps, the loop starts Dark
    s_idle.startDark(lastTick);
    enterDark();                       // save, backlight 0, panel asleep: exactly the state after a normal enterDark
    logCare("dark boot");
    return;
  }
  // The first frame, then the backlight: the one place a boot lights the screen (D8).
  lv_refr_now(nullptr);
  backlight(BL_FULL);
  logHeap("first frame");
}

void loop() {
  powerDarkPoint();   // power-saving D5/D6: goes dark / light-sleeps / leaves dark; BEFORE `now` and the care tick
  const uint32_t now = millis();

  // Apply a latched species swap at exactly ONE point — the top of loop() (AD-13).
  // Render the "swapping..." beat first, so it is actually seen.
  if (s_pendingSwap >= 0) {
    const int idx = s_pendingSwap;
    s_pendingSwap = -1;
    lv_refr_now(nullptr);
    applySpeciesSwap(idx);
    hidePicker();
  }

#ifdef DEBUG_KEYS
  // Dev-only serial triggers (build with -DDEBUG_KEYS). The touch UI is the
  // shipping path; these just let a soak/verification run drive the device.
  while (Serial.available()) {
    const int c = Serial.read();
    const bool homeNow = pet.presence() == Presence::Home;
    if (c != 'Z' && c != 'i' && c != 'l') powerActivity();   // a debug key counts as activity, except Z and the read-only state dumps
    if (c == 'Z') powerApply(s_idle.skip(millis()));          // next idle stage now (Awake > Dozing > Dimmed; Dark in group 4)
    else if (grownups::debugKey(c)) {}         // T virtual BOOT, Y open, C cancel
    else if (c == 'O') grownups::openSettingsConfirm();   // as after a 3 s gear hold
    else if (c == '0') frame_prof::toggle();   // frame profiler: where the refresh time goes (every 3 s)
    else if (c == '9') frame_prof::dump();     // the object tree, for mapping the profiler's #indices
    else if (c == '6') frame_prof::probe();    // calibration: extra invalidated areas every loop
    else if (c == '7' && life::partyPending(activeLife()) && !s_party.active) startParty(now);   // the growing-up party without a touch
    else if (c == '8' && namepad::isOpen()) onNamed(activeSpecies().displayName);   // accept the keypad's default name
    else if (c == 'v' && homeNow && !s_eggOn && !pet.nightSleeping() && s_mode == Mode::Normal && !s_pickerOpen && !namepad::isOpen()) setMode(Mode::Catch);   // catch round; a synthetic finger sweeps it
    else if (c == 'j' && homeNow && !s_eggOn && !pet.nightSleeping() && s_mode == Mode::Normal && !s_pickerOpen && !namepad::isOpen()) { setMode(Mode::Memory); s_dbgMemSolve = true; }   // memory game, auto-solved
    else if (c == '1') { decor::setDate(0, 0); Serial.println("[prof] A/B: decor off (until reboot)"); }
    else if (c == '2') { static bool on = true; on = !on; ui::setScenery(on); Serial.printf("[prof] A/B: scenery %d\n", on); }
    else if (c == '3') { static bool on = true; on = !on; hud::setVisible(on); Serial.printf("[prof] A/B: hud %d\n", on); }
    else if (c == '4') { static bool on = true; on = !on; actionbar::setVisible(on); Serial.printf("[prof] A/B: actionbar %d\n", on); }
    else if (c == 'E') {                  // reset life to fresh: panda = egg, the others unstarted
      for (int i = 0; i < speciesCount(); i++)
        life::clear(save::lifeRec(i), i == findSpecies("panda") ? life::Kind::Egg : life::Kind::Unstarted);
      save::markLifeDirty();
      save::writeLifeNow();
      Serial.println("[life] DEBUG: reset to fresh (panda=egg); restarting");
      Serial.flush();
      esp_restart();
    }
    else if (c == 'W' && s_eggOn) { activeLife().warmth = 99; activeLife().tapPts = 0; s_eggSavedW = 99; Serial.println("[life] DEBUG: warmth 99"); }   // next step hatches
    else if (c == 'u' && s_eggOn) {       // +25 warmth (cracks at 33 / 66 / 90)
      life::LifeRec& r = activeLife();
      r.warmth = r.warmth > 75 ? 99 : (uint8_t)(r.warmth + 25);
      egg::wobble(now);
      Serial.printf("[life] DEBUG: warmth %u\n", r.warmth);
    }
    else if (c == 't') {                  // grant every trick and perform the next one (flip, dance, ...)
      static int nextTrick = 0;
      play_save::rec(activeSpeciesIndex()).tricks |= play::ALL_TRICKS;
      play_save::markDirty();
      Serial.printf("[play] DEBUG: trick %s\n", performTrick(now, nextTrick) ? "ok" : "refused");
      nextTrick = (nextTrick + 1) % play::TRICK_COUNT;
    }
    else if (c == 'Q') pet_view::hop(now);   // the tap hop alone (frame-time reference for the tricks)
    else if (c == 's' && !s_pickerOpen && !s_eggOn && !namepad::isOpen()) s_pendingSwap = (activeSpeciesIndex() + 1) % speciesCount();
    else if (c == 'P' && !s_pickerOpen && !s_eggOn && !namepad::isOpen()) openPicker();
    else if (c == 'B' && s_pickerOpen) closePicker();
    else if (c == 'h') logHeap("probe");
    else if (c == 'G') { save::writeNow(pet); setupmode::restartInto(setupmode::Intent::Settings); }
    else if (c == 'U') { save::writeNow(pet); setupmode::restartInto(setupmode::Intent::FirstTime); }
    else if (c == '!') { Serial.println("[power] DEBUG: abort (a crash at night must boot dark)"); Serial.flush(); abort(); }
    else if (c == 'X') { save::writeNow(pet); settings::forget(); Serial.flush(); esp_restart(); }   // dev: drop the settings (re-seed)
    else if (c == 'L' && !s_pickerOpen) {   // toggle NL/EN and relabel (picker re-reads tr() on open)
      setLanguage(language() == Lang::NL ? Lang::EN : Lang::NL);
      ui::relabel();
      lv_obj_update_layout(lv_screen_active());
      Serial.printf("[lang] %s:", language() == Lang::NL ? "NL" : "EN");
      Serial.printf(" %s / %s\n", tr(TextId::CtxHome), tr(TextId::PickChoose));
    }
    else if (!s_pickerOpen) {
      if      (c == 'F') { pet.update(3600000); logCare("+1h"); }
      else if (c == 'i') {
        logCare("state");
        const time_t t = time(nullptr);
        struct tm lt;
        localtime_r(&t, &lt);
        Serial.printf("[daynight] clock %s, %02d:%02d:%02d local, last sync %lld, last check %lld\n",
                      s_timeSynced ? "known" : "unknown", lt.tm_hour, lt.tm_min, lt.tm_sec,
                      (long long)s_lastSyncUtc, (long long)s_lastCheckUtc);
      }
      else if (c == 'H') { pet.callHome(); logCare("home"); }
      else if (c == 'R') {                    // a BOOK read that counts, gap ignored; its end runs as normal (books D11)
        const bool ok = homeNow && !s_eggOn && s_mode == Mode::Normal && !namepad::isOpen() &&
                        activeLife().kind == (uint8_t)life::Kind::Hatched;
        if (ok) startRead(true);
        Serial.printf("[play] DEBUG: counted read %s\n", ok ? (s_read.ignoreGap ? "started" : "joins a pending read") : "refused");
      }
      else if (c == 'm') { pet.medicine(); logCare("medicine"); }
      else if (c == 'x' && homeNow) { pet.snack(); startEat(now, (int)Consume::Snack); logCare("snack"); }
      else if (c == 'D') { s_dbgNight = 0; pet.setNight(false); logCare("forced day"); }
      else if (c == 'N') { s_dbgNight = 1; pet.setNight(true);  logCare("forced night"); }
      else if (c == 'K') runCatchUp((int64_t)time(nullptr) - 8 * 3600, "K (8 h)");
      else if (c == 'b') { pet.tuckIn(); if (pet.tucked()) lightsOut(); logCare("tuck-in"); }
      else if (c == 'M') {                    // 6.1: school/night at 10:00 instead of the real minute (toggle)
        s_dbgMin = s_dbgMin < 0 ? 10 * 60 : -1;
        updateDayNight(false);
        logCare(s_dbgMin < 0 ? "clock: real minute" : "clock: 10:00");
      }
      else if (c == 'V' && s_timeSynced) {    // 6.1: school holiday (RAM only) covering today -> ended yesterday -> none
        static int step = 0;
        step = (step + 1) % 3;
        const time_t t = time(nullptr), y = t - 86400;
        struct tm a, b; localtime_r(&t, &a); localtime_r(&y, &b);
        const uint32_t today = (uint32_t)(a.tm_year + 1900) * 10000 + (a.tm_mon + 1) * 100 + a.tm_mday;
        const uint32_t yday = (uint32_t)(b.tm_year + 1900) * 10000 + (b.tm_mon + 1) * 100 + b.tm_mday;
        s_schedule.breaks[0] = step == 1 ? care::DateRange{yday, today} : step == 2 ? care::DateRange{yday, yday}
                                                                                  : care::DateRange{0, 0};
        updateDayNight(false);
        Serial.printf("[holiday] break %lu..%lu (%s)\n", (unsigned long)s_schedule.breaks[0].from,
                      (unsigned long)s_schedule.breaks[0].to, step == 1 ? "covers today" : step == 2 ? "ended yesterday" : "none");
        logCare("holiday test");
      }
      else if (c == 'S') {                    // toggle forced school (weekday school time)
        s_dbgSchool = s_dbgSchool == 1 ? 0 : 1;
        feedSchool(s_timeSynced, 0, 0, 0);
        logCare(s_dbgSchool == 1 ? "forced school" : "forced no school");
      }
      else if (c == 'f' && homeNow) { pet.meal();  startEat(now, (int)Consume::Food); rewardFor(Reward::Feed); }
      else if (c == 'd' && homeNow) { pet.drink(); startEat(now, (int)Consume::Water); rewardFor(Reward::Drink); }
      else if (c == 'p' && homeNow) { pet.play();  startPlay(now); rewardFor(Reward::Play); }
      else if (c == 'k' && homeNow && playKindSupported(PLAY_KICK)) { s_playKind = PLAY_KICK; startPlay(now); }
      else if (c == 'c' && homeNow) setMode(s_mode == Mode::Bath ? Mode::Normal : Mode::Bath);   // the bath (was the instant clean)
      else if (c == 'q') fx::burst(fx::Particle::Heart, 160, 120, 4);   // 'b' is tuck-in: bursts live on 'q'
      else if (c == 'y') fx::say(&icon_drop, tr(TextId::MsgNapped));   // picture + wrapped text path
      else if (c == 'J' && s_timeSynced) {    // candy D9: cycle a date override (10 Jan, 5 Feb, 10 Apr, 4 Jul, 30 Oct, 24 Dec, 1 Jan, the birthday)
        s_dbgDate = s_dbgDate >= (int)(sizeof(DBG_DATES) / sizeof(DBG_DATES[0])) ? -1 : s_dbgDate + 1;
        decor::rearm();
        updateDayNight(false);
      }
      else if (c == 'n') {                                            // four at once: three show, the fourth is dropped
        fx::banner("Fijne verjaardag, Annelotte!", fx::Burst::Hearts);
        fx::banner("Eerste", fx::Burst::Stars);
        fx::banner("Tweede", fx::Burst::Sparks);
        fx::banner("Derde (dropped)");
      }
      else if (c == 'e') {                    // cycle a forced emotion (the rig's expressions)
        s_dbgEmotion = s_dbgEmotion >= (int)Emotion::Grumpy ? -1 : s_dbgEmotion + 1;
        Serial.printf("[rig] emotion override: %s\n", s_dbgEmotion < 0 ? "off" : EMO_NAME[s_dbgEmotion]);
      }
      else if (c == 'a') {                    // toggle "away": the pet is not drawn
        s_dbgAway = !s_dbgAway;
        pet_view::setVisible(!s_dbgAway && pet.presence() == Presence::Home);
        Serial.printf("[rig] debug away %s (visible=%d)\n", s_dbgAway ? "on" : "off", pet_view::visible());
      }
      else if (c == 'z') { s_bubble.next = now - (DREAM_GAP_MS - WISH_GAP_MS); }   // the next bubble (a daydream too) now
      else if (c == 'l') {                                 // life counters + style
        const life::LifeRec& r = activeLife();
        Serial.printf("[life] counters sparkly %u sporty %u sleepy %u foodie %u | style %u gifts %u stage %u rate %u nap %d\n",
                      r.counters[0], r.counters[1], r.counters[2], r.counters[3], r.style, r.gifts, r.stage,
                      (unsigned)pet.stageRateQ8(), (int)pet.stageNapping());
      }
      else if (c == 'r') {                                 // cycle a forced style flourish: off, sparkly, sporty, sleepyhead, foodie
        s_dbgStyle = s_dbgStyle >= 3 ? -1 : s_dbgStyle + 1;
        s_nextFlourish = s_dbgStyle >= 0 ? now + 3000 : 0;
        Serial.printf("[life] DEBUG: flourish style override %d\n", s_dbgStyle);
      }
      else if (c == 'g') {                                 // +1 life day (works with and without a clock)
        life::LifeRec& r = activeLife();
        if (r.kind == (uint8_t)life::Kind::Hatched) {
          r.awakeMin = r.awakeMin > 0xFFFF - 1440 ? 0xFFFF : (uint16_t)(r.awakeMin + 1440);
          if (r.hatchEpoch > 86400) r.hatchEpoch -= 86400;
          save::markLifeDirty();
          lifeRefreshAll("g");
          updateAgeSlot();
          Serial.printf("[life] DEBUG: +1 day -> day %lu stage %u celebrated %u\n",
                        (unsigned long)life::currentDay(r, lifeUtc(), lifeTz()), r.stage, r.celebrated);
        }
      }
      else if (c == 'w') pet_view::sweep(now, 10000);      // synthetic finger for 10 s (frame-time runs)
      else if (c == 'o') { pet.load(pet.hunger(), pet.thirst(), pet.fun(), pet.hygiene(), Pet::MAX_POOP); }
    }
  }
#endif

  // INVARIANT (power-saving D7): charge the elapsed time FIRST, under the night/school flags that held
  // for all of it, THEN refresh the flags (updateDayNight / refreshCareFlags below). After a dark sleep
  // this one line charges the whole gap; never move a flag refresh above it.
  chargeCare(now);
  ui::setPhase(now);   // breeze phase for grass/clouds/birds/critters

#if DAYNIGHT_DEMO
  static uint32_t nextDemo = 0; static int demoMin = 5 * 60;
  if ((int32_t)(now - nextDemo) >= 0) {
    nextDemo = now + DAYNIGHT_DEMO_MS;
    demoMin = (demoMin + 15) % 1440;
    const int R = 6 * 60 + 33, S = 20 * 60 + 37;
    int cx, cy; bool isSun;
    celestialPos(demoMin, R, S, cx, cy, isSun);
    setCelestial(cx, cy, isSun);
    const SkyPhase p = skyPhaseFor(demoMin, R, S);
    if (p != s_dayPhase) {
      Serial.printf("[daynight] DEMO %02d:%02d phase=%s\n", demoMin / 60, demoMin % 60, PHASE_NAME[p]);
      s_dayPhase = p;
      setSkyPhase(p);
    }
  }
#else
  static uint32_t nextDayNight = 0;
  // Throttled to once a minute, except on a dark wake pass: an edge may come < 60 s after the last wake.
  if (s_wakePass || (int32_t)(now - nextDayNight) >= 0) {   // wrap-safe (millis() wraps after 49.7 days)
    nextDayNight = now + 60000;
    if (refreshCareFlags()) lightForEdge(now);
    timeCheckPoll();
  }
#endif
  // Life minutes: every whole minute elapsed (a dark gap too), and a stage/age refresh on each dark wake pass.
  static uint32_t nextLifeMin = 60000;
  if (s_wakePass || (int32_t)(now - nextLifeMin) >= 0) {
    uint32_t mins = 0;
    if ((int32_t)(now - nextLifeMin) >= 0) {
      mins = 1 + (now - nextLifeMin) / 60000;
      nextLifeMin += mins * 60000;
    }
    lifeMinuteTick(mins);
  }
  s_wakePass = false;

  // Heap trace once a minute (soak evidence).
  static uint32_t nextHeap = 60000;
  if ((int32_t)(now - nextHeap) >= 0) {
    nextHeap = now + 60000;
    logHeap("minute");
    // Keep the bubble deadline within a minute of now while it waits (away, asleep, busy), so the
    // wrap-safe compare below never meets a deadline more than 24.8 days old (it would read as future).
    if ((int32_t)(now - s_bubble.next) > 60000) s_bubble.next = now - 60000;
  }

  // Grown-ups (D13): the BOOT button on every screen (also while the picker is
  // open or the pet is away), and the picker gear's 3 s hold. The settings confirm
  // and the erase screen are modal: the pet waits under them, like the picker.
  grownups::poll(now, s_touchDown);
  if (grownups::buttonDown()) powerActivity();   // a BOOT press is activity
  powerStep();                                    // the idle chain runs before the modal early returns (D9)
  if (s_pickerOpen && s_gearAt) {
    if (s_gearUpAt) {
      if (now - s_gearUpAt > BOOK_GRACE) {   // let go for good before 3 s: a tap, say how it works
        Serial.printf("[boot] gear tap (%u ms)\n", (unsigned)(s_gearUpAt - s_gearAt));
        s_gearAt = 0;
        s_gearUpAt = 0;
        lv_label_set_text(s_pkTitle, tr(TextId::PickGearHint));
        s_gearHintUntil = now + GEAR_HINT_MS;
        if (!s_gearHintUntil) s_gearHintUntil = 1;
      }
    } else if (now - s_gearAt >= GEAR_HOLD_MS) {
      s_gearAt = 0;
      Serial.println("[boot] gear held 3 s");
      grownups::openSettingsConfirm();
    }
  }
  if (s_pickerOpen && s_gearHintUntil && (int32_t)(now - s_gearHintUntil) >= 0) {
    s_gearHintUntil = 0;
    lv_label_set_text(s_pkTitle, tr(TextId::PickChoose));
  }
  if (grownups::modal()) {
    s_bubble.active = false;        // (paused: the gap still runs from its open, so it does not pop back on close)
    lvglPass();
    delay(s_loopDelay);
    return;
  }

  // The naming keypad (D12): opens when it is due and nothing else is up (no picker, egg, mode or party;
  // s_nameAt stays pending until then); it is modal, like the picker.
  if (s_nameAt && !namepad::isOpen() && !s_pickerOpen && !s_eggOn && s_mode == Mode::Normal && !s_party.active &&
      (int32_t)(now - s_nameAt) >= 0) openNaming();

  // BOOK hold -> picker (alive only), grace-tolerant so a hold at the flaky panel
  // edge sticks. Reads the touch state latched by the indev; the tap (read)
  // already fired on the press.
  if (!s_pickerOpen && !s_eggOn && !namepad::isOpen()) {
    const bool bookTouched = s_touchDown && actionbar::hitRect(ui::BTN_BOOK).contains(s_tx, s_ty);
    if (bookTouched) {
      if (!s_bookHolding) { s_bookHolding = true; s_pressStart = now; s_longFired = false; }
      s_bookLastSeen = now;
      if (!s_longFired && now - s_pressStart >= LONG_PRESS_MS) { s_longFired = true; openPicker(); }
    } else if (s_bookHolding && now - s_bookLastSeen > BOOK_GRACE) {
      s_bookHolding = false;
    }
  }

  static bool s_fxPaused = false;   // the picker / keypad cover the scene: hold the banner / bubble timelines
  const bool modalUp = s_pickerOpen || namepad::isOpen();
  if (modalUp != s_fxPaused) { s_fxPaused = modalUp; fx::pause(s_fxPaused, now); }
  if (modalUp) {                    // modal: the scene is frozen + hidden while the picker / keypad is up
    s_bubble.active = false;        // (paused: the gap still runs from its open, so it does not pop back on close)
    lvglPass();
    delay(s_loopDelay);
    return;
  }

  ui::animateScenery();   // move movers / sway grass; LVGL redraws only what changed

  // The egg screen: it replaces the pet, the controls and the meters (hatch-and-grow D6).
  if (s_eggOn) {
    eggTick(now);
    if (s_eggOn) {                      // (hatching leaves the egg screen this frame; the rest of loop runs next time)
      save::tick(now, pet);
      decor::tick(now, !s_dimmed && !s_dark);
      fx::tick(now);
      lvglPass();
      delay(s_loopDelay);
      return;
    }
  }

  // Pet ownership: eat expiry, emotion changes, ambient animations. Exactly one
  // pose writer per frame (kick > tic > emotion).
  const bool home = pet.presence() == Presence::Home;
  if (home != s_wasHome) {              // left for / came back from school / grandma's
    s_wasHome = home;
    bool show = home;
#ifdef DEBUG_KEYS
    show = show && !s_dbgAway;
#endif
    pet_view::setVisible(show);         // away = the rig is not drawn
    if (!home) {                        // stop every foreground animation
      fx::clear();
      eat.active = play_.active = cln.active = s_bubble.active = false;
      play_.nbx = play_.nby = -999;
      s_kickPose = -1;
      if (slp.active) stopSleep();
    } else {
      updateGiraffe(shownEmotion());
      engine.enterIdle(now);
    }
  }
  if (!home) {
    // hidden: nothing to animate
  } else if (eat.active) {
    if (now - eat.start >= EAT_TOTAL) {
      eat.active = false;
      updateGiraffe(shownEmotion());
    }
  } else if (play_.active && play_.kind == PLAY_KICK) {
    tickKick(now);
  } else {
    const Emotion e = shownEmotion();
    if (e != engine.emotion()) {
      if (slp.active) stopSleep();
      updateGiraffe(e);
      if (e == Emotion::Happy) engine.enterIdle(now);
    }
    engine.tickIdle(now);

    if (e == Emotion::Sleepy) {
      if (!slp.active) startSleep(now);
    } else if (slp.active) {
      stopSleep();
    }

    if (play_.active) tickPlay(now);
  }
  if (cln.active) tickClean(now);
  const void* thought = bubbleTick(now);

  // Foreground effects: position / show / hide from this frame's state.
  const bool playing = play_.active;
  anim::showEat(eat.active, now - eat.start, (Consume)eat.kind);
  anim::showSleepZ(slp.active, now - slp.start);
  anim::showThought(s_bubble.active && !fx::speaking(), thought);
  anim::showButterfly(playing && play_.kind == PLAY_BUTTERFLY, now - play_.start, PLAY_MS[PLAY_BUTTERFLY]);
  anim::showBubbles(playing && play_.kind == PLAY_BUBBLES, now - play_.start);
  showKite(playing && play_.kind == PLAY_KITE, now - play_.start);
  showBall(playing && play_.kind == PLAY_KICK);

  // Meters + poop: update the widgets the instant a value changes.
  const uint8_t hu = pet.hunger(), th = pet.thirst(), fn = pet.fun(), hy = pet.hygiene();
  if (hu != lastStats[0] || th != lastStats[1] || fn != lastStats[2] || hy != lastStats[3]) {
    const uint8_t v[4] = {hu, th, fn, hy};
    hud::setNeeds(v, Pet::LOW_THRESHOLD);
    lastStats[0] = hu; lastStats[1] = th; lastStats[2] = fn; lastStats[3] = hy;
    save::markDirty();
  }
  const uint8_t pc = pet.poopCount();
  if (pc != lastPoop) {
    ui::setPoops(pc);
    lastPoop = pc;
    save::markDirty();
  }

  applyContext();

  // The sponge bath (D3): leaving home or the egg screen ends it; a full scrub applies the one core clean.
  if (s_mode == Mode::Bath) {
    if (!home || s_eggOn) {
      setMode(Mode::Normal);
    } else {
      const bath::Result br = bath::tick(now, s_touchDown, s_tx, s_ty);
      if (br == bath::Result::Complete) {
        const uint8_t n = pet.poopCount();
        const bool wasDirty = n > 0 || pet.hygiene() < 100;
        pet.clean(); startClean(now, n); rewardFor(Reward::Clean, n);
        if (wasDirty) careNote(life::CareKind::Clean);
        const SpeciesAnchors a = pet_view::anchors();
        fx::burst(fx::Particle::Heart, a.mouthX, a.mouthY - 6, 3, 40);
        fx::say(&icon_soap, tr(TextId::PlaySqueaky));
        Serial.printf("[play] bath complete (poops %u)\n", (unsigned)n);
        setMode(Mode::Normal);
      } else if (br == bath::Result::Idle) {
        Serial.println("[play] bath idle timeout");
        setMode(Mode::Normal);
      }
    }
  }
  // Bedtime / the play menu / the game shell: leaving home or the egg screen ends them; idle timeouts too.
  if (s_mode == Mode::Bedtime || s_mode == Mode::Menu || inGameMode()) {
    if (s_touchDown) s_modeIdleAt = now;
    const uint32_t idleMax = s_mode == Mode::Bedtime ? play_tune::BED_IDLE_MS
                           : s_mode == Mode::Menu    ? play_tune::MENU_IDLE_MS : play_tune::GAME_IDLE_MS;
    if (!home || s_eggOn || now - s_modeIdleAt >= idleMax ||
        (s_mode == Mode::Bedtime && (!pet.night() || pet.tucked())) ||
        (s_mode == Mode::Menu && pet.nightSleeping())) {
      Serial.printf("[play] mode %u ended (idle / left home / night over)\n", (unsigned)s_mode);
      setMode(Mode::Normal);
    } else if (s_mode == Mode::Bedtime) {
      bedtime::tick(now);
    }
  }
  bedtime::showSleeping(home && pet.tucked() && pet.nightSleeping(), petBox());   // the blanket stays on a tucked-in sleeper

  // The games run on their own tick (the care clock is frozen): they end on their own when the round is over.
#ifdef DEBUG_KEYS
  if (s_mode == Mode::Catch) {   // synthetic finger: sweeps the width so a debug round catches something
    const int sx = 160 + (int)(130.f * sinf((float)now / 600.f));
    if (catch_game::tick(now, true, sx, 200)) setMode(Mode::Normal);
  }
  else if (s_mode == Mode::Memory && s_dbgMemSolve) { memory_game::debugSolve(6); s_dbgMemSolve = false; }
#else
  if (s_mode == Mode::Catch && catch_game::tick(now, s_touchDown, s_tx, s_ty)) setMode(Mode::Normal);
#endif
  if (s_mode == Mode::Memory && memory_game::tick(now)) setMode(Mode::Normal);

  cuddleTick(now);

  // The growing-up party: waits for the plain home screen (Normal mode: no bath, bedtime, menu or game)
  // + home + awake + nothing playing + a touch (D7).
  if (s_party.active) {
    tickParty(now);
  } else if (s_mode == Mode::Normal && home && s_touchDown && life::named(activeLife()) && life::partyPending(activeLife()) && !slp.active && !pet.napping() &&
             !pet.nightSleeping() && !eat.active && !play_.active && !cln.active && pet_view::visible()) {
    startParty(now);
  }

  lifeBehaviourTick(now, home);

  // Care-state changes beyond the meters (weight, sick, away, timers) also persist.
  static CareState lastCare = pet.state();
  const CareState cs = pet.state();
  if (cs.weight != lastCare.weight || cs.sick != lastCare.sick || cs.away != lastCare.away ||
      cs.zeroMin != lastCare.zeroMin || cs.sickMin != lastCare.sickMin || cs.sickCares != lastCare.sickCares ||
      cs.tucked != lastCare.tucked || cs.missedBedtime != lastCare.missedBedtime) {
    if (cs.weight != lastCare.weight || cs.sick != lastCare.sick || cs.away != lastCare.away ||
        cs.tucked != lastCare.tucked || cs.missedBedtime != lastCare.missedBedtime) logCare("change");
    lastCare = cs;
    save::markDirty();
  }

  // Heartbeat: keep the saved last-seen <= 5 min stale while the clock is known (D8).
  static uint32_t nextHeartbeat = care::HEARTBEAT_SAVE_MS;
  if ((int32_t)(now - nextHeartbeat) >= 0) {   // wrap-safe; the deadline moves on even while the clock is unknown
    nextHeartbeat = now + care::HEARTBEAT_SAVE_MS;
    if (s_timeSynced) save::markDirty();
  }

  // (Clock unknown: the offline nap after NAP_AFTER_MS untouched is applied by chargeCare.)

  // A pending read whose Reading is over (books D3): after this pass's pose write, so a trick it
  // announces is not reset by the Reading -> mood change.
  if (s_read.pending && pet.emotion() != Emotion::Reading) finishRead(now);

  play_save::tick(now);
  save::tick(now, pet);   // persist on change, throttled (≤ once / 5 s)

  pet_view::tick(now, s_touchDown, s_tx, s_ty);   // rig: breathe, blink, eyes follow the finger
  { int sx, sy; if (pet_view::takeTrickSpark(sx, sy)) fx::burst(fx::Particle::Spark, sx, sy + 20, 4, 70); }   // a trick's "wow"
  gift::tick(now);                // the worn accessory follows the head (after the rig moved it)
#ifdef DEBUG_KEYS
  pet_view::debugStats(now);
  frame_prof::tick(now);
#endif
  decor::tick(now, !s_dimmed && !s_dark);    // the day's greeting banner: first time the screen is bright (picker is closed here)
  fx::tick(now);                  // particles, bubble, banner (loop clock; no lv_anim)
  hud::tick(now);                 // the low-need hop
  lvglPass();                     // input (button events) + render what changed (nothing while dark)

  delay(s_loopDelay);
}
