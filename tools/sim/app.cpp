#include "app.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <lvgl.h>

#include "pet.h"                 // Emotion (pure header, no hardware)
#include "art/panda_parts.h"

namespace {

const int32_t SCR_W = 320, SCR_H = 240;

// The panda's scene, from src/species/panda.cpp: geom {150, 160, 85, 34,
// horizon 165} and the grove's DAY / NIGHT sky + ground colours. The feet
// stand where the firmware puts them (anim/pet_view.cpp): the part set's
// boxFeet inside the geom box, or its bottom-centre.
const int32_t GEOM_X = 85, GEOM_Y = 34, GEOM_W = 150, GEOM_H = 160, HORIZON_Y = 165;
const uint16_t SKY_DAY = 0x861C, GROUND_DAY = 0x4469, SKY_NIGHT = 0x0845, GROUND_NIGHT = 0x0903;

// The board's pose buffer (150 x 160 x RGB565A8) doubles as the parts arena.
const size_t ARENA_BYTES = 150 * 160 * 3;
uint8_t s_arena[ARENA_BYTES] __attribute__((aligned(4)));

const uint32_t BABY_TWEEN_MS = 600;

PetRig s_rig;
lv_obj_t* s_prop = nullptr;   // stand-in for the food / ball / bubble
enum Anim { A_NONE, A_EAT, A_KICK, A_DREAM };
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

void paintScene() {
  lv_obj_set_style_bg_color(s_sky, c565(s_night ? SKY_NIGHT : SKY_DAY), 0);
  lv_obj_set_style_bg_color(s_ground, c565(s_night ? GROUND_NIGHT : GROUND_DAY), 0);
}

}  // namespace

namespace app {

PetRig& rig() { return s_rig; }
uint32_t arenaBytes() { return s_rig.arenaBytes(); }

bool begin(bool parts_in_ram) {
  lv_obj_t* scr = lv_screen_active();
  lv_obj_set_scrollable(scr, false);
  s_sky = rect(scr, 0, 0, SCR_W, HORIZON_Y);
  s_ground = rect(scr, 0, HORIZON_Y, SCR_W, SCR_H - HORIZON_Y);
  paintScene();

  s_rig.create(scr);
  s_prop = rect(scr, 0, 0, 12, 12);   // created after the rig: in front of the pet
  lv_obj_set_style_radius(s_prop, 6, 0);
  lv_obj_set_hidden(s_prop, true);
  const PartSet& ps = PANDA_PARTSET;
  s_rig.setFeet(GEOM_X + (ps.boxFeetX >= 0 ? ps.boxFeetX : GEOM_W / 2),
                GEOM_Y + (ps.boxFeetY >= 0 ? ps.boxFeetY : GEOM_H));
  if (!s_rig.attach(&PANDA_PARTSET, parts_in_ram ? s_arena : nullptr, ARENA_BYTES)) {
    fprintf(stderr, "[sim] rig attach failed\n");
    return false;
  }
  printf("[sim] %s: %u B of parts, RAM tier %u B, %u B copied into the %u B arena\n",
         PANDA_PARTSET.species, (unsigned)PANDA_PARTSET.totalBytes,
         (unsigned)PANDA_PARTSET.ramBytes, (unsigned)s_rig.arenaBytes(), (unsigned)ARENA_BYTES);
  return true;
}

// Mirrors anim::showEat / tickKick / showDaydream (timings from engine.h, main.cpp).
const uint32_t EAT_DROP_MS = 450, EAT_BITE_MS = 200, EAT_TOTAL_MS = EAT_DROP_MS + 3 * EAT_BITE_MS;
const uint32_t KICK_MS = 2400, KICK_ROLL_END = 600, KICK_LAUNCH = 1150, DREAM_MS = 3800;
const int32_t KICK_CONTACT_X = 195, KICK_REST_Y = 150;

void tick(const RigInput& in0) {
  RigInput in = in0;
  bool prop = false;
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
      prop = true;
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
  } else if (s_anim == A_DREAM && live) {
    if (t >= DREAM_MS) { s_anim = A_NONE; }
    else { px = a.headX + a.headHalfW + 21; py = a.headY + 1; pc = lv_color_hex(0xFFFFFF); prop = true; }
  }
  if (prop) {
    in.has_target = in.watch = true;
    in.tx = px;
    in.ty = py;
    lv_obj_set_style_bg_color(s_prop, pc, 0);
    lv_obj_set_pos(s_prop, px - 6, py - 6);
  }
  lv_obj_set_hidden(s_prop, !prop);
  s_rig.update(in);
}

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

void setAway(bool away) {
  s_away = away;
  s_rig.setVisible(!away);
  printf("[sim] %s\n", away ? "away (pet hidden)" : "home (pet shown)");
}
bool away() { return s_away; }

void setNight(bool night) {
  s_night = night;
  paintScene();
}
bool night() { return s_night; }

void pickerRoundTrip() {
  memset(s_arena, 0xA5, sizeof(s_arena));   // the picker's icons overwrite the pose buffer
  s_rig.attach(s_rig.partSet(), s_rig.arenaBytes() ? s_arena : nullptr, ARENA_BYTES);
  printf("[sim] picker round-trip: arena scribbled + parts re-copied (%u B)\n",
         (unsigned)s_rig.arenaBytes());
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

void playEat(uint32_t now_ms) { s_anim = A_EAT; s_animT0 = now_ms; printf("[sim] eat\n"); }
void playKick(uint32_t now_ms) { s_anim = A_KICK; s_animT0 = now_ms; printf("[sim] kick\n"); }
void playDaydream(uint32_t now_ms) { s_anim = A_DREAM; s_animT0 = now_ms; printf("[sim] daydream\n"); }
void playIdle(const char* name) { s_rig.playIdle(name); printf("[sim] idle %s\n", name); }

}  // namespace app
