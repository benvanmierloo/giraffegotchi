#pragma once
#include <stdint.h>
#include <lvgl.h>

// The play menu (play-and-games D2 / mini-games "Play menu"): a candy panel on lv_layer_top()
// with three big tiles (Catch, Memory, Quick play) and a back button. Built when opened and
// deleted when closed, like the species picker (a few KB only while it is up). Hardware-free
// (LVGL only): the desktop simulator builds this file too.
namespace playmenu {

enum class Choice : uint8_t { Catch, Memory, Quick, Close };
typedef void (*ChoiceFn)(Choice c);

void open(ChoiceFn cb);   // build + show; the panel absorbs every touch under it
void close();             // delete (async: may be called from one of its own events)
bool isOpen();

}  // namespace playmenu
