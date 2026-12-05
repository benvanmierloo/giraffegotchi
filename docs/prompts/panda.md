<!-- Panda "oreo" — filled-in copy of docs/PET_PROMPT.md. Paste into ChatGPT (image gen).
Save each result as (exact names matter):
  img/panda/<pose>.png        happy happy2 happy3 hungry thirsty bored dirty sad sick sleepy
                              excited reading blink ears_up ears_down tail_left kick1 kick2
                              (happy2 and ears_down are optional; no dead, no icon)
  img/panda/objects/<x>.png   food beach_ball dream1 dream3
Then: bun run cleanart panda && bun run cutparts panda && bun upload
(see docs/part-friendly-art.md; every pose on ONE canvas size, kicks included) -->

Generate a set of pixel-art sprites of a cute cartoon **giant panda cub**, in the style
of a 1990s handheld virtual pet / 16-bit Game Boy Color game. The animal looks like:
**a chubby round white body with black legs and arms, a black band across the shoulders, round
black ears, big black eye patches around shiny friendly eyes, a small black nose, rosy pink
cheeks, and a tiny white tail**.

Style, applied identically to every sprite:
- Full body, front-facing, standing, centered with even margin around it.
- Small ~64-pixel-tall sprite shown large with NO smoothing — chunky visible square pixels, hard
  edges, no anti-aliasing, no gradients.
- Limited retro palette of about 12 colors (never more than 16), bold 1-pixel dark outline, flat
  cell shading, no dithering.
- The white fur is a warm CREAM (#FAE0B4), never pure white, off-white or light grey.
- Soft pastel pink only (cheek blush, ball, heart, butterfly) — never bright neon pink.

Hard rules so the sprites are usable:
1. Give each sprite a **fully transparent background** (transparent PNG). Keep the edges **hard**:
   every pixel is either fully the animal or fully transparent — no soft, feathered, blurred, or
   semi-transparent edge pixels, no drop shadow, no scenery.
   **The bold dark outline must be fully CLOSED all the way around the silhouette — no gaps
   anywhere, especially around the white/cream fur (the background is removed by flood-fill, and
   any gap lets it eat into the fur).**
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
14. ears_up — round ears perked up
15. tail_left — little tail swished to the left
16. ears_down — **(optional)** round ears lowered / flattened

Kick mini-game (same canvas as every other pose — do NOT switch to a different size):
17. kick1 — left leg cocked back (wind-up / recovery)
18. kick2 — the same left leg fully extended forward (the kick)

If this animal genuinely lacks a body part (a snake has no ears, a fish no legs), skip that pose
rather than inventing one — but generate everything you reasonably can. There is no "dead" pose and
no icon (the animal-select menu shows the animal's head, cut from `happy`).

# Other images to generate (objects)

19. A small **food** sprite: a short green bamboo stalk with two or three leaves, same pixel-art
style, transparent background, framed as a small standalone item (shown at 40×40). Name it `food`.

20. A **beach ball** sprite: a classic round beach ball with colorful panels (include some pink),
same pixel-art style, transparent background, framed as a standalone square item (shown at
80×80). Name it `beach_ball`.

21. Two **daydream** sprites — things the panda dreams about when happy. Same pixel-art style,
transparent background, each a small standalone item (shown at 64×64), hard edges. A daydream
never looks like food, a drink, a ball, soap or medicine (it would read as a wish):
   - `dream1` — a pink heart
   - `dream3` — a pink butterfly
   (`dream2`, the steamed bun, was dropped: it read as "I'm hungry". Its PNG stays unused.)
