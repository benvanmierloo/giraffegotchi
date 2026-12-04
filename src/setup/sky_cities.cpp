#include "sky_cities.h"

const SkyCity SKY_CITIES[] = {
  {"Europe/Brussels", 5085, 435},    {"Europe/Amsterdam", 5237, 490},  {"Europe/Luxembourg", 4961, 613},
  {"Europe/Paris", 4886, 235},       {"Europe/Berlin", 5252, 1340},    {"Europe/London", 5151, -13},
  {"Europe/Dublin", 5335, -626},     {"Europe/Madrid", 4042, -370},    {"Europe/Lisbon", 3872, -914},
  {"Europe/Rome", 4190, 1250},       {"Europe/Vienna", 4821, 1637},    {"Europe/Zurich", 4738, 854},
  {"Europe/Copenhagen", 5568, 1257}, {"Europe/Stockholm", 5933, 1807}, {"Europe/Oslo", 5991, 1075},
  {"Europe/Helsinki", 6017, 2494},   {"Europe/Warsaw", 5223, 2101},    {"Europe/Prague", 5008, 1444},
  {"Europe/Budapest", 4750, 1904},   {"Europe/Athens", 3798, 2373},    {"Europe/Bucharest", 4443, 2610},
  {"Europe/Sofia", 4270, 2332},      {"Europe/Bratislava", 4815, 1711}, {"Europe/Ljubljana", 4606, 1451},
  {"Europe/Zagreb", 4581, 1598},     {"Europe/Belgrade", 4479, 2045},  {"Europe/Monaco", 4374, 742},
  {"Europe/Andorra", 4251, 152},     {"Europe/Tallinn", 5944, 2475},   {"Europe/Riga", 5695, 2411},
  {"Europe/Vilnius", 5469, 2528},    {"Europe/Malta", 3590, 1451},     {"Europe/Istanbul", 4101, 2898},
  {"Europe/Kyiv", 5045, 3052},       {"Atlantic/Reykjavik", 6415, -2194}, {"Atlantic/Canary", 2812, -1543},
};
const int SKY_CITY_COUNT = sizeof(SKY_CITIES) / sizeof(SKY_CITIES[0]);
