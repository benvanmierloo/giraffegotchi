#include "core/season.h"

namespace season {

DateDecor decorFor(int month, int day, int bdayMonth, int bdayDay) {
  DateDecor d = {Ambient::None, Special::None, false};
  if (month < 1 || month > 12 || day < 1 || day > 31) return d;

  if (month == 12 || month == 1) d.ambient = Ambient::Snow;
  else if (month == 2) d.ambient = day <= 14 ? Ambient::Hearts : Ambient::Snow;
  else if (month >= 3 && month <= 5) d.ambient = Ambient::Petals;
  else if (month >= 9 && month <= 11) d.ambient = Ambient::Leaves;

  if (month == 10 && day >= 24) d.special = Special::Pumpkin;
  else if (month == 12 && day >= 20 && day <= 26) d.special = Special::Lights;
  else if (month == 1 && day == 1) { d.special = Special::NewYear; d.greet = true; }

  if (bdayMonth >= 1 && bdayMonth <= 12 && bdayDay >= 1 && bdayDay <= 31 &&
      month == bdayMonth && day == bdayDay) {
    d.special = Special::Birthday;     // the birthday wins over any other special day
    d.greet = true;
  }
  return d;
}

}  // namespace season
