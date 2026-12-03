<!-- Panda "mochi" — filled-in copy of docs/PET_PROMPT.md. Paste into ChatGPT (image gen).
Save each result as (exact names matter):
  img/panda/<pose>.png        happy happy2 happy3 hungry thirsty bored dirty sad sick sleepy
                              excited reading blink ears_up ears_down tail_left kick1 kick2 dead icon
  img/panda/objects/<x>.png   food beach_ball dream1 dream2 dream3
Then: bun run cleanart panda && bun prep panda && bun flash -->

Generate a set of pixel-art sprites of a cute cartoon **giant panda cub**, in the style
of a 1990s handheld virtual pet / 16-bit Game Boy Color game. The animal looks like:
**a chubby round white body with black legs and arms, a black band across the shoulders, round
black ears, big black eye patches around shiny friendly eyes, a small black nose, rosy pink
cheeks, and a tiny white tail**.

Style, applied identically to every sprite:
- Full body, front-facing, standing, centered with even margin around it.
- Small ~64-pixel-tall sprite shown large with NO smoothing, no anti-aliasing — chunky visible square pixels, hard
  edges, no anti-aliasing, no gradients.
- Limited retro palette of about 12 colors, bold 1-pixel dark outline, flat cell shading with
  simple dithering for shadows.
- The white fur is a warm CREAM (#FAE0B4), never pure white, off-white or light grey.
- Soft pastel pink only (cheek blush, ball, heart, butterfly) — NEVER bright magenta/fuchsia (#FF00FF).

Hard rules so the sprites are usable:
1. Give each sprite a **fully transparent background** (transparent PNG). Keep the edges **hard**:
   every pixel is either fully the animal or fully transparent — no soft, feathered, blurred, or
   semi-transparent edge pixels, no drop shadow, no scenery.
   **The bold dark outline must be fully CLOSED all the way around the silhouette — no gaps
   anywhere, especially around the white/cream fur (the background is removed by flood-fill, and
   any gap lets it eat into the fur).**
2. **Keep the framing and scale identical in every pose** — the body and head stay in the same
   position across all sprites; only the part that moves changes (eyes for a blink, ears, a leg
   for a kick). The poses must line up exactly when overlaid, with no jump.
3. Front-facing, full body, standing in every pose except the "dead" one.
4. Consistent outline weight and palette across the whole set.
5. Output each sprite as its own separate image so I can save them individually.

Work in two steps:

**Step 1 — Generate ONLY the `happy` pose (#1 below), then STOP and wait for my approval.** Do
not generate any other pose yet. I want to check the style and the animal on one sprite first.

**Step 2 — After I say it's approved, generate the remaining 18 poses**, matching the approved
`happy` sprite's exact style, palette, framing, and scale. Generate **at most 10 per message**:
first poses #2–#10, then in your next message poses #11–#19.

The 19 poses. Use the given name for each:

Emotions:
1. happy — content, gentle smile, relaxed standing
2. hungry — droopy, mouth open, looking toward its belly
3. thirsty — parched, tongue out slightly, small sweat bead
4. bored — half-lidded eyes, slumped, looking away
5. dirty — grubby with a few dirt smudges and a little fly buzzing
6. sad — frown, head and features drooping down
7. sick — greenish tint, queasy expression, sweat drop
8. sleepy — peaceful sleep with a sleep mask and sleep hat on, stars on both, you should NOT be able to see the closed eyes through the mask
9. excited — big open smile, sparkle in the eyes, perked up
10. reading — looking down, absorbed and calm (a small book is optional)

Happy variations (all still clearly "happy", for an idle animation):
11. happy2 — happy with a slight head tilt
12. happy3 — happy with an open-mouth grin or different eye shape

Idle twitches (tiny motions over the happy face):
13. blink — eyes fully closed
14. ears_up — round ears perked up
15. ears_down — round ears lowered / flattened
16. tail_left — little tail swished to the left

Kick mini-game:
17. kick1 — left leg cocked back (wind-up / recovery)
18. kick2 — the same left leg fully extended forward (the kick)

Prank death:
19. dead — lying on its back, X-shaped eyes, tongue out (the only non-standing pose)

# Other Images to Generate
20. A small **icon** sprite for the animal-select menu: a cute badge of the panda's head/face,
same pixel-art style, transparent background, framed as a small square (not at the body poses'
scale). Name it `icon`.

21. A small **food** sprite: a short green bamboo stalk with two or three leaves, same pixel-art
style, transparent background, framed as a small standalone item. Name it `food`.

22. A **beach ball** sprite: a classic round beach ball with colorful panels (include some pink),
same pixel-art style, transparent background, framed as a standalone square item. Name it
`beach_ball`.

23. Three **daydream** sprites — things the panda dreams about when happy. Same pixel-art style,
transparent background, each a small standalone item roughly 64×64, hard edges:
   - `dream1` — a pink heart
   - `dream2` — a steamed bun / dumpling with a happy face
   - `dream3` — a pink butterfly
