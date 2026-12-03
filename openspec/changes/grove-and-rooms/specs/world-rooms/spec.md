# Spec Delta

## Purpose

Defines the pet's home as five rooms side by side: bedroom, bathroom, grove, kitchen and games corner. Covers how the child moves between them by swipe or tap, when moving is paused, what each room looks like, and which care actions and games each room offers.

## ADDED Requirements

### Requirement: Five rooms in a row
The world SHALL have five rooms side by side in this order: Bedroom, Bathroom, Grove, Kitchen, Games corner. The Grove SHALL be the home room, shown at boot. The ends SHALL NOT wrap around.

#### Scenario: Boot opens at home
- **WHEN** the device boots
- **THEN** the Grove is shown, with the Bathroom to its left and the Kitchen to its right

#### Scenario: No wrap
- **WHEN** the Games corner is shown and the child swipes to go further right
- **THEN** the view stays on the Games corner

### Requirement: Tap to change room
Each room except the end ones SHALL show an arrow tab at both the left and right screen edges; the end rooms show only the inward one. Each tab SHALL be at least 32 × 56 px and show the neighbouring room's icon. A tap on a tab SHALL move one room that way. Dots SHALL show which room is current.

#### Scenario: Tap to the kitchen
- **WHEN** the Grove is shown and the child taps the right arrow tab
- **THEN** the Kitchen slides in and the fourth dot is highlighted

### Requirement: Swipe to change room
A horizontal drag of at least 60 px that starts outside the pet and outside every control SHALL move one room in the drag's direction. A shorter or mostly vertical drag SHALL leave the room unchanged.

#### Scenario: Swipe left
- **WHEN** the Grove is shown and the child drags from the right side of the sky 100 px to the left
- **THEN** the Kitchen becomes the current room

#### Scenario: Small wobble
- **WHEN** the child's finger slides 20 px sideways during a tap on the sky
- **THEN** the room does not change

### Requirement: Drags on the pet are cuddles
A drag that starts on the pet SHALL be handled as a cuddle and SHALL NOT change the room, whatever its direction or length. A drag that starts on the sponge, the blanket or any control SHALL NOT change the room.

#### Scenario: Long rub
- **WHEN** the child rubs the pet with long sideways strokes that leave the pet's area
- **THEN** hearts appear for the cuddle and the room stays the same

### Requirement: The pet comes along
The pet and its foreground effects SHALL stay in place on screen while rooms change. The room behind them SHALL slide or switch. The pet SHALL appear in every room. Its poop SHALL be shown in every room, at the same spots, in that room's own layer.

#### Scenario: Slide past the pet
- **WHEN** the child moves from the Grove to the Kitchen
- **THEN** the pet stays where it stands while the grove leaves and the kitchen arrives behind it

### Requirement: Room change is smooth or instant
A room change SHALL either slide in under 400 ms with no visible tearing or half-drawn frame, or switch instantly. It SHALL NOT leave remnants of the previous room. A tap during or right after a room change SHALL be handled normally.

#### Scenario: Quick taps
- **WHEN** the child taps the right arrow twice quickly from the Grove
- **THEN** the Games corner is shown with nothing of the Grove or Kitchen left on screen

### Requirement: Navigation rests when busy
Room changes SHALL be disabled, and the arrow tabs hidden, while any of these is open:
- a bath;
- bedtime;
- the play menu;
- a game.

The view SHALL stay on the Bedroom while the pet sleeps tucked in. It SHALL stay on the Grove while the pet is an egg, at school or at grandma's.

#### Scenario: Bath in progress
- **WHEN** a bath is running and the child swipes across the sky
- **THEN** the room does not change and the sponge follows the finger

#### Scenario: Tucked in
- **WHEN** the pet is asleep after a tuck-in and the child taps where an arrow tab would be
- **THEN** the screen wakes, the Bedroom stays shown, and the pet keeps sleeping

#### Scenario: Away
- **WHEN** the pet goes to grandma's while the Kitchen is shown
- **THEN** the view returns to the Grove, where the call-home control is offered

### Requirement: Room action bars
The bottom bar SHALL show only the current room's actions:

| Room | Actions |
|---|---|
| Kitchen | meal, drink, snack |
| Bathroom | bath, medicine |
| Bedroom | bedtime, BOOK |
| Games corner | catch, memory, quick play |
| Grove | today's care stars and an animals button |

Each button's touch area SHALL be at least 56 × 44 px.

