# Adding an animal — AI-agent playbook

A step-by-step contract for an **AI coding agent** (Claude Code, Cursor, etc.) asked to
"add an animal" to ImagiGotchi. Follow it top to bottom. It encodes the architecture's hard
rules so you don't relearn them the painful way. The README has the human-facing version; this
file is the one to load into an agent's context.

Every animal is drawn by the **pet rig** from parts cut out of its pose PNGs by
`tools/cut_parts.py`, and its props (food, snack, ball, daydream objects) are compiled into the firmware.
There is no filesystem, sprite decode or `data/` folder: `bun upload` ships everything.

**Golden rule: an animal is _data + art_. You add art, ONE cut config (`tools/parts/<name>.toml`)
and ONE `.cpp` descriptor, and register it. You do NOT touch the render / anim / core / hardware layers.** If a task seems to need an engine change,
stop and surface that — it means the descriptor model is missing something, and that's a design
decision for the maintainer, not a silent edit.

Every animal MUST define **its own food** and **its own environment (biome)** — never ship an
animal that borrows another's world or falls back to the generic drawn apple. (This is a project
rule, not an engine limit: the engine _allows_ `food = nullptr`, but we don't.)

---

## 0. Preconditions — what to gather before writing code

Read these first (they are the source of truth; this playbook can drift):

- `src/species/species.h` — the `Species` / `AnimSpec` / `Biome` / `FoodItem` structs. Field order
  and types here win over any example below.
- `src/species/panda.cpp` (round head, kick, no trees) and `src/species/giraffe.cpp` (tree hook,
  the other anatomy) — reference descriptors.
- `docs/part-friendly-art.md` — what art cuts cleanly into parts, and why.
- `docs/development-guide.md` → "Cut parts" — every key of the cut config.
- `docs/architecture.md` §6 "Key invariants" — the rules that freeze the device if broken.

Confirm the art state:

```bash
ls img/<name>/              # source poses (transparent PNGs); img/<name>/objects/ for props
ls tools/parts/<name>.toml  # the cut config
ls src/art/<name>_parts.c   # the generated parts (committed)
```

- All three present → art is done; go straight to the descriptor (Step 4).
- `img/<name>/` only → clean it (Step 2) and write the cut config (Step 3).
- Nothing → art must be generated first (Step 1). Art generation is usually **the maintainer's lane**
  (ChatGPT + hand-tuning); don't fabricate PNGs. Flag it and continue with everything you _can_ do.

**Then get the name.** Two identifiers, both required (see the descriptor table): the internal
`name` (lowercase, = the `img/<name>/` folder, e.g. `cheetah`) and the `displayName` — the pet's
**given name** shown in the picker (e.g. giraffe→`george`, flamingo→`frances`, cheetah→`spot`,
lowercase to match). **Ask the human for the given name — do NOT invent one.** It's a personal
choice, not a derivable value; guessing it is the one step that reliably gets redone.

---

## 1. Art (usually human-run) — generate the pose set

Prompt lives in `docs/PET_PROMPT.md`: fill its two `{{...}}` slots (animal + look), paste into
ChatGPT, save the poses into `img/<name>/` (props under `img/<name>/objects/`). The prompt already
asks for the part-friendly rules in `docs/part-friendly-art.md`: **one canvas size for every pose
(kicks included)**, pupils centred with room to travel, a clear chin/neck line, separate ears and
tail, at most 16 flat colours.

Poses the cut reads: `happy blink excited happy3 sad hungry thirsty bored reading sleepy sick dirty`
(+ `ears_up`, `tail_left` if the animal has ears/crest/tail, + `kick1`, `kick2` for `CAP_KICK`).
`happy2` and `ears_down` are optional. **No `dead`, no `icon`.** Props in `objects/`: `food`, `snack`,
`beach_ball` (only with `CAP_KICK`), optional `dream1` … `dreamN` (food 40×40, snack 32×32, ball
80×80, dreams 64×64 on the device).

A single-frame blink is fine — the engine is variable-length. Never hardcode "3 frames".

