# Spec Delta

## Purpose

Defines how each animal's grove grows with good care: the daily care stars, what makes a good-care day, the levels and the flowers, pond, swing and treehouse they unlock, how unlocks are drawn in any biome, and how progress is kept. Progress only ever grows.

## ADDED Requirements

### Requirement: Daily care stars
Each day, the active animal SHALL collect up to four care stars:
- tummy, for a meal;
- fun, for a counted game, a quick play or a cuddle session;
- clean, for a completed bath;
- bedtime, for a tuck-in.

Each star SHALL be earned at most once per day. A star SHALL never be taken away.

#### Scenario: Morning meal
- **WHEN** the panda has no stars today and the child gives it a meal
- **THEN** the panda has the tummy star for today

#### Scenario: Second meal
- **WHEN** the panda already has the tummy star and gets another meal
- **THEN** it still has exactly one tummy star

### Requirement: Stars show in the grove
The Grove's bar SHALL show today's four care stars, filled for those earned and outlined for the rest. Earning a star SHALL play a small sparkle on it if the Grove is shown.

#### Scenario: Checking progress
- **WHEN** the child has given a meal and a bath today and opens the Grove
- **THEN** the tummy and clean stars are filled, and fun and bedtime are outlined

### Requirement: Good-care day
A day SHALL be a good-care day when the animal earned at least three of the four stars on it. A day with fewer stars SHALL simply not count. It SHALL NOT be shown as a failure and SHALL NOT reduce anything.

#### Scenario: Three stars
- **WHEN** the panda earned tummy, fun and bedtime stars yesterday
- **THEN** yesterday counts as a good-care day for the panda

#### Scenario: A quiet day
- **WHEN** the panda earned only one star yesterday
- **THEN** its good-care days and level are unchanged and nothing sad is shown

### Requirement: What a day is
A grove day SHALL run from one wake time to the next, using the care rules' compiled wake time, so an evening and the night after it belong to the same day. When network time is unknown, a grove day SHALL be 24 hours of powered-on time, counted across reboots.

#### Scenario: Late tuck-in
- **WHEN** the child tucks the pet in at 00:20
- **THEN** the bedtime star counts for the same grove day as that evening's meal

#### Scenario: No clock
- **WHEN** the device has no network time and has been running for 24 hours since the last day began
- **THEN** a new day begins and yesterday is scored

### Requirement: Each day credited once
A day SHALL be scored when the next grove day begins for that animal: at wake time, at boot, at activation, or just before a star is earned in a later day. A day's stars SHALL be scored before they are cleared. Each day SHALL add at most one good-care day. Days when the device was off or the animal was inactive SHALL add nothing and take nothing.

#### Scenario: Reboots on the same day
- **WHEN** the device reboots three times on the day after a good-care day
- **THEN** the good-care days rose by exactly one

#### Scenario: Care just before the reset
- **WHEN** the panda has three stars today and the child swaps to it and gives a meal at 06:50, before the 07:00 wake time
- **THEN** the meal counts for the same day, and at 07:00 that day is credited once

#### Scenario: Off for a weekend
- **WHEN** the device was off from Friday night to Monday morning
- **THEN** Friday is scored at Monday's boot if it was good, and Saturday and Sunday add nothing

### Requirement: Each animal grows its own grove
Stars, good-care days and grove level SHALL belong to the animal that received the care. A species swap SHALL keep each animal's progress unchanged. An animal's stars from before a swap SHALL still count for its own day.

#### Scenario: Swap mid-day
- **WHEN** the panda earned two stars, the child swaps to the duck, and swaps back the same day to give the panda a bath
- **THEN** the panda has three stars today and the duck has none from the panda's care

### Requirement: Grove levels
Good-care days SHALL unlock, in order:
- flowers at 1 good-care day;
- a pond at 3;
- a swing at 5;
- a treehouse at 8.

From the first good-care day, each good-care day SHALL add one flower, up to 8. Levels and flowers SHALL never decrease, including after sickness, grandma's or power loss.

