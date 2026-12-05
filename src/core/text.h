#pragma once
#include <stdint.h>

// Compiled NL/EN string table (ui-text, kind-care-rules D13). Hardware-free,
// native-tested. Every user-visible string goes through tr(id); animal display
// names stay out of the table. Table text is UTF-8 and may use any glyph in the
// Fredoka range (core/font_range.h: ASCII, Latin-1 letters, curly quotes); test_text guards it.

enum class Lang : uint8_t { NL, EN };

enum class TextId : uint16_t {
  BtnFeed, BtnDrink, BtnPlay, BtnClean,
  MeterHunger, MeterThirst, MeterFun, MeterClean,
  CtxHome, CtxMeds, CtxBed, CtxSnack,
  MsgSchool, MsgGrandma, MsgNapped,
  PickChoose, PickBack, PickMore, PickSwapping,
  // first-time-setup screens (the language screen's two names are fixed, D12)
  SetupNext, SetupWait, SetupJoin1, SetupJoin2, SetupPassword, SetupJoin3, SetupOpenPage, SetupDataHint,
  // the Wi-Fi check, Later, settings mode (first-time-setup groups 4-5)
  SetupJoining, SetupConnected, SetupTimeIs, SetupFailed, SetupFailHint, SetupFix, SetupOffline,
  SetupLater, SetupLaterAsk, SetupYes, SetupCancel, SetupBack, SetupSaved,
  // grown-ups' settings confirm + the BOOT button (D13)
  GrownupsAsk, GrownupsOpen, BootHintSettings, BootHintErase, EraseTitle, EraseInfo, EraseHold,
  // seasons / special days (candy-redesign D11): BdayNamed takes the child's name (%s)
  BdayNamed, Bday, NewYear,
  // life stages (hatch-and-grow): the egg hint and the hatch banner
  EggHint, Hatched,
  // the naming keyboard (hatch-and-grow group 3)
  NameTitle, NameOk, NameAbc,
  // play-and-games (D10b): PlayCaught takes the count (%d), the Trick* banners the pet's name (%s)
  // (books-tricks-wishes D10: the five book tricks, TrickWink..TrickJump, in Trick order)
  PlayCatch, PlayMemory, PlayQuick, PlayCaught, PlayAllPairs, PlayNewBest, PlayTryAgain,
  PlayHihi, PlayScrub, PlaySqueaky, TrickFlip, TrickDance,
  TrickWink, TrickBow, TrickPeekaboo, TrickWiggle, TrickJump, PlaySleeping,
  // growing up (hatch-and-grow group 5): the party banners take the pet's name (%s);
  // AgeFmt takes the day number ("dag 1"; no stage word, the top bar has no room for it)
  GrewKid, GrewTeen, GrewAdult, AgeFmt,
  // the picker gear's hint after a tap (the settings need a 3 s hold)
  PickGearHint,
  // the picker's confirm before an unhatched animal's egg starts (the egg screen has no way back until it hatches)
  PickEggAsk, PickEggYes,
  Count
};

const char* tr(TextId id);        // current language; empty/missing NL -> EN; never null
void setLanguage(Lang l);         // runtime override (call ui::relabel() after)
Lang language();                  // starts at UI_DEFAULT_LANG (care_config.h)

// The lookup rule tr() uses, exposed so the EN fallback is testable.
const char* pickText(Lang l, const char* en, const char* nl);
