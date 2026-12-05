# Design

## Context

See proposal.md for motivation and scope. This design covers the code as it stands on `main` (LVGL 9), plus the hooks that `pet-parts-rig`, `candy-redesign` and `kind-care-rules` are planned to export.

**Touch input**
- Touch is one LVGL pointer indev (`touchRead` in `src/main.cpp`), polled at about 100 Hz.
- It reports raw pressed/released with no debounce.
- The XPT2046 jitters a few pixels while the finger rests. It can report a large jump on press or release. Contact drops briefly at the panel edge, and the BOOK hold already bridges this with a 160 ms grace (`BOOK_GRACE`).
- Buttons act on `LV_EVENT_PRESSED`.

**Pet and foreground objects**
- The pet is one `lv_image` (`s_petImg`) bound to the 72 KB pose buffer. For rigged animals, it is the rig's part images.
- Foreground effects live in `src/anim/engine.cpp`: eat, sleep Z's, daydream, butterfly and bubbles. They are LVGL objects created once and shown or hidden each frame.
- The kick ball and kite live in `main.cpp`.

**Clean**
- CLEAN calls `pet.clean()`, then `startClean`. This draws four sparkles over the poop slots. candy-redesign moves those sparkles into its particle pool.

**Picker**
- The species picker is a panel on `lv_layer_top()`. It is built on open and deleted on close (about 11 KB, only while it is up).
- It decodes 64×64 icons as opaque RGB565 into the hidden pose buffer, used as an arena: no heap. This works because the scene is hidden while the picker is up.

**Memory budget**
- Measured in the LVGL baseline: about 105 KB free with WiFi off, and the largest free block is about 16 KB.
- The busy scene runs at 33–37 ms per frame.
- The spike redrew the whole rigged pet in about 10–15 ms (scaled about 15–20 ms).

**Save**
- `src/io/save.cpp` holds one care blob, versioned by `SAVE_MAGIC`.
- `kind-care-rules` bumps it to v2.
- `hatch-and-grow` adds its own `life` NVS key instead of bumping it.

## Goals / Non-Goals

**Goals:**
- Every interaction is driven by finger travel, thresholded so that resistive noise never triggers it.
- Games take the whole screen, freeze the care clock, and always have a way out, including an idle timeout so a forgotten game cannot freeze the pet forever.
- No new runtime allocation over about 4 KB. Games reuse buffers that already exist.
- All new numbers (thresholds, speeds, points) live in one tuning header, so they can be adjusted on the device.

**Non-Goals:**
- A general gesture framework. Only the gestures below are classified.
- Pixel-accurate hit tests on the pet's silhouette. The pet's box is close enough for a child's finger.
- Animated card flips or fancy game backdrops.

## Decisions

### D1. One pet hit object classifies tap and rub
A transparent, clickable `lv_obj` sits over the pet's current box:
- for a rigged animal, the rig's bounds;
- otherwise the descriptor geometry.

It is created above the pet and foreground objects and below the controls. It handles `PRESSED`, `PRESSING` and `RELEASED` through a pure `TravelMeter` in `src/core/play.{h,cpp}`, which works like this:
- Each sample adds `min(|Δ|, 24)` px to the travel, or nothing if `|Δ| < 2` px.
- Each 60 px of travel is a beat, with at least 300 ms between beats.
- A touch that ends with travel under 10 px within 400 ms is a tap.

A release followed by a re-press within 160 ms and 20 px is bridged into the same touch, reusing the `BOOK_GRACE` idea, so contact drops don't split a rub.

The rig's eye-follow keeps reading the indev directly, so it is unaffected.

*Alternatives:*
- `LV_EVENT_GESTURE`: it only reports direction, not distance, so it cannot measure rubbing.
- Polling `s_touchDown`/`s_tx` in `loop()`, as the BOOK hold does: it bypasses LVGL's notion of which object is on top, so taps on buttons over the pet would also count as rubs.

### D2. One interaction mode at a time
`main.cpp` gains a small mode enum: Normal, Bath, Bedtime, Menu, Catch, Memory. Each mode has enter and exit functions that show and hide their objects and restore the scene.

