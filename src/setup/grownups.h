#pragma once
#include <stdint.h>

// Grown-ups' re-entry (first-time-setup D13), shared by the pet and setup mode:
// the BOOT button (GPIO0) hold, its hint overlay, the settings confirm (also
// opened by the picker's gear) and the "Alles wissen?" erase screen. Every
// overlay lives on lv_layer_top(), is built when it opens and deleted when it
// closes (nothing is kept on the pet's heap while closed).
namespace grownups {

struct Hooks {
  void (*openSettings)();   // confirm "Open": the pet saves + restarts into settings. nullptr (setup
                            // mode): a 3..10 s BOOT release does nothing
  void (*erase)();          // the erase screen's 3 s hold: factory reset (task 7.1). nullptr = log only
};

void begin(const Hooks& h);                // GPIO0 as INPUT_PULLUP: read only after boot (D13)
void poll(uint32_t nowMs, bool touchDown); // BOOT debounce (50 ms) + hold rule + overlay timers; every loop
bool modal();                              // the settings confirm or the erase screen is up
bool buttonDown();                         // BOOT held (debounced): activity for setup-mode timeouts
void openSettingsConfirm();                // "Instellingen voor volwassenen..." Open / Cancel

#ifdef DEBUG_KEYS
// T toggles a virtual BOOT press (so "10:T,14:T" is a 4 s hold), Y = Open on the
// settings confirm, C = Cancel on either screen. True when the key was used.
bool debugKey(int c);
#endif

}  // namespace grownups
