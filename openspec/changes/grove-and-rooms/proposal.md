# Proposal

## Why

Today the pet lives on one screen: its outdoor biome, with five buttons along the bottom. The glow-up adds a sponge bath, a blanket bedtime, games, snacks and medicine. These need places where they make sense, and enough room for big buttons that a child can hit on a resistive screen.

Another favourite is the borrowed idea "Mochi's grove grows". Good care should make the pet's world visibly richer over days, never poorer.

## What Changes

- **Five rooms, side by side.** In order: Bedroom, Bathroom, Grove (home, in the middle), Kitchen, Games corner. Every room is at most two moves from home.
  - The child swipes sideways to move between rooms. Big arrow tabs at the left and right edges also do it with a single tap, because swipes are unreliable under light pressure on a resistive panel.
  - Dots show the current room.
  - The pet comes along: it stays in place while the room slides behind it.
- **Each care action lives in its room.** The bottom bar becomes per-room, and each room shows only its own actions, as big buttons:

  | Room | Actions |
  |---|---|
  | Kitchen | meal, drink, snack |
  | Bathroom | sponge bath, medicine |
  | Bedroom | bedtime (blanket and lamp), read (BOOK, hold for the species picker) |
  | Games corner | catch, memory, quick play |
  | Grove | today's care stars and an "animals" button that opens the species picker |

  The heart meters stay global in the top bar. Tapping a meter jumps to the room that fixes it, so no need is ever more than one tap from its action.
- **Indoor rooms are drawn, not painted.** Each indoor room is a procedural backdrop: wall, floor, a window showing the current sky, and a few furniture shapes in the candy palette. The grove is today's biome scene, so every animal's grove is its own biome.
- **Navigation rests while something else owns the screen or the finger.** Room changes are off:
  - during a bath, bedtime, the play menu or a game;
  - while the pet sleeps tucked in, when the view stays in the bedroom;
  - while it is an egg, at school or at grandma's, when the view stays in the grove.

  A drag that starts on the pet is always a cuddle, never a room swipe.
- **Grove progression.**
  - **Care stars.** Each day, the active animal collects up to four care stars: tummy (a meal), fun (a counted game, quick play or cuddle session), clean (a bath) and bedtime (a tuck-in).
  - **Good-care days.** A grove day runs from wake time to wake time, so a late tuck-in counts for its evening. Three or more stars make a good-care day. Each date is credited at most once. Missed days simply don't count: levels never go down, and nothing is ever taken away.
  - **Unlocks.** The flowers come with the first good-care day and add one flower per good-care day after that, up to 8. Then a pond at 3, a swing at 5 and a treehouse at 8.
  - **Morning reveal.** It happens when the pet is next awake: "Your grove grew!".
- **Unlocks are procedural and generic.** They are drawn with the same primitives as the biome trees, so there are no bitmaps.
  - The treehouse brings its own trunk, since five of six biomes have no trees.
  - The pond reflects the current sky colour.
  - Positions come from a shared default layout that stays clear of the pet and the poop. A biome may optionally override positions or a draw hook, but no existing biome data has to change.
- **Save.** Its own versioned NVS slot, `grove`, holds each animal's grove (good-care days, today's stars, the day they belong to, the last credited day, a pending reveal) and the global no-clock day counter. This is the agreed layout: one slot per feature (`pet`, `life`, `play`, `grove`, settings), and the care slot is untouched.

## Capabilities

### New Capabilities
- `world-rooms`: the five rooms and how the child moves between them. It covers:
  - swipe and tap navigation, and when navigation rests;
  - how drags are resolved against cuddles and the sponge;
  - indoor room appearance and day/night;
  - the per-room action bars, the meter jump links, and where each care action and game lives.
- `grove-progression`: the grove that grows with good care. It covers:
  - daily care stars and what makes a good-care day, with crediting at most once per date;
  - level thresholds and their unlocks;
  - drawing and layering the unlocks in any biome, the morning reveal, small tap reactions, and persistence per animal.

