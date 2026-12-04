#include "text.h"
#include "care_config.h"

namespace {
struct Entry { const char* en; const char* nl; };

// Indexed by TextId. ASCII only (see text.h).
const Entry kText[] = {
  /* BtnFeed      */ {"FEED",  "ETEN"},
  /* BtnDrink     */ {"DRINK", "DRINK"},
  /* BtnPlay      */ {"PLAY",  "SPELEN"},
  /* BtnClean     */ {"CLEAN", "WASSEN"},
  /* MeterHunger  */ {"H", "H"},   // honger
  /* MeterThirst  */ {"T", "D"},   // dorst
  /* MeterFun     */ {"F", "P"},   // plezier
  /* MeterClean   */ {"C", "S"},   // schoon
  /* CtxHome      */ {"HOME",  "THUIS"},
  /* CtxMeds      */ {"MEDS",  "PIL"},
  /* CtxBed       */ {"BED",   "BEDJE"},
  /* CtxSnack     */ {"SNACK", "SNOEP"},
  /* MsgSchool    */ {"See you after school!", "Tot na school!"},
  /* MsgGrandma   */ {"At grandma's! Tap HOME", "Bij oma! Tik op THUIS"},
  /* MsgNapped    */ {"I napped while you were gone!", "Ik heb een dutje gedaan!"},
  /* PickChoose   */ {"choose animal", "kies een dier"},
  /* PickBack     */ {"back", "terug"},
  /* PickMore     */ {"more", "meer"},
  /* PickSwapping */ {"swapping...", "wisselen..."},
  /* SetupNext    */ {"Next", "Verder"},
  /* SetupWait    */ {"One moment...", "Even geduld..."},
  /* SetupJoin1   */ {"1. Scan this code with your phone camera", "1. Scan deze code met de camera van je gsm"},
  /* SetupJoin2   */ {"2. Or join this Wi-Fi:", "2. Of kies deze wifi:"},
  /* SetupPassword*/ {"Password:", "Wachtwoord:"},
  /* SetupJoin3   */ {"3. The setup page opens", "3. De instelpagina gaat open"},
  /* SetupOpenPage*/ {"Open the page that popped up, or scan this code", "Open de pagina die verscheen, of scan deze code"},
};
static_assert(sizeof(kText) / sizeof(kText[0]) == (unsigned)TextId::Count,
              "kText must have exactly one row per TextId");

Lang s_lang = (UI_DEFAULT_LANG == UI_LANG_EN) ? Lang::EN : Lang::NL;
}  // namespace

const char* pickText(Lang l, const char* en, const char* nl) {
  if (l == Lang::NL && nl && nl[0]) return nl;
  return en ? en : "";
}

const char* tr(TextId id) {
  const unsigned i = (unsigned)id;
  if (i >= (unsigned)TextId::Count) return "";
  return pickText(s_lang, kText[i].en, kText[i].nl);
}

void setLanguage(Lang l) { s_lang = l; }
Lang language() { return s_lang; }
