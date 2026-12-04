#pragma once
#include <stdint.h>

// Seasons, special days and the birthday from the calendar date (openspec
// candy-redesign D9). Pure logic, hardware-free, native-tested; the scene side
// is src/ui/decor.*. Northern-hemisphere dates.
namespace season {

enum class Ambient : uint8_t { None, Snow, Hearts, Petals, Leaves };
// What stands out on top of the season. Birthday (cake + bunting) beats the other
// special days; NewYear has no prop, only the greeting.
enum class Special : uint8_t { None, Pumpkin, Lights, NewYear, Birthday };

struct DateDecor {
  Ambient ambient;
  Special special;
  bool greet;       // the day has a banner: the birthday, or New Year
};

// month 1-12, day 1-31. bdayMonth 0 = no birthday configured. An out-of-range
// date (the clock is unknown) yields no decoration at all.
DateDecor decorFor(int month, int day, int bdayMonth, int bdayDay);

}  // namespace season
