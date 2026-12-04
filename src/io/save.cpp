#include "save.h"
#include "../pet.h"
#include "../species/registry.h"
#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include <time.h>

// Per-species care state (survives power loss). One block per animal + the active
// id + last-seen, versioned by SAVE_MAGIC. Restore is as-is — catch-up for the
// time the device was off is a separate, capped step (kind-care-rules D8).
namespace {
  const int MAX_SP = 8;                     // fixed capacity (registry has fewer)

  // --- v1 (magic 0x69): read only, for the one-time migration ---
  struct CareBlockV1 { uint8_t hu, th, fn, hy, poop, dead; };
  struct PetSaveV1   { uint8_t magic; uint8_t activeIdx; CareBlockV1 sp[MAX_SP]; };
  const uint8_t SAVE_MAGIC_V1 = 0x69;
  static_assert(sizeof(PetSaveV1) == 50, "v1 layout is fixed (on-device saves)");

  // --- v2 (magic 0x6A): current ---
  enum : uint8_t { F_SICK = 1 << 0, F_AWAY = 1 << 1, F_TUCKED = 1 << 2, F_MISSED_BED = 1 << 3 };
  struct CareBlockV2 {
    uint8_t  hu, th, fn, hy, poop;
    uint8_t  weight;
    uint8_t  flags;                         // F_SICK | F_AWAY | F_TUCKED | F_MISSED_BED
    uint8_t  sickCares;                     // 0..2
    uint16_t zeroMin;                       // sick-onset timer, minutes (<= 120)
    uint16_t sickMin;                       // time sick, minutes (<= 1440)
  };
  struct PetSaveV2 {
    uint8_t  magic;
    uint8_t  activeIdx;
    uint8_t  pad[2];
    uint32_t lastSeenUtc;                   // 0 = unknown
    CareBlockV2 sp[MAX_SP];
  };
  const uint8_t SAVE_MAGIC = 0x6A;          // bump on layout change (was 0x69 v1, 0x68 single-block)
  static_assert(sizeof(CareBlockV2) == 12, "v2 care block is 12 bytes");
  static_assert(sizeof(PetSaveV2) == 104, "v2 blob is 104 bytes");

  // --- life records (hatch-and-grow D4): their own NVS key "life", own magic + version ---
  struct LifeSaveV1 {
    uint8_t magic;                          // LIFE_MAGIC
    uint8_t ver;                            // 1
    uint8_t pad[2];
    life::LifeRec sp[MAX_SP];               // by registry slot (append-only, like the care blocks)
  };
  const uint8_t LIFE_MAGIC = 0x4C;
  const uint8_t LIFE_VER   = 1;
  static_assert(sizeof(LifeSaveV1) == 324, "life v1 blob is 324 bytes");

  Preferences prefs;
  PetSaveV2 s_blob;
  LifeSaveV1 s_life;
  bool     s_lifeDirty = false;
  bool     s_lifeFresh = false;             // created at this boot (no/unknown "life" key)
  uint32_t s_lifeLast  = 0;
  bool     s_clockKnown = false;           // NTP time set at boot (last-seen is meaningful)
  bool     s_dirty    = false;
  uint32_t s_lastSave = 0;

  int activeSlot() {
    const int i = activeSpeciesIndex();
    return (i >= 0 && i < MAX_SP) ? i : 0;
  }
  CareBlockV2 fullBlock() {                 // never-visited animal = full, weight at start
    CareBlockV2 b = {100, 100, 100, 100, 0, Pet::WEIGHT_START, 0, 0, 0, 0};
    return b;
  }
  void freshBlob() {
    memset(&s_blob, 0, sizeof(s_blob));
    s_blob.magic = SAVE_MAGIC;
    for (int i = 0; i < MAX_SP; i++) s_blob.sp[i] = fullBlock();
    s_blob.activeIdx   = activeSpeciesIndex();   // compile-time default on first boot
    s_blob.lastSeenUtc = 0;
  }
  const char* slotName(int i) { return i < speciesCount() ? speciesAt(i).name : "-"; }

