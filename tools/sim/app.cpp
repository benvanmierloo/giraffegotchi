#include "../../src/play/tricks.h"
#include "app.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <lvgl.h>

#include "pet.h"                 // Emotion (pure header, no hardware)
#include "rig/face_icon.h"       // the picker tiles' faces (firmware: openPicker)
#include "ui/theme.h"            // the real candy chrome (candy-redesign groups 1-2)
#include "ui/actionbar.h"
#include "ui/icons.h"
#include "ui/hud.h"
#include "ui/fx.h"
#include "ui/decor.h"
#include "core/text.h"
#include "core/life.h"
#include "ui/egg.h"
#include "ui/namepad.h"
#include "ui/gift.h"
#include "ui/bath.h"
#include "ui/bedtime.h"
#include "ui/playmenu.h"
#include "ui/gameshell.h"
#include "ui/catchgame.h"
#include "ui/memorygame.h"
#include "art/panda_props.h"
#include "art/cheetah_props.h"
#include "art/duck_props.h"
#include "art/groundhog_props.h"
#include "art/flamingo_props.h"
#include "art/giraffe_props.h"
#include "ui/drink.h"              // the drink glass (anim::showEat draws the same)
#include "render/draw.h"
#include "species/egg_looks.h"
#include "species/registry.h"      // the firmware's descriptors (activeSpecies: dreams, food)
#include "anim/engine.h"           // the real thought bubble (anim::showThought)
namespace pet_view { bool simTakeLook(int& x, int& y); }   // pet_view_shim.cpp
// CMakeLists.txt defines SIM_HAVE_<SPECIES> for every src/art/<species>_parts.c
// it found, so a species shows up here as soon as it has been cut.
#ifdef SIM_HAVE_PANDA
#include "art/panda_parts.h"
#endif
#ifdef SIM_HAVE_DUCK
#include "art/duck_parts.h"
#endif
#ifdef SIM_HAVE_GROUNDHOG
#include "art/groundhog_parts.h"
#endif
#ifdef SIM_HAVE_CHEETAH
#include "art/cheetah_parts.h"
#endif
#ifdef SIM_HAVE_GIRAFFE
#include "art/giraffe_parts.h"
#endif
#ifdef SIM_HAVE_FLAMINGO
#include "art/flamingo_parts.h"
#endif

