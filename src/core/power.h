#pragma once
#include <stdint.h>

// Pure idle machine for power saving (power-saving D2). Hardware-free: no Arduino
// includes, native-tested. main owns ONE power::Idle and drives it from the loop;
// the machine only decides the stage, main does the backlight / refresh rate / sleep.
//
// Stages, in order: Awake -> Dozing -> Dimmed -> Dark. Timings come from
// include/care_config.h (DOZE_AFTER_MS, DIM_AFTER_DOZE_MS, DARK_AFTER_DIM_MS,
// LIGHTS_OUT_DARK_MS), measured from the idle reference (the last activity).
//
// Usage (every loop pass, times are millis(), wrap-safe):
//   if (touch / care action / BOOT press) idle.activity(now);   // BEFORE handling the press
//   power::Result r = idle.update(now, busy, petShown, noSleep);
//   if (r.changed) { ...react to r.stage... }
//   tuck-in lights out:                    idle.lightsOut(now);
//   wake that lights the screen:           idle.litWake(now);
//   debug key Z:                           r = idle.skip(now);
//
// Edge reporting: `changed` is true on the first update()/skip() after the stage
// differs from the one last reported, whatever caused it (time passing, activity(),
// lightsOut(), litWake(), skip()). So main sees every transition exactly once, and
// a touch from Dark shows up as {Awake, changed=true} on the next update().
namespace power {

enum class Stage : uint8_t { Awake, Dozing, Dimmed, Dark };

struct Result {
  Stage stage;
  bool  changed;   // stage differs from the one returned by the previous update()/skip()
};

class Idle {
public:
  explicit Idle(uint32_t now = 0) { reset(now); }

  // Back to Awake with the chain starting at `now` (also clears lights-out). Not reported
  // as an edge: the reported stage becomes Awake too.
  void reset(uint32_t now);

  // A boot that starts with the screen dark (the nightly time check, a reset at night;
  // power-saving D8): Dark at once, reported as already Dark (no edge). Only activity() /
  // litWake() leave it; a lit wake restarts the chain from then.
  void startDark(uint32_t now);

  // A touch, care action or BOOT press. Returns to Awake from any stage, restarts the
  // chain from `now`, cancels lights-out. Call it before the press is handled.
  void activity(uint32_t now);

  // A wake that lights the screen without a press (wake-time or school-end edge). Same
  // effect as activity(): Awake, chain restarts from `now` (no instant return to Dark).
  void litWake(uint32_t now) { activity(now); }

  // The tuck-in turned the lights out: jump to Dimmed (never back from Dark), Dark after
  // LIGHTS_OUT_DARK_MS. activity()/litWake() cancel it. Skips Dozing.
  void lightsOut(uint32_t now);

  // Sample the inputs and advance. busy: something is happening (game, bath, bedtime,
  // menu, eating, party, egg, finger down, kick ball): the idle reference (and a running
  // lights-out countdown) is held at `now`, so the chain counts from the end of the
  // activity. Ignored while Dark (only activity()/litWake() leave Dark). petShown=false
  // (away or egg screen): Dozing is skipped, the chain Awake -> Dimmed -> Dark keeps the
  // same timestamps. noSleep: caps the stage at Dimmed.
  Result update(uint32_t now, bool busy, bool petShown, bool noSleep);

  // Debug: jump to the next stage at once (Awake -> Dozing (Dimmed when !petShown) ->
  // Dimmed -> Dark; Dark stays; noSleep stops at Dimmed). Uses the inputs of the last
  // update(). Returns the new stage with changed = true when it moved.
  Result skip(uint32_t now);

  Stage stage() const { return stage_; }

private:
  Stage compute(uint32_t now) const;
  Result report();

  uint32_t ref_;        // idle reference
  uint32_t loAt_;       // lights-out start
  bool     lo_;
  bool     petShown_ = true, noSleep_ = false;
  Stage    stage_, reported_;
};

}  // namespace power
