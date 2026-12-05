#pragma once
// Every number of play-and-games in one place (design D11), so they can be tuned on the device.
// Header-only constants; the pure core (core/play.cpp) and main both read them.
#include <stdint.h>

namespace play_tune {

// --- touch travel (D1) ---
constexpr int      JITTER_FLOOR_PX   = 2;     // a sample moving less than this counts as nothing
constexpr int      SAMPLE_CAP_PX     = 24;    // one sample counts for at most this (glitch on press/release)
constexpr int      BEAT_PX           = 60;    // cuddle beat per this much travel
constexpr uint32_t BEAT_MIN_MS       = 300;   // at most one beat per this
constexpr int      TAP_MAX_PX        = 10;    // a tap strays less than this ...
constexpr uint32_t TAP_MAX_MS        = 400;   // ... and lifts within this
constexpr uint32_t BRIDGE_MS         = 160;   // re-press within this and BRIDGE_PX is the same touch
constexpr int      BRIDGE_PX         = 20;
constexpr int      CUDDLE_FUN        = 3;     // Fun per beat (D8b)
constexpr int      CUDDLE_SESSION_BEATS = 3;  // a session of this many beats earns a play point

// --- sponge bath (D3) ---
constexpr int      BATH_PX           = 500;   // scrub travel over the pet that completes the bath
constexpr int      BATH_BUBBLE_PX    = 80;    // one soap bubble per this much travel
constexpr uint32_t BATH_IDLE_MS      = 30000; // no touch for this long ends the bath

// --- bedtime (D4) ---
constexpr uint32_t BED_IDLE_MS       = 30000; // no touch for this long closes bedtime (the pet stays untucked)
constexpr uint32_t BED_LAY_MS        = 300;   // the blanket slides onto the pet
constexpr int      BED_DRAG_PX       = 8;     // a blanket press that strays more than this is a drag, not a tap

// --- play menu (D2) ---
constexpr uint32_t MENU_IDLE_MS      = 60000; // no touch for this long closes the play menu

// --- game mode shell (D5) ---
constexpr uint32_t GAME_IDLE_MS      = 60000; // no touch for this long closes any game

// --- catch the food (D6) ---
constexpr uint32_t CATCH_ROUND_MS    = 15000;
constexpr int      CATCH_POOL        = 5;     // live items at most
constexpr uint32_t CATCH_SPAWN_MIN_MS = 550;
constexpr uint32_t CATCH_SPAWN_MAX_MS = 850;
constexpr int      CATCH_X_MIN       = 20;    // spawn x range
constexpr int      CATCH_X_MAX       = 300;
constexpr int      CATCH_FALL_MIN    = 60;    // px/s
constexpr int      CATCH_FALL_MAX    = 110;
constexpr int      CATCH_STAR_ODDS   = 7;     // 1 in this is a star (counts double)
constexpr int      CATCH_STAR_SCORE  = 2;
constexpr int      CATCH_STEER_PXS   = 400;   // pet steering speed cap, px/s
constexpr int      CATCH_ZONE_DX     = 22;    // mouth zone half-width at scale 1.0
constexpr int      CATCH_ZONE_DY_MIN = -8;    // item centre relative to the mouth anchor
constexpr int      CATCH_ZONE_DY_MAX = 20;
constexpr uint32_t CATCH_MOUTH_MS    = 150;   // rigged mouth stays open after a catch

// --- memory (D7) ---
constexpr int      MEM_COLS          = 4;
constexpr int      MEM_ROWS          = 3;
constexpr int      MEM_PAIRS         = 6;
constexpr int      MEM_CARD_W        = 72;
constexpr int      MEM_CARD_H        = 56;   // 3 rows + the 44 px header (close control) fit 240 px; 72 wide keeps the 64 px floor
constexpr uint32_t MEM_MISMATCH_MS   = 800;

// --- tricks (D9) ---
constexpr int      TRICK_FLIP_PTS    = 3;     // play points that teach flip
constexpr int      TRICK_DANCE_PTS   = 7;     // ... and dance
constexpr uint32_t TRICK_FLIP_MS     = 1100;
constexpr uint32_t TRICK_DANCE_MS    = 1600;
constexpr uint32_t TRICK_WINK_MS     = 1000;  // the five book tricks (books-tricks-wishes D5)
constexpr uint32_t TRICK_BOW_MS      = 1400;
constexpr uint32_t TRICK_PEEKABOO_MS = 1500;
constexpr uint32_t TRICK_WIGGLE_MS   = 1200;
constexpr uint32_t TRICK_JUMP_MS     = 1200;

// --- books (books-tricks-wishes D2) ---
constexpr uint32_t BOOK_GAP_MS       = 20 * 60000UL;        // one counted book per animal per this (RAM only)
constexpr int      BOOK_TRICK_AT[5]  = {2, 4, 7, 10, 14};   // counted books that teach wink, bow, peekaboo, wiggle, jump

}  // namespace play_tune