`sleepy` is the **night-sleep** pose (the only time it's shown — `Emotion::Sleepy` is night-only,
drawn with rising Z's). Draw it **fully asleep, eyes closed** — not merely drowsy — or the animal
looks awake while it "sleeps".

## 2. Clean the art

```bash
bun run cleanart <name>   # bg-remove + align frames; originals -> img/<name>/.backups/
```

Revert a bad clean with `bun run cleanart:revert <name>`. Check that every pose is transparent
(no baked-in checkerboard) and on one canvas size; `cleanart` pads frames to a common size. Re-run
it after adding a pose.

## 3. Cut config + cut — `tools/parts/<name>.toml`

Copy the toml with the **nearest anatomy**, then edit its boxes (source px on `img/<name>/happy.png`):

| Anatomy | Copy | `[base] split` |
|---|---|---|
| round head, ring outline closes around the face | `panda.toml` / `cheetah.toml` | `outline` |
| long neck | `giraffe.toml` / `flamingo.toml` | `neck` (`neck_box`) |
| one blob, no neck | `duck.toml` / `groundhog.toml` | `line` (polyline under the chin) |

```bash
bun run cutparts <name> --dry-run   # table only: per part rect, bytes, tier; the RAM-tier total vs the arena
bun run cutparts <name>             # writes src/art/<name>_parts.{c,h}, <name>_props.{c,h}, img/<name>/.parts/*.png
```

Look at the previews in `img/<name>/.parts/` (`_recomposite.png` next to `_reference.png`,
`_bob.png`, `_tic.png`) — the exit status only proves the tool ran. It fails, writing nothing,
when a base role is missing, a selector finds nothing, or the RAM-tier parts exceed the 72,000 B
arena. The config needs `[[prop]]` entries for `food` (40), `snack` (32), `ball` (80, if it
kicks) and `dream1..N` (64).

Then **look-check on the desktop simulator** (no board needed):

```bash
bun run sim:shots <name>    # emotion/gaze/blink/baby/kick/... PNGs -> tools/sim/shots/<name>/
bun run sim -- --species <name> --shot out.png --emotion sad
```

The simulator lists a species from a row in `tools/sim/app.cpp` (an `#ifdef SIM_HAVE_<NAME>`
include of `art/<name>_parts.h` and a table row with its `geom` and biome sky colours): add it.

## 4. Descriptor — `src/species/<name>.cpp`

Copy `panda.cpp` (food + kick) or `giraffe.cpp` (tree hook) and edit values. `extern const Species`
for external linkage. Fill every field:

| Field | What it is | How to pick it |
|---|---|---|
| `name` | lowercase internal id + registry key + `img/` folder + save id | must equal the `img/<name>/` folder name |
| `displayName` | the pet's given name in the picker | **ASK the human — never invent it** (see Step 0). e.g. `"frances"`, lowercase; separate from `name` |
| `geom` | `{ w, h, x, y, horizonY }` — footprint + screen placement | reuse `{150,160,85,34,165}`; the cut's `box_feet` stands the feet inside it |
| `anchors` | mouth / food-drop / sleep-Z / daydream screen points | copy the reference, then **refine on device** — these are visual (the rig derives the live ones from the head; these are the fallback) |
| `caps` | OR of `Capability` flags for signature moves | only flags whose **art + code** exist: `CAP_KICK` needs `kick1`/`kick2` parts and the `ball` prop. Omit → that code never runs |
| `anims` | `&<X>_ANIMS` (idle rotation + tics) | frame lists are pose-name arrays the rig plays (`happy2`, `happy3`, `blink`, `ears_up`/`ears_down`, `tail_left`); sizes are per-species |
| `biome` | `&<X>_BIOME` — REQUIRED, see below | build a real world, don't borrow one |
| `food` | `&<X>_FOOD` — REQUIRED, see below | define one even if the art lands later |
| `snack` | `&<X>_SNACK` — REQUIRED, see below | a treat that is NOT the meal (32×32) |
| `ball` | `&<X>_PROP_BALL`, or `nullptr` | the kick ball from `src/art/<name>_props.h`; `nullptr` = the kick plays without a ball |
| `dreams`, `dreamN` | `<X>_PROP_DREAMS`, `<X>_PROP_DREAM_N` | from `src/art/<name>_props.h`; `nullptr, 0` = no daydreams |
| `parts` | `&<X>_PARTSET` | `extern "C" const PartSet <X>_PARTSET;` — REQUIRED (non-null) |
| `egg` | `EGG_<X>` | an `EggLook` (base colour, mark colour, `EggPattern`) added to `src/species/egg_looks.h`; the animal starts as this egg (hatch-and-grow) |

### Food (required)

```cpp
static const FoodItem <X>_FOOD = { &<X>_PROP_FOOD, 40, 40 };   // the compiled-in prop, w, h
```

Pick a thematic food (flamingo → shrimp; that's why they're pink). It is a const image in flash
cut from `img/<name>/objects/food.png` (the `food` `[[prop]]`). With no art yet, set
`img = nullptr`: the eat animation safely draws nothing, no crash. So you can commit the
descriptor before the art exists; just flag the gap.

### Snack (required)

```cpp
static const FoodItem <X>_SNACK = { &<X>_PROP_SNACK, 32, 32 };   // the treat: smaller, never the meal
```

The SNACK button (and the `x` debug key) drops this, the FEED button drops the food, so they must
look different at a glance: panda apple (meal bamboo), groundhog strawberry (clover), giraffe carrot
(acacia), flamingo watermelon (shrimp), cheetah fish (steak), duck corn (bread). Cut from
`img/<name>/objects/snack.png` (the `snack` `[[prop]]`, size 32). The six shipped snacks (and the
giraffe's acacia) are drawn in code by `tools/pixel_props.py`: add a function there and run
`.venv/bin/python tools/pixel_props.py` (`--preview out.png` to look), or generate the art like the
food. Drawn art must fill the prop box minus the 2 px margin exactly (28 px for a snack, 36 for a
food), so the cut downscales by a whole number and keeps every pixel.

### Daydream objects (optional)

While idle + content, the pet floats a thought bubble that cycles through `dreamN` wish-objects —
one per thing the animal daydreams about (a heart, a butterfly, the sun). Source PNGs go in
`img/<name>/objects/dream1.png` … `dreamN.png`, with a `[[prop]]` each (64×64) in the cut config;
the cut writes `<X>_PROP_DREAMS[]` and `<X>_PROP_DREAM_N`. Pass `nullptr, 0` to opt out (no
bubble). The bubble draws the object straight from flash. Wishes are **happy things only**: never
prey, never a hurt or X-eyed creature (the pet never dies; it is made for children).
**A daydream never looks like food, a drink, a ball, soap or medicine.** The same thought bubble
shows the pet's real wishes (its own food, a drink glass, a ball, soap, medicine), so a daydream
that looks like one would read as a wish. Pick other happy things (a heart, a butterfly, the sun,
a medal, a flower). The dream numbers need not be consecutive. The cheetah's (sun, medal) and the
duck's (water lily) are drawn by `tools/pixel_props.py`.

### Biome (required)

```cpp
static const Blade   <X>_GRASS[] = { {x,y,h,amp,color565}, ... };  // props stay clear of pet box x 85..235
static const Star    <X>_STARS[] = { {x,y}, ... };
static const Firefly <X>_FF[]    = { {x,y}, ... };
static const Biome <X>_BIOME = {
  { /*NIGHT*/{sky,ground}, DAWN, SUNRISE, MORNING, DAY, AFTERNOON, SUNSET, DUSK },  // 8 phases, RGB565
  <X>_GRASS, N, <X>_STARS, N,
  nullptr, 0, nullptr,     // trees: {array, N, drawHook} — null hook => no trees
  <X>_FF, N,
};
```

- Palette is 8 `{sky, ground}` pairs indexed `NIGHT..DUSK`. Give the world a distinct identity
  (savanna = tan ground; meadow = green; lagoon = turquoise water + pink skies). RGB565 values are
  hard to eyeball — expect to **tune on device**.
- Trees are a **draw hook**, not data: `typedef void (*TreeDrawFn)(DrawCtx& dc, int x, int baseY);`
  (`species.h`). Acacia lives in `ui.cpp` as `drawAcaciaTree` — copy it. Draw only with the
  `draw::` helpers from `src/render/draw.h` (`fillRect`/`fillCircle`/`fillEllipse`/`fillTriangle`/
  `line`/`pixel`; screen coords, RGB565, `dc` passed through) — species code never includes LVGL.
  Every helper culls against the clip area, but a custom draw runs once per redraw chunk, so keep
  it cheap (few primitives). A new tree shape is the ONE case that needs a render-layer function.
  Prefer `nullptr` (no trees) unless a tree is core to the animal's world; if you add a hook,
  that's a flagged render-layer change, not a silent one.
- Keep every prop out of the pet box (x `85..235`) so it never fights the pet.


## 5. Register — `src/species/registry.cpp`

```cpp
extern const Species FLAMINGO;                                   // add the extern
static const Species* const SPECIES[] = { /* ...existing... */, &FLAMINGO };  // append the pointer (slots are append-only: saves index by slot)
```

That's it — the picker, save system, and swap logic read the array. The picker tile is drawn from
the part set's head (`rig/face_icon`), so there is no icon to make. The parts arena is a fixed
72,000 B and the cut tool guarantees the RAM tier fits, so a bigger animal needs no other change.

## 6. Verify — gates in order

```bash
bun native             # hardware-free tests (pet, sky, rig expressions, ...) — must stay green
bun compile            # REQUIRED: native does NOT compile the descriptors; this catches C++ errors + link
bun run cutparts all   # the grand flash total vs the app budget (warns above 85%)
```

Then hand off to the maintainer for the on-device gate (only the maintainer has the hardware):

```bash
bun upload     # firmware + all compiled-in art (there is no separate sprite flash)
```

On device: hold **BOOK** → the new tile appears in the picker → select it → watch idle, blink,
eye-follow, ears, tail, eat, sleep, day/night. Serial traces `[daynight]` `[save]` `[swap]` `[rig]`
`[heap]`. Anchors and palette are the two things you'll almost always tweak here.

---

## Invariants that bite (do not relearn these)

- **Nothing species-specific outside the `Species` descriptor** (and its cut config). No
  paths/geometry/palette/food in render or engine code.
- **No direct panel draws.** Everything on screen is an LVGL object or a custom-draw callback
  (`draw::` helpers, which cull against the clip area). Never write to the panel.
- **Every animal has its own food and biome.** `food->img == nullptr` draws nothing, but we ship one.
- **One pet writer per frame**, priority `kick > tic > emotion`, always through `anim/pet_view`.
  Foreground effects (eat/sleep/food) are separate LVGL objects in front of the pet and never touch
  its parts.
- **Never edit `src/art/*` by hand** — they are generated by `bun run cutparts`; fix the toml or the
  art and re-cut. Commit the generated files.
- **The RAM tier must fit the 72,000 B arena** (`arena_bytes`); the cut tool refuses otherwise. The
  arena is allocated once at boot and never reallocated.
- **Species swap is latched, applied only at the top of `loop()`** — atomic, no frame straddles two
  species.
- **Heap is tight (no PSRAM):** no per-frame big mallocs. Everything animal-specific is const flash
  data apart from the arena and the 80×80 kick-ball buffer.

## Worked example: the flamingo ("frances")

`src/species/flamingo.cpp` + `tools/parts/flamingo.toml` are the reference for a `neck` split with a
tiny face: 150×160 footprint; 3-frame idle + single-frame blink; `CAP_KICK` (one-leg kick, no
kite); its own `FL_FOOD` (shrimp) and its own `LAGOON` biome (turquoise water, flamingo-pink
sunrise/sunset, teal reeds, no trees); `leanPx = 3` so the head lean carries the gaze its ~3 px
pupils cannot. For a round head, read `panda.toml`; for one blob with a beak, `duck.toml`.
