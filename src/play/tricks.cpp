#include "tricks.h"

#include "../core/play.h"
#include "tuning.h"

namespace play {
namespace {

struct Key { uint16_t t; int16_t dx, dy, ang, sx, sy; };

// Flip: crouch, leap with one full turn about the body centre, land with a squash, settle.
const Key FLIP_ROT[] = {
    {0, 0, 0, 0, 256, 256},       {140, 0, 3, 0, 292, 222},   {260, 0, -26, 0, 232, 286},
    {420, 0, -34, 1200, 256, 256}, {600, 0, -34, 2400, 256, 256}, {760, 0, -22, 3300, 256, 256},
    {860, 0, 0, 3600, 276, 236},  {940, 0, 0, 3600, 262, 250},  {1000, 0, 0, 3600, 256, 256}};
// The cheap flip: the same leap, no rotation; a coin-turn (width pinch twice) fakes the spin.
const Key FLIP_FAKE[] = {
    {0, 0, 0, 0, 256, 256},    {140, 0, 3, 0, 292, 222},  {260, 0, -26, 0, 232, 286},
    {420, 0, -34, 0, 60, 256}, {520, 0, -34, 0, 256, 256}, {620, 0, -32, 0, 60, 256},
    {760, 0, -20, 0, 256, 256}, {860, 0, 0, 0, 276, 236}, {940, 0, 0, 0, 262, 250},
    {1000, 0, 0, 0, 256, 256}};
// Dance: three sways side to side, each with a little bounce and a squash on the beat.
const Key DANCE[] = {
    {0, 0, 0, 0, 256, 256},      {200, -9, -5, -90, 248, 266}, {400, 0, 0, 0, 266, 244},
    {600, 9, -5, 90, 248, 266},  {800, 0, 0, 0, 266, 244},     {1000, -9, -5, -90, 248, 266},
    {1200, 0, 0, 0, 266, 244},   {1400, 7, -4, 60, 250, 262},  {1600, 0, 0, 0, 256, 256}};

template <size_t N>
bool run(const Key (&k)[N], uint32_t t, int pivotUp, TrickPose& o) {
  o = {0, 0, 0, 256, 256, (int16_t)pivotUp};
  if (t >= k[N - 1].t) return false;
  size_t i = 0;
  while (i + 2 < N && t >= k[i + 1].t) i++;
  const Key &a = k[i], &b = k[i + 1];
  const int span = b.t - a.t, e = (int)(t - a.t);
  auto lerp = [&](int16_t p, int16_t q) { return (int16_t)(p + ((int)q - p) * e / span); };
  o.dx = lerp(a.dx, b.dx); o.dy = lerp(a.dy, b.dy); o.angle10 = lerp(a.ang, b.ang);
  o.sx256 = lerp(a.sx, b.sx); o.sy256 = lerp(a.sy, b.sy);
  return true;
}

}  // namespace

uint32_t trickDurationMs(Trick t) { return t == Trick::Flip ? play_tune::TRICK_FLIP_MS : play_tune::TRICK_DANCE_MS; }

bool trickPose(Trick t, uint32_t ms, TrickPose& out) {
  if (t == Trick::Dance) return run(DANCE, ms, 0, out);
  return FLIP_ROTATES ? run(FLIP_ROT, ms, 40, out) : run(FLIP_FAKE, ms, 40, out);
}

bool pickTrick(uint8_t learned, uint32_t r, Trick& out) {
  Trick known[2];
  int n = 0;
  if (learned & TRICK_FLIP) known[n++] = Trick::Flip;
  if (learned & TRICK_DANCE) known[n++] = Trick::Dance;
  if (!n) return false;
  out = known[(r >> 8) % n];
  return true;
}

}  // namespace play
