#include "setup_rules.h"
#include <string.h>

namespace setup_rules {

SetupValues emptyValues() {
  SetupValues v;
  memset(&v, 0, sizeof(v));
  v.lat100 = BRUSSELS_LAT100;
  v.lon100 = BRUSSELS_LON100;
  v.schoolDays = UNSET_DAYS;
  v.schoolStartMin = v.schoolEndMin = v.bedMin = v.wakeMin = UNSET_MIN;
  return v;
}

}  // namespace setup_rules
