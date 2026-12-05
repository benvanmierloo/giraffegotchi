# Proposal

## Why

Today the pet arrives fully grown and nameless. It already has a default name in the
species descriptor (the panda is "mochi"), and nothing about it changes with time. The
gift's best-loved ideas were "hatch and name it", "growing-up party" and "personality
from care". Each needs a life that starts somewhere and moves forward on real days.

The parts rig (`pet-parts-rig`) can now draw a baby by rescaling parts, with no new art.
The kind care rules (`kind-care-rules`) give a gentle care core and a boot catch-up.
Together they make a one-week egg-to-grown-up story cheap to build.

## What Changes

- **First boot is an egg.** On a device with no life record, the panda appears as a
  drawn egg. Warmth comes with time, and taps add more. The egg wobbles, cracks and
  hatches after a few minutes. No needs drop while it is an egg.
- **Naming keyboard.** When the egg hatches, an on-screen LVGL keyboard asks for a
  name. It accepts letters only, at most 8, with an accent key for é è ê ë à ç ï ö ü (Chloë,
  Loïc, Inès, François), and has an OK button. The 8-letter limit counts letters, not bytes, and
  the name is saved as UTF-8. The name is shown in
  the species picker and in party banners.
- **Life stages on real days.** The pet grows from baby (days 1–2) to kid (3–4), teen
  (5–6) and grown-up (day 7+). Days are counted as local calendar dates from the hatch
  date. Baby, kid and teen are drawn by scaling the rig's parts: baby proportions, then
  the grown-up rig at about 70% and 85%.
  - The stage is recomputed at boot after a power loss.
  - It never goes backwards.
  - If no clock is available, powered-on time is counted instead.
- **Growing-up party.** Each stage change plays a party once the pet is home, awake, and
  the child is there: confetti, a banner and a grow tween. The party gives a small gift accessory
  worn at the rig's head anchor: a bow at kid, a star clip at teen, and a style
  accessory at grown-up.
- **Style from care.** Hardware-free counters track the care from baby to teen. At
  grown-up they settle one style: sparkly, sporty, sleepyhead or foodie. The style shows
  as the grown-up accessory and a small favourite idle flourish. No new body art.
- **Babies need more.** Babies' and kids' needs drop faster (×1.5 and ×1.25), and they
  take short daytime naps that a tap can end. This is applied as a multiplier on top of
  `kind-care-rules`' decay. It never touches the sick or grandma timers. The hatch day
  is a home day: school mode starts from day 2.
- **Every animal is its own egg.** The panda hatches first. Every other animal starts
  as its own egg the first time it is picked, and then has its own name, hatch date and
  stages. Each egg has its own look from a small descriptor field: colours plus a
  pattern, drawn in code. Unhatched animals show their egg on the picker tile.
  - Hatching needs the rig, so an animal with no parts shows a sleeping egg tile and
    can't be picked. The recommended order is `parts-all-animals` first.
  - Ages follow real days for every hatched animal. Needs stay frozen while an animal
    isn't on screen, as they do today.
- **Save.** The per-species life records (hatch time, name, stage, egg progress, style
  counters, gifts, pending party) go into their own versioned NVS key, `"life"`, with
  their own migration. `kind-care-rules`' `"pet"` care blob (v2) is untouched, following
  the one-slot-per-feature save layout.
- **Dutch first.** Every on-screen text in this change, such as the egg hint, the
  naming title, the banners ("Bao is nu een kind!") and the stage names
  (baby/kind/tiener/volwassen), comes from the shared NL/EN text table, with Dutch as
  the default.
- **Dev aids.** `DEBUG_KEYS` gets keys to skip a day and to reset to the egg, plus a
  `LIFE_DEMO` build flag that makes a day last a few minutes.

## Capabilities

### New Capabilities
- `life-stages`: the pet's life cycle. It covers the egg and hatching, naming, stages
  on real days and their rig scales, growing-up parties and gifts, style from care, the
  stage-based care multipliers and naps, and the persistence of all of this, including
  across power loss and species swaps.

### Modified Capabilities
None. Two existing requirements are affected:
- `touch-controls` "Action buttons": the egg and naming screens temporarily take the
  place of the controls.
