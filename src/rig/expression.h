// Emotion -> expression for the pet rig (openspec pet-parts-rig, design D6).
// Pure: no LVGL, no Arduino. Compiled in env:native and tested there.
//
// An expression is a combination of parts: eyes, a mouth and extras, plus a
// few motion settings. Fallbacks are built in: a missing special eye set gives
// the pupils, a missing mouth gives the smile, a missing extra gives nothing.
#pragma once
#include <stdint.h>
#include "../pet.h"        // Emotion
#include "part_role.h"

typedef uint64_t RoleMask;   // bit r set = the part set has role r (R_COUNT > 32)
inline RoleMask roleBit(int r) { return (RoleMask)1 << r; }

static const int EXPR_MAX_EXTRAS = 3;

struct Expression {
  // Eyes: -1 = the open pupils (follow the gaze, blink). Otherwise a pair of
  // drawn-in eye roles that stay put (the head lean still follows).
  int8_t eyeL = -1, eyeR = -1;
  int8_t mouth = R_MOUTH_SMILE;
  int8_t extras[EXPR_MAX_EXTRAS] = {-1, -1, -1};   // overlays, -1 = none
  // Motion
  uint8_t breathPct = 100;    // breathing speed (100 = normal, lower = slower)
  uint8_t blinkPct = 100;     // blink interval (100 = normal, higher = rarer)
  int8_t headDrop = 0;        // px the head sits lower (sad / sagging)
  bool follow = true;         // eyes + head lean follow the finger / gaze target
  bool slowLook = false;      // gaze moves sluggishly (sick)
  bool blink = true;          // auto-blink (pupils only)
  bool mouthOnTouch = true;   // the mouth opens while the pet itself is touched
  bool hop = false;           // a small hop when the expression starts (excited)
  bool flyBuzz = false;       // the fly extra buzzes around (dirty)
  bool tint = false;          // the part set's skin tint shows, if it has one (sick)
};

// The expression for `e` given the roles the part set has.
Expression expressionFor(Emotion e, RoleMask present);
