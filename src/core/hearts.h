#pragma once
#include <stdint.h>

// Heart meters (candy-redesign D4): a 0-100 care value as 0-4 filled hearts,
// rounded UP so any care left shows at least one heart (1..25 -> 1, 26..50 -> 2,
// 51..75 -> 3, 76..100 -> 4; only 0 shows none). Pure + header-only: native-tested.
inline uint8_t heartsFor(int v) {
  if (v <= 0) return 0;
  if (v > 100) v = 100;
  return (uint8_t)((v + 24) / 25);
}
