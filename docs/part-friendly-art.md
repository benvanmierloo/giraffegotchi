# Part-friendly art — a template for new (or re-drawn) animals

Every animal is drawn by the pet rig (`src/rig/`) from **parts** that `tools/cut_parts.py` cuts out
of its pose PNGs (`img/<name>/*.png`). The cut reads the poses; the rig then moves the parts: eyes
follow the finger, the head leans and breathes, the mouth opens on touch, the eyes blink.

None of this needs special art. All six shipped animals were cut from poses drawn with no thought
for parts. But **art drawn to this template cuts cleanly with a short config**, and each rule below
is there because it enables one specific cut method or rig behavior. The rule says which.

Use this together with [`PET_PROMPT.md`](./PET_PROMPT.md) (the generation prompt, which already
carries these rules) and [`adding-an-animal-agent.md`](./adding-an-animal-agent.md) (the playbook).
Method names (`base`, `feature`, `region`, `overlay`, `appendage`, `variant_body`) and config keys
are explained in [`development-guide.md`](./development-guide.md#cut-parts-rig-species).

---

## 1. One canvas for every pose

**Rule:** every pose PNG has the same pixel size, and the animal stands in the same place in all
of them. That includes the kick poses (`kick1`, `kick2`): no 1254×1254 squares next to 872×1164
bodies.

**Why:** the cut registers each pose to the reference (`happy`) before cutting, so one set of
boxes works for every pose. Same canvas = an integer shift found by FFT cross-correlation of the
head window (exact, scores near 100%). A different canvas forces the scale search, which can drift
by a few pixels and sometimes needs a hand-fixed `[register]` entry. The recomposite check
(`img/<name>/.parts/_recomposite.png`) is only trustworthy when registration is exact.

Also: leave **room around the animal** (a margin on every side) so a pose that reaches out (a
kicking leg, an ear flick) isn't clipped. If one reaches past the reference canvas anyway,
`canvas_pad` adds transparent pixels on the right and bottom.

## 2. The face template: pupils with room to travel

**Rule:**
- The pupils (or whole eyes) are **dark, solid shapes sitting in the middle of a round eye patch or
  white**, with at least **30 source px (about 4 device px) of clear patch in every direction**.
- The patch colour behind the pupil is one flat colour.
- The pupil is one connected blob (a highlight inside it is fine).

**Why:** `pupil_l` / `pupil_r` are `feature` cuts (`select`ed by darkness, flooded from a `seed`).
The head is painted with the pupils **removed** (`[[base.paint]]`, filled with the patch colour,
which `[patch_colour]` measures), and the rig draws the pupils as separate slots. Gaze is the
pupils sliding over the patch (`PartDef` look range, measured by the cut from the `eyezone`
masks, and clamped by the rig). No room in the patch = no travel. A face where the eye fills its
whole patch (the flamingo, the giraffe) has a look range of 0–1 px; those animals use `leanPx`
(head lean) to carry the gaze instead, which reads less well.

## 3. Lids over the same pupils

**Rule:** draw half-lidded (bored, sleepy-ish) and sad eyes as **lids or brows drawn over the same
pupils**, not as a different eye shape. The pupils stay in the same place as in `happy`.

**Why:** `eyes_*` parts (`eyes_sad`, `eyes_hungry`, `eyes_tired`, `eyes_bored`, `eyes_read`,
`eyes_star`) are `region` cuts: a drawn-in eye set that **covers the base eye patch completely**
and hides the pupils while it shows, so a mood's eyes are fixed pixels, not moving pupils. Lids
drawn over pupils that sit where `happy`'s do keep the face consistent from mood to mood, and
leave the door open to keeping the pupils live in those moods later. Extra brow or tear pixels
outside the patch go in the part's `extra` boxes.

Provide the **closed** eye as its own pose (`blink`; a 3-frame blink can name the closed frame via
`[sources] closed = "blink2"`). `closed_l` / `closed_r` are `feature` cuts of it.

## 4. A clear chin / neck line

**Rule:** between head and body, a **clear line** where the head ends: a visible chin, or a neck
that is narrower than the head, with a **dark outline along it** (no shading that crosses it).

**Why:** the base cut splits head from body with one ownership map, and the split method depends
on the anatomy:
- `split = "outline"`: a head whose outline ring closes around the face (round heads: panda,
  cheetah). The cleanest.
- `split = "neck"`: a long neck: the head is everything above the **narrowest row** in
  `neck_box` (giraffe, flamingo).
- `split = "line"`: one blob with no neck: a hand-placed polyline under the chin (groundhog, duck).
  The most fragile: fur shading or spots that cross the line make the seam show when the head
  bobs.

The body continues `overlap_px` up behind the head (the "neck fill"), so a bob, the breathing
lift or a bigger baby head never shows a gap. A dark line at the join gives the fill a clean edge
to repeat.

## 5. Separate appendages

**Rule:** ears, crest, tail (and arms, for animals that move them) are drawn so they **don't
overlap other parts' outlines**, or meet the body along one **clean join line**. Draw them in
the happy pose at rest. Give each tic its own pose:
- `ears_up`: ears (or crest) perked,
- `tail_left`: the tail flicked,
- `ears_down` is optional (the rig settles the ears back by itself).

**Why:** `method = "appendage"` cuts the silhouette inside a box, takes it **out of its parent**
(head or body), and leaves a `join_px` band so a moved appendage never shows a hole. A `tic_source`
pose (`ears_up`, `tail_left`) gives the tic offset (registered displacement) or, for a crest or
an alternative tail, the part itself. An ear that overlaps the face outline can't be separated
without a hole in the head.

## 6. Mouth and eye sets

**Rule:** one **mouth position** on the face for all moods, with these shapes (the poses that show
them in brackets):

| Mouth (`PartRole`) | Pose |
|---|---|
| `mouth_smile` (closed / smile; also baked into the head) | `happy` |
| `mouth_open` (the mouth-on-touch and eating shape) | `excited` |
| `mouth_grin` | `happy3` |
| `mouth_frown` | `sad` |
| `mouth_o` (hungry; the cheetah's sleepy yawn) | `hungry` |
| `mouth_tongue` | `thirsty` |
| `mouth_flat` | `bored` |
| `mouth_wavy` | `sick` |

Eye sets, one per mood pose: `star` (excited), `sad`, `hungry`, `tired` (the half-lidded eyes of
`thirsty`), `bored`, `read` (reading, looking down). Sleepy needs no eye set: it shows the closed eyes
(`closed_l` / `closed_r`, from `blink`) under the sleep gear.

**Why:** every mouth is a `region` cut of that pose's mouth box, and the rig picks one per
emotion (`src/rig/expression.cpp`, native-tested). Not every animal needs every shape: a missing
optional mouth falls back to the smile, and an animal whose beak is its mouth (duck, flamingo)
cuts beak shapes as the mouths. Keep each mood pose's **head and body registered to `happy`**, so
only the face region differs. Grumpy needs no art: it reuses the bored eyes and the frown.

## 7. Extras as separate items

**Rule:** sweat, tear, dirt, the fly, the book, and sleep gear (mask, nightcap) are drawn as
**distinct items** over an otherwise unchanged pose: clear of the face outline, not tangled into
the body shading.

**Why:** these are `overlay` cuts: the cut keeps **what the pose adds over the reference**
(differing pixels in a `box`, small blobs dropped). The sleep gear is the `sleep_gear` overlay
(an animal without gear falls back to closed eyes and a yawn). `sick` is either an overlay (a
green cheek patch, `sick_face`) or, when the whole body tints green, `sick = "recolor"`
(the rig recolors the body/head slots; no extra pixels). A sick tint baked into every pixel
that also changes the outline colour makes the overlay difference noisy: prefer a patch or
a plain tint.

## 8. Minimum sizes at device scale

The device draws the animal at about **0.135 of source size** (a pose 1,100 px tall becomes ~150
px). Check each feature at that scale:

| Feature | Minimum on the device | In source px |
|---|---|---|
| an eye (or the open patch it moves in) | 8 px | ~60 |
| a mouth | 12 px wide | ~90 |
| an outline | 2 px (1 px survives, thinner doesn't) | ~15 |
| a pupil | 3 px, plus 4 px of clear patch around it | ~25 + 30 |

**Why:** the downscale is a per-output-pixel **majority vote** over palette labels. It keeps
colours exact and keeps outlines of at least one output pixel, but anything thinner than that
disappears or becomes a speck. `min_thick` / `min_blob` / `keep_largest` clean up specks; they can't
restore a feature that voted away. A 3 px eye can't visibly travel; this is why the flamingo's
face is hard.

## 9. Palette rules

**Rule:**
- **At most 16 colours** in the animal's art (excluding the props), flat fills.
- **No anti-aliasing, no dithering, no gradients, no semi-transparent edge pixels** (hard alpha).
- **No colour that nearly matches another** (a fur shade a hair off the main fur).
- A **transparent background** only. Never paint a background colour or a checkerboard in.

**Why:** all parts of an animal share ONE palette (`palette_sources`: `happy`, `blink`, `excited`
by default; `palette_extra` poses only add colours they bring). Every part snaps to it, which is
what keeps the seams exact and the const images small (RGB565A8 in flash, ~3 bytes per pixel).
Near-twin colours blur the `diff_tol` test that `region` and `overlay` use to decide what a pose
"adds" (so a nearly-equal fur shade shows up as a difference everywhere). `cleanart` floods a
fake checkerboard from the border but cannot fix art where the animal itself has a similar colour.

## 10. Props

Props are cut from `img/<name>/objects/*.png` (`[[prop]]` entries) at fixed sizes:

| Prop | File | Device size | Notes |
|---|---|---|---|
| `food` | `objects/food.png` | 40×40 | its own food, a thematic item the animal eats |
| `ball` | `objects/beach_ball.png` | 80×80 | the kick ball. Only for animals with `CAP_KICK`; copied to RAM and rotated |
| `dream1` … `dreamN` | `objects/dream1.png` … | 64×64 | optional: things the animal daydreams about |

Square-ish, centred, hard edges. Drawn from flash (food, dreams) or copied to the ball buffer (ball).

## 11. Poses the cut reads

The poses the cut configs read (`source =` in `tools/parts/*.toml`). Anything else is optional:

| Pose | Used for |
|---|---|
| `happy` | the reference: body, head, pupils, smile |
| `blink` | the closed eyes (a 3-frame blink may use `blink2` via `[sources]`) |
| `excited` | star eyes, the open mouth |
| `happy3` | the grin (optional) |
| `sad`, `hungry`, `thirsty`, `bored`, `reading` | eye sets and mouths (`thirsty` also the sweat) |
| `sleepy` | sleep gear (draw it **fully asleep**, eyes closed) |
| `sick`, `dirty` | the sick patch or tint; dirt and the fly |
| `ears_up` | the tic of ears or crest (optional) |
| `tail_left` | the tail flick (optional) |
| `kick1`, `kick2` | the kick bodies (only for animals with `CAP_KICK`) |

`happy2` (a slight head tilt) is **optional**: the rig leans and glances by itself. `dead` and
`icon` are **not** used: the rig has no death pose, and the picker tile is the animal's head,
drawn from its parts.

## Checklist before running `cutparts`

- [ ] Every pose is the same canvas size; the animal does not jump between poses.
- [ ] Transparent backgrounds, hard edges, at most 16 colours, no anti-aliasing.
- [ ] Pupils centred in their patch with clear room; lids drawn over the same pupils.
- [ ] A visible chin or neck line with a dark outline.
- [ ] Ears, crest and tail separable; `ears_up` / `tail_left` drawn if the animal has them.
- [ ] Mouth set on one face position; sleepy is fully asleep.
- [ ] `food`, `beach_ball` (if it kicks) and optional `dream*` in `objects/`.

Then `bun run cleanart <name>` → copy the nearest `tools/parts/*.toml` → `bun run cutparts <name>`.
