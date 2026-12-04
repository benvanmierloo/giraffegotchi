# Proposal

## Why

The 9-year-old play-tested the glow-up build and gave three pieces of feedback:

- **"More tricks."** The pet knows two tricks, flip at 3 play points and dance at 7. After about a day of play there is nothing left to learn.
- **"Is it asking for something?"** She reads the daydream bubble as a request. The panda's bao-bun daydream looks exactly like "I'm hungry". Today the bubble means nothing: it cycles through three mood pictures whenever the pet is content. The real request is a tiny 16 px speech-bubble icon below a need of 30, and she doesn't notice it.
- **"Does it get smarter from books?"** No. BOOK plays a 5 s reading pose and adds a hidden point to the grown-up "sleepyhead" style. Nothing she can see rewards reading.

All three point the same way: the pet should learn visibly, and its big thought bubble should mean what she thinks it means.

## What Changes

- **Books teach tricks.** Each animal counts the books it reads.
  - A read counts when the pet is hatched, home and awake, is not already reading, and at least 20 min have passed since its last counted book. Faster taps still read, but don't count.
  - A counted book ends with a little "idea" spark at the head, so she sees it learned something.
  - At 2, 4, 7, 10 and 14 books the animal learns a new trick. A banner announces it and the pet performs it once.
  - Play points keep teaching flip and dance as today.
- **Five new tricks**, each built from motion and face parts every animal already has (no new art):
  - **Wink** (knipogen): one eye shut, with a grin.
  - **Bow** (buigen): a deep head bow with the eyes shut.
  - **Peekaboo** (kiekeboe): the head ducks with the eyes shut, then pops up with star eyes and an "O" mouth.
  - **Wiggle** (wiebelen): a fast, silly head wiggle with the tongue out and the tail flicking.
  - **Big jump** (hoog springen): crouch, a high leap with star eyes, then land with sparks.
  - "Wave" from the first pitch is dropped: no animal has arms or paws as separate parts.
  - A tap on the pet picks at random from all the tricks it knows (up to 7).
- **The rig gets four more trick face cues**: a one-eye wink, star eyes, the "O" mouth and the tongue. These are part swaps, not transforms, so the performance budget holds.
- **Wish bubbles replace the small need ask.** The daydream bubble becomes the pet's wish.
  - When a need is below 40, the bubble shows what fixes it:
    - Hunger: the animal's own food, the same item FEED drops.
    - Thirst: a drink glass.
    - Fun: a ball.
    - Hygiene: soap.
  - A sick pet wishes for medicine.
  - With no wish and a content pet, the happy daydreams play as today.
  - The 16 px speech-bubble need ask is removed, so the pet asks in one way only.
  - Daydreams that look like a wish item are dropped: the panda's bao (food) and the cheetah's yarn ball (a ball). The panda keeps the heart and the butterfly, the cheetah the sun and the medal, and the duck its lotus. From now on, a daydream must not look like food, a drink, a ball, soap or medicine.
- **The play save moves to v2** and adds a book count per animal. A v1 save migrates forward, so learned flip and dance, play points and best catch scores survive.
- **Debug keys**:
  - `t` grants all seven tricks and cycles through them.
  - `R` adds one counted book, ignoring the 20 min gap.

## Capabilities

### New Capabilities
None.

### Modified Capabilities
- `play-activities`: "Learning tricks" gains learning from books. "Tricks are rig motion" now describes the real held-pose motion and the seven tricks. "Play progress survives power loss" now includes the book count and the v1 migration. "Play text" gains the five new trick banners. There is also a new requirement for how a book counts.
- `visual-feedback`: "Asking for a low need" changes from the small speech-bubble icon to the wish thought bubble at a need below 40, with medicine when sick. There is also a new requirement for when the happy daydreams show.

## Impact

- **Core (native-tested):**
  - `src/core/play.{h,cpp}`: trick bits for seven tricks, book thresholds and the counted-book rule.
  - `src/play/tricks.{h,cpp}` and `tuning.h`: five keyframe tables, 16-bit pose flags, and a pick across seven tricks.
  - `src/pet.{h,cpp}`: `Pet::wish()`.
  - `test/test_play` and `test/test_pet` get new cases.
- **Rig:** `src/rig/pet_rig.{h,cpp}` `Motion` gains wink, star, mouthO and tongue. `pet_view` maps the new flags.
- **Save:** `src/io/play_save.{h,cpp}` moves to v2 (36 B), with v1 → v2 migration.
- **Orchestration:** `src/main.cpp`:
  - BOOK counting and the end-of-read announcement.
  - Wish and daydream scheduling (replaces the `s_nextAsk` speech ask).
  - Trick logging and the debug keys.
- **Foreground:** `src/anim/engine.{h,cpp}`: the bubble shows any 40 px image, not only the species' dream objects.
- **Icons:** four 40 px wish icons (glass, ball, soap, medicine) drawn by `tools/draw_ui_icons.py` and generated with `bun run icons`.
- **Text:** five banners in `src/core/text.{h,cpp}`, NL and EN. They use no diacritics, so the font range is unchanged.
- **Unchanged:** care math, the life blob, the reading pose, and reading's sleepyhead style point.
