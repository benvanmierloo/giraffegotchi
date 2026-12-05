<!-- Fill in the two {{...}} slots, then paste this whole file into a ChatGPT chat. -->

Generate a set of pixel-art sprites of a cute cartoon **{{ANIMAL — e.g. "zebra"}}**, in the style
of a 1990s handheld virtual pet / 16-bit Game Boy Color game. The animal looks like:
**{{body color, markings, distinctive features — e.g. "white body with black stripes, short
upright mane, little hooves"}}**.

Style, applied identically to every sprite:
- Full body, front-facing, standing, centered with even margin around it.
- Small ~64-pixel-tall sprite shown large with NO smoothing — chunky visible square pixels, hard
  edges, no anti-aliasing, no gradients.
- Limited retro palette of about 12 colors (never more than 16), bold 1-pixel dark outline, flat
  cell shading, **no dithering**.

Hard rules so the sprites are usable:
1. Give each sprite a **fully transparent background** (transparent PNG). Keep the edges **hard**:
   every pixel is either fully the animal or fully transparent — no soft, feathered, blurred, or
   semi-transparent edge pixels, no drop shadow, no scenery.
2. **One canvas for every pose, kicks included.** Every sprite has the **same pixel size** (e.g. all
   1024×1024) with the animal at the **same scale and position**, with an even empty margin on every
   side (leave room for a raised leg or an ear flick). Only the part that moves changes (eyes for a
   blink, ears, a leg for a kick). The poses must line up exactly when overlaid, with no jump.
3. Front-facing, full body, standing in every pose.
4. Consistent outline weight and palette across the whole set: **at most 16 colours**, flat fills,
   no anti-aliasing, no gradients, and no two colours that are almost the same.
5. Output each sprite as its own separate image so I can save them individually.

**Face template — the sprites are cut into parts afterwards (eyes, mouth, head, body), so the face
must be built to be cut:**
- **Eyes:** each pupil is a solid dark shape sitting in the **middle of a round eye patch or white**,
  with **plenty of clear patch around it on every side** (about a third of the pupil's width at the
  very least) — the pupils slide around in the patch to follow a finger. Pupils at least ~25 px
  across on a 1000 px tall sprite; the whole eye at least ~60 px.
- **Lids:** half-lidded (bored, thirsty) and sad eyes are drawn as **lids or brows over the same
  pupils in the same place**, not as a different eye shape.
- **Mouth:** every mood uses **one mouth position** on the face, at least ~90 px wide (on a 1000 px
  tall sprite). A beak counts as the mouth.
- **Chin / neck line:** a clear chin, or a neck narrower than the head, with a **dark outline
  along the line** where head meets body. No shading or spots that cross that line.
- **Appendages:** ears, crest, tail and arms don't overlap the face outline; each joins the body or
  head along one clean line.
- **Outlines** at least ~15 px thick on a 1000 px tall sprite.
- **Extras** (sweat drop, dirt, fly, book, sleep mask, nightcap) are separate little items sitting
  on an otherwise unchanged pose, clear of the face outline.

Work in two steps:

**Step 1 — Generate ONLY the `happy` pose (#1 below), then STOP and wait for my approval.** Do
not generate any other pose yet. I want to check the style, the face template and the animal on one
sprite first.

**Step 2 — After I say it's approved, generate the remaining poses**, matching the approved
`happy` sprite's exact style, palette, framing, canvas size, and scale. Generate **at most 10 per
message**: first poses #2–#10, then in your next message the rest.

The poses. Use the given name for each:

Emotions:
1. happy — content, gentle smile, relaxed standing
2. hungry — droopy, small round open mouth, looking toward its belly
3. thirsty — parched, half-lidded eyes, tongue out slightly, small sweat bead
4. bored — half-lidded eyes, flat mouth, slumped, looking away
5. dirty — grubby with a few dirt smudges and a little fly buzzing
6. sad — frown, droopy brows over the eyes
7. sick — greenish tint (a patch on the face, or the whole body), wavy mouth, sweat drop
8. sleepy — fully asleep, eyes closed, with a sleep mask and sleep hat on, stars on both, you should NOT be able to see the closed eyes through the mask (an animal with no gear: just closed eyes and a yawn)
9. excited — big open smile, sparkles in the eyes, perked up
10. reading — looking down, absorbed and calm (a small book is optional)

Happy variations:
11. happy3 — happy with an open-mouth grin
12. happy2 — **(optional)** happy with a slight head tilt (the pet leans and glances by itself, so you can skip it)

Idle twitches (tiny motions over the happy pose):
13. blink — eyes fully closed
14. ears_up — ears (or fins/crest) perked up
15. tail_left — tail swished to the left
16. ears_down — **(optional)** ears flattened or lowered

Kick mini-game (same canvas as every other pose — do NOT switch to a different size):
17. kick1 — left leg cocked back (wind-up / recovery)
18. kick2 — the same left leg fully extended forward (the kick)

If this animal genuinely lacks a body part (a snake has no ears, a fish no legs), skip that pose
rather than inventing one — but generate everything you reasonably can. There is no "dead" pose and
no icon (the animal-select menu shows the animal's head, cut from `happy`).

# Other images to generate (objects)

These are small standalone items: same pixel-art style, transparent background, hard edges, one
object centred in a square image with a small margin. They go to `objects/`.

19. A small **food** sprite (the item it eats — e.g. a carrot for a groundhog). Name it `food`.
    Shown at 40×40 on the device.

19b. A small **snack** sprite: a treat that is clearly NOT the food (e.g. a strawberry when the food
    is clover). Name it `snack`. Shown at 32×32 on the device.

20. A **beach ball** sprite, only if the animal kicks (poses 17–18). Name it `beach_ball`. Shown at
    80×80 (it spins).

21. **(Optional) Daydream objects.** A few small **wish** sprites — things this animal daydreams
    about while it's happy (a heart, a butterfly, a flower, the sun). Name them
    `dream1`, `dream2`, `dream3`, … (as few or as many as you like). They appear one at a time
    inside a floating thought bubble above the pet, shown at 64×64. Happy things only: never
    prey, never a hurt, knocked-out or X-eyed creature. **A daydream must never look like food,
    a drink, a ball, soap or medicine** — the same bubble shows the pet's real wishes (its food,
    a drink glass, a ball, soap, medicine), and a daydream that looks like one would read as a
    wish. So no treats, snacks, buns, yarn or toy balls; a heart, a butterfly, the sun, a flower
    or a medal are fine. Skip this if the animal has no daydreams — the bubble just won't show.
