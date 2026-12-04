#pragma once
#include <stdint.h>

// Setup mode (first-time-setup D2): a separate boot path that never builds the
// pet scene. It brings up the display + LVGL with its own small screens, opens the
// ImagiGotchi access point and the setup page, and always leaves by esp_restart().
namespace setupmode {

// Hardware bring-up owned by main (pins, calibration), lent to setup mode so the
// TFT/touch setup lives in one place.
struct Hooks {
  void (*displayBegin)();               // tft init + rotation + backlight PWM at 0 + display::begin (setup mode lights after its first frame)
  void (*touchBegin)();                 // touch SPI + controller
  bool (*touchPoint)(int& x, int& y);   // pressed? + point in screen pixels
  void (*backlight)(uint8_t level);     // 0..255 (dims after 2 min idle)
};

// Why the next boot should open setup mode. Kept in RTC_NOINIT memory, trusted
// only after a software restart and cleared as soon as it is read, so leaving
// settings mode (another restart) or a power cut boots back into the pet.
enum class Intent : uint8_t {
  None,
  Settings,    // grown-ups' settings (fields pre-filled)
  FirstTime,   // dev only (DEBUG_KEYS): force the first-time path without touching NVS
};
Intent takeBootIntent();                  // read + clear (call once, early in setup())
[[noreturn]] void restartInto(Intent i);  // set the intent and esp_restart()

// Run setup mode; never returns. firstTime = no timeout, "Later" offered, a Save
// is always Wi-Fi checked; askLanguage = the language screen first (first time
// with nothing saved yet: after a Save the language is known).
[[noreturn]] void run(const Hooks& hw, bool firstTime, bool askLanguage);

}  // namespace setupmode
