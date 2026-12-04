#include "power.h"
#include "care_config.h"

namespace power {

static constexpr uint32_t T_DOZE = DOZE_AFTER_MS;
static constexpr uint32_t T_DIM  = DOZE_AFTER_MS + DIM_AFTER_DOZE_MS;
static constexpr uint32_t T_DARK = DOZE_AFTER_MS + DIM_AFTER_DOZE_MS + DARK_AFTER_DIM_MS;

void Idle::reset(uint32_t now) {
  ref_ = now; loAt_ = now; lo_ = false;
  stage_ = reported_ = Stage::Awake;
}

void Idle::startDark(uint32_t now) {
  reset(now);
  stage_ = reported_ = Stage::Dark;
}

void Idle::activity(uint32_t now) {
  ref_ = now; lo_ = false;
  stage_ = Stage::Awake;
}

void Idle::lightsOut(uint32_t now) {
  if (stage_ == Stage::Dark) return;
  lo_ = true; loAt_ = now;
  if (stage_ < Stage::Dimmed) stage_ = Stage::Dimmed;
}

Stage Idle::compute(uint32_t now) const {
  const uint32_t e = now - ref_;   // wrap-safe
  Stage s = Stage::Awake;
  if (e >= T_DARK)                 s = Stage::Dark;
  else if (e >= T_DIM)             s = Stage::Dimmed;
  else if (e >= T_DOZE && petShown_) s = Stage::Dozing;
  if (lo_) {
    const Stage l = (now - loAt_ >= LIGHTS_OUT_DARK_MS) ? Stage::Dark : Stage::Dimmed;
    if (l > s) s = l;
  }
  if (noSleep_ && s > Stage::Dimmed) s = Stage::Dimmed;
  return s;
}

Result Idle::report() {
  Result r{stage_, stage_ != reported_};
  reported_ = stage_;
  return r;
}

Result Idle::update(uint32_t now, bool busy, bool petShown, bool noSleep) {
  petShown_ = petShown;
  noSleep_  = noSleep;
  if (busy && stage_ != Stage::Dark) {
    ref_ = now;
    if (lo_) loAt_ = now;
  }
  // The stage never moves back by itself: only activity()/litWake()/reset() lower it.
  // (compute() can be lower than stage_ when petShown flips or noSleep is set; honour
  // those, but never leave Dark.)
  const Stage c = compute(now);
  if (stage_ == Stage::Dark) {
    if (noSleep) stage_ = Stage::Dimmed;   // a NO_SLEEP flag never leaves a dark device dark
  } else {
    stage_ = c;
  }
  return report();
}

Result Idle::skip(uint32_t now) {
  Stage next = stage_;
  switch (stage_) {
    case Stage::Awake:  next = petShown_ ? Stage::Dozing : Stage::Dimmed; break;
    case Stage::Dozing: next = Stage::Dimmed; break;
    case Stage::Dimmed: next = Stage::Dark;   break;
    case Stage::Dark:   break;
  }
  if (noSleep_ && next > Stage::Dimmed) next = stage_;
  if (next != stage_) {
    // Move the clocks to the start of `next` so the chain carries on from there.
    const uint32_t off = next == Stage::Dozing ? T_DOZE : next == Stage::Dimmed ? T_DIM : T_DARK;
    ref_ = now - off;
    if (lo_) loAt_ = now - (next == Stage::Dark ? LIGHTS_OUT_DARK_MS : 0);
    stage_ = next;
  }
  return report();
}

}  // namespace power
