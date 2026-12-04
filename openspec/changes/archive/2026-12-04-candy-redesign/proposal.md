# Proposal

## Why

The pet is a gift for a 9-year-old. She voted for a "candy" look: heart meters, round bubble buttons, sparkle bursts, a pet that talks in pictures, and a world that changes with the seasons and on her birthday. Today's UI is functional but plain: thin bars with letters, grey-bordered rectangle buttons, and Montserrat text. The LVGL migration is done, so styles, rounded shapes, real alpha and small moving objects are now cheap. The parts rig (change `pet-parts-rig`) gives a head to anchor speech to. That makes now the time to restyle.

## What Changes

- **Candy theme.** One palette and style set applied to every on-screen control, with day and night variants: bubblegum pink, mint, sunshine yellow, cream/white, a navy night chrome, and ink for text. Each animal's biome palette is retuned as data so the day sky reads pastel and the night sky reads navy. The biome still owns its own sky.
- **Rounded font.** A rounded display font (Fredoka, OFL) is converted to small LVGL bitmap fonts: one weight, three sizes, ASCII plus the Latin-1 accented letters for Dutch. It replaces Montserrat everywhere.
- **Dutch first.** Every text this change adds (greetings, picker labels) is in Dutch by default, with English as the alternative, through `kind-care-rules`' string table.
- **Top bar.** It shows the pet's name, optional slots for age and a status badge, and four heart meters (tummy, drink, fun, clean), 0–4 hearts each. These replace the four labelled bars. A low need gets a gentle wiggle cue instead of turning red.
- **Round action buttons.**
  - The bottom row becomes round 36 px candy buttons with picture icons and generous touch areas.
  - The row is built from a list of actions, so later changes can add or swap actions without touching the bar.
  - This change restyles the current five actions (FEED, DRINK, PLAY, CLEAN, BOOK). It also moves `kind-care-rules`' context button (HOME / MEDS / BED / SNACK) into the bar as a sixth slot whose picture follows the state (house, medicine, moon, treat). BOOK keeps its tap and hold-for-picker.
- **Particle bursts.** One fixed pool of at most 8 live particles (sparkle, heart, star, plus seasonal flakes). Bursts reward care. The existing clean sparkles move into the pool.
- **Picture speech bubbles.** A white rounded bubble with an icon and optional short text. It is anchored to the pet's head: the rig's head anchor for rig animals, and a descriptor anchor for whole-sprite animals. It is clamped on-screen. The pet uses it to ask for a low need.
- **Celebration banner.** A reusable pink pill banner that drops in, holds, and leaves, with an optional burst. It has a short queue so two celebrations in a row are both seen. Later changes use it for hatching, growing up, tricks, coins and grove levels.
- **Seasons and special days from the date.**
  - Seasons: winter snow, February hearts, spring petals, autumn leaves.
  - Special days: Halloween and Christmas decorations.
  - Her birthday: cake, bunting, and a once-a-day "Happy birthday!" banner, read from the compiled-in birthday setting owned by `kind-care-rules`.
  - If the date is unknown, nothing seasonal is shown.
- The species picker, and `kind-care-rules`' centred state-message label, are restyled with the theme. The picker's behaviour is unchanged; the label becomes a cream pill.

## Capabilities

### New Capabilities
- `ui-theme`: the candy look of every control: palette and day/night variants, font, the top bar with name and slots, the round list-driven action bar and its icon set, the themed state message, and harmonised biome palettes. What the meters show stays in `touch-controls`.
- `visual-feedback`: transient and ambient effects layered over the scene: the capped particle system, picture speech bubbles anchored to the pet's head, the reusable celebration banner, and date-driven seasonal, special-day and birthday decorations.