#### Scenario: Kitchen bar
- **WHEN** the Kitchen is shown
- **THEN** the bar shows meal, drink and snack buttons, with meal leftmost

#### Scenario: Grove bar
- **WHEN** the Grove is shown
- **THEN** no care button is shown; the bar shows today's care stars and an animals button

### Requirement: Every care action has a room
Every care action SHALL be reachable in the room the table names:
- the meal, drink and snack in the Kitchen;
- the bath and medicine in the Bathroom;
- bedtime and reading in the Bedroom;
- the games and quick play in the Games corner.

While the pet is at school or at grandma's, the call-home control SHALL be offered in the Grove.

#### Scenario: Medicine
- **WHEN** the pet is sick and the child goes to the Bathroom
- **THEN** the medicine button is offered and pressing it gives medicine

#### Scenario: Bedtime outside the night window
- **WHEN** it is daytime and the Bedroom is shown
- **THEN** the bedtime button is shown resting and does nothing, while BOOK reads as usual

### Requirement: Species picker stays reachable
The species picker SHALL open from the Grove's animals button with one tap, and from holding BOOK in the Bedroom. It SHALL NOT open while a bath, bedtime, menu or game is open.

#### Scenario: Pick from home
- **WHEN** the Grove is shown and the child taps the animals button
- **THEN** the species picker opens

### Requirement: Meters lead to their room
Tapping a need's heart meter SHALL move to the room that meets it:
- tummy and drink to the Kitchen;
- fun to the Games corner;
- clean to the Bathroom.

The tap SHALL perform no care action. While navigation rests, a meter tap SHALL do nothing.

#### Scenario: Hungry pet
- **WHEN** the Grove is shown and the child taps the tummy meter
- **THEN** the view moves to the Kitchen and nothing is eaten

### Requirement: Indoor room look
Each indoor room SHALL show:
- a wall and a floor in the candy palette;
- a window showing the current sky colour, and the sun or moon by phase;
- a few furniture shapes that fit the room.

Furniture SHALL stay clear of the pet's area, except low pieces drawn behind the pet. Indoor rooms SHALL use no picture files.

#### Scenario: Night in the kitchen
- **WHEN** it is night and the Kitchen is shown
- **THEN** the window shows the night sky colour with the moon, and the room uses the theme's night chrome

### Requirement: Grove is the animal's own world
The Grove room SHALL be the active animal's biome scene exactly as the scene-rendering requirements define it, including its day/night palette, scenery and motion. Swapping species SHALL change the Grove to the new animal's biome and leave the indoor rooms the same.

#### Scenario: Swap shows a new grove
- **WHEN** the child swaps from the panda to the flamingo and goes to the Grove
- **THEN** the lagoon biome is shown, and the Kitchen looks as it did before the swap

### Requirement: Scenery moves only when seen
Moving scenery (clouds, birds, critters, grass sway, fireflies) SHALL be animated only while the Grove is at least partly on screen.

#### Scenario: Indoors
- **WHEN** the Bedroom is shown for a minute
- **THEN** no scenery redraws happen, and the grove's scenery is moving again when the child returns to it

### Requirement: Care happens in its room
The sponge bath SHALL run in the Bathroom. Bedtime's blanket and lamp SHALL appear in the Bedroom, with the pet in its bed. Meals, drinks and snacks SHALL be given in the Kitchen. Games SHALL start from the Games corner, and SHALL return to it when they end.

#### Scenario: Game returns to the corner
- **WHEN** the child finishes a catch round started in the Games corner
- **THEN** the Games corner is shown again with the pet in it

### Requirement: Rooms fit the device
Rooms SHALL be built once at boot and SHALL NOT allocate memory when changing room. With the device in any room, motion SHALL stay smooth and taps SHALL be acted on at once.

#### Scenario: Many room changes
- **WHEN** the child moves through all five rooms back and forth 50 times
- **THEN** the device never reboots or freezes, and free heap is unchanged afterwards

### Requirement: Room names in Dutch and English
On arriving in a room, its name SHALL show briefly in the top bar's status slot, from the shared text table in the current language. The Dutch names SHALL be Slaapkamer, Badkamer, Tuin, Keuken and Spelhoek. The English names SHALL be Bedroom, Bathroom, Grove, Kitchen and Games corner.

#### Scenario: Into the kitchen in Dutch
- **WHEN** the language is Dutch and the child taps through to the Kitchen
- **THEN** "Keuken" shows for a moment and then fades
