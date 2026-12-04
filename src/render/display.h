#pragma once
#include <TFT_eSPI.h>

// LVGL display bring-up over our own TFT_eSPI instance (design D1): one 320x24
// partial draw buffer, a blocking SPI flush, millis() tick. This flush is the ONLY
// code that writes pixels to the panel, and sleep()/wake()/on() are the only panel
// commands outside TFT_eSPI's init (power-saving D5).
namespace display {
bool begin(TFT_eSPI& tft);   // tft must already be init()'d + setRotation(1)

// Panel sleep for the dark stage (power-saving D5): waits for any LVGL flush in progress,
// then DISPOFF (0x28) + SLPIN (0x10). The panel keeps its memory (the stale frame).
void sleep();
// Leaving dark, step 1: SLPOUT (0x11). Honours the ILI9341's 120 ms SLPIN -> SLPOUT gap
// (a tap during the dark entry). Pixels may be flushed 5 ms later; the image settles in 120 ms.
void wake();
// Leaving dark, step 2, after the fresh frame is flushed: waits until 120 ms after SLPOUT,
// then DISPON (0x29). Only then may the backlight come on.
void on();
bool asleep();
}
