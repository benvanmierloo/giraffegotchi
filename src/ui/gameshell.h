#pragma once
#include <stdint.h>
#include <lvgl.h>

// The game-mode shell (play-and-games D5): the one always-visible close control (44x44, a
// screen corner) that every full-screen game shares, plus a placeholder title that the games
// (catch, memory: groups 6-7) replace. The shell itself does not own the screen: main.cpp's
// mode enter/exit hides the top bar, the action bar and the moving scenery. Created once at
// boot, hidden. Hardware-free (LVGL only): the desktop simulator builds this file too.
namespace gameshell {

typedef void (*CloseFn)();

void build(lv_obj_t* screen, CloseFn onClose);   // after the bath / bedtime objects, before the egg screen
void show(bool on);
bool visible();
void setTitle(const char* text);                 // a placeholder line mid-screen; null hides it
void raise();                                    // bring the close control to the front (after a game builds objects)

}  // namespace gameshell
