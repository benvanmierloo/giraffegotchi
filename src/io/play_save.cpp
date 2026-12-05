#include "play_save.h"
#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include "../species/registry.h"

namespace {
  const int     MAX_SP    = 8;              // same fixed capacity as the care and life blobs
  const uint8_t PLAY_MAGIC = 0x50;          // 'P'
  const uint8_t PLAY_VER   = 2;

  struct PlaySaveV2 {
    uint8_t magic;
    uint8_t ver;
    uint8_t pad[2];
    play_save::Rec sp[MAX_SP];              // by registry slot (append-only)
  };
  static_assert(sizeof(PlaySaveV2) == 36, "play v2 blob is 36 bytes");

  // v1 (play-and-games): no books. Read once to migrate, never written.
  struct RecV1 { uint8_t points, tricks, bestCatch; };
  struct PlaySaveV1 {
    uint8_t magic;
    uint8_t ver;
    uint8_t pad[2];
    RecV1   sp[MAX_SP];
  };
  static_assert(sizeof(PlaySaveV1) == 28, "play v1 blob is 28 bytes");

  Preferences prefs;
  PlaySaveV2  s_play;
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
  PlaySaveV2 buf;
  PlaySaveV1 v1;
  if (len == sizeof(buf) && prefs.getBytes("play", &buf, sizeof(buf)) == sizeof(buf) &&
      buf.magic == PLAY_MAGIC && buf.ver == PLAY_VER) {
    s_play = buf;
  } else if (len == sizeof(v1) && prefs.getBytes("play", &v1, sizeof(v1)) == sizeof(v1) &&
             v1.magic == PLAY_MAGIC && v1.ver == 1) {
    fresh();                                // v1 -> v2: the three fields per slot, books = 0
    for (int i = 0; i < MAX_SP; i++) {
      s_play.sp[i].points    = v1.sp[i].points;
      s_play.sp[i].tricks    = v1.sp[i].tricks;
      s_play.sp[i].bestCatch = v1.sp[i].bestCatch;
    }
    s_dirty = true;                         // the next tick() stores v2
    Serial.println("[play] v1 -> v2");
  } else {
    if (len) Serial.printf("[play] unknown record (len %u) -> fresh\n", (unsigned)len);
    fresh();
  }
  for (int i = 0; i < speciesCount() && i < MAX_SP; i++)
    Serial.printf("[play] %s pts=%u tricks=%u best=%u books=%u\n", slotName(i),
                  s_play.sp[i].points, s_play.sp[i].tricks, s_play.sp[i].bestCatch, s_play.sp[i].books);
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
