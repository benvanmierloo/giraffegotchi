# scene-rendering Specification

## Purpose

Defines what the pet's screen shows and how it updates: a layered world with the active animal and its effects in front, correct transparency, flicker-free motion, day/night appearance, and swap repaints. All of this has to fit in the device's flash and memory.

## Requirements

### Requirement: Layered scene order
The screen SHALL compose the scene back to front in this order: sky/ground, stars, sun/moon, trees, clouds, birds, critters, poop and grass, the pet, then foreground effects (food, drink, sleep Z's, dream bubble, play props). Where they overlap, an element in a later layer SHALL appear in front of an element in an earlier layer.

#### Scenario: Cloud passes behind the pet
- **WHEN** a drifting cloud's path crosses the pet
- **THEN** the cloud is hidden wherever the pet's silhouette covers it and visible everywhere else, with no gap or seam at the pet's bounding box edge

#### Scenario: Food appears in front of the pet
- **WHEN** the FEED animation brings the food to the pet's mouth
- **THEN** the food is drawn over the pet's face

### Requirement: Silhouette transparency
Each pet, food, dream-object and play-prop sprite SHALL be transparent outside its drawn silhouette, so whatever layers are behind it show through. Pixels inside the silhouette SHALL be opaque. No background tint or fringe from the source art SHALL be visible around the edge.

#### Scenario: Scene shows around the pet
- **WHEN** any pet pose is displayed
- **THEN** sky, ground and props are visible in every pixel of the pose's rectangle outside the animal's outline

#### Scenario: Interior pixels stay solid
- **WHEN** a pose contains interior pixels whose color matches the source art's background color
- **THEN** those pixels are drawn as part of the animal and are not transparent holes

### Requirement: Flicker-free updates
Every frame SHALL be presented without visible intermediate states. No element SHALL be seen erased to a flat color, half-drawn, or briefly missing while anything moves, animates or changes pose.

#### Scenario: Pose change does not flash
- **WHEN** the pet changes pose (emotion change, idle tic, happy-face rotation, kick pose)
- **THEN** the old pose is replaced by the new one with no visible blank or background-colored frame in between

#### Scenario: Moving prop over swaying grass
- **WHEN** the kick ball rolls across swaying grass
- **THEN** neither the ball nor the grass flickers, and no trail is left behind

### Requirement: Rotating play prop
The kick-play ball SHALL be shown rotating as it travels, layered in front of the pet and the scene. It SHALL move freely across the boundary between open scene and the pet's area without splitting, clipping or changing appearance.

#### Scenario: Ball crosses the pet's area
- **WHEN** the kicked ball travels from beside the pet to the open sky
- **THEN** it appears as one continuous, rotating ball for its whole path

### Requirement: Day/night appearance
The sky and ground colors SHALL follow the active animal's biome palette for the current day/night phase. Stars and the sun or moon SHALL appear according to that phase. A phase change SHALL update the whole scene without disturbing the pet or the controls.

#### Scenario: Dusk to night
- **WHEN** the day/night phase changes from dusk to night
- **THEN** the sky and ground switch to the biome's night colors, stars appear and the moon replaces the sun, all without flicker

### Requirement: Species-swap repaint
After a species swap, the screen SHALL show only the new animal's world, sprites and food. No element of the previous animal or its biome SHALL remain visible after the swap.

#### Scenario: Swap from giraffe to panda
- **WHEN** the user selects the panda in the picker while the giraffe is active
- **THEN** the next scene shows the panda's biome, the panda's sprite, and the panda's own food on the next FEED, with no giraffe or savanna remnant

### Requirement: Missing art is harmless
A missing or undecodable sprite (food, dream object, pose frame) SHALL draw nothing for that element and SHALL NOT crash, freeze or corrupt the rest of the scene.

#### Scenario: Species without food art
- **WHEN** FEED is pressed for an animal whose food sprite file is absent
- **THEN** the eat animation runs without a food image and the device keeps running normally

### Requirement: Fits device resources
The firmware SHALL fit its flash partition. All shipped animals' sprites SHALL fit the sprite filesystem partition. With WiFi connected and every animal selectable, the device SHALL run continuously without out-of-memory failures.

#### Scenario: Build and asset budget
- **WHEN** the firmware is built and the sprites are prepared for all shipped animals
- **THEN** both report sizes within their partitions, and the sprite prep tool fails loudly if they are over budget

#### Scenario: Long run with swaps
- **WHEN** the device runs for at least 30 minutes with WiFi on, cycling through every animal and every care action
- **THEN** it never reboots, freezes or fails to show a sprite because of memory exhaustion

### Requirement: Smooth animation rate
Ongoing scene animation (grass sway, clouds, birds, critters, idle poses, play effects) SHALL update at a rate that reads as smooth motion. It SHALL NOT slow touch response perceptibly.

#### Scenario: Busy frame stays responsive
- **WHEN** a play animation runs while the grass sways and clouds drift
- **THEN** motion stays smooth and a button tap during it is acted on immediately
