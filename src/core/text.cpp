#include "text.h"
#include "care_config.h"

namespace {
struct Entry { const char* en; const char* nl; };

// Indexed by TextId. UTF-8 inside the Fredoka range (core/font_range.h; test_text guards it).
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
  /* SetupDataHint*/ {"Not loading? Turn off mobile data.", "Laadt het niet? Zet mobiele data uit."},
  /* SetupJoining */ {"Connecting to", "Verbinden met"},
  /* SetupConnected*/ {"Connected!", "Verbonden!"},
  /* SetupTimeIs  */ {"It's", "Het is"},
  /* SetupFailed  */ {"Could not connect to", "Geen verbinding met"},
  /* SetupFailHint*/ {"Is the password right? Only 2.4 GHz Wi-Fi works.", "Klopt het wachtwoord? Alleen 2,4 GHz-wifi werkt."},
  /* SetupFix     */ {"Fix Wi-Fi", "Wifi aanpassen"},
  /* SetupOffline */ {"Continue without Wi-Fi", "Verder zonder wifi"},
  /* SetupLater   */ {"Later", "Later"},
  /* SetupLaterAsk*/ {"Set up later? The pet starts without a clock. You can finish in the grown-ups' settings.",
                      "Later instellen? Het huisdier start zonder klok. Je kan het later afmaken bij de instellingen."},
  /* SetupYes     */ {"Yes", "Ja"},
  /* SetupCancel  */ {"Cancel", "Annuleren"},
  /* SetupBack    */ {"Back to my pet", "Terug naar mijn huisdier"},
  /* SetupSaved   */ {"Saved! Restarting...", "Opgeslagen! Even herstarten..."},
  /* GrownupsAsk  */ {"Settings for grown-ups. The pet will be back in a moment.",
                      "Instellingen voor volwassenen. Het huisdier is zo terug."},
  /* GrownupsOpen */ {"Open", "Openen"},
  /* BootHintSettings*/ {"Release: settings", "Loslaten: instellingen"},
  /* BootHintErase*/ {"Keep holding to erase everything", "Blijf duwen om alles te wissen"},
  /* EraseTitle   */ {"Erase everything?", "Alles wissen?"},
  /* EraseInfo    */ {"All pets and settings will be gone.", "Alle dieren en instellingen gaan weg."},
  /* EraseHold    */ {"Hold to erase", "Houd vast om te wissen"},
  /* BdayNamed    */ {"Happy birthday, %s!", "Fijne verjaardag, %s!"},
  /* Bday         */ {"Happy birthday!", "Fijne verjaardag!"},
  /* NewYear      */ {"Happy New Year!", "Gelukkig Nieuwjaar!"},
  /* EggHint      */ {"Tap me to keep me warm!", "Tik op mij, dan word ik warm!"},
  /* Hatched      */ {"Hooray, I'm here!", "Hoera, ik ben er!"},
  /* NameTitle    */ {"What's my name?", "Hoe heet ik?"},
  /* NameOk       */ {"OK", "OK"},
  /* NameAbc      */ {"abc", "abc"},
  /* PlayCatch    */ {"Catch", "Vangen"},
  /* PlayMemory   */ {"Memory", "Memory"},
  /* PlayQuick    */ {"Quick play", "Snel spelen"},
  /* PlayCaught   */ {"%d caught! Well done!", "%d gevangen! Goed gedaan!"},
  /* PlayAllPairs */ {"All pairs found!", "Alle paren gevonden!"},
  /* PlayNewBest  */ {"New best!", "Nieuw record!"},
  /* PlayTryAgain */ {"Let's try again!", "Nog eens proberen?"},
  /* PlayHihi     */ {"Hee hee!", "Hihi!"},
  /* PlayScrub    */ {"Scrub me!", "Schrob me!"},
  /* PlaySqueaky  */ {"Squeaky clean!", "Blinkend schoon!"},
  /* TrickFlip    */ {"%s learned to flip!", "%s kan nu een salto!"},
  /* TrickDance   */ {"%s learned to dance!", "%s kan nu dansen!"},
  /* TrickWink    */ {"%s learned to wink!", "%s kan nu knipogen!"},
  /* TrickBow     */ {"%s learned to bow!", "%s kan nu buigen!"},
  /* TrickPeekaboo*/ {"%s learned to play peekaboo!", "%s kan nu kiekeboe spelen!"},
  /* TrickWiggle  */ {"%s learned to wiggle!", "%s kan nu wiebelen!"},
  /* TrickJump    */ {"%s learned the big jump!", "%s kan nu hoog springen!"},
  /* PlaySleeping */ {"Shh... sleeping", "Sst... slapen"},
  /* GrewKid      */ {"%s is a kid now!", "%s is nu een kind!"},
  /* GrewTeen     */ {"%s is a teenager now!", "%s is nu een tiener!"},
  /* GrewAdult    */ {"%s is all grown up!", "%s is nu volwassen!"},
  /* AgeFmt       */ {"day %lu", "dag %lu"},
  /* PickGearHint */ {"Settings: hold for 3 s", "Instellingen: houd 3 s vast"},
  /* PickEggAsk   */ {"Hatch this egg? It takes a few minutes.", "Dit ei uitbroeden? Dat duurt een paar minuutjes."},
  /* PickEggYes   */ {"Yes!", "Ja!"},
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