#### Scenario: Third good day
- **WHEN** the panda reaches 3 good-care days
- **THEN** its grove shows 3 flowers and a pond

#### Scenario: After grandma's
- **WHEN** the panda with a swing went to grandma's and is called home
- **THEN** its grove still has the swing and all its flowers

### Requirement: Morning reveal
When a day is scored as a good-care day, the next time the pet is awake and at home, a banner SHALL say the grove grew, with a sparkle burst. If the Grove is shown, the burst SHALL be at the new or added unlock. A reveal SHALL play at most once per scored day.

#### Scenario: Wake to a new pond
- **WHEN** the third good-care day is scored overnight and the pet wakes at 07:00 with the Grove shown
- **THEN** a "your grove grew!" banner shows, and the pond sparkles as it appears

### Requirement: Unlocks drawn in any biome
Unlocks SHALL be drawn as shapes, with no picture files, in every biome, including biomes with no trees: the treehouse SHALL bring its own trunk. The pond SHALL show the current sky colour. Unlocks SHALL stay clear of the pet's area and SHALL NOT cover a poop.

#### Scenario: Treehouse in the lagoon
- **WHEN** the flamingo, whose biome has no trees, reaches 8 good-care days
- **THEN** a treehouse on its own trunk appears beside the pet and covers neither the pet nor a poop

#### Scenario: Pond at night
- **WHEN** a grove with a pond changes from day to night
- **THEN** the pond's water changes with the sky to the night colour

### Requirement: Unlock layering
The pond, swing and treehouse SHALL appear in front of the biome's trees and sky, and behind its grass and the pet. Flowers SHALL appear in front of the grass and behind the pet and foreground effects.

#### Scenario: Grass before the swing
- **WHEN** grass blades sway in front of the swing's legs
- **THEN** the blades are drawn over the swing, and the pet is drawn over both

### Requirement: Biomes may adjust their grove
A biome SHALL be able to supply its own unlock positions or its own drawing for any unlock. A biome that supplies neither SHALL use the shared default layout and drawings, with no change to its existing data.

#### Scenario: Default layout
- **WHEN** the duck's marsh biome defines no grove layout
- **THEN** its unlocks appear at the default positions with the default drawings

### Requirement: Unlocks react to a tap
A tap on the swing SHALL make it sway, a tap on the pond SHALL show a ripple, and a tap on a flower SHALL make it wiggle. These reactions SHALL change no need, star or level.

#### Scenario: Swing
- **WHEN** the child taps the swing
- **THEN** it sways for a moment and settles

### Requirement: Grove progress survives power loss
Each animal's stars, the day they belong to, good-care days, last credited day and pending reveal SHALL be saved when they change, and restored at boot. A device with no saved grove record SHALL start every animal at no stars and no good-care days.

#### Scenario: Battery runs flat overnight
- **WHEN** the panda earned three stars, the battery runs flat at 22:00, and the device is charged and booted the next afternoon
- **THEN** yesterday is scored as a good-care day, and the reveal plays

### Requirement: Grove fits the device
Unlocks SHALL use no picture files and no memory allocated after boot. With every unlock shown and the grass swaying, the Grove's motion SHALL stay smooth.

#### Scenario: Full grove
- **WHEN** a grove with 8 flowers, a pond, a swing and a treehouse is shown at dusk with fireflies
- **THEN** motion stays smooth and a tap on an arrow tab is acted on at once

### Requirement: Grove text in Dutch and English
Every grove message SHALL come from the shared text table in Dutch and English: the reveal banner and the name of each unlock. Dutch texts: "Je tuin groeit!", "Bloemen", "Een vijver!", "Een schommel!", "Een boomhut!".

#### Scenario: Dutch reveal
- **WHEN** the language is Dutch and a good-care day brings the pond
- **THEN** the banner reads "Je tuin groeit!" and names the pond as "Een vijver!"