- Entering a mode first exits the current one. Pressing another care button during a bath ends the bath, then acts.
- A species swap, which is already latched to the top of `loop()`, forces Normal first.
- Only Normal allows the picker.

This mirrors how `applySpeciesSwap` cancels in-flight animations today.

*Alternative:* independent flags per feature, which is today's style (`eat.active`, `play_.active`, ...). Rejected because the modes are mutually exclusive and hide shared UI. Flags would let two of them fight over the controls.

### D3. Sponge bath reuses the meter, adds two objects
- The sponge is one custom-draw object: a rounded candy-yellow block with holes, about 34×24, drawn through `DrawCtx`.
- The progress bar is one themed `lv_bar` under the top bar.

While the bath is running:
- Any touch moves the sponge to the finger. The child does not have to grab the sponge first, which matters on resistive touch.
- Its travel goes to a `TravelMeter` only while the finger is inside the pet box.
- Progress is `travel / 500` px.
- About every 80 px of travel, the bath asks candy-redesign's pool for one soap bubble particle.

At 100% the bath calls `pet.clean()` once, which keeps today's Hygiene and poop rule, fires the existing poop sparkle and a burst, shows a bubble, and exits.

*Alternatives:*
- Raising Hygiene progressively: this needs a new core API in `kind-care-rules`' territory and gains little.
- Grab-the-sponge-first: it fails too often with light resistive pressure.

### D4. Bedtime is a front end to `tuckIn`
The tuck-in control from `kind-care-rules` opens the Bedtime mode instead of calling `tuckIn()` directly. Bedtime shows two custom-draw objects:
- a quilted blanket, sized from the pet's body box (the rig body part's rect, or the lower 55% of the sprite box);
- a lamp beside the pet.

The blanket is clickable:
- `PRESSING` drags it.
- On `RELEASED`, it snaps onto the pet if its centre is inside the pet box. Otherwise it returns to its spot.
- A tap animates it on with `lv_anim` (about 300 ms).

A lamp tap lays the blanket on if needed, then calls `tuckIn()`. That puts the pet to sleep and dims the backlight, as `kind-care-rules` specifies; no overlay is drawn. The blanket stays visible while `nightSleeping()` holds.

Before `grove-and-rooms`, the lamp stands on the ground in today's outdoor scene. Rooms later move both into the bedroom.

*Alternative:* a dark semi-transparent overlay for lights out. Rejected: blending the whole screen on every redraw costs frame time. The backlight dim is free and is already the care-rules behaviour.

### D5. Game mode freezes the care clock in orchestration
While a game is open, `loop()` sets `lastTick = now` and skips `pet.update()`. When the game ends, decay resumes from that moment, so nothing is charged retroactively.

The top bar, the action bar and the scene's moving scenery are hidden: clouds, birds, critters, grass and trees. The sky/ground layer and the sun or moon stay as the catch backdrop. Memory hides the whole scene, as the picker does.

The world clock from `kind-care-rules` lives in core (`Pet::update`, their D2). Not feeding it during a game is enough, and needs no core change.

Once `grove-and-rooms` lands, a game started from the Games corner switches instantly to the Grove tile, so this backdrop is the active biome's.

*Alternative:* `pet.setPaused()` in core. Rejected: it would edit a capability another change owns, for no gain.

### D6. Catch is time-based, pooled and generic over food
- **Timing.** Everything runs on `dt` in ms, because the frame rate varies (22–30 fps).
- **Spawning.**
  - Items spawn every 550–850 ms at a random x in 20..300.
  - They fall at 60–110 px/s.
  - At most 5 are live: a fixed pool, created on entry and deleted on exit.
- **Items.**
  - Each pool slot has an `lv_image` and a star custom-draw object.
  - The images all point at the food descriptor the eat animation already decodes. `anim` gains `const lv_image_dsc_t* foodImage()`.
  - Each item is a star with a 1-in-7 chance, or always if the food image is missing.
