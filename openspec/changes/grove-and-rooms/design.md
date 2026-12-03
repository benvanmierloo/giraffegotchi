# Design

## Context

See proposal.md for motivation and scope. Current state on `main`, plus what the earlier changes add:

**Scene**
- `ui::buildScene` creates one scene root (`ui::sceneRoot()`).
- The root holds the sky/ground layer, the sun or moon, a trees layer, clouds, birds, fireflies, a butterfly, poop and the grass layer, in that order.
- `main.cpp` adds the pet image, the foreground pool (`anim::buildForeground`), the kick ball, the kite and the clean sparkles to the same root, then the controls on the screen.
- Biome data (`Biome` in `src/species/species.h`) holds the palette, grass, stars, trees with an optional `treeDraw`, and fireflies.
- Five of six biomes have `treeDraw = nullptr`.

**Performance**
- The baseline (LVGL migration) measured a busy scene at 33–37 ms per frame, with full-scene redraws at 50–100 ms max.
- The lesson from that baseline: draw callbacks must cull every primitive against the layer clip area.
- There is about 105 KB of free heap (WiFi off), and the largest block is about 16 KB.
- `include/lv_conf.h` has `LV_USE_TILEVIEW 0`.

**From earlier changes (planned)**
- `candy-redesign`:
  - a list-driven action bar (1–6 actions);
  - a top bar with heart meters;
  - the banner, the particle pool, and day/night chrome.
- `play-and-games`:
  - one interaction mode at a time (Normal, Bath, Bedtime, Menu, Catch, Memory);
  - a pet hit object that owns drags starting on the pet;
  - the sponge, the blanket and the lamp.
- `kind-care-rules`:
  - meal, snack, medicine, `tuckIn`, `callHome`;
  - the night window (default 20:00–07:00);
  - Home/School/Grandma location;
  - one context control.
- `hatch-and-grow`:
  - the egg state.
- `kind-care-rules` `ui-text`: `tr(TextId)` with NL (the default) and EN.

## Goals / Non-Goals

**Goals:**
- A tap-only way to reach every room. Swipe is a bonus.
- No allocation on room change: everything is built at boot.
- The grove looks exactly like today's scene until something unlocks. Every unlock works in every biome with no edit to biome data.
- Grove rules are pure and hardware-free, so the "never lose progress" and "credit once" rules are checked by `bun native`.

**Non-Goals:**
- Finger-tracking room drags, where the room follows the finger. A completed swipe triggers an animated snap.
- Per-room poop rules, or different needs per room.
- Different interiors per animal. The house is the same for everyone; the grove is the animal's own.

## Decisions

### D1. Rooms are a tileview; the pet lives on an overlay above it
`ui::buildScene` creates a horizontal `lv_tileview` with five tiles. The current scene tree becomes the children of the Grove tile, at the same coordinates. The other tiles each get a backdrop object.

Everything that must not slide goes on an overlay container above the tileview:
- the pet image or rig parts;
- the foreground pool;
- the kick ball and the kite;
- `play-and-games`' pet hit object, sponge, blanket and lamp;
- the arrow tabs and the dots.

The controls stay above the overlay. Pop-ups stay on `lv_layer_top()`: the picker, games, the banner.

The tileview's own drag scrolling is turned off with `lv_obj_remove_flag(tv, LV_OBJ_FLAG_SCROLLABLE)`. Rooms change only through `lv_tileview_set_tile_by_index(tv, i, 0, anim)`, called by the arrow tabs, the meter links and the swipe detector (D2).

*Alternatives:*
- `lv_screen_load_anim` between five screens: two screens are alive during the animation, the pet would have to be re-parented on every change, and five object trees would sit in memory.
- One scene whose backdrop callback switches on a room id, with a hand-made slide: this rebuilds what the tileview's scroll animation already does.
- Letting the tileview scroll with the finger: every frame of a drag would be a full redraw. Its snap rules don't give the 60 px / horizontal-dominance rule the spec wants. And it would capture drags meant for grove unlocks.

### D2. A world-input object detects swipes and forwards taps
A full-screen, transparent, clickable object sits at the bottom of the overlay. It is above the tileview and below the pet hit object, the interaction objects, the tabs and the controls. So any press that reaches it did not start on the pet or on a control: those are above it and take the press. This is how "drags on the pet are cuddles" works without any extra rule.