### Modified Capabilities
- `touch-controls`: `Action buttons`. The bottom row shows the current room's actions instead of one fixed row of five.
  - This block is based on `play-and-games`' version, which builds on `candy-redesign`'s.
  - All three changes edit this requirement in turn. Each must re-copy it from `openspec/specs/` before archiving.
  - `BOOK tap and hold`, `Species picker` and `Accurate touch mapping` keep their text: BOOK stays rightmost in the bedroom bar, and meal (FEED) stays leftmost in the kitchen bar.

## Impact

- **Dependencies:**
  - **`candy-redesign` (change 4):** the theme, top bar and heart meters, the list-driven action bar, the banner and the particles.
  - **`hatch-and-grow` (change 5):** the egg state. The grove keeps its own day count, since `hatch-and-grow`'s no-clock counter is per hatch:
    - when the clock is known, a grove day runs from one wake time to the next;
    - when it is unknown, a grove day is 24 h of powered-on time.
  - **`kind-care-rules`' `ui-text`:** `tr()` with Dutch (the default) and English. Room names (Slaapkamer, Badkamer, Tuin, Keuken, Spelhoek) and grove messages ("Je tuin groeit!") go through it.
  - **`play-and-games` (change 6):** this is not in the brief's dependency list but is required. The rooms host its sponge bath, bedtime blanket and lamp, play menu tiles and games, and its "pet touch is always a cuddle" rule.
  - **`kind-care-rules` (change 3):** through 5. It supplies meal, snack, medicine, tuck-in, the night window, and the away and school states.
  - **`kind-care-rules`' requirement "Every care action is reachable"** promises one context control beside the five buttons. Rooms replace that with per-room bars that hold the same actions. Because `kind-care-rules` is not archived yet, this change states the room placement as ADDED requirements in `world-rooms`. Once `kind-care-rules` is archived, that requirement must be MODIFIED to say "reachable in its room".
- **Code:**
  - **Render:**
    - `src/ui.{h,cpp}`: the scene root becomes the Grove tile of a horizontal `lv_tileview`.
    - New `src/ui/rooms.{h,cpp}`: the tiles, the indoor backdrops and furniture, the arrow tabs and the dots.
    - New `src/ui/grove.{h,cpp}`: the unlock objects and their draw functions.
  - **Orchestration:** `src/main.cpp`:
    - the pet, foreground, poop, controls and interaction objects move onto an overlay above the tileview;
    - per-room action lists;
    - the navigation lock;
    - meter jump links;
    - scenery motion only while the grove is on-screen.
  - **Core and save:**
    - New hardware-free `src/core/grove.{h,cpp}`: stars, day scoring, level and flowers, with a few `bun native` tests.
    - New `src/io/grove_save.{h,cpp}`.
  - **Species data:** `src/species/species.h` gains an optional `const GroveLayout*` on `Biome`, null by default. Existing biome entries need no edit.
  - **Config:** `include/lv_conf.h` sets `LV_USE_TILEVIEW 1`.
- **Performance:** the room slide redraws the whole screen for a few frames. It is measured in the first story, with an instant-switch fallback if it is too slow.
- **Memory:** about 40 small LVGL objects for the indoor rooms and unlocks, created once. There are no bitmaps.

## Non-goals

- **Playdates** between two devices.
- **A phone or web settings page**, including room or grove settings. Settings stay compiled in, as in `kind-care-rules`.
- **Painted full-screen room backgrounds.** There is no SD card, and the flash budget rules them out. Rooms are procedural.
- **Interactive grove play:** riding the swing, swimming in the pond, entering the treehouse. Unlocks are decorative, with a small tap reaction.
- **Levels beyond the treehouse**, and any currency, shop or decorating with bought items.
- **Owned by other changes:**
  - care rules and their numbers (`kind-care-rules`);
  - the interactions and games themselves (`play-and-games`);
  - the look, banner and particles (`candy-redesign`);
  - eggs, stages and the day count (`hatch-and-grow`).
- **Saving the current room.** Boot always opens in the grove.
