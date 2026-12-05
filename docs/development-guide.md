# Development Guide — ImagiGotchi

_Updated 2026-12-04 (every animal on the pet rig; art compiled in; `max_app_4MB.csv`)._

## Prerequisites

- **[PlatformIO](https://platformio.org/)** (`pio`).
- **[bun](https://bun.sh)** + **Python 3.12** — for the art pipeline and the command shortcuts.
- **A CYD board** (ESP32-2432S028R) + USB. Find the port with `ls /dev/cu.*usbserial*`.

One-time: `bun setup` creates `.venv/` and installs Pillow (Python 3.14 has no Pillow wheels yet, so the venv pins 3.12).

## Commands (`package.json` bun scripts)

| Command | Raw equivalent |
|---|---|
| `bun run help` | (lists these commands) |
| `bun compile` | `pio run -e esp32dev` |
| `bun upload` | `pio run -e esp32dev -t upload` |
| `bun upload:gift` | `pio run -e gift -t upload` (gift build: no `.env` credentials; `bun erase` first) |
| `bun erase` | `pio run -e esp32dev -t erase` (whole flash, NVS included) |
| `bun native` | `pio test -e native` |
| `bun monitor` | `pio device monitor -e esp32dev` |
| `bun run cleanart <name>` | `.venv/bin/python tools/clean_art.py <name>` (bg-remove + align raw art; `cleanart:revert` undoes it) |
| `bun run cutparts <name>` | `.venv/bin/python tools/cut_parts.py <name>` (rig parts, see [Cut parts](#cut-parts-rig-species)) |
| `bun run sim [-- args]` | `sh tools/sim/run.sh [args]` (build + run the [desktop simulator](#desktop-simulator)) |
| `bun run sim:shots` | `sh tools/sim/shots.sh` (headless look-check PNGs → `tools/sim/shots/`) |

- **Partitions:** `board_build.partitions = max_app_4MB.csv` (stock table): app 3.875 MB (0x3E0000) at `0x10000`, **no filesystem, no OTA**; NVS unchanged at `0x9000`/`0x5000`, so saves survive a partition change. The first `bun upload` after a partition change writes the new table.
- **Optimization:** built `-O2` (`build_unflags = -Os`) — LVGL's software renderer is ~25% faster than at Arduino's `-Os`.
- **`bun upload`** is the only flash step: the firmware carries every animal's parts and props as `const` images in flash (`src/art/`). There is no filesystem, `data/` folder or sprite decode. After a re-cut (`bun run cutparts`), just `bun compile` / `bun upload`.
- Port "busy or doesn't exist" ≈ board unplugged or a serial monitor holding it.

## Environments

`platformio.ini`:

| Env | Target | Compiles | Use |
|---|---|---|---|
| `esp32dev` | ESP32 | all of `src/` (+ LVGL via `include/lv_conf.h`) | build + flash (upright only; no flipped env) |
| `native` | host | `pet.cpp` + the pure `core/` files + `rig/expression.cpp` (`build_src_filter`) | unit tests, no board |
| `tools/sim` (CMake, not PlatformIO) | Mac | `src/rig/` + `src/art/*_parts.c` + LVGL 9.6.0 + SDL2 | [desktop simulator](#desktop-simulator) |

## Desktop simulator

`tools/sim/` is a Mac simulator for the pet rig (openspec `pet-parts-rig`, design D12). It compiles the **real** `src/rig/` and the generated `src/art/*_parts.c` against LVGL **9.6.0**, the same tag `platformio.ini` pins, and renders with the firmware's own `include/lv_conf.h`. So a part, expression or proportion looks the same as on the board, with no flashing.
- It does not build `main.cpp` or anything board-specific.
- It shows one species at a time: the panda by default, or `--species NAME` (any species with a generated `src/art/<species>_parts.c`; CMake defines `SIM_HAVE_<SPECIES>` per part set it finds, and a new animal also needs its `#ifdef SIM_HAVE_<SPECIES>` include and table row in `tools/sim/app.cpp`). `--list-species` prints them.
- The scene is a stub: a flat sky and ground in that species' biome DAY / NIGHT colours, with its `geom` box and horizon from `src/species/<species>.cpp` (copied into `tools/sim/app.cpp`'s species table).
- The feet stand where the firmware puts them: the part set's `box_feet` inside the species' `geom` box (the panda: (155, 191)).

One-time setup: `brew install cmake sdl2` (Homebrew's `sdl2` is sdl2-compat over SDL3, which works). The first build also needs network: CMake fetches LVGL v9.6.0 into `tools/sim/build/_deps/`.

```sh
bun run sim                 # configure (first time) + build + open the window (320x240 at 3x)
bun run sim -- --zoom 2     # smaller window
```

`bun run sim` runs `tools/sim/run.sh`, which passes every argument on to `tools/sim/build/pet_sim`, and writes the build output to stderr. You can also run the binary directly once it is built.

**Interactive:**
- The **mouse is the finger.** Move it and the eyes follow; they keep looking for ~1.5 s after it stops. Hold the button on the pet and the mouth opens; held anywhere else, it doesn't.
- Keys:

| Key | Does |
|---|---|
| `e` / `E` | next / previous emotion (all 11 from `src/pet.h`, Grumpy included) |
| `a` | away: hide / show the pet |
| `g` | baby ↔ grown-up proportions (0.6 s tween) |
| `n` | night sky on / off (scene stub only) |
| `p` | picker round-trip: scribble over the arena, re-copy the parts |
| `s` | next species (detach, re-place the feet and the scene, attach) |
| `f` / `k` / `d` | eat / kick / daydream, with a small square standing in for the bamboo / ball / bubble |
| `i` | the next idle look or tic (happy2, happy3, ears_up, tail_left, blink, happy) |
| `q` / Esc | quit |

- The terminal prints `fps` every 3 s. It counts only redrawn frames, so it reads low while the pet is idle.
- Every emotion shows its rig expression (`src/rig/expression.cpp`); `bun run sim:shots` writes `emotion_<name>.png` for each. The animations use the firmware's timing and cues: the pupils watch the prop, the mouth chomps per bite, the kick swaps in the kick bodies.

**Headless screenshots (the visual check for agents and CI):** no window. The sim renders N frames on a fake 33 ms clock with a fixed blink seed, then writes a 320x240 PNG, upscaled 3x by default. The same flags always give the same image.

```sh
bun run sim -- --shot /tmp/p.png --pointer 10,90                  # eyes look left
bun run sim -- --shot /tmp/sick.png --emotion sick                # an emotion (by name)
bun run sim -- --shot /tmp/baby.png --baby --pointer 300,120      # baby proportions, eyes right
bun run sim -- --shot /tmp/mid.png --frames 30 --toggle-at 20     # mid grown-up -> baby tween
bun run sim -- --shot /tmp/d.png --species duck --emotion sad     # another species
bun run sim -- --list-emotions                                    # the accepted emotion names
bun run sim -- --list-species                                     # the species the sim was built with
bun run sim:shots                                                 # the whole set, panda -> tools/sim/shots/
bun run sim:shots duck                                            # the whole set, duck -> tools/sim/shots/duck/
bun run sim:shots all                                             # every cut species
```

| Flag | Meaning |
|---|---|
| `--shot PATH` | headless: write the PNG here (parent folders are created) |
| `--species NAME` | the species to show (default `panda`; see `--list-species`) |
| `--emotion NAME` | happy, hungry, sad, excited, sleepy, sick, reading, thirsty, bored, dirty, grumpy |
| `--pointer X,Y` | a finger held at screen (X, Y) for the whole run (the eyes follow it) |
| `--press` | with `--pointer`: the finger is down. On the pet, the mouth opens |
| `--baby` / `--away` / `--night` | start as a baby / hidden / with the night sky |
| `--blink 0\|1\|2`, `--mouth 0\|1` | force open / half / closed eyes, or the open mouth |
| `--frames N` | frames to run before the shot (default 60, ~2 s; the first auto-blink is at 2 s) |
| `--toggle-at F` | start the baby ↔ grown-up tween at frame F |
| `--picker-at F` | do a picker round-trip at frame F |
| `--swap-at F` | do a species-swap round-trip at frame F (detach, scribble over the arena, attach again) |
| `--play eat\|kick\|dream` | start that animation at frame 0 (frame F is at (F+1)×33 ms); `dream` is the real thought bubble with the species' daydream `--dream N` (default 0) |
| `--wish food\|drink\|play\|clean\|meds` | the real thought bubble with that wish's picture (the species' food, or a 40 px wish icon) |
| `--idle POSE` | play an idle look / tic by pose name (unknown names are ignored) |
| `--date M-D` | the date the firmware would read from the clock: shows that day's season / special-day decor and greeting |
| `--birthday M-D`, `--child NAME`, `--lang nl\|en` | the birthday (set before `--date`), the name for the birthday banner, the UI language |
| `--in-ram 0\|1` | copy the RAM tier into a 72,000 B arena (default 1), or draw everything from the const data |
| `--scale S` | PNG upscale (default 3) |
| `--aa 0\|1` | bilinear scaling of scaled parts |
| `--bench` | redraw the pet box every frame and print ms/frame (Mac numbers: only ratios mean anything) |

- **Exit status:** 0 ok; 1 if the attach or the PNG write failed; 2 for an unknown flag, emotion or species.
- **Check stdout for `[rig] arena too small`:** the rig then draws that species from flash (the RAM tier passed `arena_bytes` or the rig's 16 RAM-part limit, `PetRig::MAX_RAM_PARTS`).
- **Look at the PNGs.** Open them, or Read them as an agent; the exit status only proves the sim ran.
- **AddressSanitizer build** (checks the arena copy):

  ```sh
  cmake -S tools/sim -B /tmp/sim-asan -DSIM_ASAN=ON -DCMAKE_BUILD_TYPE=Debug && cmake --build /tmp/sim-asan -j
  ```

## Configuration (`.env`, a developer seed)

The pet's Wi-Fi, location and name are set by the grown-up in setup mode (the phone page), not at
build time. A gitignored `.env` is only a **developer seed**, injected as `SEED_*` build flags by
`tools/load_env.py`:

```ini
WIFI_SSID="Your Network"
WIFI_PW="your-password"
LAT=50.85
LON=4.35
TZ=CET-1CEST,M3.5.0,M10.5.0/3
# optional: CHILD_NAME=Chloe  BIRTHDAY=2015-06-21  LANG=nl
SETUP_SKIP=1
```

- With `SETUP_SKIP=1` and no stored settings, the firmware writes the seed as complete settings and
  boots straight into the pet. Without it, a fresh board opens first-time setup.
- A factory reset on a `SETUP_SKIP` dev build re-seeds on the next boot. To rehearse the real flow use the gift build.
- `env:gift` ignores `.env` entirely (the build log says so), so no credentials end up in the binary.
- Gifting: `bun erase` (whole flash, NVS included), then `bun upload:gift`. The device opens first-time setup with empty fields.
- NVS is **not encrypted**: the stored Wi-Fi password is readable from a flash dump.
- **BOOT button (GPIO0)**, read only after boot: hold 3 s and release = grown-ups' settings (pet mode); hold 10 s =
  the erase screen, then hold the red button 3 s = factory reset (`nvs_flash_erase()` + restart; settings, pets and
  progress). Never hold BOOT while switching on or pressing EN: that enters the ROM download mode (a normal restart fixes it).
- **Birthday and seasons:** the birthday and the child's name are entered in setup mode and read through
  `settings::birthday()` / `settings::childName()` (`CARE_BIRTHDAY_MONTH/DAY` in `include/care_config.h` is only
  the fallback, 0 = none by default: without a stored birthday there is no birthday decor). Seasons, Halloween, Christmas and the birthday decor come from the
  clock, so a boot **without Wi-Fi shows none** (the date is unknown). With `-DDEBUG_KEYS`, serial `J` cycles
  date overrides; in the simulator use `--date M-D [--birthday M-D --child NAME]`.
- The settings page has the same factory reset (type WISSEN/ERASE) in settings mode.

## Art pipeline

Source art is **transparent-background**, in per-species folders:

```
img/<species>/*.png          poses (one canvas size per animal) -> parts, via tools/parts/<species>.toml
img/<species>/objects/*.png  props: food (40 px), snack (32 px), beach_ball (80 px), dream1..N (64 px)
```

`bun run cleanart <species>` (`tools/clean_art.py`) comes first: it floods the background from the border (including ChatGPT's fake checkerboard), aligns the body poses to a reference, backs the originals up to `img/<species>/.backups/` (`bun run cleanart:revert <species>` restores them), and pads frames to a common size. Re-run it after adding a pose. Then `bun run cutparts <species>` turns the clean poses into compiled-in parts and props.

Draw new art to [`part-friendly-art.md`](./part-friendly-art.md): one canvas for every pose, pupils with room to travel, a clear chin/neck line, separable ears and tail, at most 16 flat colours.

### Cut parts (rig species)

Every animal is drawn by the pet rig (`src/rig/`) from separate parts, cut from its `img/<species>/` poses and **compiled into the firmware** as `const` LVGL RGB565A8 images in flash.

```sh
bun run cutparts panda                      # cut + write src/art/panda_parts.{c,h} and previews
bun run cutparts panda --dry-run            # print the table only
bun run cutparts panda --register kick1     # print how a pose aligns to the reference
bun run cutparts all                        # every tools/parts/*.toml, then the grand total vs the app budget
cp tools/parts/panda.toml /tmp/x.toml && bun run cutparts panda --config /tmp/x.toml --dry-run   # try a scratch copy
```

- **Writes:**
  - `src/art/<species>_parts.{c,h}`: the generated `const PartSet <SPECIES>_PARTSET` plus the image data. Never edit these by hand; commit them.
  - `src/art/<species>_props.{c,h}` when the config has `[[prop]]` entries: one `const lv_image_dsc_t <SPECIES>_PROP_<ROLE>` per prop, plus `<SPECIES>_PROP_DREAMS[]` / `<SPECIES>_PROP_DREAM_N`. Unreferenced props are dropped by the linker, so they cost no flash until a descriptor uses them. The firmware sizes are food 40, snack 32, ball 80 (copied into the 80×80 ball buffer), dreams 64.
  - `img/<species>/.parts/`: one preview PNG per part, plus `_recomposite.png` (the parts put back together, resting appendages included) next to `_reference.png` (the voted `happy`). Also `_bob.png` (the rest pose with the head 2 px up, for a `line`/`neck` split or resting appendages), `_tic.png` (every appendage at its tic offset), and `prop_<role>.png` (4x). This folder is gitignored.
- **Prints:**
  - each pose's alignment to the reference (shift, scale and a % score);
  - per part: its rectangle, bytes and tier (RAM or flash);
  - the RAM-tier total against the arena, the pupil look ranges, the feet and neck anchors, and the recomposite pixel diff;
  - per appendage: at rest or tic only, and its tic offset with the overlap it was measured at;
  - per prop: its size and bytes;
  - with `all`: per species RAM tier, parts, props and flash, the grand total, and the share of `APP_BUDGET`. `APP_BUDGET` is the app partition (from `platformio.ini`'s `board_build.partitions`) minus the firmware without art (`.pio/build/esp32dev/firmware.bin` minus the part sets and props the species descriptors link). Over 85% prints a warning. Without a build it falls back to the whole app partition.
- **Fails, writing nothing,** when:
  - a base role is missing (body, head, pupil L/R, closed L/R, mouth_smile, mouth_open);
  - a selector finds no pixels;
  - the RAM-tier parts exceed `arena_bytes`.
- **Deterministic:** a re-run on unchanged art leaves the generated files byte-identical.
- After a re-cut, `bun compile` / `bun upload` (or rebuild the simulator).

**The cut config** is `tools/parts/<species>.toml`. See `tools/parts/panda.toml` for a commented example.

| Key | Meaning |
|---|---|
| `species`, `reference` | species name; the pose every other pose is aligned to and the base is cut from (`happy`) |
| `target_h`, `source_h` | grown-up height in device px, and the reference height it maps from (default: the reference's opaque rows) |
| `arena_bytes` | RAM-tier budget (the 72,000 B pose buffer). RAM parts count padded to 4 B, as the rig copies them |
| `palette_sources` | poses whose colours make the palette every part snaps to. Default: every pose used |
| `palette_extra` | poses that only ADD the colours they bring (each judged on its own pixel count, so a small sweat drop or a book isn't drowned out); the base palette keeps its colours |
| `box_feet` | where the feet stand inside the species' footprint box (geom w×h, device px). Default: bottom-centre |
| `diff_tol` | how far apart two palette colours must be to count as "different" for `region`/`overlay` (sum of \|dR\|+\|dG\|+\|dB\|, default 48) |
| `sources` | a table renaming pose names to files, e.g. `[sources]` `closed = "blink2"`: every `source`, `tic_source`, `reference` and palette entry named `closed` loads `img/<species>/blink2.png` |
| `register` | a table fixing a pose's alignment instead of the head-window search: `[register]` `sleepy = [dx, dy]` (or `[scale, dx, dy]`), source px. For a pose whose head is drawn elsewhere (the duck's slumped sleepy head under its cap); the cut prints it as "fixed by [register]" |
| `canvas_pad` | `[right, bottom]` transparent px added to every pose before cutting, so a registered pose that reaches past the reference canvas (the giraffe's kick2 leg) isn't clipped. Right/bottom only, so every coordinate in the config stays valid |
| `leanPx` | head lean toward the gaze, ±px (default 0 = the rig's 2). Raise it (e.g. 3) for animals whose pupils barely move (flamingo, giraffe) |
| `sick` | `"overlay"` (default: the `sick_face` part shows) or `"recolor"`: Sick tints the body, head and appendage slots with `sick_colour` (RGB, default `[96, 200, 72]`) at `sick_opa` (1..255, default 90 ≈ 35%). Written to `PartSet.sickRecolor` |
| `[base]` | head/body split on the reference. `split` picks how (below). For `outline` (the default): `face_seed`, `face_select`, `outline_select`, `ring_px`, `ears_max_y`, `shoulder_y`, `body_top_y`, `neck_top_y`, `neck_inset`, `neck_colour`, `outline_colour` |
| `[base]` `split = "line"` | one-blob animals (groundhog, duck): `line = [[x, y], ...]`, a polyline in source px (held flat past its ends); opaque pixels above it are head. `overlap_px` (device px, default 3): the body continues that far up behind the head, each body column's top pixel repeated, so a bob never shows a gap. Optional `overlap_colour` (RGB) recolours the band's inside; the band's left/right edge pixels keep the repeated outline. Optional `face_seed`/`face_select` make the `face` mask (default: the filled head) |
| `[base]` `split = "neck"` | long necks (giraffe, flamingo): head = every opaque pixel above the narrowest silhouette row inside `neck_box = [x0, y0, x1, y1]` (topmost on a tie), or above `neck_y` if given. The neck stays in the body and continues `overlap_px` up under the jaw like `line`. `body_boxes = [[...]]` force pixels above the cut to the body |
| `[[base.paint]]` | a feature painted out of the head: `mask`, `dilate`, `clip`, `colour` (RGB or `"patch"`) |
| `[masks.<name>]` | a helper mask (not a part), same keys as a `feature` part. `face` is built in |
| `[patch_colour]` | which masks give the eye-patch colour (`masks`, `exclude`, `exclude_dilate`) |
| `[[part]]` | one part: `role` (a `PartRole` from `src/rig/part_role.h`, lower case), `method`, `source`, `ram`, optional `attach` (`head`/`body`) and `nudge = [dx, dy]` |
| `[[prop]]` | one prop: `role` (`food`, `snack`, `ball` or `dream1`..`dream9`), `source` (a file stem in `img/<species>/objects/`; default the role, `beach_ball` for `ball`), `size` (px, or `[w, h]`: the uncropped output box), optional `margin` (px kept clear, default 2) and `keep_largest`. The firmware sizes are food 40, snack 32, ball 80 (copied into the 80×80 ball buffer), dreams 64. `tools/pixel_props.py` draws the snacks and the giraffe's acacia in code (`--preview out.png` to look) |

Part methods:
- **`base`** makes `body` and `head` from the reference pose.
- **`feature`** makes one connected feature. It takes the source pixels inside `box` (and inside the `within` mask, grown by `within_dilate`) that match `select`, floods them from a `seed` pixel, and optionally fills holes (`fill_holes`).
- **`variant_body`** makes the body of another pose (e.g. a kick): its opaque pixels minus the reference head, plus the base split's neck fill and shoulder outline (so a head bob mid-kick shows no gap). The cut writes `.parts/_<role>_bob.png`: that body under the base head bobbed 2 px up.
- **`region`** makes a drawn-in eye set: the source inside the `within` mask grown by `within_dilate` (∩ `box`), plus whatever differs from the reference inside the `extra` boxes (e.g. a worried brow), minus `exclude` boxes. It covers the base eye patch completely, so the head's painted-out patch never shows through.
- **`overlay`** makes what a pose adds over the reference (sweat, sick tint, dirt, a fly, a book, sleep gear, a tail): the pixels that differ from the reference inside `box` (and `within`), minus `exclude` boxes, plus everything opaque inside `solid` boxes. Blobs without a `min_thick`×`min_thick` square (default 2: the 1-px slivers where two poses' outlines differ) or under `min_blob` px (default 3) are dropped; `keep_largest` keeps one blob. `attach` defaults to `head`.
- **`appendage`** makes an ear, a head crest or a tail (roles `ear_l`, `ear_r`, `crest`, `tail`, `tail_alt`): the source's opaque pixels inside `box`, minus `exclude` boxes, optionally ∩ `select` and flooded from `seed`; one blob unless `keep_largest = false`. `attach` defaults to `head` (use `body` for a tail).
  - **Cut from the reference** (no `source`, or `source` = the reference): the part is drawn **at rest** (`PartDef.atRest`) and is taken out of its parent (head or body). The parent keeps `join_px` device px (default 3) of the cut so a moved appendage never shows a hole: `join_fill = "source"` (default) keeps the appendage's own pixels there, so the rest pose is unchanged; `"parent"` grows the parent's neighbouring colours into it instead.
  - **Cut from another pose** (e.g. a crest that only shows in `ears_up`, or the `tail_left` tail as `tail_alt`): only what that pose adds over the reference (`diff = false` takes every opaque pixel in the box); `min_thick`/`min_blob` as for `overlay`. It is shown only by its tic.
  - **Tic offset:** `tic_source` (e.g. `ears_up`) measures where the appendage sits in that pose: the shift (±10 device px) with the best overlap against what the pose has near the box outside the resting head and body. Under 30% overlap it stays (0, 0) (the rig then lifts ears 2 px / flicks a tail 2 px). `tic = [dx, dy]` sets it by hand. Written to `PartDef.ticDx/ticDy`.
- Differences are judged after the downscale, between palette colours more than `diff_tol` apart, so near-twin colours don't count.
- Props use the same majority-vote downscale with **their own** palette (the parts palette is untouched), hard alpha, centred in the uncropped box.

How the rig uses the appendage parts (`src/rig/pet_rig.cpp`):
- **Ear tic** (`ears_up` then `ears_down`): resting ears and crest move to their tic offset and settle back; a tic-only crest shows meanwhile. A set with no ears or crest does the small head hop instead.
- **Tail tic** (`tail_left`): shows `tail_alt` in place of `tail` if the set has it; else a resting tail flicks by its tic offset; else a tic-only `tail` (the panda's `tail_left` overlay) shows. A kick body carries its own tail, so a resting or alternative tail hides during the kick.
- Draw order, back to front: tail, body, …, ears, crest, head. Sick with `sickRecolor` tints the tail, body, ear, crest and head slots.

Notes on the coordinates and selectors:
- Boxes, seeds and y-lines are **source px on the reference canvas**. That works because every pose is registered (aligned) to the reference first:
  - **same canvas:** an integer translation found by FFT cross-correlation of the head window (silhouette plus dark features);
  - **another canvas** (the 1254x1254 `kick*` poses): a scale search, then the translation.
- `nudge` is in **device px**. Use it when the drawing itself differs, not the alignment. For example, the panda's open mouth comes from `excited`, whose nose is drawn higher than `happy`'s, so it is nudged down 4 px.
- Selectors are numpy expressions over the registered source: `R`, `G`, `B`, `A` (0..255) and `L` (the mean of R, G, B), combined with `&`, `|`, `~` and comparisons. Example: `"(L < 100) | (G < 165)"`.

## Adding an animal

Data + art only — no engine changes. Full human steps: the **Adding an animal** section in the top-level [README](../README.md#adding-an-animal). Using an AI agent: [`adding-an-animal-agent.md`](adding-an-animal-agent.md) (the playbook — encodes invariants, the food+biome rule, and the ask-the-human-for-a-name step). Flow: drop `img/<name>/` art (see [`part-friendly-art.md`](part-friendly-art.md)) → `bun run cleanart <name>` (bg-remove + align; re-runnable after adding one pose) → copy the nearest `tools/parts/<sp>.toml` to `tools/parts/<name>.toml` → `bun run cutparts <name>` → `bun run sim:shots <name>` (look at the PNGs) → add `src/species/<name>.cpp` (copy `panda.cpp`; give it its own food + biome) → register in `registry.cpp` → `bun native && bun compile` → `bun upload`.

## Testing

- **The pure core is the tested surface** — Unity tests (`test/test_*`: pet, sky, care, life, text, the rig's expression table, …) cover decay/clamp/poop/emotion/night/load, the solar/phase math and more. They run on `native` (no hardware includes) — keep it that way.
- **The rig and the generated parts are look-checked on the desktop simulator** (`bun run sim:shots`), no board needed.
- `render`/`anim`/`species`/`io`/`main` are hardware-bound; verify by flashing + watching the device and the serial traces (`[daynight]`, `[save]`, `[swap]`, `[rig]`, `[heap]`).
- The Epic 1 behavior-neutral A/B baseline lives in `openspec/changes/archive/2026-07-01-swappable-animals/baseline.md` — a good on-device checklist after render changes.

## Conventions

- One-way layer deps: `main → {render, anim, species, core} → hardware`. `core`/`species` are hardware-free.
- Everything species-specific (paths, geometry, anchors, palette, anims, food) lives **only** in the `Species` descriptor — no giraffe-isms in render/anim/main.
- LVGL is the only renderer: only the flush in `render/display.cpp` writes to the panel. The scene is an object tree created once at boot (`ui::buildScene`, `anim::buildForeground`, `ui::buildControls`); afterwards objects are only moved/shown/hidden/invalidated.
- Custom draw callbacks use the `draw::` helpers (`render/draw.h`), which cull against the clip area — keep procedural art cheap.
- Heap is tight (no PSRAM): no per-frame or per-animation big mallocs. Watch the `[heap]` serial lines; an LVGL assert logs `[lv-assert]` and restarts.
- Constants are `static constexpr`/`static const` with an inline rationale; comments explain **why**.

## Debug builds

`PLATFORMIO_BUILD_FLAGS=-DDEBUG_KEYS bun upload` adds single-key serial commands (`bun monitor`). This
list is the one home for them; the handler is the `#ifdef DEBUG_KEYS` block in `src/main.cpp` `loop()`.
Any key except `Z`, `i` and `l` counts as idle activity. Keep on-device captures short (minutes):
compress the schedule with the flags below instead of waiting real hours.

| Area | Keys |
|---|---|
| Clock and care | `F` +1 h · `D` / `N` force day / night · `S` force school (toggle) · `M` school/night at 10:00 (toggle) · `V` cycle a school holiday (covers today / ended yesterday / none) · `K` 8 h catch-up · `b` tuck in · `H` call home · `m` medicine · `x` snack · `f` meal · `d` drink · `p` play · `k` kick · `c` bath (toggle) · `o` poop to the cap · `i` state + clock (known/unknown, local time, last sync, last check) |
| Look and effects | `e` cycle a forced emotion · `a` hide/show the pet (away) · `w` 10 s synthetic finger sweep · `Q` the tap hop · `q` heart burst · `y` picture bubble · `n` four banners at once · `z` next thought bubble now · `J` cycle a date override (needs a synced clock) · `L` NL/EN |
| Life | `g` +1 life day · `l` life counters / style / rate / nap · `r` cycle a forced style flourish · `E` reset life (panda = egg, others unstarted) and restart (with the erase screen open, `E` completes its 3 s hold instead) · `W` egg warmth 99 · `u` egg +25 warmth · `7` start a pending party without a touch · `8` accept the keypad's default name |
| Play | `v` catch round (a synthetic finger sweeps it) · `j` memory game, auto-solved · `t` grant all seven tricks and perform the next · `R` a counted BOOK read (gap ignored) |
| Swap and picker | `s` next species · `P` open the picker · `B` close it |
| Power | `Z` next idle stage now (doze > dim > dark) · `!` `abort()` (inside the night window it must boot dark) |
| Settings | `T` virtual BOOT down/up · `Y` confirm the settings prompt · `C` cancel it · `O` the settings confirm (as a 3 s gear hold) · `G` restart into settings · `U` restart into first-time setup · `X` forget the settings and restart (a dev build re-seeds from `.env`; never leave a board with `complete=0`) |
| Profiling | `0` frame profiler on/off · `9` object-tree dump · `6` invalidation probe · `1` decor off · `2` / `3` / `4` toggle scenery / HUD / action bar · `h` heap line |

Setup mode has its own keys (`src/setup/setup_mode.cpp`): `E` / `N` language, `n` next, `r` rescan,
`z` portal dry run, `c` / `x` Wi-Fi check with the right / a wrong password, `f` fix Wi-Fi, `o` continue offline, `h` heap.

Serial lines worth watching: `[rig]` (frame time every 3 s, the pet's own draw ms, `[rig] head anchor`,
`[rig] idle <pose>`), `[power]`, `[care]`, `[daynight]`, `[save]`, `[swap]`, `[life]`, `[play]`, `[heap]`.

Build flags (add to `PLATFORMIO_BUILD_FLAGS`, e.g. `"-DDEBUG_KEYS -DPOWER_NO_SLEEP"`):

| Flag | Effect |
|---|---|
| `-DPOWER_NO_SLEEP` | the power chain stops at Dimmed (never dark). Serial input cannot wake light sleep, so use it with `DEBUG_KEYS` for long serial sessions. (Not `NO_SLEEP`: ESP-IDF's `rtc.h` has an enum of that name.) |
| `-DPOWER_TEST_TIMER_MS=N` | a silent timer wake at least every N ms while dark (unattended checks of the dark path) |
| `-DSCHEDULE_FROM_BUILD` | the `-DCARE_*` times (bedtime, wake, school days/start/end) win over the stored settings, to shift the schedule a few minutes ahead without the portal (`[power] edge ...`, `[power] timer Ns (edge)`) |
| `-DTIME_CHECK_MIN=M` | moves the nightly time check (with `SCHEDULE_FROM_BUILD`, inside the shifted night) |
| `-DPOWER_TEST_NTP_FAIL` | skips the Wi-Fi join on the quiet boots (nightly check, clock retry): the router-off stand-in |
| `-DPOWER_TEST_CLOCK_RETRY_MS=N` | the first clock retry N ms after boot (then doubling, cap 8 h) |
| `-DDEBUG_OFFLINE` | skips Wi-Fi (the offline nap comes after 20 s) |
| `-DLIFE_DEMO` | a life day lasts 3 minutes (see below) |

`bun run serial:capture --boot "t:0.3"` presses BOOT through DTR, which wakes a dark board.

## Life stages: testing growth

- Serial `g` (needs `-DDEBUG_KEYS`) adds one life day to the active animal; the stage rises and a party is pending until the pet is home, awake and touched.
- `-DLIFE_DEMO` (`PLATFORMIO_BUILD_FLAGS="-DDEBUG_KEYS -DLIFE_DEMO" bun upload`) makes a day last 3 minutes by ignoring the calendar and counting each real minute as 480 awake minutes: baby, kid, teen, grown-up in about 20 minutes, with `[life] stage` lines.
- Simulator: `bun run sim -- --shot x.png --stage 1..4 [--gift 1|2|4|8|16|32]` shows each stage's size and a worn accessory.