namespace {

const int32_t SCR_W = 320, SCR_H = 240;

// Each species' scene, from src/species/<species>.cpp: geom {w, h, x, y,
// horizon} and its biome's DAY / NIGHT sky + ground colours. The feet stand
// where the firmware puts them (anim/pet_view.cpp): the part set's boxFeet
// inside the geom box, or its bottom-centre.
struct SimSpecies {
  const char* name;
  const PartSet* parts;
  int32_t w, h, x, y, horizon;
  uint16_t skyDay, groundDay, skyNight, groundNight;
  EggLook egg;
  const lv_image_dsc_t* food;    // the meal and the snack (src/species/<species>.cpp)
  const lv_image_dsc_t* snack;
};
const SimSpecies SPECIES[] = {
#ifdef SIM_HAVE_PANDA
  {"panda", &PANDA_PARTSET, 150, 160, 85, 34, 165, 0x861C, 0x4469, 0x0845, 0x0903, EGG_PANDA, &PANDA_PROP_FOOD, &PANDA_PROP_SNACK},       // grove
#endif
#ifdef SIM_HAVE_DUCK
  {"duck", &DUCK_PARTSET, 150, 160, 85, 34, 165, 0x8D74, 0x5348, 0x08A3, 0x0881, EGG_DUCK, &DUCK_PROP_FOOD, &DUCK_PROP_SNACK},         // marsh
#endif
#ifdef SIM_HAVE_GROUNDHOG
  {"groundhog", &GROUNDHOG_PARTSET, 150, 150, 85, 44, 165, 0x6DBC, 0x4E4C, 0x0865, 0x0A22, EGG_GROUNDHOG, &GROUNDHOG_PROP_FOOD, &GROUNDHOG_PROP_SNACK},  // meadow
#endif
#ifdef SIM_HAVE_CHEETAH
  {"cheetah", &CHEETAH_PARTSET, 150, 160, 85, 34, 165, 0x7DBB, 0xCD2A, 0x0885, 0x20E2, EGG_CHEETAH, &CHEETAH_PROP_FOOD, &CHEETAH_PROP_SNACK},   // plains
#endif
#ifdef SIM_HAVE_GIRAFFE
  {"giraffe", &GIRAFFE_PARTSET, 150, 160, 85, 34, 165, 0x6DBC, 0xCD4B, 0x0865, 0x2104, EGG_GIRAFFE, &GIRAFFE_PROP_FOOD, &GIRAFFE_PROP_SNACK},   // savanna
#endif
#ifdef SIM_HAVE_FLAMINGO
  {"flamingo", &FLAMINGO_PARTSET, 150, 160, 85, 34, 165, 0x5DFB, 0x4657, 0x08C6, 0x0946, EGG_FLAMINGO, &FLAMINGO_PROP_FOOD, &FLAMINGO_PROP_SNACK}, // lagoon
#endif
};
const int SPECIES_COUNT = sizeof(SPECIES) / sizeof(SPECIES[0]);
const SimSpecies* s_sp = &SPECIES[0];   // the panda (the firmware's default) unless --species

// The board's pose buffer (150 x 160 x RGB565A8) doubles as the parts arena.
const size_t ARENA_BYTES = 150 * 160 * 3;
uint8_t s_arena[ARENA_BYTES] __attribute__((aligned(4)));

const uint32_t BABY_TWEEN_MS = 600;

PetRig s_rig;
bool s_trickOn = false;
play::Trick s_trick = play::Trick::Flip;
uint32_t s_trickT0 = 0;
uint8_t s_trickKey = 0xFF;
bool s_trickSpark = false;
lv_obj_t* s_prop = nullptr;   // stand-in for the kick ball
lv_obj_t* s_eatImg = nullptr;   // the meal / snack image (anim::showEat)
lv_obj_t* s_glass = nullptr;    // the drink glass
int s_eatKind = 0, s_glassFill = 100;   // 0 meal, 1 snack, 2 drink
enum Anim { A_NONE, A_EAT, A_KICK, A_DREAM, A_WISH };
int s_dreamIdx = 0;               // the daydream picture (Species::dreams index)
Wish s_wish = Wish::None;         // the wish picture (A_WISH)
Anim s_anim = A_NONE;
uint32_t s_animT0 = 0;
lv_obj_t* s_sky = nullptr;
lv_obj_t* s_ground = nullptr;
int s_emotion = 0;
bool s_baby = false, s_away = false, s_night = false;

struct EmotionName { Emotion e; const char* name; };
const EmotionName EMOTIONS[] = {
  {Emotion::Happy, "happy"},     {Emotion::Hungry, "hungry"},   {Emotion::Sad, "sad"},
  {Emotion::Excited, "excited"}, {Emotion::Sleepy, "sleepy"},   {Emotion::Sick, "sick"},
  {Emotion::Reading, "reading"}, {Emotion::Thirsty, "thirsty"}, {Emotion::Bored, "bored"},
  {Emotion::Dirty, "dirty"},     {Emotion::Grumpy, "grumpy"},
};
const int EMOTION_COUNT = sizeof(EMOTIONS) / sizeof(EMOTIONS[0]);

lv_color_t c565(uint16_t c) {
  const uint8_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
  return lv_color_make((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
}

lv_obj_t* rect(lv_obj_t* parent, int32_t x, int32_t y, int32_t w, int32_t h) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_clickable(o, false);
  lv_obj_set_scrollable(o, false);
  return o;
}

// Same table as ACTIONS[] in src/main.cpp (ids = ui::Btn).
const ActionDef SIM_ACTIONS[] = {
  {0, &icon_bowl, theme::MINT}, {1, &icon_drop, theme::SKY_CANDY}, {2, &icon_ball, theme::PLAY_PINK},
  {3, &icon_soap, theme::LAVENDER}, {4, &icon_treat, theme::PEACH}, {5, &icon_book, theme::SUN},
};
uint8_t s_needs[4] = {100, 70, 40, 20};   // hunger thirst fun hygiene: the last one is low (its icon hops)
bool rigHead(int& x, int& y, int& hw) {   // the speech bubble anchors on the rig's live head
  RigAnchors a;
  if (!s_rig.anchors(a)) return false;
  x = a.headX; y = a.headY; hw = a.headHalfW;
  return true;
}
void onAction(lv_event_t* e) { printf("[sim] action %d pressed\n", (int)(intptr_t)lv_event_get_user_data(e)); }

void paintScene() {
  lv_obj_set_style_bg_color(s_sky, c565(s_night ? s_sp->skyNight : s_sp->skyDay), 0);
  lv_obj_set_style_bg_color(s_ground, c565(s_night ? s_sp->groundNight : s_sp->groundDay), 0);
}

}  // namespace

namespace app {

PetRig& rig() { return s_rig; }
uint32_t arenaBytes() { return s_rig.arenaBytes(); }

int speciesCount() { return SPECIES_COUNT; }
const char* speciesName(int i) { return SPECIES[i].name; }
bool selectSpecies(const char* name) {
  for (int i = 0; i < SPECIES_COUNT; i++)
    if (!strcasecmp(name, SPECIES[i].name)) { s_sp = &SPECIES[i]; setActiveSpecies(findSpecies(s_sp->name)); return true; }
  return false;
}
const char* species() { return s_sp->name; }

bool begin(bool parts_in_ram) {
  lv_obj_t* scr = lv_screen_active();
  lv_obj_set_scrollable(scr, false);
  s_sky = rect(scr, 0, 0, SCR_W, s_sp->horizon);
  s_ground = rect(scr, 0, s_sp->horizon, SCR_W, SCR_H - s_sp->horizon);
  paintScene();

  theme::init();
  decor::build(scr);                       // after the sky + ground, before the pet (as ui::buildScene)
  decor::setHorizon(s_sp->horizon);
  s_rig.create(scr);
  s_prop = rect(scr, 0, 0, 12, 12);   // created after the rig: in front of the pet
  lv_obj_set_style_radius(s_prop, 6, 0);
  lv_obj_set_hidden(s_prop, true);
  s_eatImg = lv_image_create(scr);
  lv_obj_set_hidden(s_eatImg, true);
  s_glass = draw::obj(scr, 0, 0, 20, 26, [](lv_event_t* e) {
    DrawCtx dc = draw::ctx(e);
    lv_area_t a;
    lv_obj_get_coords(static_cast<lv_obj_t*>(lv_event_get_target(e)), &a);
    drawDrink(dc, a.x1 + 10, a.y1 + 13, s_glassFill);
  });
  draw::show(s_glass, false);
  const PartSet& ps = *s_sp->parts;
  s_rig.setFeet(s_sp->x + (ps.boxFeetX >= 0 ? ps.boxFeetX : s_sp->w / 2),
                s_sp->y + (ps.boxFeetY >= 0 ? ps.boxFeetY : s_sp->h));
  if (!s_rig.attach(&ps, parts_in_ram ? s_arena : nullptr, ARENA_BYTES)) {
    fprintf(stderr, "[sim] rig attach failed\n");
    return false;
  }
  fx::setHeadAnchor(rigHead);
  gift::setHeadAnchor(rigHead);
  gift::build(scr);                        // the worn accessory: in front of the pet, behind the particles
  anim::buildForeground(scr);              // the firmware's foreground pool (thought bubble): in front of the gift
  fx::build(scr);                          // particles + bubble: in front of the pet, behind the chrome
  hud::build(scr);
  hud::setName(s_sp->name);
  hud::setNeeds(s_needs, 30);
  actionbar::build(scr, SIM_ACTIONS, sizeof(SIM_ACTIONS) / sizeof(SIM_ACTIONS[0]), onAction);
  bath::build(scr);                        // sponge + bar + bubbles (hidden), under the egg screen
  bedtime::build(scr, nullptr);            // blanket + lamp (hidden)
  catch_game::build(scr);                  // the falling items (hidden)
  gameshell::build(scr, nullptr);          // game close control (hidden)
  egg::build(scr);                         // the egg screen overlay (hidden)
  fx::buildBanner(scr);                    // after the action bar: draws over the buttons
  printf("[sim] %s: %u B of parts, RAM tier %u B, %u B copied into the %u B arena\n",
         ps.species, (unsigned)ps.totalBytes,
         (unsigned)ps.ramBytes, (unsigned)s_rig.arenaBytes(), (unsigned)ARENA_BYTES);
  return true;
}

// Mirrors anim::showEat / tickKick (timings from engine.h, main.cpp); the thought bubble is the real
// anim::showThought with the firmware's pictures (anim::wishPicture / Species::dreams).
const uint32_t EAT_DROP_MS = 450, EAT_BITE_MS = 200, EAT_TOTAL_MS = EAT_DROP_MS + 3 * EAT_BITE_MS;
const uint32_t KICK_MS = 2400, KICK_ROLL_END = 600, KICK_LAUNCH = 1150, DREAM_MS = 3800;
const int32_t KICK_CONTACT_X = 195, KICK_REST_Y = 150;

bool s_catchOn = false, s_mouthOpenCue = false;
void catchFeet(bool on, int x, int y) { if (on) s_rig.setFeet(x, y); else s_rig.setFeet(s_sp->x + (s_sp->parts->boxFeetX >= 0 ? s_sp->parts->boxFeetX : s_sp->w / 2), s_sp->y + (s_sp->parts->boxFeetY >= 0 ? s_sp->parts->boxFeetY : s_sp->h)); }
bool catchMouth(int& mx, int& my, int& hw) { RigAnchors a; if (!s_rig.anchors(a)) return false; mx = a.mouthX; my = a.mouthY; hw = a.headHalfW; return true; }
void catchMouthOpen() { s_mouthOpenCue = true; }

void tick(const RigInput& in0) {
  RigInput in = in0;
  if (s_catchOn) {
    if (catch_game::tick(in.now_ms, in.pointer, in.px, in.py)) { s_catchOn = false; printf("[sim] catch over: %d\n", catch_game::count()); catch_game::stop(); }
    if (s_mouthOpenCue) { in.force_mouth = 1; s_mouthOpenCue = false; }
  }
  if (memory_game::active()) memory_game::tick(in.now_ms);
  bool prop = false, eating = false;
  int32_t px = 0, py = 0;
  lv_color_t pc = lv_color_hex(0x3A9A3A);
  const uint32_t t = in.now_ms - s_animT0;
  RigAnchors a;
  const bool live = s_rig.anchors(a);
  if (s_anim == A_EAT && live) {
    if (t >= EAT_TOTAL_MS) { s_anim = A_NONE; }
    else {
      const int32_t drop = a.headY + 11;
      px = a.mouthX;
      py = t < EAT_DROP_MS ? drop + (int32_t)((a.mouthY - drop) * ((float)t / EAT_DROP_MS)) : a.mouthY;
      if (t < EAT_DROP_MS) in.force_mouth = t * 10 >= EAT_DROP_MS * 6 ? 1 : 2;
      else in.force_mouth = (t - EAT_DROP_MS) % EAT_BITE_MS < EAT_BITE_MS / 2 ? 1 : 2;
      in.has_target = in.watch = true;
      in.tx = px;
      in.ty = py;
      eating = true;
    }
  } else if (s_anim == A_KICK) {
    if (t >= KICK_MS) { s_anim = A_NONE; s_rig.setBody(-1); }
    else {
      const int pose = t < KICK_LAUNCH - 150 ? 0 : t < KICK_LAUNCH ? 1 : t < KICK_LAUNCH + 200 ? 2
                       : t < KICK_LAUNCH + 400 ? 1 : 0;
      s_rig.setBody(pose == 2 ? R_BODY_KICK2 : pose == 1 ? R_BODY_KICK1 : -1);
      if (t < KICK_ROLL_END) { px = 305 + (int32_t)((KICK_CONTACT_X - 305) * ((float)t / KICK_ROLL_END)); py = KICK_REST_Y; }
      else if (t < KICK_LAUNCH) { px = KICK_CONTACT_X; py = KICK_REST_Y; }
      else {
        const float tt = (float)(t - KICK_LAUNCH) / (KICK_MS - KICK_LAUNCH);
        px = KICK_CONTACT_X + (int32_t)(155.f * tt);
        py = KICK_REST_Y - (int32_t)(230.f * tt) + (int32_t)(120.f * tt * tt);
      }
      pc = lv_color_hex(0xE8562A);
      prop = true;
    }
  }
  const void* thought = nullptr;
  if ((s_anim == A_DREAM || s_anim == A_WISH) && live) {
    if (t >= DREAM_MS) s_anim = A_NONE;
    else if (s_anim == A_WISH) thought = anim::wishPicture(s_wish);
    else if (activeSpecies().dreamN > 0) thought = activeSpecies().dreams[s_dreamIdx % activeSpecies().dreamN];
  }
  anim::showThought(thought != nullptr, thought);
  int lx, ly;
  if (pet_view::simTakeLook(lx, ly) && !eating && !prop) { in.has_target = in.watch = true; in.tx = lx; in.ty = ly; }
  if (prop) {
    in.has_target = in.watch = true;
    in.tx = px;
    in.ty = py;
    lv_obj_set_style_bg_color(s_prop, pc, 0);
    lv_obj_set_pos(s_prop, px - 6, py - 6);
  }
  lv_obj_set_hidden(s_prop, !prop);
  const lv_image_dsc_t* eatSrc = eating && s_eatKind != 2 ? (s_eatKind == 1 ? s_sp->snack : s_sp->food) : nullptr;
  if (eatSrc) {
    lv_image_set_src(s_eatImg, eatSrc);
    lv_obj_set_pos(s_eatImg, px - (int32_t)eatSrc->header.w / 2, py - (int32_t)eatSrc->header.h / 2);
  }
  lv_obj_set_hidden(s_eatImg, !eatSrc);
  if (eating && s_eatKind == 2) {   // the glass drains in gulps (anim::showEat)
    const int step = t < EAT_DROP_MS ? -1 : (int)((t - EAT_DROP_MS) / EAT_BITE_MS);
    const int fill = step < 0 ? 100 : 100 - (step + 1) * 100 / 3;
    if (fill != s_glassFill) { s_glassFill = fill < 0 ? 0 : fill; lv_obj_invalidate(s_glass); }
    lv_obj_set_pos(s_glass, px - 10, py - 13);
  }
  draw::show(s_glass, eating && s_eatKind == 2);
  if (s_trickOn) {
    play::TrickPose tp;
    if (play::trickPose(s_trick, in.now_ms - s_trickT0, tp)) {
      PetRig::Motion m;   // as pet_view::tick does it
      m.dx = tp.dx; m.dy = tp.dy; m.headDx = tp.headDx; m.headDy = tp.headDy; m.look = tp.look;
      m.ears = tp.flags & play::POSE_EARS; m.tail = tp.flags & play::POSE_TAIL;
      m.grin = tp.flags & play::POSE_GRIN; m.shut = tp.flags & play::POSE_SHUT;
      m.wink = tp.flags & play::POSE_WINK; m.star = tp.flags & play::POSE_STAR;
      m.mouthO = tp.flags & play::POSE_O; m.tongue = tp.flags & play::POSE_TONGUE;
      m.upsideDown = tp.flags & play::POSE_UPSIDE;
      s_rig.setMotion(m);
      if (tp.key != s_trickKey) { s_trickKey = tp.key; s_trickSpark = (tp.flags & play::POSE_SPARK) != 0; }
    } else { s_trickOn = false; s_rig.clearMotion(); }
  }
  s_rig.update(in);
  if (s_trickSpark) {   // main.cpp fires it from pet_view::takeTrickSpark
    s_trickSpark = false;
    RigAnchors a;
    if (s_rig.anchors(a)) fx::burst(fx::Particle::Spark, a.headX, a.headY + 20, 4, 70);
  }
  gift::tick(in.now_ms);
  decor::tick(in.now_ms, true);
  fx::tick(in.now_ms);
  hud::tick(in.now_ms);
}

void setNeeds(int hunger, int thirst, int fun, int hygiene) {
  s_needs[0] = (uint8_t)hunger; s_needs[1] = (uint8_t)thirst; s_needs[2] = (uint8_t)fun; s_needs[3] = (uint8_t)hygiene;
  hud::setNeeds(s_needs, 30);
}
void setHudText(const char* name, const char* age, const char* badge) {
  if (name) hud::setName(name);
  if (age) hud::setAge(age);
  if (badge) hud::setBadge(badge);
}
void fxBurst(int kind, int n) {
  static const fx::Particle K[] = {fx::Particle::Heart, fx::Particle::Star, fx::Particle::Spark};
  fx::burst(K[((kind % 3) + 3) % 3], 160, 120, (uint8_t)n);
}
void fxBurstAt(int kind, int n, int x, int y) {
  static const fx::Particle K[] = {fx::Particle::Heart, fx::Particle::Star, fx::Particle::Spark};
  fx::burst(K[((kind % 3) + 3) % 3], x, y, (uint8_t)n, 8);
}
void showBath(int pct, int sx, int sy, uint32_t now_ms) { bath::debugShow(pct, sx, sy, now_ms); }
void showBedtime(bool lay) { bedtime::debugShow(Rect{(int16_t)s_sp->x, (int16_t)s_sp->y, (int16_t)s_sp->w, (int16_t)s_sp->h}, lay); }
void showSleepBlanket() { bedtime::showSleeping(true, Rect{(int16_t)s_sp->x, (int16_t)s_sp->y, (int16_t)s_sp->w, (int16_t)s_sp->h}); }
void showPlayMenu() { playmenu::open(nullptr); }
void startCatch(uint32_t now_ms) {
  actionbar::setVisible(false); hud::setVisible(false); gameshell::show(true);
  const lv_image_dsc_t* food = s_sp->food;   // the animal's own meal (catch)
  static const catch_game::PetHooks hooks = {catchFeet, catchMouth, catchMouthOpen};
  catch_game::start(now_ms, hooks, food, food ? 40 : 0, food ? 40 : 0, 256, 12345);
  s_catchOn = true;
  gameshell::raise();
}
void startMemory(uint32_t now_ms, int solvePairs, int flipTo) {
  actionbar::setVisible(false); hud::setVisible(false); gameshell::show(true);
  const PartSet* sets[8]; int n = 0;
  for (int i = 0; i < SPECIES_COUNT && n < 8; i++) sets[n++] = SPECIES[i].parts;
  memory_game::start(lv_screen_active(), sets, n, now_ms, 777);
  if (solvePairs > 0) memory_game::debugSolve(solvePairs);
  if (flipTo >= 0) memory_game::debugTap(flipTo);
  gameshell::raise();
}
void showGame(const char* title) { actionbar::setVisible(false); hud::setVisible(false); gameshell::show(true); gameshell::setTitle(title); }
void setDate(int month, int day) { decor::setDate(month, day); }
void setBirthday(int month, int day, const char* name) { decor::setBirthday(month, day, name); }
void setLanguageEn(bool en) { setLanguage(en ? Lang::EN : Lang::NL); }
void fxSay(const char* text) { fx::say(&icon_drop, text); }
void fxBanner(const char* text) { fx::banner(text, fx::Burst::Hearts); }

int emotionCount() { return EMOTION_COUNT; }
const char* emotionName(int i) { return EMOTIONS[i].name; }
int emotionByName(const char* name) {
  for (int i = 0; i < EMOTION_COUNT; i++)
    if (!strcasecmp(name, EMOTIONS[i].name)) return i;
  return -1;
}
int emotion() { return s_emotion; }

void setEmotion(int i) {
  s_emotion = ((i % EMOTION_COUNT) + EMOTION_COUNT) % EMOTION_COUNT;
  printf("[sim] emotion %s\n", EMOTIONS[s_emotion].name);
  s_rig.setExpression(expressionFor(EMOTIONS[s_emotion].e, s_rig.roles()));
}

void setBaby(bool baby, uint32_t now_ms, bool instant) {
  s_baby = baby;
  s_rig.setProportions(baby ? PetRig::BABY : PetRig::GROWN_UP, instant ? 0 : BABY_TWEEN_MS, now_ms);
  printf("[sim] %s\n", baby ? "baby" : "grown-up");
}
bool baby() { return s_baby; }
void setStage(int stage, uint8_t giftBit) {
  const life::StageProfile p = life::stageProfile((life::Stage)stage);
  RigProportions rp;
  rp.body = p.body; rp.head = p.head; rp.eye = p.eyeBoost;
  s_rig.setProportions(rp, 0, 0);
  gift::wear(giftBit, 0, false);
  printf("[sim] stage %d: body %.2f head %.2f gift 0x%02X\n", stage, p.body, p.head, giftBit);
}

void setAway(bool away) {
  s_away = away;
  s_rig.setVisible(!away);
  printf("[sim] %s\n", away ? "away (pet hidden)" : "home (pet shown)");
}
bool away() { return s_away; }

void setNight(bool night) {
  s_night = night;
  theme::setNight(night);
  paintScene();
}
void showEgg(int warmth) {
  // The egg screen as main.cpp's enterEggScreen: no pet, no controls, no meters.
  setAway(true);
  actionbar::setVisible(false);
  hud::setVisible(false);
  egg::setGround(s_night ? s_sp->groundNight : s_sp->groundDay);
  egg::show(s_sp->egg, life::crackLevel((uint8_t)warmth));
  printf("[sim] egg: warmth %d, cracks %d\n", warmth, life::crackLevel((uint8_t)warmth));
}
void setLatched(int id, bool latched) { actionbar::setLatched((uint8_t)id, latched); }
bool night() { return s_night; }

void pickerRoundTrip() {
  // The picker no longer borrows the arena (its faces draw from flash), but a
  // re-attach after a scribble must still bring every part back.
  memset(s_arena, 0xA5, sizeof(s_arena));
  s_rig.attach(s_rig.partSet(), s_rig.arenaBytes() ? s_arena : nullptr, ARENA_BYTES);
  printf("[sim] picker round-trip: arena scribbled + parts re-copied (%u B)\n",
         (unsigned)s_rig.arenaBytes());
}

// The firmware picker's tile grid (src/main.cpp buildPicker/pickerFill): a dark
// panel, 4 columns of 72x80 tiles, each with the species' face (64 px box) and
// its name. Every cut species, in the sim's order.
void showFaces() {
  const int32_t COLS = 4, TW = 72, TH = 80, GAP = 5, ICON = 64;
  lv_obj_t* pk = rect(lv_layer_top(), 0, 0, SCR_W, SCR_H);
  lv_obj_add_style(pk, &theme::pickerPanel, 0);
  const int32_t rows = (SPECIES_COUNT + COLS - 1) / COLS;
  const int32_t gx = (SCR_W - (COLS * TW + (COLS - 1) * GAP)) / 2;
  const int32_t gy = (SCR_H - (rows * TH + (rows - 1) * GAP)) / 2;
  for (int i = 0; i < SPECIES_COUNT; i++) {
    lv_obj_t* t = rect(pk, gx + (i % COLS) * (TW + GAP), gy + (i / COLS) * (TH + GAP), TW, TH);
    lv_obj_add_style(t, &theme::pickerTile, 0);
    if (lv_obj_t* f = buildFaceIcon(t, SPECIES[i].parts, ICON)) lv_obj_align(f, LV_ALIGN_TOP_MID, 0, 2);
    lv_obj_t* l = lv_label_create(t);
    lv_label_set_text(l, SPECIES[i].name);
    lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -1);
  }
  printf("[sim] picker faces: %d tiles\n", SPECIES_COUNT);
}

void showPickerNames() {
  const int32_t COLS = 4, TW = 72, TH = 80, GAP = 5, ICON = 64, EGGH = 54;
  lv_obj_t* pk = rect(lv_layer_top(), 0, 0, SCR_W, SCR_H);
  lv_obj_add_style(pk, &theme::pickerPanel, 0);
  const int32_t rows = (SPECIES_COUNT + COLS - 1) / COLS;
  const int32_t gx = (SCR_W - (COLS * TW + (COLS - 1) * GAP)) / 2;
  const int32_t gy = (SCR_H - (rows * TH + (rows - 1) * GAP)) / 2;
  for (int i = 0; i < SPECIES_COUNT; i++) {
    const bool noRig = i == SPECIES_COUNT - 1 && SPECIES_COUNT > 3;
    const bool hatched = i < 2 && !noRig;
    lv_obj_t* t = rect(pk, gx + (i % COLS) * (TW + GAP), gy + (i / COLS) * (TH + GAP), TW, TH);
    lv_obj_add_style(t, &theme::pickerTile, 0);
    if (i == 0) {
      lv_obj_set_style_border_width(t, 3, 0);
      lv_obj_set_style_border_color(t, theme::col(theme::PINK_DEEP), 0);
    }
    lv_obj_t* f;
    if (hatched) f = buildFaceIcon(t, SPECIES[i].parts, ICON);
    else {
      f = egg::drawIcon(t, &SPECIES[i].egg, EGGH);
      if (noRig) lv_obj_set_style_opa(f, LV_OPA_40, 0);
    }
    if (f) lv_obj_align(f, LV_ALIGN_TOP_MID, 0, hatched ? 2 : 2 + (ICON - EGGH) / 2);
    lv_obj_t* l = lv_label_create(t);
    lv_obj_set_width(l, TW - 4);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, i == 0 ? "Bao" : SPECIES[i].name);
    lv_obj_align(l, LV_ALIGN_BOTTOM_MID, 0, -1);
  }
  printf("[sim] picker names: %d tiles\n", SPECIES_COUNT);
}