- **The pet.**
  - It stands with its feet at the bottom edge. There is no button bar in game mode, so items have about 110 px to fall to the mouth.
  - It steers toward the finger's x at up to 400 px/s.
  - It moves through `pet-parts-rig`'s `pet_view` facade. A rigged pet moves its feet placement, which this change adds as `pet_view::setFeet(x, y)` if it is missing. An unrigged pet moves by setting its image's position.
- **Catching.**
  - The mouth comes from `pet_view::anchors().mouth`: the live rig anchor, or the descriptor anchor for sprite animals.
  - The catch zone is `|dx| ≤ 22·s` and `-8 ≤ dy ≤ 20`, where `s` is the pet's drawn scale.
  - A catch opens a rigged pet's mouth for 150 ms.
- **Frame cost.** It is bounded by one moving pet plus 5 small items over a plain sky/ground layer, so it is cheaper than today's busy scene.

### D7. Memory uses the picker's icon source and panel pattern
The board is a panel on `lv_layer_top()`. It is built on entry and deleted on exit (about 12 card objects, a few KB, only while open). The scene is hidden.

**Icons.** The picker's inline decode in `pickerFill` is extracted into a shared helper, `ui::speciesIcon(int species, int slot, lv_image_dsc_t* out)`. Today, slot `k` is decoded into the pose-buffer arena at `k·8 KB`, exactly as the picker does. Once `parts-all-animals` removes LittleFS/PNGdec, the helper returns that change's flash icons, and memory follows with no edit. Six icons fit the 72 KB arena. The two cards of a pair share one descriptor.

**Cards.**
- Cards are 72×68 buttons in a 4×3 flex grid under a 26 px header that holds the close control.
- Turning a card over shows or hides its child image. There is no flip animation.
- A mismatch sets a 0.8 s `lv_timer`, which ignores taps until it turns both cards back.

**On exit**, `sprite::reload(s_pose)` restores the pose, as `closePicker` does.

### D8. Tricks and bests in their own versioned NVS slot
`src/io/play_save.{h,cpp}` stores the record under the `play` key in the existing `giraffe` namespace:

```c
struct PlaySave { uint8_t ver; struct { uint8_t points, tricks, bestCatch; } sp[8]; }
```

- `tricks` is a bitmask. `bestCatch` is the animal's best catch count, 0 meaning no best yet.
- **Reading:** the record is read once at boot. If the key is absent, the defaults are used. Read by version: any older version this code knows is upgraded field by field. An unknown version starts fresh.
- **Writing:** events trigger writes (game end, trick learned, cuddle session counted, new best), not the 5 s loop tick. That means a few writes per play session.
- **Layout:** this follows the agreed layout of one separate, versioned NVS slot per feature: care `pet` (v2, from `kind-care-rules`), `life`, `play`, `grove` and settings. The care slot is never touched.

There are no coins: the user ruled out any currency, earning or spending loop.

### D8b. Stat changes come only from care-rules actions
This change invents no need or weight math of its own. Snacks stay `kind-care-rules`' plain care action and are not part of this change.
- a bath calls `clean()`;
- a counted game or Quick play calls `play()`, whose Fun gain and 1-point weight burn belong to `kind-care-rules`;
- bedtime calls `tuckIn()`.

**The one exception is a cuddle beat's small Fun gain (+3).** It goes through a tiny `Pet::addFun(n)` (clamped), because a cuddle is not a play: it must not burn weight or count as play for style. If `kind-care-rules` prefers to own it, the number moves to `care-rules` unchanged.

### D9. Tricks are a motion overlay applied per part
A trick is a keyframe table of `{t_ms, dx, dy, angle_deg10, sx256, sy256}` about a pivot, stored as data in `src/play/tricks.cpp`:
- flip: about 1.0 s, pivot at the body centre;
- dance: about 1.6 s, pivot at the feet.

The rig composes the interpolated overlay with its own breathing, lean and age scale. For each part, it sets `lv_image_set_pivot` to the shared pivot in part-local coordinates, plus rotation and scale. The pet turns as one rigid body, and no layer buffer is needed.

The overlay does not write the pose. Face, blink and eye-follow keep running, so the AD-5 single-pose-writer rule is untouched.

