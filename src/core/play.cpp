#include "play.h"
#include "../play/tuning.h"
#include <stdlib.h>
#include <math.h>

namespace play {
using namespace play_tune;

static int dist(int dx, int dy) { return (int)(sqrtf((float)(dx * dx + dy * dy)) + 0.5f); }

void TravelMeter::begin(int x, int y, uint32_t now) {
  x0_ = lx_ = x; y0_ = ly_ = y;
  travel_ = acc_ = beats_ = maxDev_ = 0;
  t0_ = now; lastBeat_ = 0; haveBeat_ = false;
}

bool TravelMeter::sample(int x, int y, uint32_t now) {
  const int dev = dist(x - x0_, y - y0_);
  if (dev > maxDev_) maxDev_ = dev;
  int d = dist(x - lx_, y - ly_);
  if (d < JITTER_FLOOR_PX) return false;     // resting finger: keep the anchor so jitter never adds up
  if (d > SAMPLE_CAP_PX) d = SAMPLE_CAP_PX;  // panel glitch
  lx_ = x; ly_ = y;
  travel_ += d;
  acc_ += d;
  if (acc_ >= BEAT_PX) {
    if (haveBeat_ && now - lastBeat_ < BEAT_MIN_MS) { acc_ = BEAT_PX; return false; }   // paced: hold, don't burst
    acc_ -= BEAT_PX;
    if (acc_ > BEAT_PX) acc_ = BEAT_PX;
    beats_++; lastBeat_ = now; haveBeat_ = true;
    return true;
  }
  return false;
}

bool TravelMeter::end(uint32_t now) const { return maxDev_ < TAP_MAX_PX && now - t0_ <= TAP_MAX_MS; }

int TravelMeter::progress(int totalPx) const {
  if (totalPx <= 0) return 100;
  const int p = (int)((int64_t)travel_ * 100 / totalPx);
  return p > 100 ? 100 : p;
}

bool bridges(uint32_t releaseMs, int rx, int ry, uint32_t pressMs, int px, int py) {
  return pressMs - releaseMs <= BRIDGE_MS && dist(px - rx, py - ry) <= BRIDGE_PX;
}

bool catchHit(int dx, int dy, int scaleQ8) {
  const int zx = CATCH_ZONE_DX * scaleQ8 / 256;
  return abs(dx) <= zx && dy >= CATCH_ZONE_DY_MIN && dy <= CATCH_ZONE_DY_MAX;
}

uint8_t tricksForPoints(int points) {
  uint8_t t = 0;
  if (points >= TRICK_FLIP_PTS)  t |= TRICK_FLIP;
  if (points >= TRICK_DANCE_PTS) t |= TRICK_DANCE;
  return t;
}

uint8_t newTricks(int oldPoints, int newPoints) {
  return tricksForPoints(newPoints) & (uint8_t)~tricksForPoints(oldPoints);
}

bool updateBest(uint8_t& best, int count) {
  if (count <= 0 || count <= best) return false;
  best = count > 255 ? 255 : (uint8_t)count;
  return true;
}

uint8_t addPoint(uint8_t points) { return points == 255 ? points : points + 1; }

}  // namespace play