void showNamepad(const char* prefill, bool accents) {
  namepad::open(prefill, nullptr);
  namepad::showAccents(accents);
  printf("[sim] namepad: '%s'%s\n", namepad::text(), accents ? " (accents)" : "");
}

void nextSpecies() {
  const bool inRam = s_rig.arenaBytes() != 0 || !s_rig.partSet();
  s_rig.detach();
  s_sp = &SPECIES[((s_sp - SPECIES) + 1) % SPECIES_COUNT];
  setActiveSpecies(findSpecies(s_sp->name));
  lv_obj_set_height(s_sky, s_sp->horizon);
  lv_obj_set_pos(s_ground, 0, s_sp->horizon);
  lv_obj_set_height(s_ground, SCR_H - s_sp->horizon);
  paintScene();
  decor::setHorizon(s_sp->horizon);
  const PartSet& ps = *s_sp->parts;
  s_rig.setFeet(s_sp->x + (ps.boxFeetX >= 0 ? ps.boxFeetX : s_sp->w / 2),
                s_sp->y + (ps.boxFeetY >= 0 ? ps.boxFeetY : s_sp->h));
  s_rig.attach(&ps, inRam ? s_arena : nullptr, ARENA_BYTES);
  s_rig.setExpression(expressionFor(EMOTIONS[s_emotion].e, s_rig.roles()));
  printf("[sim] species %s (%u B of parts, %u B in the arena)\n", s_sp->name,
         (unsigned)ps.totalBytes, (unsigned)s_rig.arenaBytes());
}

