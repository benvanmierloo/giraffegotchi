// LVGL v9 config for the CYD (ESP32, no PSRAM). Only overrides are listed;
// everything else takes lv_conf_internal.h defaults. See openspec change
// migrate-render-to-lvgl, design D1.
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16

// Allocate from the same heap we measure (ESP.getFreeHeap), not a hidden pool.
#define LV_USE_STDLIB_MALLOC  LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING  LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

#define LV_USE_OS LV_OS_NONE
#define LV_DEF_REFR_PERIOD 33

// Software renderer: only what we draw.
#define LV_USE_DRAW_SW 1
#define LV_DRAW_SW_SUPPORT_RGB565          1
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED  1
#define LV_DRAW_SW_SUPPORT_RGB565A8        1
#define LV_DRAW_SW_SUPPORT_RGB888          0
#define LV_DRAW_SW_SUPPORT_XRGB8888        0
#define LV_DRAW_SW_SUPPORT_ARGB8888        0
#define LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED 0
#define LV_DRAW_SW_SUPPORT_L8              0
#define LV_DRAW_SW_SUPPORT_AL88            0
#define LV_DRAW_SW_SUPPORT_A8              1   // font glyphs + masks
#define LV_DRAW_SW_SUPPORT_I1              0
#define LV_DRAW_SW_COMPLEX                 1   // rounded rects, arcs, transforms
#define LV_USE_DRAW_VG_LITE 0
#define LV_USE_VECTOR_GRAPHIC 0
#define LV_USE_THORVG_INTERNAL 0

// Image cache: our hot sprites are owned RGB565A8 buffers (no decoder needed).
#define LV_CACHE_DEF_SIZE 0
#define LV_IMAGE_HEADER_CACHE_DEF_CNT 0
#define LV_USE_LODEPNG 0
#define LV_USE_LIBPNG 0
#define LV_USE_TJPGD 0
#define LV_USE_BMP 0
#define LV_USE_GIF 0
#define LV_USE_QRCODE 1   // first-time-setup: the join + page QR codes (setup mode only)
#define LV_USE_LZ4_INTERNAL 0
#define LV_USE_FS_STDIO 0
#define LV_USE_FS_ARDUINO_ESP_LITTLEFS 0

// Debug / perf: sysmon was spike-only (task 2); off in the firmware.
#define LV_USE_SYSMON 0
#define LV_USE_PERF_MONITOR 0
#ifdef DEBUG_KEYS
#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1
#else
#define LV_USE_LOG 0
#endif
#define LV_USE_ASSERT_NULL 1
#define LV_USE_ASSERT_MALLOC 1
#define LV_ASSERT_HANDLER { extern void lvAssertHook(void); lvAssertHook(); }
#define LV_USE_OBJ_ID 0
#define LV_USE_OBJ_ID_BUILTIN 0
#define LV_USE_OBJ_PROPERTY 0
#define LV_USE_OBJ_PROPERTY_NAME 0
#define LV_USE_OBSERVER 0

// Fonts: Fredoka SemiBold 12/14/20 (src/ui/fonts, tools/fonts.sh; glyph range in
// src/core/font_range.h). No Montserrat.
#define LV_FONT_CUSTOM_DECLARE LV_FONT_DECLARE(fredoka_12) LV_FONT_DECLARE(fredoka_14) LV_FONT_DECLARE(fredoka_20)
#define LV_FONT_DEFAULT &fredoka_14
// Explicit: no missing-glyph placeholder box. test_text is the guard instead - every
// tr() string must stay inside the converted font range (candy-redesign D11).
#define LV_USE_FONT_PLACEHOLDER 0

// Themes / layouts.
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 1
#define LV_USE_THEME_MONO 0
#define LV_USE_FLEX 1
#define LV_USE_GRID 1

// Widgets: image, label, button, bar. Everything else off.
#define LV_USE_IMAGE 1
#define LV_USE_LABEL 1
#define LV_USE_BUTTON 1
#define LV_USE_BAR 1
#define LV_USE_ANIMIMG 0
#define LV_USE_ARC 0
#define LV_USE_ARCLABEL 0
#define LV_USE_BUTTONMATRIX 1   // the naming keypad (src/ui/namepad.cpp); lv_keyboard + lv_textarea stay off
#define LV_USE_CALENDAR 0
#define LV_USE_CANVAS 1   // the QR code widget is built on the canvas
#define LV_USE_CHART 0
#define LV_USE_CHECKBOX 0
#define LV_USE_DROPDOWN 0
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_KEYBOARD 0
#define LV_USE_LED 0
#define LV_USE_LINE 0
#define LV_USE_LIST 0
#define LV_USE_MENU 0
#define LV_USE_MSGBOX 0
#define LV_USE_ROLLER 0
#define LV_USE_SCALE 0
#define LV_USE_SLIDER 0
#define LV_USE_SPAN 0
#define LV_USE_SPINBOX 0
#define LV_USE_SPINNER 0
#define LV_USE_SWITCH 0
#define LV_USE_TEXTAREA 0
#define LV_USE_TABLE 0
#define LV_USE_TABVIEW 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0

// No bundled display/input drivers: we flush through our own TFT_eSPI.
#define LV_USE_TFT_ESPI 0
#define LV_USE_ILI9341 0

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#endif  // LV_CONF_H
