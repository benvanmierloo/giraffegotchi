#pragma once
#include <stdint.h>

// Pure play logic (play-and-games D11): finger-travel metering with a jitter floor and a
// per-sample cap, tap classification, the catch hit test, trick thresholds and best score.
// Hardware-free (no Arduino includes), native-tested. main feeds raw touch samples + millis.
namespace play {

// Learned-trick bits (PlaySave tricks bitmask). A trick's bit is 1 << its play::Trick index.
enum : uint8_t {
  TRICK_FLIP = 1, TRICK_DANCE = 2,
  TRICK_WINK = 4, TRICK_BOW = 8, TRICK_PEEKABOO = 16, TRICK_WIGGLE = 32, TRICK_JUMP = 64,   // taught by books
};

// Measures one touch. begin() on press, sample() on every poll, end() on release.
// Resting-finger jitter (< floor px from the last counted point) adds nothing; one sample
// adds at most the cap; every beatPx of travel is a beat, paced to one per beatMinMs.
class TravelMeter {
public:
  void begin(int x, int y, uint32_t now);
  bool sample(int x, int y, uint32_t now);   // true when this sample completes a beat
  bool end(uint32_t now) const;              // true when the finished touch was a tap
  int  travel() const { return travel_; }    // counted px since begin()
  int  beats() const  { return beats_; }
  int  progress(int totalPx) const;          // travel as 0..100 % of totalPx (bath bar)
private:
  int x0_ = 0, y0_ = 0, lx_ = 0, ly_ = 0;
  int travel_ = 0, acc_ = 0, beats_ = 0, maxDev_ = 0;
  uint32_t t0_ = 0, lastBeat_ = 0;
  bool haveBeat_ = false;
};

// A release followed by a re-press within the bridge time and distance is the same touch.
bool bridges(uint32_t releaseMs, int rx, int ry, uint32_t pressMs, int px, int py);

// Catch: item centre (dx,dy) from the mouth anchor, scale in Q8 (256 = 1.0), is in the mouth zone.
bool catchHit(int dx, int dy, int scaleQ8);

// Tricks learned at the given play points (cumulative bitmask), and which are new from old->now.
uint8_t tricksForPoints(int points);
uint8_t newTricks(int oldPoints, int newPoints);

// Books (books-tricks-wishes D2): tricks learned at the given counted books (2/4/7/10/14 teach
// wink/bow/peekaboo/wiggle/jump), and which are new from old->now.
uint8_t tricksForBooks(int books);
uint8_t newBookTricks(int oldBooks, int newBooks);
// A finished read counts as a book when it started eligible and is still fine at its end, and the
// animal has no counted book this boot (haveLast false) or its last one is >= BOOK_GAP_MS ago.
bool bookCounts(bool startedOk, bool stillOk, uint32_t sinceLastMs, bool haveLast);

// Higher count replaces the best (true); equal or lower leaves it.
bool updateBest(uint8_t& best, int count);

uint8_t addPoint(uint8_t points);          // saturating +1

// Catch (D6). One caught item's score; a spawn delay / fall speed from a random word; a steering
// step toward a target at a capped speed; a Fisher-Yates shuffle (memory) from a seed.
int      catchScore(bool star);
uint32_t catchSpawnDelay(uint32_t r);      // CATCH_SPAWN_MIN_MS..MAX_MS
int      catchFallSpeed(uint32_t r);       // CATCH_FALL_MIN..MAX px/s
int      steerStep(int cur, int target, uint32_t dtMs, int maxPxPerS);   // never overshoots the target
void     shuffle(uint8_t* a, int n, uint32_t seed);

}  // namespace play
