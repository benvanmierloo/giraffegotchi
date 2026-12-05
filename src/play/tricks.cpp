#include "tricks.h"

#include "../core/play.h"
#include "tuning.h"

namespace play {
namespace {

// A key holds from its t until the next key's t (no tweening: every pose change costs a redraw).
struct Key { uint16_t t; int16_t dx, dy, hdx, hdy; int8_t look; uint16_t flags; };

constexpr uint16_t E = POSE_EARS, T = POSE_TAIL, G = POSE_GRIN, S = POSE_SHUT, SP = POSE_SPARK;
constexpr uint16_t W = POSE_WINK, ST = POSE_STAR, O = POSE_O, TG = POSE_TONGUE;
constexpr uint16_t APEX = FLIP_UPSIDE_DOWN ? (POSE_UPSIDE | S | E) : (S | E);
constexpr int16_t APEX_HDY = FLIP_UPSIDE_DOWN ? 0 : 5;   // no turn: a tuck (head sunk into the body)

// Flip: crouch, stretch up on its toes (ears up), upside down in the air (eyes shut), land with a
// squash and a spark burst, settle with a grin. Whole-pet steps: the top and the landing (2): the
// crouch and the stretch move only the head (an upright "in the air" pose cost ~60 ms more and
// read no better than going straight over).
const Key FLIP[] = {
    {0, 0, 0, 0, 4, 0, 0},                          // crouch: the head sinks into the body
    {160, 0, 0, 0, -4, 0, E},                       // stretch: head up, ears up
    {280, 0, -10, 0, APEX_HDY, 0, APEX},            // the top: upside down, eyes shut (turned about
                                                    // its centre, so it stays clear of the top bar)
    {620, 0, 0, 0, 5, 0, SP},                       // land: squash + sparks
    {780, 0, 0, 0, 2, 0, G},                        // spring back
    {900, 0, 0, 0, 0, 0, G},                        // ta-da
    {(uint16_t)play_tune::TRICK_FLIP_MS, 0, 0, 0, 0, 0, 0}};

// Dance: the head bops left / down / right / down to a 200 ms beat with the eyes, ears and tail,
// grinning; a little jump with sparks to finish. Whole-pet steps: the jump and the landing (2).
const Key DANCE[] = {
    {0, 0, 0, -4, 0, -1, G | T},
    {200, 0, 0, 0, 3, 0, G | E},
    {400, 0, 0, 4, 0, 1, G | T},
    {600, 0, 0, 0, 3, 0, G | E},
    {800, 0, 0, -4, 0, -1, G | T},
    {1000, 0, 0, 0, 3, 0, G | E},
    {1200, 0, 0, 4, 0, 1, G | T},
    {1360, 0, -8, 0, -2, 0, G | E | SP},            // jump
    {1480, 0, 0, 0, 2, 0, G},                       // land
    {(uint16_t)play_tune::TRICK_DANCE_MS, 0, 0, 0, 0, 0, 0}};

// Wink (book trick): glance aside with the head tilted and a grin, shut the left eye, open it again,
// settle. Head and face only: no whole-pet steps.
const Key WINK[] = {
    {0, 0, 0, 2, 0, 1, G},                          // glance right, grinning
    {150, 0, 0, 4, 1, 1, G},                        // the head tilts
    {300, 0, 0, 4, 1, 1, G | W},                    // the wink
    {650, 0, 0, 4, 1, 1, G},                        // the eye opens again
    {800, 0, 0, 0, 0, 0, G},                        // back to the front, still grinning
    {(uint16_t)play_tune::TRICK_WINK_MS, 0, 0, 0, 0, 0, 0}};

// Bow: the head dips with the eyes shut, holds, rises with a grin and the ears up. No whole-pet steps.
const Key BOW[] = {
    {0, 0, 0, 0, 3, 0, S},                          // dipping
    {200, 0, 0, 0, 6, 0, S},                        // down, eyes shut
    {800, 0, 0, 0, 4, 0, S},                        // starting to rise
    {1000, 0, 0, 0, -3, 0, G | E},                  // up: grin, ears up
    {1200, 0, 0, 0, 0, 0, G},                       // settled
    {(uint16_t)play_tune::TRICK_BOW_MS, 0, 0, 0, 0, 0, 0}};

// Peekaboo: duck and hide (eyes shut), hold, pop up with star eyes, the "O" mouth, ears up and a
// spark, then settle with a grin. No whole-pet steps.
const Key PEEKABOO[] = {
    {0, 0, 0, 0, 4, 0, S},                          // ducking
    {150, 0, 0, 0, 6, 0, S},                        // hidden
    {750, 0, 0, 0, -4, 0, ST | O | E | SP},         // boo!
    {1000, 0, 0, 0, -2, 0, ST | O},                 // still amazed
    {1200, 0, 0, 0, 0, 0, G},                       // settled with a grin
    {(uint16_t)play_tune::TRICK_PEEKABOO_MS, 0, 0, 0, 0, 0, 0}};

// Wiggle: the head shakes +-5 every 150 ms, tongue out, eyes glancing with it, tail and ears
// flicking in turn. Head-only (a whole-pet wiggle would be 6-8 whole-pet steps).
const Key WIGGLE[] = {
    {0, 0, 0, -5, 0, -1, TG | T},
    {150, 0, 0, 5, 0, 1, TG | E},
    {300, 0, 0, -5, 0, -1, TG | T},
    {450, 0, 0, 5, 0, 1, TG | E},
    {600, 0, 0, -5, 0, -1, TG | T},
    {750, 0, 0, 5, 0, 1, TG | E},
    {900, 0, 0, -3, 0, -1, TG | T},
    {1050, 0, 0, 0, 0, 0, G},                       // tongue in, a grin
    {(uint16_t)play_tune::TRICK_WIGGLE_MS, 0, 0, 0, 0, 0, 0}};

// Big jump: crouch, leap -16 (twice the dance's jump) with star eyes and the ears up, land with a
// squash and sparks, spring back, grin. Whole-pet steps: the leap and the landing (2). The head is
// tucked into the shoulders (+6) while up, so its top rises no more than the dance's (-8 / -2) and
// clears the top bar on all six animals (sim look-check: with the head stretched, -16 and even the
// -14 fallback touched the bar on five of six; the giraffe has 9 px above its head at rest).
const Key JUMP[] = {
    {0, 0, 0, 0, 5, 0, 0},                          // crouch
    {250, 0, -16, 0, 6, 0, ST | E},                 // the leap, head tucked
    {600, 0, 0, 0, 5, 0, SP},                       // land: squash + sparks
    {760, 0, 0, 0, 2, 0, G},                        // spring back
    {900, 0, 0, 0, 0, 0, G},                        // ta-da
    {(uint16_t)play_tune::TRICK_JUMP_MS, 0, 0, 0, 0, 0, 0}};

// Hold the key at `t`; false once past the end key (out = identity).
bool run(const Key* k, size_t n, uint32_t t, TrickPose& o) {
  o = {0, 0, 0, 0, 0, 0, 0};
  if (t >= k[n - 1].t) return false;
  size_t i = 0;
  while (i + 2 < n && t >= k[i + 1].t) i++;
  const Key& a = k[i];
  o = {a.dx, a.dy, a.hdx, a.hdy, a.look, a.flags, (uint8_t)i};
  return true;
}

// One row per Trick, in enum order. The last key of each table is its end (t = its duration).
struct TrickDef { const Key* keys; size_t count; uint32_t durationMs; const char* name; };
template <size_t N>
constexpr TrickDef def(const Key (&k)[N], uint32_t ms, const char* name) { return {k, N, ms, name}; }
const TrickDef TRICKS[] = {
    def(FLIP, play_tune::TRICK_FLIP_MS, "flip"),
    def(DANCE, play_tune::TRICK_DANCE_MS, "dance"),
    def(WINK, play_tune::TRICK_WINK_MS, "wink"),
    def(BOW, play_tune::TRICK_BOW_MS, "bow"),
    def(PEEKABOO, play_tune::TRICK_PEEKABOO_MS, "peekaboo"),
    def(WIGGLE, play_tune::TRICK_WIGGLE_MS, "wiggle"),
    def(JUMP, play_tune::TRICK_JUMP_MS, "jump"),
};
static_assert(sizeof(TRICKS) / sizeof(TRICKS[0]) == TRICK_COUNT, "one TRICKS row per Trick");
static_assert(trickBit(Trick::Flip) == TRICK_FLIP && trickBit(Trick::Dance) == TRICK_DANCE &&
              trickBit(Trick::Wink) == TRICK_WINK && trickBit(Trick::Bow) == TRICK_BOW &&
              trickBit(Trick::Peekaboo) == TRICK_PEEKABOO && trickBit(Trick::Wiggle) == TRICK_WIGGLE &&
              trickBit(Trick::Jump) == TRICK_JUMP, "Trick order = the TRICK_* bit order");

const TrickDef* find(Trick t) { return (int)t < TRICK_COUNT ? &TRICKS[(int)t] : nullptr; }

}  // namespace

uint32_t trickDurationMs(Trick t) {
  const TrickDef* d = find(t);
  return d ? d->durationMs : 0;
}

const char* trickName(Trick t) {
  const TrickDef* d = find(t);
  return d ? d->name : "?";
}

bool trickPose(Trick t, uint32_t ms, TrickPose& out) {
  const TrickDef* d = find(t);
  if (!d) { out = {0, 0, 0, 0, 0, 0, 0}; return false; }
  return run(d->keys, d->count, ms, out);
}

bool pickTrick(uint8_t learned, uint32_t r, Trick& out) {
  Trick known[TRICK_COUNT];
  int n = 0;
  for (int i = 0; i < TRICK_COUNT; i++)
    if (learned & trickBit((Trick)i)) known[n++] = (Trick)i;
  if (!n) return false;
  out = known[(r >> 8) % n];
  return true;
}

}  // namespace play