  CareState toState(const CareBlockV2& b) {
    CareState s;
    s.hunger = b.hu; s.thirst = b.th; s.fun = b.fn; s.hygiene = b.hy; s.poop = b.poop;
    s.weight        = b.weight;
    s.sick          = b.flags & F_SICK;
    s.away          = b.flags & F_AWAY;
    s.tucked        = b.flags & F_TUCKED;
    s.missedBedtime = b.flags & F_MISSED_BED;
    s.sickCares     = b.sickCares;
    s.zeroMin       = b.zeroMin;
    s.sickMin       = b.sickMin;
    return s;
  }
  CareBlockV2 fromState(const CareState& s) {
    CareBlockV2 b;
    b.hu = s.hunger; b.th = s.thirst; b.fn = s.fun; b.hy = s.hygiene; b.poop = s.poop;
    b.weight    = s.weight;
    b.flags     = (s.sick ? F_SICK : 0) | (s.away ? F_AWAY : 0) |
                  (s.tucked ? F_TUCKED : 0) | (s.missedBedtime ? F_MISSED_BED : 0);
    b.sickCares = s.sickCares;
    b.zeroMin   = s.zeroMin;
    b.sickMin   = s.sickMin;
    return b;
  }

  void logBlock(const char* tag, int i, const CareBlockV2& b) {
    Serial.printf("[save] %s %d %s H%u T%u F%u C%u poop%u w%u sick%u away%u tucked%u missed%u cares%u zero%u sickmin%u\n",
                  tag, i, slotName(i), b.hu, b.th, b.fn, b.hy, b.poop, b.weight,
                  !!(b.flags & F_SICK), !!(b.flags & F_AWAY), !!(b.flags & F_TUCKED),
                  !!(b.flags & F_MISSED_BED), b.sickCares, b.zeroMin, b.sickMin);
  }

  // v1 -> v2, per animal: needs + poop copied, weight 20, sick/timers/bedtime 0,
  // dead -> away (at grandma's), last-seen unknown.
  void migrateV1(const PetSaveV1& v1) {
    freshBlob();
    s_blob.activeIdx = v1.activeIdx;
    for (int i = 0; i < MAX_SP; i++) {
      const CareBlockV1& o = v1.sp[i];
      CareBlockV2 b = fullBlock();
      b.hu = o.hu; b.th = o.th; b.fn = o.fn; b.hy = o.hy; b.poop = o.poop;
      if (o.dead) b.flags |= F_AWAY;
      s_blob.sp[i] = b;
      if (i < speciesCount())
        Serial.printf("[save] v1 %d %s H%u T%u F%u C%u poop%u dead%u\n",
                      i, slotName(i), o.hu, o.th, o.fn, o.hy, o.poop, o.dead);
    }
  }
}

void save::begin() { prefs.begin("giraffe", false); }   // NVS namespace

void save::loadActive(Pet& pet) {
  pet.restore(toState(s_blob.sp[activeSlot()]));
}

void save::captureActive(const Pet& pet) {
  s_blob.sp[activeSlot()] = fromState(pet.state());
}

void save::restore(Pet& pet) {
  // Dispatch on the stored size + magic. Preferences::getBytes returns 0 when the
  // stored blob is larger than the buffer, so read into one big enough for both.
  union { PetSaveV1 v1; PetSaveV2 v2; uint8_t raw[sizeof(PetSaveV2)]; } buf;
  const size_t len = prefs.getBytesLength("pet");
  const size_t got = (len > 0 && len <= sizeof(buf)) ? prefs.getBytes("pet", &buf, sizeof(buf)) : 0;

  bool migrated = false;
  if (got == sizeof(PetSaveV2) && buf.v2.magic == SAVE_MAGIC) {
    s_blob = buf.v2;
    Serial.printf("[save] v2 load (last-seen %lu)\n", (unsigned long)s_blob.lastSeenUtc);
  } else if (got == sizeof(PetSaveV1) && buf.v1.magic == SAVE_MAGIC_V1) {
    migrateV1(buf.v1);
    migrated = true;
  } else {
    Serial.printf("[save] no valid save (len %u) -> fresh\n", (unsigned)len);
    freshBlob();                              // no/stale save -> fresh (no boot-loop)
  }

  int idx = s_blob.activeIdx;
  if (idx < 0 || idx >= speciesCount()) idx = 0;   // unknown id -> default species (NFR7)
  setActiveSpecies(idx);
  s_blob.activeIdx = idx;
  if (migrated) {
    prefs.putBytes("pet", &s_blob, sizeof(s_blob));   // write v2 now: the migration runs once
    Serial.println("[save] migrated v1\xE2\x86\x92v2");
  }
  for (int i = 0; i < speciesCount() && i < MAX_SP; i++) logBlock(migrated ? "v2<-v1" : "v2", i, s_blob.sp[i]);
  loadActive(pet);
  Serial.printf("[save] active=%s H%u T%u F%u C%u poop%u w%u\n",
                activeSpecies().name, pet.hunger(), pet.thirst(), pet.fun(),
                pet.hygiene(), pet.poopCount(), pet.weight());
}

