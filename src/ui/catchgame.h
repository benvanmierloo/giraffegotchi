#pragma once
#include <stdint.h>
#include <lvgl.h>

// Catch the food (play-and-games D6, mini-games "Catch round"): a 15 s round on the plain scene.
// The active animal's OWN food (a const flash image; null for an animal without food art, then
// stars only -- never another animal's food) and the occasional star fall in a fixed pool of 5
// lv_images (created once at boot, only moved / shown / hidden: no lv_anim, no per-frame malloc).
// The pet follows the finger left/right at a capped speed; an item passing its mouth is caught.
// Hardware-free (LVGL + fx + gameshell only): the pet is reached through PetHooks, so firmware
// (pet_view) and the desktop simulator (the rig) both drive it.
namespace catch_game {

struct PetHooks {
  void (*setFeet)(bool on, int x, int y);                  // steer the pet's feet; off = rest placement
  bool (*mouth)(int& mouthX, int& mouthY, int& halfW);     // live mouth anchor + half the head's width
  void (*mouthOpen)();                                     // per frame while the mouth should be open
};

void build(lv_obj_t* screen);          // once at boot, hidden, under the game shell's close control
// Begin a round. food == nullptr: stars only. scaleQ8 = the pet's drawn size (256 = 1.0).
void start(uint32_t now, const PetHooks& hooks, const lv_image_dsc_t* food, int foodW, int foodH,
           int scaleQ8, uint32_t seed);
// Per frame, before the pet's tick. True when the 15 s are up.
bool tick(uint32_t now, bool touchDown, int tx, int ty);
void stop();                           // hide the items, give the pet its rest placement back
int  count();                          // caught so far (a star counts 2)
int  secondsLeft(uint32_t now);

}  // namespace catch_game
