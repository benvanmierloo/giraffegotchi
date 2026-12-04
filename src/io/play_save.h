#pragma once
#include <stdint.h>

// Play record (play-and-games D8): NVS key "play" in the "giraffe" namespace, with its own
// magic, version and dirty flag, apart from the care ("pet") and "life" blobs. One block per
// registry slot: play points, learned-trick bitmask (core/play.h TRICK_*) and best catch count.
// Read once at boot (defaults when absent or unknown); written on events, never per frame.
// Factory reset erases all NVS, so this key goes with it. No currency: points only teach tricks.
namespace play_save {
  struct Rec { uint8_t points, tricks, bestCatch; };

  void begin();                           // load (or fresh) + log "[play] <name> pts= tricks= best=" per animal
  Rec& rec(int slot);                     // the slot's record: edit it, then markDirty() (or writeNow())
  void markDirty();                       // persisted by tick() (<= once / 5 s)
  void writeNow();                        // persist at once (game end, trick learned, new best)
  void flushIfDirty();                    // persist now if anything changed (before going dark)
  void tick(uint32_t now);                // throttled write when dirty
}