// Fresh records: the panda is the egg (and the active animal, set by restoreLife),
// every other animal is Unstarted until it is first picked.
static void freshLife() {
  memset(&s_life, 0, sizeof(s_life));
  s_life.magic = LIFE_MAGIC;
  s_life.ver   = LIFE_VER;
  for (int i = 0; i < MAX_SP; i++) life::clear(s_life.sp[i], life::Kind::Unstarted);
  const int panda = findSpecies("panda");
  if (panda >= 0 && panda < MAX_SP) life::clear(s_life.sp[panda], life::Kind::Egg);
}

static void writeLife() {
  prefs.putBytes("life", &s_life, sizeof(s_life));
  s_lifeDirty = false;
  s_lifeLast  = millis();
}

void save::restoreLife(Pet& pet) {
  // Dispatch on stored size + magic + version. A future version must migrate its
  // records forward here, never reset them; anything unknown starts fresh (no boot loop).
  const size_t len = prefs.getBytesLength("life");
  LifeSaveV1 buf;
  const size_t got = (len == sizeof(buf)) ? prefs.getBytes("life", &buf, sizeof(buf)) : 0;
  if (got == sizeof(LifeSaveV1) && buf.magic == LIFE_MAGIC && buf.ver == LIFE_VER) {
    s_life = buf;
    for (int i = 0; i < MAX_SP; i++) life::sanitize(s_life.sp[i]);
    s_lifeFresh = false;
    Serial.println("[life] load v1");
  } else {
    Serial.printf("[life] no valid record (len %u) -> fresh\n", (unsigned)len);
    freshLife();
    s_lifeFresh = true;
    // An upgraded device may have booted on another animal: the panda hatches first.
    const int panda = findSpecies("panda");
    if (panda >= 0) {
      captureActive(pet);                       // keep the current animal's care block
      setActiveSpecies(panda);
      s_blob.activeIdx = panda;
      loadActive(pet);
      writeNow(pet);                            // care blob: only its active id changed
    }
    writeLife();
    Serial.println("[life] fresh: panda=egg, others=unstarted");
  }
  for (int i = 0; i < speciesCount() && i < MAX_SP; i++) {
    const life::LifeRec& r = s_life.sp[i];
    Serial.printf("[life] %d %s kind%u stage%u cel%u warm%u awake%u epoch%lu name'%s' style%u gifts%u\n",
                  i, slotName(i), r.kind, r.stage, r.celebrated, r.warmth, r.awakeMin,
                  (unsigned long)r.hatchEpoch, r.name, r.style, r.gifts);
  }
}

life::LifeRec& save::lifeRec(int slot) { return s_life.sp[(slot >= 0 && slot < MAX_SP) ? slot : 0]; }
bool save::lifeFresh() { return s_lifeFresh; }
void save::markLifeDirty() { s_lifeDirty = true; }
void save::writeLifeNow() { writeLife(); }

void save::writeNow(const Pet& pet) {
  captureActive(pet);
  s_blob.activeIdx   = activeSpeciesIndex();
  s_blob.lastSeenUtc = s_clockKnown ? (uint32_t)time(nullptr) : 0;   // D7: unknown clock -> 0
  prefs.putBytes("pet", &s_blob, sizeof(s_blob));
  if (s_lifeDirty) writeLife();                 // whichever slot is dirty (own flag, own key)
  Serial.printf("[save] write %s last-seen %lu\n", activeSpecies().name, (unsigned long)s_blob.lastSeenUtc);
}

void save::setClockKnown(bool known) { s_clockKnown = known; }
uint32_t save::lastSeen() { return s_blob.lastSeenUtc; }

void save::markDirty() { s_dirty = true; }

// Persist on change, throttled to spare the flash (<= once / 5 s).
void save::tick(uint32_t now, const Pet& pet) {
  if (s_dirty && now - s_lastSave >= 5000) {
    writeNow(pet);
    s_lastSave = now;
    s_dirty    = false;
  }
  if (s_lifeDirty && now - s_lifeLast >= 5000) writeLife();   // the life key has its own dirty flag
}

// Before a dark sleep (power-saving D5/D7): write what changed now, unthrottled, and clear the
// flags, so the next silent re-entry writes only if that wake pass changed something again.
void save::flushIfDirty(uint32_t now, const Pet& pet) {
  if (s_dirty) {
    writeNow(pet);                              // (also the life blob when dirty)
    s_lastSave = now;
    s_dirty    = false;
  } else if (s_lifeDirty) {
    writeLife();
  }
}