- `touch-controls` "Species picker": the tiles show each pet's own name, unhatched
  animals show their egg, and animals without parts can't be picked yet.

Both are written as ADDED requirements in `life-stages`, so this change does not edit
the same requirement blocks as `candy-redesign` (restyled controls) or `kind-care-rules`
(the death rules).

## Impact

**Depends on `pet-parts-rig` (change 1).** It needs:
- the rig module in `src/rig/`;
- a way to set a per-stage scale profile (body, head, eye boost) with a tween,
  generalising the spike's two-state `setBaby`;
- the live head-top anchor (position and current head scale) to hang an accessory on;
- an expression override (eyes closed, mouth open) and a small feet y-offset, for the
  yawn and hop flourishes;
- the species descriptor's rig field, to know which animals have a rig.

If the rig ships only `setBaby`, this change adds the profile setter and the anchor
accessor to the rig module.

**Depends on `kind-care-rules` (change 3).** It needs:
- its world clock. This change adds a stage rate to the care core that shortens the
  decay and poop intervals without speeding up the world clock, so the sick and grandma
  timers are untouched and school mode composes by itself;
- the boot catch-up (`Pet::catchUp`), which must run after the stage is recomputed;
- the snack and tuck-in actions, which feed the style counters.

**Save coordination.** The layout is one versioned NVS slot per feature. Care stays in
`kind-care-rules`' `"pet"` blob (v2); this change owns `"life"` and its version. Neither
reads nor writes the other's slot (design D4).

**Order with `parts-all-animals` (change 2).** Recommended: change 2 lands before this
one, so every animal can hatch. The spec also gates any animal without parts (a
sleeping, unpickable egg tile), so this change is safe in either order (design D16).

**Age counts every calendar day** from hatching, including days at grandma's, at
school, or with a flat battery. Kids expect a birthday to be a birthday. Ageing can't
be "lost" by neglect, so it never punishes. And it needs no bookkeeping, because only
the hatch date matters. The needs, by contrast, stay frozen for inactive or away
animals, under `kind-care-rules`.

**Depends on `ui-text` (from `kind-care-rules`).** It needs the EN+NL table and
`tr(key)`. This change adds its own keys to the table (design D15).

**Needs `candy-redesign`'s font with Dutch diacritics** for accented names on the
keyboard, the picker, the top bar and the banners. The built-in Montserrat is
ASCII-only.

**Uses `candy-redesign` (change 4), if present.** It uses the particle bursts, the
celebration banner, picture bubbles, and the top bar's name and age slots. Without them, a plain LVGL label banner and
LVGL-drawn confetti dots are the fallback, so this change does not have to wait for
change 4.

**Code:**
- new `src/core/life.{h,cpp}` (hardware-free; added to `[env:native]`
  `build_src_filter` in `platformio.ini`);
- `src/io/save.{h,cpp}` (the `"life"` key, its version and restore);
- `src/species/species.h` and each `src/species/*.cpp` (an `EggLook` field);
- `src/pet.{h,cpp}` (stage rate on the decay and poop intervals, and nap pause);
- `src/main.cpp` (boot order, egg and keyboard modals, the picker, the party, debug
  keys);
- `include/lv_conf.h` (enable `LV_USE_KEYBOARD`, `LV_USE_BUTTONMATRIX`,
  `LV_USE_TEXTAREA`);
- a few small part images for the gift accessories (bow, star clip, tiara,
  sweatband, nightcap, chef hat), converted with `tools/cut_parts.py` from change 1 into `src/art/accessories.{c,h}`;
- a few small additions to `test/` (stage-from-day, day counting, style pick, hatch
  progress).

**Non-goals (owned by other changes or deferred):**
- Rig mechanics and emotion mapping (`pet-parts-rig`).
- Rigging the other five animals (`parts-all-animals`).
- Decay, school-mode, sick, grandma and boot catch-up rules themselves
  (`kind-care-rules`).
- The candy look, particles, banners, bubbles and HUD placement of the name
  (`candy-redesign`).
- Cuddle, bath and games, and a wardrobe for choosing among gifts (`play-and-games`).
  The gifts are saved so a wardrobe can use them later.
- Grove levels (`grove-and-rooms`).
- Renaming an already-named pet.
- A settings page.