void swapRoundTrip() {
  const PartSet* set = s_rig.partSet();
  const bool inRam = s_rig.arenaBytes() != 0;
  s_rig.detach();
  memset(s_arena, 0x5A, sizeof(s_arena));   // the sprite species decodes its pose here
  s_rig.attach(set, inRam ? s_arena : nullptr, ARENA_BYTES);
  printf("[sim] swap round-trip: detached, arena scribbled, re-attached (%u B)\n",
         (unsigned)s_rig.arenaBytes());
}

void playEat(uint32_t now_ms, int kind) {
  s_anim = A_EAT; s_animT0 = now_ms; s_eatKind = kind;
  printf("[sim] %s\n", kind == 1 ? "snack" : kind == 2 ? "drink" : "eat");
}
void playKick(uint32_t now_ms) { s_anim = A_KICK; s_animT0 = now_ms; printf("[sim] kick\n"); }
void playDaydream(uint32_t now_ms, int index) {
  s_anim = A_DREAM; s_animT0 = now_ms; s_dreamIdx = index;
  printf("[sim] daydream %d of %d\n", index, activeSpecies().dreamN);
}
void playWish(uint32_t now_ms, Wish w) {
  s_anim = A_WISH; s_animT0 = now_ms; s_wish = w;
  printf("[sim] wish %d%s\n", (int)w, anim::wishPicture(w) ? "" : " (no picture: no bubble)");
}
void playTrick(int kind, uint32_t now) { s_trickOn = true; s_trick = (play::Trick)kind; s_trickT0 = now; s_trickKey = 0xFF; }
void playIdle(const char* name) { s_rig.playIdle(name); printf("[sim] idle %s\n", name); }

}  // namespace app