If `pet-parts-rig` doesn't export an overlay, this change adds `PetRig::setMotion(const Motion&)`.

An unrigged animal's tap hop is a plain `lv_obj_set_y` bounce of the pet image, with no rotation.

*Alternatives:*
- `transform_rotation` on a container object: LVGL renders the transformed subtree into an intermediate layer buffer about the size of the pet (tens of KB, and more with alpha). That is unaffordable against a largest free block of about 16 KB. Whether `include/lv_conf.h`'s colour-format settings would even allow it is moot.
- Rotating the 72 KB whole-sprite image: costly, and the user scoped tricks to the rig.

### D10. Result banners instead of rewards
A game that ends with something caught or found shows `candy-redesign`'s banner: "{n} gevangen! Goed gedaan!" or "Alle paren gevonden!". If a catch round beats the animal's `bestCatch`, the banner adds "Nieuw record!" and the record is saved. Nothing is collected or carried over except the play point and the best.

### D10b. All text through `tr()`
Every user-visible string here is a `ui-text` id (`kind-care-rules`' `tr()`) with NL (the default) and EN text. Counts and the pet's name are filled in with `snprintf` from a `{n}`/`{name}` template. Picture bubbles carry an icon and optional text.

| NL | EN |
|---|---|
| Vangen | Catch |
| Memory | Memory |
| Snel spelen | Quick play |
| {n} gevangen! Goed gedaan! | {n} caught! Well done! |
| Alle paren gevonden! | All pairs found! |
| Nieuw record! | New best! |
| Nog eens proberen? | Let's try again! |
| Hihi! | Hee hee! |
| Schrob me! | Scrub me! |
| Blinkend schoon! | Squeaky clean! |
| {name} kan nu een salto! | {name} learned to flip! |
| {name} kan nu dansen! | {name} learned to dance! |
| Sst... slapen | Shh... sleeping |

These are ASCII-only, as `ui-text` requires until the Latin-1 font ships.

### D11. One tuning header and a small pure core
`src/play/tuning.h` holds every number from the specs: the jitter floor and cap, the beat and bath distances, timeouts, catch speeds, the pool size and point thresholds.

`src/core/play.{h,cpp}` is hardware-free. It holds `TravelMeter`, the catch hit test, the trick-threshold check and the best-score update. It adds a handful of `bun native` tests, and `platformio.ini` `[env:native]` gains `+<core/play.cpp>`.

## Risks / Trade-offs

- **Rotating 8 parts per frame may be slow.** The spike measured scaling, not rotation.
  → Task 8.1 measures a flip's frame time on the device first. If it is over about 40 ms, flip becomes hop, squash and a horizontal squeeze that reads as a turn, with no rotation.
- **Short contact drops on the resistive panel could split a rub or scrub.**
  → The 160 ms re-press bridge in D1. The thresholds are tunable.
- **Leaving a game open would freeze the pet's needs indefinitely.**
  → A 60 s idle timeout ends every game. Catch also ends after 15 s.
- **Rub hearts could swamp the 8-particle pool**, starving care bursts.
  → At most one beat every 300 ms. The pool already skips, rather than queues, when it is full.
- **The memory arena only works while the pose buffer exists and the scene is hidden.**
  → It is the same invariant as the picker. Both go through the one icon helper, so `parts-all-animals` changes them together.
- **`touch-controls` "Action buttons" is also MODIFIED by `candy-redesign` and `grove-and-rooms`.**
  → This delta is based on candy-redesign's text. Each change re-copies the block from `openspec/specs/` before archive (workflow follow-up in tasks.md).
- **The rig hooks this change assumes (feet move, motion overlay, mouth pulse) may not ship in `pet-parts-rig`.**
  → This change adds them to the rig module. The tasks say where.
- **Frequent play-record writes could wear the NVS.**
  → Writes are event-driven, a handful per session. NVS wear levelling covers that.

## Migration Plan

- The first boot with this firmware finds no `play` key. Every animal starts with 0 points, no tricks and no best. The care blob is not touched.
- **Rollback:** an older firmware ignores the `play` key. Re-flashing this change later picks the record up again.
