// Simulator "app": a flat scene stub (sky + ground) and the real pet rig on
// it, wired the way the firmware will be (pose-buffer-sized arena, feet on the
// species' geom box). main.cpp owns the display, input and the CLI.
#pragma once
#include <stdint.h>
#include "rig/pet_rig.h"
#include "pet.h"   // Wish

namespace app {

// Scene + rig. `parts_in_ram` copies the RAM tier into a 72,000 B arena (like
// the board's pose buffer); false draws everything from the const data.
bool begin(bool parts_in_ram);

// The species to show (before begin()): its part set, geom box and biome
// colours. Only species with a generated src/art/<species>_parts.c are listed.
int speciesCount();
const char* speciesName(int i);
bool selectSpecies(const char* name);  // false if unknown
const char* species();
void nextSpecies();                    // interactive: swap to the next cut species
void tick(const RigInput& in);

// Emotions in src/pet.h order; each shows its rig expression (design D6).
int emotionCount();
const char* emotionName(int i);
int emotionByName(const char* name);   // -1 if unknown
void setEmotion(int i);
int emotion();

void setBaby(bool baby, uint32_t now_ms, bool instant);
void setStage(int stage, uint8_t giftBit);   // life stage 1..4 (baby kid teen grown) proportions + the worn gift (0 = none)
bool baby();
void setAway(bool away);               // away = the pet is not drawn
bool away();
void setNight(bool night);             // scene stub colours + the theme variant (candy chrome)
void showEgg(int warmth);                // the egg screen (0..100 warmth: cracks at 33 / 66 / 90)
void setLatched(int id, bool latched); // action-bar latched ring (ids 0..4: feed drink play clean book)
bool night();
// The firmware's animations on the rig (design D7): the species' food / snack, the glass, a
// stand-in square for the kick ball, and the real thought bubble (anim::showThought). Same timing
// and cues as src/anim/engine.cpp / src/main.cpp.
void playEat(uint32_t now_ms, int kind = 0);   // 0 the meal, 1 the snack, 2 the drink (anim::showEat)
void playKick(uint32_t now_ms);
void playDaydream(uint32_t now_ms, int index = 0);   // the real thought bubble with the species' daydream `index`
void playWish(uint32_t now_ms, Wish w);             // the real thought bubble with the wish picture (main.cpp's)
// An idle look / tic by pose name (happy, happy2, happy3, blink, ears_up,
// ears_down, tail_left); unknown names are ignored, like on the board.
void playIdle(const char* name);
void playTrick(int kind, uint32_t now);   // a play::Trick index: flip, dance, wink, bow, peekaboo, wiggle, jump (a motion overlay on the rig)

// A re-attach after something scribbled over the arena: the rig re-copies its
// parts. (The picker no longer touches the arena; this stays as an arena check.)
void pickerRoundTrip();
// The picker's tile grid with every species' face from its parts (--faces).
void showFaces();
// The same grid as the firmware's picker with names and eggs (hatch-and-grow 3.5): tile 0 is the
// current animal (pink ring) hatched and named "Bao", tile 1 hatched with its default name, the
// rest unhatched eggs in their own look, and the last tile a dimmed sleeping egg (no parts rig).
void showPickerNames();
// The naming keypad (hatch-and-grow 3.2), pre-filled; accents = the accent pad open.
void showNamepad(const char* prefill, bool accents);
// A species swap away and back: detach (a sprite species takes over and
// scribbles the pose buffer), then attach the part set again.
void swapRoundTrip();

// Candy chrome (candy-redesign groups 3-6): the real top bar and effects.
void setNeeds(int hunger, int thirst, int fun, int hygiene);     // hearts + the low hop (< 30)
void setHudText(const char* name, const char* age, const char* badge);   // null = leave as is
void showBath(int pct, int sx, int sy, uint32_t now_ms);   // the sponge bath: a bar at pct, the sponge at (sx, sy) (play-and-games 3)
void showBedtime(bool lay);              // bedtime: blanket (folded, or laid on the pet) + lamp (play-and-games 4)
void showSleepBlanket();                 // the blanket over a sleeping pet, no lamp
void showPlayMenu();                     // the play menu panel (play-and-games 5)
void startCatch(uint32_t now_ms);        // catch the food (play-and-games 6): the round runs from tick()
void startMemory(uint32_t now_ms, int solvePairs, int flipTo);   // memory (7): optionally pairs already found, or one card up
void showGame(const char* title);        // the game shell: bars hidden, close control, a title
void fxBurstAt(int kind, int n, int x, int y);   // a few particles at the finger (the cuddle heart)
void fxBurst(int kind, int n);              // 0 hearts, 1 stars, 2 sparkles at the middle of the scene
// Seasons / special days / birthday (candy-redesign group 7): the date the firmware
// would read from the clock. setBirthday before setDate; month 0 = no birthday.
void setDate(int month, int day);
void setBirthday(int month, int day, const char* name);
void setLanguageEn(bool en);
void fxSay(const char* text);               // picture bubble beside the head (text optional)
void fxBanner(const char* text);            // celebration banner (queued like the firmware)

PetRig& rig();
uint32_t arenaBytes();

}  // namespace app
