# pet-rig Specification

## Purpose

Defines how a pet that has a part set is drawn and brought to life from separate parts. The parts are body, head, eyes, mouths and optional extras. The capability covers idle life, eye-follow, expressions for every emotion, how the existing animations play, proportions, live anchor points, memory use, and the tools that produce and preview the parts.

## Requirements

### Requirement: Pet drawn from parts
An animal whose descriptor provides a part set SHALL be drawn as separate parts placed together on screen, not as whole-pose pictures. At rest, with eyes centred and a smile, the composed pet SHALL match the animal's `happy` pose. It SHALL stand in the same place on screen as that animal's whole-pose sprite did.

#### Scenario: Panda at rest
- **WHEN** the panda is active, content, and nothing is touching the screen
- **THEN** it looks like its `happy` pose: same outline, colours and position, with no visible seam between head and body

### Requirement: Coexistence with whole-pose animals
An animal without a part set SHALL be drawn and animated with its whole-pose sprites, with the same behavior as before this change. Animals of both kinds SHALL be selectable in the picker, and swapping between them SHALL work in both directions.

#### Scenario: Swap from the panda to the giraffe and back
- **WHEN** the user swaps from the panda (parts) to the giraffe (whole-pose sprites) and then back to the panda
- **THEN** the giraffe shows and animates exactly as before, and the panda comes back drawn from parts, with no leftover image of the other animal

### Requirement: Optional parts fall back
Only the base parts SHALL be required: body, head, open eyes, closed eyes, a smile and an open mouth. If an expression or animation needs an optional part that the animal does not have, the pet SHALL show the nearest base look instead: open eyes for missing special eyes, the smile for a missing mouth, nothing for a missing extra. The device SHALL NOT crash, freeze, or show an empty gap.

#### Scenario: Animal with only base parts turns sad
- **WHEN** an animal whose part set has no sad eyes or frown becomes Sad
- **THEN** it shows its open eyes and smile, and the device keeps running normally

### Requirement: Breathing
While the pet is shown and not mid-kick, it SHALL show a slow breathing motion of the head and face. The motion SHALL be a few pixels, repeating every few seconds. While asleep it SHALL be slower.

#### Scenario: Idle pet breathes
- **WHEN** the pet is content and left untouched for ten seconds
- **THEN** its head rises and falls gently and steadily, with the body staying planted

### Requirement: Blinking
While the pet is awake and its expression shows open eyes, it SHALL blink by itself every few seconds, sometimes twice in a row. Each blink SHALL go from open, through half-closed and closed, back to open, in about 0.2 s.

#### Scenario: Idle blink
- **WHEN** the pet is content and awake for ten seconds
- **THEN** it blinks at least once, and the eyes are fully open again within about 0.2 s of each blink starting

### Requirement: Eyes follow a touch
While a finger is held anywhere on the screen and the expression shows open eyes, the eyes SHALL look toward the finger and the head SHALL lean slightly toward it. This includes taps on the buttons. About 1.5 s after the finger lifts, the eyes and head SHALL drift back to centre.

#### Scenario: Finger on the left
- **WHEN** the user holds a finger on the left edge of the screen
- **THEN** the pupils move toward the left of their eye patches and the head leans a little left

#### Scenario: Finger lifts
- **WHEN** the finger is lifted and the screen is untouched for 3 s
- **THEN** the eyes and head are back at centre

### Requirement: Fixed eyes stay put
When the expression shows drawn-in eyes rather than open pupils, the eyes SHALL NOT move with a touch, but the head lean SHALL still follow the finger. This covers half-lidded, sad, star, X or covered eyes.

#### Scenario: Touch while sad
- **WHEN** the pet is Sad and the user holds a finger to one side
- **THEN** the sad eyes keep their drawn shape and place on the face, and the head leans slightly toward the finger

### Requirement: Touching the pet opens its mouth
While a touch is held on the pet itself, an awake pet SHALL show its open, delighted mouth. When the touch ends it SHALL return to the mouth of its current expression. This reaction SHALL NOT change any care stat.

#### Scenario: Finger on the panda
- **WHEN** the user holds a finger on the panda's belly while it is content
- **THEN** its mouth shows open, and it returns to a smile when the finger lifts, with all four meters unchanged

### Requirement: Each emotion has its own expression
Each emotion SHALL be shown by its own combination of eyes, mouth and extras: Happy, Excited, Hungry, Thirsty, Bored, Sad, Sick, Dirty, Sleepy, Reading and, where the pet core has it, Grumpy. The combinations are those listed in this requirement's scenarios. Where the animal has the parts, no two emotions SHALL look the same.

