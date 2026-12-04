// Desktop simulator LVGL config: the FIRMWARE's render config
// (include/lv_conf.h, so the sim draws exactly like the board) + the SDL2
// window / mouse driver. Own include guard: include/lv_conf.h owns LV_CONF_H.
#ifndef PET_SIM_LV_CONF_H
#define PET_SIM_LV_CONF_H
#include "../../include/lv_conf.h"

#define LV_USE_SDL 1
#define LV_SDL_INCLUDE_PATH <SDL2/SDL.h>
#define LV_SDL_RENDER_MODE LV_DISPLAY_RENDER_MODE_DIRECT
#define LV_SDL_BUF_COUNT 1
#define LV_SDL_FULLSCREEN 0
#define LV_SDL_DIRECT_EXIT 1

// LVGL warnings (e.g. a bad image source) to the terminal.
#undef LV_USE_LOG
#define LV_USE_LOG 1
#ifndef LV_LOG_LEVEL
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#endif
#ifndef LV_LOG_PRINTF
#define LV_LOG_PRINTF 1
#endif

#endif  // PET_SIM_LV_CONF_H
