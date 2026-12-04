# animal-parts Specification

## Purpose

Makes every shipped animal a parts animal. It covers how each animal's anatomy (neck, beak, ears, crest, tail) behaves on the rig, the props and picker faces compiled into the firmware, single-step flashing, the flash budget, and the documented data-plus-art path for adding an animal.

## Requirements

### Requirement: Every animal is drawn from parts
Every shipped animal SHALL have a part set and SHALL be drawn and animated by the parts rig. These are the giraffe, groundhog, flamingo, cheetah, duck and panda. No animal SHALL depend on whole-pose pictures.

#### Scenario: Cycle through all animals
- **WHEN** the user selects each of the six animals in the picker in turn
- **THEN** each one breathes, blinks, and turns its head toward a held finger, showing it is drawn from parts

### Requirement: Each animal looks like its art at rest
At rest, each animal's composed parts SHALL match its own `happy` pose. That means the same outline, colours and on-screen position, with no visible seam at the head/body join and no gap when the head bobs.

#### Scenario: Giraffe at rest
- **WHEN** the giraffe is content and untouched
- **THEN** it matches its `happy` pose, and its long neck stays joined to its head through every breath

### Requirement: Necks stay attached
For an animal with a long neck (giraffe, flamingo), the head SHALL stay visually joined to the neck through breathing, head lean and proportion changes. No gap or double outline SHALL appear at the join.

#### Scenario: Flamingo leans toward a finger
- **WHEN** the user holds a finger beside the flamingo
- **THEN** its head leans slightly toward the finger and the S-shaped neck stays continuous with the head

### Requirement: Beaks act as mouths
For an animal with a beak (duck, flamingo), the beak SHALL play the mouth's role: it opens for Excited, eating and touch, and changes shape for the expressions that have beak art. The rest of the face stays in place.

#### Scenario: Duck eats
- **WHEN** the user taps FEED for the duck
- **THEN** the duck's beak opens as the food arrives and opens and closes once per bite

### Requirement: Separate appendages move
Where an animal's art lets ears, a head crest or a tail be cut as separate parts, the idle ear tic SHALL move the ears or raise the crest, and the tail tic SHALL swish the tail. Moving an appendage SHALL NOT reveal a hole in the part behind it.

#### Scenario: Giraffe ear tic
- **WHEN** the giraffe's ear tic plays while it is content
- **THEN** its ears flick and settle back, and no sky shows through where the ears join the head

#### Scenario: Duck crest
- **WHEN** the duck's ear tic plays
- **THEN** its head tuft perks up and settles back

### Requirement: Every emotion shows on every animal
Every animal SHALL show a recognisable expression for every emotion, using its own parts. Where an animal lacks an expression's part, it SHALL use the rig's fallback. Nothing SHALL ever be missing or garbled.

#### Scenario: Sick cheetah
- **WHEN** the cheetah becomes Sick
- **THEN** it shows a green-tinged look and its queasy mouth, and its eyes, spots and tail are drawn normally

#### Scenario: Animal without sleep gear
- **WHEN** an animal whose art has no sleep mask or nightcap (the cheetah) falls asleep at night
- **THEN** it sleeps with its eyes closed and the Z's rise beside its head

### Requirement: Props are part of the firmware
Each animal's food, snack, kick ball and daydream objects SHALL be drawn from images built into the firmware, not loaded from a filesystem. An animal without a given prop SHALL simply not show it.

#### Scenario: Feed after a fresh flash
- **WHEN** the firmware has just been flashed with no other upload step and the user taps FEED
- **THEN** the active animal's own food appears and is eaten

### Requirement: Snack looks different from the meal
Each animal SHALL have its own snack image, built into the firmware like its food, and it SHALL show a different item from its food. A meal SHALL show the animal's food; a snack SHALL show the animal's snack. The drink SHALL be one glass for every animal.

#### Scenario: Snack after a meal
- **WHEN** the child gives the panda a meal and then a snack
- **THEN** the panda first eats bamboo and then eats an apple

### Requirement: Picker shows each animal's face
Each picker tile SHALL show the animal's own face, drawn from its head part and scaled to fit the tile, together with its display name.

#### Scenario: Open the picker
- **WHEN** the user long-presses BOOK
- **THEN** every tile shows that animal's face from its parts and its name, and no tile is blank

### Requirement: One flash step
Flashing the firmware alone SHALL fully update the device: animals, props and settings. There SHALL be no separate sprite upload step and no sprite filesystem.

#### Scenario: First flash after the change
- **WHEN** a device that ran the previous firmware is flashed once with the new firmware
- **THEN** it boots and shows every animal correctly without any further upload

### Requirement: Saves survive the change
Moving to the new flash layout SHALL keep each animal's saved care state and the active-animal choice.

#### Scenario: Upgrade keeps the pet's state
- **WHEN** a device with saved care stats for several animals is flashed with this change
- **THEN** after boot the same animal is active and each animal's meters show the values they had before

### Requirement: Flash budget is checked
Building the firmware with every animal's parts and props SHALL fit the app partition with at least 10% to spare. The cut tool SHALL report each animal's flash and RAM bytes and the total. It SHALL fail with a clear message if an animal's everyday parts exceed the RAM space for parts.

#### Scenario: Build all animals
- **WHEN** the developer cuts all six animals and builds the firmware
- **THEN** the cut tool prints per-animal and total bytes, and the build reports the app at 90% of its partition or less

### Requirement: Swapping animals does not allocate
Swapping between any two animals SHALL reuse the same RAM space for parts, which is reserved once at boot. A swap SHALL NOT allocate or free large blocks of memory.

#### Scenario: Swap soak
- **WHEN** the user swaps through all six animals three times
- **THEN** the free-heap and largest-block lines after each swap stay within 4 KB of the first one

### Requirement: Adding an animal is data and art
A new animal SHALL be addable without changing the rig, the render code or the engine. It takes art made to the documented part-friendly template, a cut configuration, a descriptor and a registry entry. The repository SHALL document that path and the art template.

#### Scenario: Follow the playbook
- **WHEN** a developer or coding agent follows the documented add-an-animal steps with a new animal's art
- **THEN** the steps lead to a selectable parts animal using only new files in the art, cut-config and species folders plus one registry line