#### Scenario: Happy and Excited
- **WHEN** the pet is Happy, and then becomes Excited after a care action
- **THEN** Happy shows open eyes and a smile; Excited shows sparkle eyes and the open mouth

#### Scenario: Needs show on the face
- **WHEN** the pet is Hungry, then Thirsty, then Bored
- **THEN** Hungry shows half-lidded eyes and a small open mouth. Thirsty shows tired eyes, the tongue out and a sweat drop. Bored shows flat half-lidded eyes and a flat mouth.

#### Scenario: Sad and Sick
- **WHEN** the pet is Sad, and later Sick
- **THEN** Sad shows droopy eyes with a tear and a frown, and the head sits slightly lower. Sick shows a green-tinged face with a sweat drop and a wavy mouth.

#### Scenario: Dirty
- **WHEN** the pet is Dirty
- **THEN** it shows dirt smudges on the face and belly and a small fly buzzing near its head, with its usual eyes and smile

#### Scenario: Reading
- **WHEN** the user taps BOOK
- **THEN** the pet shows downcast reading eyes and holds a book in front of its body until reading ends

#### Scenario: Grumpy
- **WHEN** the pet is Grumpy
- **THEN** it shows flat half-lidded eyes with a frown, a look distinct from both Sad and Bored

### Requirement: One look at a time
In every frame the pet's look SHALL come from exactly one source, by priority: kick, then idle tic, then emotion. A lower-priority source SHALL NOT override, or mix into, a higher one.

#### Scenario: Tic during a kick
- **WHEN** an idle tic comes due while a kick is playing
- **THEN** the kick poses play undisturbed, and idle tics resume only after the kick ends

### Requirement: Eating and drinking
During the FEED and DRINK animations the pet SHALL look at the food or glass as it arrives. Its mouth SHALL open as the item reaches it, then open and close once per bite. The item SHALL be at the pet's current mouth position.

#### Scenario: Feed the panda
- **WHEN** the user taps FEED
- **THEN** the bamboo drops to the panda's mouth, its eyes follow it down, and its mouth chomps once per bite until the bamboo is gone

### Requirement: Sleeping
While the pet sleeps at night (Sleepy), it SHALL wear its sleep gear (mask and nightcap) where the animal has it, and otherwise show its eyes closed. It SHALL breathe more slowly. It SHALL NOT blink, follow touches or open its mouth. The sleep Z's SHALL rise from beside its head.

#### Scenario: Night falls
- **WHEN** the night sleep window starts and the pet falls asleep
- **THEN** it shows its mask and nightcap, breathes slowly, ignores a finger held on the screen, and Z's drift up from beside its head

### Requirement: Gaze during play and daydreams
During PLAY the pet's open eyes SHALL track the butterfly, the bubbles or the kick ball as it moves. While a daydream bubble shows, the pet SHALL glance toward the bubble. A finger held on the screen SHALL take precedence over these gaze targets.

#### Scenario: Butterfly play
- **WHEN** the user taps PLAY and the butterfly flies its loop
- **THEN** the pet's pupils follow the butterfly around, and return to centre when the play ends

### Requirement: Kick on the rig
For an animal with the kick move and kick body parts, the kick SHALL swap the body to the wind-up and kick poses on the kick's existing timing, with the head staying attached and expressive. Without kick body parts, the kick SHALL play the ball with the standing body.

#### Scenario: Panda kicks the ball
- **WHEN** the panda's PLAY turn is the kick
- **THEN** the ball rolls in, the panda's body cocks a leg back and then kicks as the ball launches, and it returns to standing when the kick ends

### Requirement: Idle variety
While content and idle, the pet SHALL vary its look at the animal's idle cadence (a grin, a little lean, glancing around) and play its idle tics. Ear tics SHALL wiggle the ears if the animal has ear parts, otherwise make a small head hop. A tail tic SHALL flick the tail if the animal has a tail part.

#### Scenario: Idle panda
- **WHEN** the panda stays content and untouched for 30 seconds
- **THEN** it shows at least two different idle looks and at least one ear or tail tic, besides breathing and blinking

