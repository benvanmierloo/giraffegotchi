# Design

## Context

See proposal.md for why. This design starts from the state after **pet-parts-rig**:
- the rig in `src/rig/`;
- the `pet_view` seam with a sprite branch and a rig branch;
- the `const PartSet* parts` descriptor field;
- `tools/cut_parts.py` with methods `base` / `feature` / `region` / `overlay` / `variant_body` and registration;
- the panda cut config;
- the parts arena borrowing the 72,000 B pose buffer;
- the simulator in `tools/sim/`.

**What still uses the sprite path** (verified on `main`):

| Asset or code | Used by |
|---|---|
| `render/sprite.cpp` (PNGdec + `LittleFS.open`) | pose decode for sprite species; `decodeOpaque` for picker icons; food (`anim::ensureFood`); daydream objects (`showDaydream`); `beach_ball` (`reloadBall`) |
| `LittleFS.begin()` in `setup()` | only `render/sprite` |
| `board_build.filesystem = littlefs`, `no_ota.csv` (1.875 MB spiffs) | `bun uploadfs` |
| `tools/prep_sprite.py` (`MAGENTA_RGB`, `FS_BUDGET`, LANCZOS + 1-bit alpha + palette-64) | produces `data/<sp>/` |
| `tools/gen_giraffe.py` | legacy procedural giraffe, writes `data/` |
| `data/` (gitignored, ~1.0 MB) | LittleFS image |

- **Nothing else uses LittleFS.** Saves are NVS (`src/io/save.cpp`), and there are no config files, fonts or logs on the FS. LittleFS can be removed entirely.
- `C_MAGENTA` in `ui.cpp` is the Hygiene meter colour, not the key, so it stays.
- **Flash:** about 1.5 MB of 2,097,152 B after pet-parts-rig.
- **Heap after setup** (WiFi off): ~105 KB free, largest block ~15.9 KB. Static buffers are the 72,000 B pose/arena and the 19,200 B ball.

**The other five animals' art** (from the `img/<sp>/` poses):

| Animal | Device size (h = 150) | Anatomy notes |
|---|---|---|
| giraffe "george" | ~84×150 | small face high on a long spotted neck; ossicones; big ears sticking out sideways; tufted tail on the right; happy mouth is an open grin; 3-frame blink (`blink2` = closed); kick poses splay arms and legs; sick tints the **whole body** green; reading adds glasses + book; sleepy has mask + cap |
| groundhog | ~94×150 (geom 150×150) | squat; head and body are **one blob, no neck**; small round ears in the head outline; buck teeth in the mouth; dark paws over the belly; **no `happy3`**; kick art named `kick.png` (and `CAP_NONE`, so unused); sick = green cheeks |
| flamingo "frances" | ~66×150 | **tiny head** (eyes ~3 px at device scale) on a thin S-neck; black-tipped beak as mouth; thin long legs; `ears_up` shows a small head crest; kick = one leg raised; sick = local green blush |
| cheetah "spot" | ~114×150 | big head, large eyes with tear marks; spots cross every seam; long curling tail on the right (`tail_left` moves it left); **sleepy has no mask/hat** (closed eyes + yawn); kick poses are very different bodies; sick = green face and belly |
| duck | ~95×150 | **one blob, no neck**; orange beak; head tuft (perks up in `ears_up`); good-sized eyes; **`kick2.png` has a baked checkerboard and no alpha**; sick = green face patch |

In every species, `kick1`, `kick2` (groundhog: `kick`), `dead` and `icon` are on a 1254×1254 canvas, not registered to `happy`.

## Goals / Non-Goals

**Goals:**
- All six animals on the rig, with part layouts that suit their anatomy.
- One flash step.
- No PNGdec, LittleFS or magenta key anywhere in code, tools or docs.
- Saves survive.
- Documentation that makes the next animal cheap and part-friendly.

