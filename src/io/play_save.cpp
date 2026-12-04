#include "play_save.h"
#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include "../species/registry.h"

namespace {
  const int     MAX_SP    = 8;              // same fixed capacity as the care and life blobs
  const uint8_t PLAY_MAGIC = 0x50;          // 'P'
  const uint8_t PLAY_VER   = 1;

  struct PlaySaveV1 {
    uint8_t magic;
    uint8_t ver;
    uint8_t pad[2];
    play_save::Rec sp[MAX_SP];              // by registry slot (append-only)
  };
  static_assert(sizeof(PlaySaveV1) == 28, "play v1 blob is 28 bytes");

  Preferences prefs;
  PlaySaveV1  s_play;
  bool        s_dirty = false;
  uint32_t    s_last  = 0;

  const char* slotName(int i) { return i < speciesCount() ? speciesAt(i).name : "-"; }
  void fresh() {
    memset(&s_play, 0, sizeof(s_play));
    s_play.magic = PLAY_MAGIC;
    s_play.ver   = PLAY_VER;
  }
}

void play_save::begin() {
  prefs.begin("giraffe", false);            // same namespace as save::begin (separate handle)
  // Dispatch on stored size + magic + version. A future version upgrades field by field here;
  // anything unknown starts fresh (no boot loop). A fresh record is not written until an event.
  const size_t len = prefs.getBytesLength("play");
  PlaySaveV1 buf;
  const size_t got = (len == sizeof(buf)) ? prefs.getBytes("play", &buf, sizeof(buf)) : 0;
  if (got == sizeof(buf) && buf.magic == PLAY_MAGIC && buf.ver == PLAY_VER) {
    s_play = buf;
  } else {
    if (len) Serial.printf("[play] unknown record (len %u) -> fresh\n", (unsigned)len);
    fresh();
  }
  for (int i = 0; i < speciesCount() && i < MAX_SP; i++)
    Serial.printf("[play] %s pts=%u tricks=%u best=%u\n", slotName(i),
                  s_play.sp[i].points, s_play.sp[i].tricks, s_play.sp[i].bestCatch);
}

play_save::Rec& play_save::rec(int slot) { return s_play.sp[(slot >= 0 && slot < MAX_SP) ? slot : 0]; }

void play_save::markDirty() { s_dirty = true; }

void play_save::writeNow() {
  prefs.putBytes("play", &s_play, sizeof(s_play));
  s_dirty = false;
  s_last  = millis();
}

void play_save::flushIfDirty() {
  if (s_dirty) writeNow();
}

void play_save::tick(uint32_t now) {
  if (s_dirty && now - s_last >= 5000) writeNow();
}