On `RELEASED`, the world-input object classifies the gesture:
- `|dx| ≥ 60` and `|dx| > 2|dy|`: a swipe. It moves one room if `navAllowed()`.
- Travel under 10 px: a tap. It is forwarded by hit-testing the grove unlock rectangles (D7).

Contact drops are bridged with the same 160 ms re-press rule as `play-and-games`.

`navAllowed()` is one predicate. It is false when:
- the mode is not Normal;
- the pet is asleep after a tuck-in;
- it is an egg;
- it is away or at school.

On entering one of those states, the view is pinned:
- tucked in → Bedroom;
- egg, away or school → Grove.

### D3. Five prebuilt action bars, one shown
`candy-redesign`'s bar builder is called five times at boot, once per room's action list, and only the current room's bar is shown. Changing room shows or hides bars, so there is no allocation.

`candy-redesign` D5 sketches `actionbar` as a single bar addressed by action id. This change gives `actionbar::build` a returned bar handle (or a parent container per call), so several bars can coexist. The ids, icons and touch-area rules are unchanged. With at most four buttons per room, each button's touch area (candy's "generous touch areas") is at least 80 px wide. `ui-theme` keeps owning the visible circle size.

The rooms' actions map to the code like this:
- Kitchen: meal (`FEED`), drink, snack (`kind-care-rules`' plain `snack()`).
- Bathroom: bath (`CLEAN`, which enters Bath mode), medicine.
- Bedroom: bedtime (enters Bedtime mode in the night window, otherwise rests), `BOOK` (tap reads, hold opens the picker; it keeps `BOOK_HIT` as its generous hit box).
- Games corner: the play menu's tiles as buttons: catch, memory, quick play.
- Grove: a stars widget (D8) and an animals button that calls `openPicker()`. While the pet is away or at school, it shows the call-home control instead.

The bars replace `kind-care-rules`' single context control. Its four faces each live in their room. Buttons that don't apply (medicine when well, bedtime by day) are shown resting rather than hidden, so the bar layout stays stable.

`play-and-games`' play-menu panel is not shown in the room UI: the Games corner bar replaces it.

*Alternative — keep one global bar of five or six actions that jump to their room:* it keeps today's muscle memory, but it needs six 36 px buttons in 320 px. Rooms would also become decoration.

**Why per-room bars suit a 9-year-old on a resistive screen:**
- Two to four buttons per room allows at least 56×44 px targets with wide gaps. On resistive touch, a child's touch lands a few millimetres off, and misses go to the neighbouring button.
- Each room has a single clear purpose.
- "Where's the food?" is answered by the hearts: tap the tummy meter and you are in the Kitchen. Every need is therefore one tap from the room that fixes it, and the action is one more tap.

### D4. Indoor rooms are one culled draw callback each
Each indoor tile has one full-tile custom-draw backdrop. Its callback draws, in order:
1. the wall, in the theme's day or night colour;
2. the floor, below the pet's feet line;
3. the window: `SKY_COLOR` plus a small sun or moon, depending on the phase;
4. two to four furniture shapes:
   - Bedroom: a bed whose headboard sits behind the pet, a rug and a shelf;
   - Bathroom: a tub, tiles and a cabinet;
   - Kitchen: a table, a fridge and a fruit bowl;
   - Games corner: a toy box, a ball and a star rug.

Every primitive is culled against `layer->_clip_area` (the baseline lesson).

`setSkyPhase` already invalidates the scene, and it now also invalidates the indoor backdrops so the window follows the phase.

Bedtime's lamp and blanket objects are shown only while the Bedroom is current. The Bedroom's bed is drawn so the pet stands in front of the headboard, and the blanket then covers the pet's body.

### D4b. Games played from the Games corner use the grove's sky
When a full-screen game starts from the Games corner, the view switches to the Grove tile instantly, with `LV_ANIM_OFF` and before the game's first frame. This is because `play-and-games`' catch backdrop is the active biome's sky/ground layer, with the moving scenery hidden. When the game ends, the view switches back to the Games corner the same way. Memory hides the whole scene, so the tile under it doesn't matter.

### D4c. Room names and grove messages through `tr()`
Every room name and grove message is a `ui-text` id with NL and EN text. On arrival, the room name shows for about 1.2 s in `candy-redesign`'s top-bar status slot.

| | NL | EN |
|---|---|---|
| Room names | Slaapkamer, Badkamer, Tuin, Keuken, Spelhoek | Bedroom, Bathroom, Grove, Kitchen, Games corner |
| Reveal banner | "Je tuin groeit!" | "Your grove grew!" |
| Flowers | "Bloemen" | "Flowers" |
| Pond | "Een vijver!" | "A pond!" |
| Swing | "Een schommel!" | "A swing!" |
| Treehouse | "Een boomhut!" | "A treehouse!" |

The texts are ASCII-only, so they render before the Latin-1 font ships.

### D5. Poop is per room, in each room's own layer
Each tile gets its own four poop objects. On the Grove tile these are the existing `s_poop`, which keep their place between the critters and the grass. `ui::setPoops(n)` shows the same count in every tile.

That is 16 extra small objects, cheap. The grove keeps `scene-rendering`'s layer order, with grass in front of poop. Poop slides with its room, which reads naturally as "the mess is here too".

### D6. Scenery runs only when the grove is visible
`ui::animateScenery()` returns early unless the Grove tile intersects the screen: it is the current tile, or the tileview is animating to or from it. This saves indoor frame time and is required by the "scenery moves only when seen" spec.

### D7. Grove unlocks: four custom-draw objects with an optional per-biome layout
The Grove tile gets four objects. Each one's draw function reads the active biome's layout:
- **treehouse:** its own trunk, a ladder and a hut, left back, over about x 4–80 and y 40–horizon;
- **swing:** an A-frame on the right, about x 244–312;
- **pond:** a flat ellipse just below the horizon on the right, filled with `SKY_COLOR` so it reflects the sky, with a lighter rim;
- **flowers:** one object, up to 8 small flowers in the front strip at fixed x slots off the poop columns.

The treehouse, swing and pond are inserted after the trees layer and before the clouds. The flowers go after the grass and before the pet overlay. That gives the "unlock layering" spec without moving any existing object.

`Biome` gains `const GroveLayout* grove;` (null means the defaults). The layout holds:
- the anchor positions;
- the flower x slots;
- `GroveDrawFn draw[4]`, overrides for each unlock, null by default.

Positions are relative to `geom.horizonY`, so different horizons work. No existing biome initializer changes: the trailing field zero-initializes.

**Tap reactions:** a hit on an unlock rectangle (D2) starts a short `lv_anim` on a per-object phase (swing angle, ripple radius or flower wiggle), which invalidates only that object.

Cost: four objects, no bitmaps, a few hundred bytes of code-side data.

### D8. Grove rules are pure core; a grove day runs wake to wake
`src/core/grove.{h,cpp}` is hardware-free, added to `[env:native]` `build_src_filter`.

```c
enum Star : uint8_t { STAR_TUMMY = 1, STAR_FUN = 2, STAR_CLEAN = 4, STAR_BED = 8 };
struct GroveState { uint16_t goodDays, starsDay, lastCredited; uint8_t stars, pendingReveal; };

bool     score(GroveState&, uint16_t today);            // credits starsDay once if starsDay < today, >= 3 stars, > lastCredited
void     earn(GroveState&, Star, uint16_t today);       // score() first, then reset stars if today > starsDay, then OR the star
uint8_t  level(uint16_t goodDays);                      // 0..4 at 1/3/5/8
uint8_t  flowers(uint16_t goodDays);                    // min(goodDays, 8)
uint16_t groveDay(int64_t localMinutes, int wakeMin);   // calendar day of (local time - wake time)
```

**The grove day.** It is the calendar day of `local time − wake time`, using `kind-care-rules`' compiled wake time (default 07:00). An evening, the night after it and the hours before wake time all belong to one day. So a tuck-in at 00:20 or a meal at 06:50 needs no special case.

**When a day is scored:**
- `earn` always scores the old day before it clears the stars, so no star is lost to the reset.
- `score` also runs at the wake transition, at boot and on species activation.
- `lastCredited` guarantees each day is credited at most once, whatever the number of reboots or activations.
- Nothing ever decrements `goodDays`.

**Without a clock** (no NTP at boot, which `kind-care-rules` treats as clock-unknown), the day is `poweredOnMin / 1440`. `poweredOnMin` is one global counter in the grove record. It is advanced from `millis()` once a minute and saved with the record at most every 15 minutes, so a power cut loses at most 15 minutes.

`hatch-and-grow`'s own no-clock counter (`awakeMin`) is per animal and only starts when that animal hatches. So the grove keeps its own counter and does not borrow it. The two counters may disagree by a few minutes offline. Nothing depends on them agreeing.

**Which events earn stars:** the hooks in `main.cpp` sit where the care actions already fire:
- `meal()` → tummy;
- `play-and-games`' counted game, quick play or cuddle session → fun;
- bath completion (`clean()`) → clean;
- `tuckIn()` → bedtime.

Only the active animal's `GroveState` changes.

### D9. Grove record in its own NVS key; reveal through the banner
`src/io/grove_save.{h,cpp}` stores `{ver; uint32_t poweredOnMin; GroveState sp[8];}` (about 90 B) under the `grove` key. This follows the pattern of `play-and-games`' `play` key and `hatch-and-grow`'s `life` key.

- An absent key means defaults. A known older version is upgraded field by field, and an unknown one starts fresh.
- It is written when a star is earned, when a day is scored, and when a reveal has played.
- This is the agreed layout: one separate, versioned NVS slot per feature (care `pet` v2, `life`, `play`, `grove`, settings). The care slot is never touched.

**Reveal:** when `pendingReveal` is set and the pet is awake, home and in Normal mode, `candy-redesign`'s banner shows "Your grove grew!".
- If the Grove is current, a burst plays at the newest unlock's rectangle.
- Otherwise the burst waits for the next time the Grove is shown.
- The flag then clears and is saved.

## Risks / Trade-offs

- **The room slide may be too slow.** Animating a tile change redraws the whole tileview area each frame, and the grove is the costliest scene (35 ms or more per frame).
  → Story 1 enables the tileview, measures the frame times of a Grove→Kitchen slide over the serial log, and keeps the animation only if every frame is under about 45 ms and it finishes within 400 ms. Otherwise `set_tile` runs with `LV_ANIM_OFF` (instant switch). The spec allows either.
- **The 72 KB pose buffer and the rig parts compete with LVGL objects for heap.**
  → Everything is created once at boot: about 40 objects (5 backdrops, 16 poop, 4 unlocks, 5 bars of 2–4 buttons, tabs, dots). It is measured with `logHeap` in story 1. There is no per-change allocation, and the biggest single allocation is unchanged.
- **Forwarding taps from the world-input object to the grove unlocks is manual hit-testing.** It is small and contained in `ui/grove.cpp`.
  → It applies only to the four unlock rectangles.
- **Requirements owned by unarchived changes are superseded here:**
  - `kind-care-rules`' "Every care action is reachable" (one context control);
  - `play-and-games`' "Play menu" (PLAY opens a panel).

  This change cannot MODIFY those capabilities yet.
  → The proposal names both. When those changes archive first, the tasks' workflow follow-up converts this change's matching ADDED requirements into MODIFIED blocks on `care-rules` and `mini-games` before this change archives.
- **`touch-controls` "Action buttons" is edited by `candy-redesign`, `play-and-games` and this change.**
  → Each re-copies the block from `openspec/specs/` before archiving (workflow follow-up).
- **The kid may not find the bath at first.**
  → The clean meter jumps to the Bathroom, and the low-need picture bubble from `candy-redesign` shows the soap icon.
- **A day with no wake transition (device off overnight)** must still close.
  → Scoring also runs at boot and inside `earn`, against the current grove day.

## Migration Plan

- The first boot finds no `grove` key, so every animal starts at 0 good-care days with no stars. The grove looks exactly as before.
- Rooms need no saved state, because boot opens in the Grove.
- **Rollback:** an older firmware ignores the `grove` key. Biome data is unchanged except for the zero-initialized optional field.

## Open Questions

- **Exact unlock positions and flower slots per horizon.** These are tuned on the device in story 6, with no spec change. A biome whose props clash gets a `GroveLayout`.