**Non-Goals:**
- New poses, or redrawing to the new template.
- Rig behavior changes beyond what the anatomy needs: appendage tic motion and the recolor tint mode.
- The picker's visual design (candy-redesign) and the `dead` pose (kind-care-rules removes death).

## Decisions

### D1. Per-animal part layouts

The table lists each animal's split, base parts beyond the panda's 8, and extras.
- **RAM** = base body, head and features, ≤ 72,000 B.
- **Flash** = everything else.
- **"Region" eyes** are drawn-in eye sets cut from that emotion's pose (pet-parts-rig D11).

| Animal | Head/body split | Extra base parts | Mouth parts | Sick tint | Sleep | Difficulty |
|---|---|---|---|---|---|---|
| **giraffe** | `neck`: head = everything above the narrowest neck row under the jaw (auto-found inside a config box); neck stays in the body; neck fill up under the jaw | `ear_l`, `ear_r` (appendage, from `happy`; `ears_up`/`ears_down` give the tic offsets); `tail` + `tail_left` variant | open grin is the base `mouth_smile`; excited mouth → `mouth_open`; sad/sick/hungry/thirsty/bored mouths from their poses | `recolor` (whole-body tint): body + head slots, green ~35% | sleep_gear overlay (mask + cap) | **hard**: small face (eye travel ±1–2 px), ears join the head over a long edge, splayed kick bodies are big (two flash-tier `variant_body` parts) |
| **flamingo** | `neck`: head = round head + beak above the top of the S-neck; neck in the body | `crest` (appendage from `ears_up` overlay, hidden at rest) | beak = mouth: `region` cut of the beak per pose (closed → base; excited → open beak) | `overlay` (cheek blush) | sleep_gear overlay | **hardest**: eyes ~3 px, so pupils barely move (gaze is mostly head lean); the beak dominates the face; thin legs make kick bodies mostly transparent (cheap) but fringe-prone |
| **groundhog** | `line`: one blob, so a config chin-curve (polyline) splits head from body; the body gets a 3 px overlap band in body colour under the chin so a bob never shows a gap | none (ears stay in the head; paws in the body) | teeth stay **in** the mouth parts (a mouth is cut as a region including teeth) | `overlay` (cheeks + mouth area) | sleep_gear overlay | **medium**: the chin-line seam crosses fur shading; `happy3` missing (idle rotation is n=2 already); no kick (CAP_NONE), so `kick.png` is only renamed |
| **cheetah** | `outline`: like the panda, a face flood bounded by the head outline; spots belong to whichever side owns the pixel | `tail` (appendage, big curl) + `tail_left` variant | excited open fang mouth; sleepy **yawn** → `mouth_o` role | `overlay` (face + belly) or `recolor` if the overlay is >12 KB | **no sleep gear**: Sleepy falls back to closed eyes (rig rule) + `mouth_o` yawn | **medium**: spots across seams make the ownership vote noisy (tune `keep_largest`); kick bodies differ a lot from standing |
| **duck** | `line`: one blob, chin-curve split just under the beak | `crest` (head tuft from `ears_up`, appendage) | beak = mouth: base closed beak painted **into the head**; `mouth_open` = excited open beak region; sad/sick beak shapes from their poses | `overlay` (green face patch) | sleep_gear overlay | **easy–medium** once `kick2.png` is re-cleaned |

- **Shared across all five:**
  - **Pupils** are `feature` cuts from `happy` (blink from `blink`; giraffe `blink2`).
  - **Expression eyes:** `region` cuts from sad / hungry / thirsty / bored / reading / excited.
  - **Extras:** `overlay` cuts for sweat, dirt, the fly, the book and sleep gear.
  - **Kick bodies:** `variant_body` from `kick1`/`kick2` for the `CAP_KICK` animals (giraffe, flamingo, cheetah, duck), flash tier.
- **No dead parts** are cut for any animal.
- **Grumpy** reuses the bored eyes and the frown, so it needs no new parts.
- **Gaze for tiny eyes.** The rig already clamps pupil travel to the measured look range. Where that range is 0–1 px (flamingo, possibly giraffe), gaze is carried by the head lean.
  - A config value `leanPx = 3` raises lean to ±3 px for those animals. `PartSet` gains an appended `int8_t leanPx`; the rig uses 2 when it is 0.

