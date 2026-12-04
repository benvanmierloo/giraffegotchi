# Spec Delta

## MODIFIED Requirements

### Requirement: Silhouette transparency
Each pet part, food, dream-object and play-prop image SHALL be transparent outside its drawn silhouette, so whatever layers are behind it show through. Pixels inside the silhouette SHALL be opaque. No background tint or fringe from the source art SHALL be visible around the edge.

#### Scenario: Scene shows around the pet
- **WHEN** any pet expression or pose is displayed
- **THEN** sky, ground and props are visible in every pixel around the animal's outline, including between its parts (for example between a flamingo's legs)

#### Scenario: Interior pixels stay solid
- **WHEN** a part contains interior pixels whose color matches the source art's background color
- **THEN** those pixels are drawn as part of the animal and are not transparent holes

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
