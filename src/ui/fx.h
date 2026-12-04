#pragma once
#include <stdint.h>
#include <lvgl.h>

// Candy effects (openspec candy-redesign D8): the particle pool, the picture
// speech bubble and the celebration banner. Hardware-free (LVGL only): the
// desktop simulator builds this file too.
//
// Heap rules (no PSRAM): EVERYTHING is created once at boot -- 8 particle images,
// one bubble (+ tail), one banner pill -- and afterwards only moved, shown or
// hidden. There is no lv_anim and no per-effect malloc: every motion is computed
// from the loop's clock in tick(). Particles use plain image opacity and the
// bubble/banner use translate/position only, so nothing allocates a draw layer.
namespace fx {

enum class Particle : uint8_t { Heart, Star, Spark, Flake, Petal, Leaf };
// Auto picks the natural motion for the kind (Heart/Star Rise, Spark Twinkle,
// Flake/Petal/Leaf Fall).
enum class Motion : uint8_t { Auto, Rise, Fall, Up, Twinkle };
enum class Burst : uint8_t { None, Hearts, Stars, Sparks };   // what a banner shouts with

// Where the pet's head is: top-centre (x, y) and half-width. Returns false when
// unknown (the pet is hidden). main.cpp installs the rig's petHeadAnchor with the
// species descriptor as fallback (design D7); the simulator installs the rig's own.
typedef bool (*HeadAnchorFn)(int& x, int& y, int& halfW);

// Boot-time construction. `sceneParent` is ui::sceneRoot() (the particles and the
// bubble draw in front of the pet, behind the HUD / buttons, and hide with the
// scene while the picker is up); create them AFTER the kite. buildBanner() takes
// the screen and runs AFTER the action bar so the banner draws over the buttons.
void build(lv_obj_t* sceneParent);
void buildBanner(lv_obj_t* screen);

void seed(uint32_t s);                 // LCG seed (main: esp_random() at boot)
void setHeadAnchor(HeadAnchorFn fn);

// n particles of `kind` around (x, y), staggered. `spread` is the sideways scatter
// in px. A burst takes free slots first, then evicts ambient ones; extras are dropped.
void burst(Particle kind, int x, int y, uint8_t n, uint8_t spread = 30, Motion m = Motion::Auto);

// The season's ambient drift (candy-redesign D9): while on, `kind` particles are
// added every ~0.7 s, at most 6 live at once, only into free slots (a burst evicts
// them; they come back afterwards). Flake/Petal/Leaf fall by default; pass
// Motion::Up for hearts drifting up. setAmbient(false) stops and removes them.
// Survives clear() (a species swap): it is the date's decoration, not the pet's.
void setAmbient(bool on, Particle kind = Particle::Flake, Motion m = Motion::Auto);

// A speech bubble beside the pet's head for 2.5 s: a 16 px picture and an optional
// short text (clipped to 18 characters). A new say() replaces the current one.
void say(const lv_image_dsc_t* icon, const char* text = nullptr);
bool speaking();

// A celebration pill that drops in from the top (y overshoot), holds, and leaves.
// Requests queue (current + 2 waiting, texts up to 48 bytes); a fourth is logged
// ("[fx] banner queue full") and dropped. Long text wraps to two lines.
void banner(const char* text, Burst burst = Burst::None, uint16_t holdMs = 1700);

// Once per loop(), before lv_timer_handler(). `now` is millis().
void tick(uint32_t now);

// The picker covers the scene: hold every timeline while it is up (and shift them
// by the time spent paused on resume, so nothing is missed or cut short).
void pause(bool on, uint32_t now);

// Drop everything (species swap, the pet leaving): particles, bubble, banner + queue.
void clear();

int activeParticles();   // slots in use (debug / tests)

}  // namespace fx