### D1b. Small rig additions this change needs (`src/rig/`, task 1.2)

pet-parts-rig built only what the panda exercises. The anatomy above needs a few generic, data-driven additions. These are rig code, made once here and used by any animal:
- **New roles, appended** (never renumbered): `R_CREST`, `R_TAIL_ALT` (the `tail_left` variant). The reserved `R_EAR_L/R` get wired to slots, and the slot table gains crest and ear slots.
- **`PartDef.ticDx/ticDy`:** a per-part tic offset (ears, crest). The ear tic moves the ears by it and back. Animals without ear or crest parts keep the head hop.
- **Tail tic:** shows `R_TAIL_ALT` instead of `R_TAIL` for the tic's cadence, if present. Otherwise it flicks `R_TAIL` by its offset.
- **`PartSet.sickRecolor {colour, opa}`:** when non-zero, Sick sets `image_recolor` on the body and head slots, and clears it on leaving Sick.
- **`PartSet.leanPx`:** read by the gaze code.

The simulator picks these up automatically because it compiles `src/rig/`. Its `p` key cycles part sets, so each animal can be checked there. pet-rig's requirements already describe this behavior (optional parts, idle tics); the new `animal-parts` requirements pin down the per-anatomy results.

### D2. Cut-tool generalization (`tools/cut_parts.py`)

These are additions only; the panda config keeps working unchanged.
- **`split`:**
  - `outline`: panda and cheetah, face flood.
  - `line`: groundhog and duck. A config polyline separates head from body, with an `overlap_px` body band under it.
  - `neck`: giraffe and flamingo. Head = above the narrowest silhouette row inside `neck_box`; the neck fill extends the body under the jaw.
- **`appendage` method** (ears, tail, crest): the connected silhouette inside a box, cut along its join with the parent.
  - The parent gets the join area filled in its own neighbouring colour (like the neck fill), so moving the appendage never shows a hole.
  - A `tic_source` pose (`ears_up`, `ears_down`, `tail_left`) gives either the tic offset (registered displacement) or a variant image.
- **`sick = "overlay" | "recolor"`:** recolor stores `{colour, opa}` in the `PartSet`. The rig applies `image_recolor` to the body and head slots while Sick.
  - Measured on LVGL 9.6: recolor mallocs a ≤2,560 B temporary buffer per draw chunk (`MAX_BUF_SIZE` = 4 × 320 × 2), well under the largest free block.
