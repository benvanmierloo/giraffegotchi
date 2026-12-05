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
Each pet part, food, dream-object and play-prop image SHALL be transparent outside its drawn silhouette, so whatever layers are behind it show through. Pixels inside the silhouette SHALL be opaque. No background tint or fringe from the source art SHALL be visible around the edge.

#### Scenario: Scene shows around the pet
- **WHEN** any pet expression or pose is displayed
- **THEN** sky, ground and props are visible in every pixel around the animal's outline, including between its parts (for example between a flamingo's legs)

#### Scenario: Interior pixels stay solid
- **WHEN** a part contains interior pixels whose color matches the source art's background color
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
After a species swap, the screen SHALL show only the new animal's world, parts and food. No element of the previous animal or its biome SHALL remain visible after the swap.

#### Scenario: Swap from giraffe to panda
- **WHEN** the user selects the panda in the picker while the giraffe is active
- **THEN** the next scene shows the panda's biome, the panda drawn from its parts, and the panda's own food on the next FEED, with no giraffe or savanna remnant

### Requirement: Missing art is harmless
An animal that has no image for an optional element SHALL draw nothing for that element. Optional elements are food, a dream object, the kick ball, or an expression or appendage part. A missing element SHALL NOT crash, freeze or corrupt the rest of the scene.

#### Scenario: Species without food art
- **WHEN** FEED is pressed for an animal whose descriptor provides no food image
- **THEN** the eat animation runs without a food image and the device keeps running normally

### Requirement: Fits device resources
The firmware SHALL fit its flash partition with every shipped animal's parts and props built in. No separate sprite filesystem SHALL be used. With WiFi connected and every animal selectable, the device SHALL run continuously without out-of-memory failures.

#### Scenario: Build and asset budget
- **WHEN** the parts and props are generated for all shipped animals and the firmware is built
- **THEN** the cut tool reports the art's size, the build reports the app within its partition, and the cut tool fails loudly if any animal is over its budget

#### Scenario: Long run with swaps
- **WHEN** the device runs for at least 30 minutes with WiFi on, cycling through every animal and every care action
- **THEN** it never reboots, freezes or fails to show an animal because of memory exhaustion

### Requirement: Smooth animation rate
While the screen is at full brightness, ongoing scene animation (grass sway, clouds, birds, critters, idle poses, play effects) SHALL update at a rate that reads as smooth motion. It SHALL NOT slow touch response perceptibly. While the screen is dimmed to save power, animation MAY step at about 5 frames per second, and the first tap SHALL restore the smooth rate at once.

#### Scenario: Busy frame stays responsive
- **WHEN** a play animation runs while the grass sways and clouds drift
- **THEN** motion stays smooth and a button tap during it is acted on immediately

#### Scenario: Dimmed screen steps slowly
- **WHEN** the screen is dimmed and the pet dozes
- **THEN** the scenery moves in slower steps, and a tap brings smooth motion back at once