### Modified Capabilities
- `touch-controls`:
  - `Care meters` becomes heart meters with a gentle low cue instead of red bars.
  - `Action buttons` becomes round picture buttons built from an action list. The five actions and press-edge firing are kept. The text adds `kind-care-rules`' context button and its rule that care buttons rest while the pet is away, as that change asked.
  - `Accurate touch mapping` has its corner-tap scenario updated, because the top-left meter is no longer a bar under the finger.

`Fast-mash death and revival` is left alone; `kind-care-rules` removes it. `scene-rendering` is not modified. New overlay layering is specified in `visual-feedback`, so change `parts-all-animals` can edit `Layered scene order` without a clash.

## Impact

- **Code:**
  - `src/ui.{h,cpp}`: controls move out; the scene stays.
  - New `src/ui/` modules: theme, top bar, action bar, fx (particles, bubble, banner), season decor, and generated icons and fonts.
  - New pure `src/core/season.{h,cpp}` and heart-count helper, with a few `bun native` tests.
  - `src/main.cpp`: button wiring through the action list; clean sparkles move to the particle pool; hooks for bursts, bubbles and the banner.
  - `src/species/*.cpp`: palette data only.
  - `include/lv_conf.h`: custom fonts, Montserrat off.
  - `platformio.ini`: native filter adds `core/season.cpp`.
- **Tooling:**
  - `tools/ui_icons.py` (PNG to const RGB565A8).
  - An icon rasteriser and `lv_font_conv` run through `bunx`.
  - A vendored Fredoka TTF plus its OFL licence under `assets/fonts/`.
  - New `bun` scripts.
- **Flash:**
  - About 46 KB of fonts (161 glyphs) against about 20–25 KB of Montserrat removed, plus about 20 KB of icons.
  - This is measured in a task against the 2 MB app slot (`firmware.bin` is 1.31 MB today, before about 57 KB per animal of rig parts).
- **Heap:** about 60 small objects created once at boot (the HUD alone is about 30). There is no runtime allocation per effect. `[heap] setup done` is logged before and after.
- **Dependencies:**
  - **Needs `pet-parts-rig`** for a head-anchor query: a screen point at the top of the head that tracks breathing, lean and age scale.
  - **Builds on `kind-care-rules`:**
    - every user-visible string this change adds or restyles goes through its `ui-text` table (`tr()`, Dutch default, English alternative). This change adds rows to the table but does not modify that capability;
    - it reads `CARE_BIRTHDAY_MONTH` / `CARE_BIRTHDAY_DAY` from that change's `include/care_config.h`; if the header is missing, there is no birthday decoration;
    - it restyles that change's context button and state label (story 9).
  - **Reads `first-time-setup`'s name accessor, when present,** for the birthday banner ("Fijne verjaardag, <naam>!"). With no name, the banner has no name in it. Archive this change after `kind-care-rules`, because the `Action buttons` text refers to the context button.
  - Changes `play-and-games`, `hatch-and-grow`, `kind-care-rules` and `grove-and-rooms` build on the action list, banner, bursts, bubble and top-bar slots exported here.

### Non-goals
- **Which actions exist:** meal vs snack, medicine and bedtime belong to `kind-care-rules`; games, bath and cuddle to `play-and-games`. This change restyles the existing actions (including the context button) and makes the bar list-driven.
- **Care rules:** what the context button does, when the pet is away, Grumpy and death removal are all `kind-care-rules`.
- **Interactions:** rub to cuddle, the sponge, the blanket and lights-out are `play-and-games`.
- **Values shown in the slots:** the name, age, life stage and growing-up party are `hatch-and-grow`. School mode and its badge text are `kind-care-rules`. This change provides the slots and the banner.
- **Need rules:** decay rates, thresholds and the grandma state are `kind-care-rules`. Hearts display whatever the core reports.
- **Rig parts and anchors:** `pet-parts-rig` and `parts-all-animals`.
- **Rooms and grove scenery:** `grove-and-rooms`.
- **Not planned at all:** sound, LED, a settings page or user-chosen colours, full-screen fades or blurs, and a gradient sky.