- **`[[prop]]` entries** (D3): `source` (an `objects/` file), `size` (fit box), and `role` (`food`, `ball`, `dream1..n`). Same majority-vote downscale and alpha hardening as the parts.
- **`sources` map:** a role's source pose can be renamed per species, e.g. `closed = "blink2"` for the giraffe.
- **Budget output:**
  - Per animal: RAM bytes, flash bytes (parts + props), and the look ranges.
  - Across all configs (`bun run cutparts all`): the grand total, plus a warning when it exceeds 85% of `APP_BUDGET` (the app partition minus the current non-art firmware size, which the tool reads from the last build's `firmware.bin` when present).

### D3. Props and the picker go compiled-in

- **Descriptor fields** (`species.h` stays LVGL-free: images are `const void*`, the type `lv_image_set_src` takes):

  ```cpp
  struct FoodItem { const void* img; int w, h; };          // was: const char* sprite
  struct Species {
    const char* name; const char* displayName;
    SpeciesGeometry geom; SpeciesAnchors anchors; uint16_t caps;
    const AnimSet* anims; const Biome* biome; const FoodItem* food;
    const void* ball;                    // kick ball (null => no kick ball; CAP_KICK requires it)
    const void* const* dreams; uint8_t dreamN;   // daydream objects (was objects/dreamN.png)
    const PartSet* parts;                // now required (non-null) for every species
  };                                     // removed: assetFolder, icon
  ```

- **Food** draws straight from flash: the image is small and static while dropping. `anim::ensureFood`, `s_food` and the `FoodItem*`-keyed cache are deleted. The CLAUDE.md gotcha about that cache goes with them.
- **Kick ball** rotates every frame, so it stays in RAM. `reloadBall()` `memcpy`s the active animal's ball (19,200 B for 80×80) into the existing `s_ball` buffer at kick start. The rotation path then reads RAM, as it does today.
- **Daydream objects** draw straight from flash (static inside the bubble). `setDreamScratch` and the borrowed-buffer dance are deleted.
- **Picker:** each tile's `lv_image` shows the species' `R_HEAD` descriptor from flash, scaled to fit 64 px (`lv_image_set_scale`).
  - Icon decoding, the 8 KB-per-icon arena use of the pose buffer, and `closePicker`'s re-copy are all deleted. The arena is now touched only by swaps.
  - `icon.png` art is retired, and the "picker icons are fixed 64×64" invariant goes.
  - *Alternative:* keep `icon` as a 64×64 prop (~8 KB each). Rejected: it adds flash for the same face.

### D4. Removing the whole-sprite path

1. `pet_view`: delete the sprite branch. `onSpeciesChanged` always attaches the rig, and `s_petImg` is gone.
2. `src/render/sprite.{h,cpp}`: deleted. `SpriteBuf` users are left with the arena (now a plain `uint8_t*` allocated first in `setup()`, `ARENA_BYTES = 72000`) and `s_ball`.
   - `maxPose()` goes. The arena size is a constant, and the cut tool guarantees every animal fits.
3. `main.cpp`: delete `#include <LittleFS.h>`, `LittleFS.begin()` and the "run bun uploadfs" message.
4. `platformio.ini`:
   - drop `bitbank2/PNGdec` and `board_build.filesystem`;
   - set `board_build.partitions = max_app_4MB.csv`;
   - remove the `FS_BUDGET` comment.
5. `tools/prep_sprite.py` and `tools/gen_giraffe.py`: deleted.
   - `tools/clean_art.py` stays: raw art still needs background removal and frame alignment. Its docstring changes from "before `bun prep`" to "before `bun run cutparts`".
6. `package.json`: delete `prep`, `uploadfs` and `flash`; update the `help` text.
7. `.gitignore`: drop the `data/` line, and delete the local `data/` folder.
8. The magenta key disappears with `sprite.cpp` and `prep_sprite.py`. Grep for `F81F`, `MAGENTA_RGB` and "magenta" in code and docs; only `C_MAGENTA` (meter colour) may remain.

### D5. Partition tables: `huge_app.csv` while migrating, then `max_app_4MB.csv`

Stock Arduino-ESP32 tables:

| Table | nvs | app | fs |
|---|---|---|---|
| `no_ota.csv` (today) | 0x9000 / 0x5000 | 0x10000 / 0x200000 (2 MB) | 0x210000 / 0x1E0000 |
| `huge_app.csv` | 0x9000 / 0x5000 | 0x10000 / 0x300000 (3 MB) | 0x310000 / 0xE0000 (unused) |
| **`max_app_4MB.csv`** | **0x9000 / 0x5000** | **0x10000 / 0x3E0000 (3.875 MB)** | none |

**Estimated flash** (the cut tool prints the real numbers):

| Item | Estimate |
|---|---|
| Firmware without art, after removing PNGdec + LittleFS | ~1.27 MB |
| Panda parts (from pet-parts-rig) | ~0.19 MB |
| Five more animals' parts (base ~45–65 KB + expressions ~40 KB + kick bodies ~40–55 KB each) | ~0.65–0.75 MB |
| Props (6 foods × 4.8 KB, 5 balls × 19.2 KB, 7 dreams × 12.3 KB) | ~0.21 MB |
| **Total** | **~2.3–2.4 MB**: over the 2 MB slot, ~60% of 3.875 MB |

- **The 2 MB slot overflows mid-change.** Firmware is ~1.50 MB after pet-parts-rig, and five more part sets add 0.65–0.75 MB. That passes 2,097,152 B around the giraffe or flamingo, while the sprite animals still need LittleFS. So the change uses **two steps**:
  1. **Group 1: interim `huge_app.csv`** (3 MB app, 896 KB FS at 0x310000). `tools/prep_sprite.py` sets `FS_BUDGET = 0xE0000` and **skips pose PNGs for any species that has a `tools/parts/<sp>.toml`** (their poses are compiled in), keeping only their props. Panda poses leave the FS at once, and each migrated animal frees more. This needs one `bun flash` (upload + uploadfs), because the FS moved.
  2. **Group 7: final `max_app_4MB.csv`**, once nothing uses LittleFS. A single `bun upload`.
- **Per-story size check.** Every story's verify step reads `bun compile`'s app size against the current slot (≤ 90%) and `bun prep`'s FS total against `FS_BUDGET`.
- **Why `max_app_4MB`:** NVS keeps the same offset and size, so `save::restore` reads the existing blob and saves survive. `coredump` is unchanged.
- **Why not `huge_app`:** 3 MB would be ~80% full on day one and leaves the growth from changes 4–7 (grove art, accessories) tight.
- **Partition changes:** `pio run -t upload` writes the bootloader, the partition table and the app. At group 1 it is followed by `uploadfs` for the moved FS. At group 7 the old FS bytes become app space and are overwritten.
- *Alternative:* keep `no_ota` and cut flash by dropping kick bodies or using a smaller downscale. Rejected: kicks are loved, and the user voted against SD, so flash is the budget.

### D6. Art touch-ups

- **Duck `kick2.png`:** run `bun run cleanart duck`. `clean_art.py` floods ChatGPT's fake checkerboard; the duck kick poses were evidently never cleaned. Check alpha and registration in the cut previews.
- **Groundhog:** `git mv img/groundhog/kick.png img/groundhog/kick1.png`, for consistency only (CAP_NONE). No `happy3` is needed.
- **Fringe:** any part preview with stray specks gets `keep_largest` or a `min_blob` setting in config first, and a hand pixel-fix in `img/<sp>/` (with `.backups/`) only if config can't fix it.
- **No other art is required.** Flamingo and giraffe eyes stay small (see Open Questions).

### D7. Docs and the part-friendly art guideline

- **New `docs/part-friendly-art.md`** — a template for future animals, and for optional re-draws:
  - **One canvas for every pose.** Same size and registration, including kick poses (no 1254² squares).
  - **Face template.** Pupils sit centred in round eye patches or whites, with ≥ 30 source px (~4 device px) of room in every direction, for real eye travel.
  - **Lids.** Half-lid and sad eyes are drawn as **lids over the same pupils**, so eyes can move in every mood.
  - **Clear joins.** A clear chin/neck line between head and body, with a dark outline along it.
  - **Separate appendages.** Ears, arms and tail drawn so they don't overlap other parts' outlines, or with a clean join line.
  - **Minimum sizes at device scale** (~0.135 of source): eye ≥ 8 px, mouth ≥ 12 px wide, outline ≥ 2 px.
  - **Mouth set** on a shared face position: smile, open, grin, frown, o, tongue, flat, wavy.
  - **Extras as separate items:** sweat, tear, dirt, fly, book, sleep mask, nightcap.
  - **Palette:** ≤ 16 colours, no anti-aliasing, hard alpha.
- **`docs/PET_PROMPT.md`:**
  - Require one canvas for all poses, including kicks, and the face-template rules.
  - Drop `dead` (kind-care-rules) and `icon` (the picker uses the head).
  - `happy2` becomes optional (the rig leans).
  - Keep `food`, `beach_ball` and `dream*` as objects. State the sizes the cut tool fits them to.
- **`docs/adding-an-animal-agent.md`:** rewrite steps 2–5 as:
  1. `cleanart`
  2. write `tools/parts/<name>.toml`, copying the nearest anatomy (round head: panda; no neck + beak: duck; long neck + ears: giraffe)
  3. `bun run cutparts <name>`
  4. `bun run sim:shots`
  5. descriptor with `parts`, `food`, `ball` and `dreams`
  6. register
  7. `bun upload`

  Replace the invariants section.
- **`CLAUDE.md`:** remove the sprite-only invariants:
  - the magenta key;
  - LANCZOS/palette-64 prep;
  - the food cache keyed on `FoodItem*`;
  - fixed 64×64 picker icons;
  - `bun flash` / `uploadfs` / `prep`;
  - "Pose buffer is allocated once at the max species size" (reworded to the parts arena).

  Also remove the pre-LVGL compositor invariants that only existed for sprite blitting: `pushImage`, `restoreBg`, the out-of-box split and `giraffeBuf`. Update Commands and "Art flow".
- **`README.md`, `docs/development-guide.md`, `docs/architecture.md`, `docs/STATUS.md`, `docs/source-tree-analysis.md`, `docs/project-overview.md`, `docs/index.md`, `docs/prompts/panda.md`:** remove `prep`, `uploadfs`, `data/` and LittleFS references, and point to the cut tool and the simulator.

### D8. Order of work: rig first, removal last

Each animal moves to the rig in its own story, while the sprite path still exists, on the interim `huge_app.csv` table (D5). A bad cut can then be rolled back per animal by setting `parts = nullptr`.

The removal story runs only after all five are verified on the device, and after pet-parts-rig is archived. At that point this change also gains the pet-rig REMOVED delta for "Coexistence with whole-pose animals".

## Risks / Trade-offs

- **[Flamingo and giraffe faces are tiny]** Eye-follow is barely visible. → Head lean carries the gaze (`leanPx`). The guideline covers future re-draws. See Open Questions.
- **[Chin-line split on one-blob animals shows a seam when the head bobs]** → An overlap band in body colour under the line. Bob ≤ 2 px. Review in simulator shots at the bob extremes.
- **[Recolor tints the outline too (giraffe sick)]** → Low opacity (~35%). Fall back to an `overlay` part if it reads badly on the device.
- **[Flash estimate is off and even 3.875 MB gets tight later]** → The cut tool warns at 85% of budget. The levers are flash-tier props at lower size and dropping `variant_body` kick parts for a "lean + leg-lift" rig motion.
- **[Partition change on a device with unsaved changes]** → NVS is untouched. The only loss is the LittleFS content, which is no longer needed.
- **[Rollback after removal needs the sprite path back]** → Removal is its own commit and story. `git revert` of that commit, plus `bun flash` on the old partition table, restores it.
- **[Spots and fur dither make the ownership vote noisy at seams (cheetah, groundhog)]** → Per-config `keep_largest` / `min_blob`, and seam review in the `_recomposite.png` diff (≤ ~1% of pixels).

## Migration Plan

1. Story 1 switches to the interim `huge_app.csv` and re-preps a smaller FS: **one `bun flash`** (upload + uploadfs). Check the `[save]` restore line and the meters before and after. Stories 2–6 then move animals one at a time with `bun upload`, plus `bun flash` if `bun prep` output changed. Each animal can be rolled back via `parts = nullptr`, after re-running `bun prep` so its poses return to the FS.
2. Story 7 removes the sprite path and switches the partition table. Run `bun upload` **once** (it writes the new partition table). Saves survive because NVS is unchanged. Check the `[save]` restore line and the meters before and after.
3. **Rollback:** revert the story-7 commit, then `bun flash` (interim table + `uploadfs`), after re-running `bun prep`.

## Open Questions

- Should the flamingo (and maybe the giraffe) get a touch-up so their eyes are a few pixels bigger, giving real eye travel? This is optional art work for the artist. The plan ships without it (head-lean gaze), and a later re-cut picks it up without code changes.
