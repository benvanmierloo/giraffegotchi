#pragma once
#include <TFT_eSPI.h>

// LVGL display bring-up over our own TFT_eSPI instance (design D1): one 320x24
// partial draw buffer, a blocking SPI flush, millis() tick. This flush is the ONLY
// code that writes pixels to the panel.
namespace display {
bool begin(TFT_eSPI& tft);   // tft must already be init()'d + setRotation(1)
}