### Requirement: Live anchor points
The pet SHALL report the current screen positions of its head top (top-centre of the head, with the head's current half-width), mouth and feet. These SHALL track breathing, head lean and proportions. The food, drink, sleep Z's and daydream bubble SHALL attach to these live points. When the active animal is not drawn by the rig, or the pet is hidden, the head anchor SHALL report that it is unavailable.

#### Scenario: Food lands in a moving mouth
- **WHEN** the user taps FEED while the pet is breathing and leaning toward a finger
- **THEN** the food arrives at the mouth wherever the mouth is at that moment, not at a fixed spot

#### Scenario: Head anchor follows the baby scale
- **WHEN** the pet's proportions tween from grown-up to baby
- **THEN** the reported head top moves down with the head and the reported half-width shrinks with it, frame by frame

#### Scenario: No head anchor for a sprite animal
- **WHEN** the active animal has no part set, or the pet is hidden
- **THEN** the head anchor reports unavailable, and callers fall back to their own placement

### Requirement: Adjustable proportions
The pet SHALL be drawable at different head, body and eye proportions, from grown-up to a baby about 55% as tall with a bigger head and eyes. Its feet SHALL stay planted. A change of proportions SHALL animate smoothly over about 0.6 s. All of this SHALL use the same parts, with no extra art.

#### Scenario: Developer toggles baby proportions
- **WHEN** the developer triggers the baby-proportions toggle (debug build) and then triggers it again
- **THEN** the panda smoothly shrinks to the baby shape with its feet in place, then smoothly grows back to grown-up size

### Requirement: Active animal's parts in RAM
The active animal's everyday parts (body, head, eyes and smile) SHALL be drawn from RAM. Its rarely shown parts, and every inactive animal's parts, SHALL be drawn from flash. This SHALL use no more heap than the whole-pose pet used before the change. A swap SHALL move the new active animal's everyday parts into RAM.

#### Scenario: Heap after boot
- **WHEN** the device boots with the panda active and finishes setup
- **THEN** the serial heap log shows free heap and largest free block no lower than the same build point before this change, give or take 4 KB

#### Scenario: Swap re-copies
- **WHEN** the user swaps away from the panda and back
- **THEN** the panda is drawn correctly again, and the swap takes no visibly longer than before

### Requirement: Picker round-trip
Opening and closing the species picker SHALL leave the active parts-drawn pet looking and behaving exactly as before the picker opened.

#### Scenario: Back out of the picker
- **WHEN** the user long-presses BOOK to open the picker and then taps back
- **THEN** the panda reappears intact (no garbled or missing parts) and keeps breathing, blinking and following touches

### Requirement: Rig frame time
Redrawing the parts-drawn pet SHALL take at most 20 ms on average at grown-up proportions, and at most 33 ms on average at baby proportions. Both are measured on the device while a finger steers the eyes continuously.

#### Scenario: Measure on the board
- **WHEN** a debug build runs and the user drags a finger around for 10 s at grown-up proportions, then again at baby proportions
- **THEN** the serial frame-time lines report averages within those limits

### Requirement: The pet can be hidden
The parts-drawn pet SHALL be hideable and showable again without losing its expression, proportions or position. Being away (at school or at grandma's) SHALL mean the pet is not drawn; it is not a pose or an expression.

#### Scenario: Hide and show
- **WHEN** the pet is hidden and later shown again
- **THEN** nothing of the pet is visible while hidden, and it reappears with the same expression and proportions

### Requirement: Parts generated from the art
A repository tool SHALL generate an animal's parts from its source poses and a per-animal cut configuration.
- It SHALL align each source pose to `happy`.
- It SHALL report each part's size and the total bytes.
- It SHALL fail with a clear message if the everyday parts exceed the RAM space for parts, or if a required part is missing.
- Re-running it on unchanged inputs SHALL produce identical output.

#### Scenario: Re-cut the panda
- **WHEN** the developer runs the cut command for the panda twice without changing the art
- **THEN** both runs succeed, print the same part list and byte totals, and leave the generated files unchanged

#### Scenario: Over budget
- **WHEN** a cut configuration marks more everyday parts than fit in the RAM space for parts
- **THEN** the tool exits with an error naming the overage, and writes no generated files

### Requirement: Desktop simulator
The repository SHALL provide a desktop simulator, as a developer tool. It SHALL build from the same rig code and generated parts as the firmware. It SHALL show the pet interactively, with the mouse as the finger and keys to change emotion and proportions. It SHALL also write a screenshot of a chosen emotion without a window.

#### Scenario: Screenshot an emotion
- **WHEN** the developer runs the simulator headless, asking for the panda's Sick expression and an output file
- **THEN** it writes a 320×240 image (optionally zoomed) showing the panda with its Sick expression
