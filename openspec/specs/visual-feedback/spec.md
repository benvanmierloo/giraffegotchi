# visual-feedback Specification

## Purpose

Defines the transient and ambient effects drawn over the pet's world:

- a capped particle system for sparkle, heart and star bursts and seasonal flakes;
- picture speech bubbles anchored to the pet's head;
- a reusable celebration banner;
- date-driven seasonal, special-day and birthday decorations.

All of it fits the device's frame and memory budget.

## Requirements

### Requirement: Particle bursts
The device SHALL be able to show a burst of small heart, star or sparkle particles at a screen point. Each particle SHALL rise and drift from the point, fade near the end of its life, and disappear within about 1.5 s. A burst SHALL not leave anything behind on the scene.

#### Scenario: Heart burst
- **WHEN** a burst of four hearts is requested beside the pet
- **THEN** four small hearts rise and drift apart from that point, fade, and are gone within about 1.5 s with no trail or leftover pixels

### Requirement: Particle cap
No more than 8 particles SHALL be alive at once, counting burst particles, cleaning sparkles and seasonal flakes together. Bursts SHALL take precedence: a burst reuses slots held by seasonal flakes. A particle that finds no free slot SHALL be skipped, never queued.

#### Scenario: Cap holds when bursts overlap
- **WHEN** four bursts of four particles each are requested within half a second
- **THEN** at no moment are more than 8 particles visible, and the device stays responsive

#### Scenario: Burst during snowfall
- **WHEN** snow is falling and a heart burst is requested
- **THEN** the burst's hearts all appear, some flakes are briefly removed to make room, and the snowfall resumes once the burst ends

### Requirement: Care rewards sparkle
Each action in the action list SHALL be able to name a reward burst, shown near the pet when the action succeeds: hearts for feeding and drinking, stars for play, sparkles for cleaning. An action that does nothing, for example because the pet is away, SHALL show no burst.

#### Scenario: Feeding earns hearts
- **WHEN** the user presses the feeding action while the pet is home
- **THEN** hearts burst near the pet's mouth during the eat animation

#### Scenario: Cleaning sparkles
- **WHEN** the user presses the cleaning action with two poops on the ground
- **THEN** sparkles twinkle over both poop spots as they disappear

#### Scenario: No reward while away
- **WHEN** the pet is away and a care button is pressed
- **THEN** no burst appears

### Requirement: Picture speech bubble
The pet SHALL be able to "talk in pictures": a white rounded bubble with a small tail pointing at the pet's head. The bubble shows a picture icon, optionally followed by short text of up to 18 characters. Only one bubble SHALL be shown at a time; a new bubble replaces the current one. A bubble SHALL disappear on its own after about 2.5 s.

#### Scenario: Icon-only bubble
- **WHEN** the pet says the drop icon with no text
- **THEN** a bubble with only the drop picture appears by its head and vanishes after about 2.5 s

#### Scenario: New bubble replaces the old
- **WHEN** a second bubble is requested while one is showing
- **THEN** the first disappears and the second appears in its place with a fresh 2.5 s lifetime

### Requirement: Bubble anchored to the head
The bubble's tail SHALL point at the pet's head anchor. For an animal drawn with the parts rig, that is the head anchor the rig reports. It tracks the head's breathing, lean and age scale while the bubble is shown. For an animal still drawn as whole sprites, it SHALL be a fixed head point from that animal's descriptor.

#### Scenario: Rig animal
- **WHEN** the panda says something while it is drawn at its smaller baby scale
- **THEN** the bubble's tail points at the panda's head at that scale, not where a grown-up's head would be

#### Scenario: Whole-sprite animal
- **WHEN** an animal without a rig, such as the duck before its parts exist, says something
- **THEN** the bubble's tail points at that animal's head point from its descriptor

### Requirement: Bubble stays on-screen
The bubble SHALL sit beside the head, not on the face, and SHALL always be fully visible. It SHALL stay below the top bar and above the button row, and SHALL NOT go past the screen's left or right edge. When there is no room on its preferred side, the bubble SHALL flip to the other side, with the tail still pointing at the head.

#### Scenario: Head near the right edge
- **WHEN** the pet's head is near the right edge and it says something with text
- **THEN** the bubble opens to the left of the head, fully on-screen, with its tail pointing at the head

#### Scenario: Head near the top
- **WHEN** the head anchor is close to the top bar
- **THEN** the bubble sits just below the top bar, beside the head, and covers neither a heart meter nor the pet's face

### Requirement: Bubble and daydream do not overlap
While a speech bubble is showing, the pet's daydream thought bubble SHALL be hidden. Once the speech bubble is gone, the daydream SHALL be allowed to return under its usual rules.

#### Scenario: Speech interrupts a daydream
- **WHEN** a speech bubble is requested while a daydream is showing
- **THEN** the daydream disappears and only the speech bubble is visible

### Requirement: Asking for a low need
While a need is below 40, the pet SHALL ask for it with its thought bubble showing what fixes it. The lowest need wins, with ties in the order Hunger, Thirst, Fun, Hygiene. The pictures are: Hunger, the animal's own food (none if it has no food art); Thirst, a drink glass; Fun, a ball; Hygiene, soap. A sick pet SHALL wish for medicine instead. A wish SHALL show for about 3.8 s, at least every 16 s. There SHALL be no other need-ask bubble.

#### Scenario: Thirsty pet asks
- **WHEN** Thirst is 35, the other needs are higher, and the pet is awake, well and idle
- **THEN** within 16 s a thought bubble with a drink glass appears by its head, and no small speech bubble asks for the same thing

#### Scenario: Hungry panda
- **WHEN** the panda's Hunger is the lowest need, below 40
- **THEN** its wish bubble shows the panda's own food, the same item FEED drops for it

#### Scenario: Sick pet
- **WHEN** the pet is sick and its Hygiene is 10
- **THEN** its wish bubble shows medicine, not soap

#### Scenario: No nagging while asleep
- **WHEN** a need is low and the pet is asleep
- **THEN** no wish bubble appears until the pet is awake

#### Scenario: Busy pet
- **WHEN** a need is low and the pet is reading, eating, being bathed, tucked in, in a game, at a party or away, or the picker is open
- **THEN** no wish bubble appears until that ends

#### Scenario: Egg
- **WHEN** the active animal is still an egg or not yet hatched
- **THEN** no wish or daydream bubble appears

#### Scenario: Wish granted
- **WHEN** the pet wishes for food and the child presses FEED so Hunger rises to 40 or above
- **THEN** the food wish stops, and the next bubble shows the next lowest need's wish, or a daydream if none is below 40

### Requirement: Happy daydreams
When the pet has no wish and is content, its thought bubble SHALL show the animal's own daydream pictures, one at a time in turn. Each SHALL stay about 3.8 s, with about 20 s between them. Daydreams SHALL NOT show while the pet shows any other mood, or when the conditions that pause a wish apply.

#### Scenario: All needs fine
- **WHEN** every need is at 40 or above, the pet is well, awake, at home and idle
- **THEN** a thought bubble with one of its daydream pictures appears now and then, and the next one shows a different picture

#### Scenario: Grumpy morning
- **WHEN** every need is at 40 or above and the pet is grumpy after a missed bedtime
- **THEN** no daydream appears

#### Scenario: A wish takes over
- **WHEN** a daydream is due but Thirst has dropped to 38
- **THEN** the bubble shows the drink glass instead of a daydream picture

### Requirement: Daydreams never look like a wish
No daydream picture SHALL look like food, a drink, a ball, soap or medicine, so a daydream can't be mistaken for a wish. The panda SHALL have no bao-bun daydream and the cheetah no yarn-ball daydream.

#### Scenario: Panda daydreams
- **WHEN** the content panda daydreams for a while
- **THEN** its bubble shows only the heart and the butterfly, never a bao bun

#### Scenario: Cheetah daydreams
- **WHEN** the content cheetah daydreams for a while
- **THEN** its bubble shows only the sun and the medal, never a yarn ball

### Requirement: Celebration banner
The device SHALL be able to show a celebration banner: a pink rounded pill with large white text, centred in the upper middle of the screen. It drops in with a little bounce, holds for about 1.7 s, then leaves. Any feature SHALL be able to show a banner by giving its text, optionally with a burst. Text too wide for one line SHALL wrap onto a second line, and the banner SHALL stay within the screen.

#### Scenario: Banner shows and leaves
- **WHEN** a banner reading "Happy birthday!" is requested
- **THEN** it drops into view, stays readable for about 1.7 s, and then leaves the screen with nothing left behind

#### Scenario: Long banner text wraps
- **WHEN** a banner reading "Fijne verjaardag, Annelotte!" is requested
- **THEN** it shows on two lines, fully on-screen, with no text cut off

### Requirement: Banner queue
Banners SHALL be shown one at a time. While one is showing, up to two more requests SHALL wait and then be shown in order. A request beyond that SHALL be dropped and logged.

#### Scenario: Two celebrations in a row
- **WHEN** a "grew up!" banner and a "learned a trick!" banner are requested in the same second
- **THEN** both are shown, one after the other, each for its full time

### Requirement: Effects layering and touch
The scene and the pet SHALL sit behind the particles, the speech bubble and the banner. These effects SHALL never be touch targets: a tap on them SHALL reach whatever control or scene lies under it. Particles and the bubble SHALL draw behind the top bar and the buttons. The banner SHALL draw in front of everything on the main screen. The species picker SHALL draw in front of all effects.

#### Scenario: Tap through a sparkle
- **WHEN** a burst particle passes over a button and the user taps that button
- **THEN** the button is pressed and is drawn over the particle

#### Scenario: Picker hides effects
- **WHEN** the species picker opens while a banner and a bubble are showing
- **THEN** neither is visible over the picker

### Requirement: Effects reset on swap
A species swap SHALL end every running burst, speech bubble and seasonal particle of the previous animal. Pending banners SHALL be dropped. After the swap, the effects SHALL resume only for the new animal, with seasonal decorations redrawn for its world.

#### Scenario: Swap mid-burst
- **WHEN** the user swaps from the panda to the giraffe while hearts are bursting
- **THEN** the hearts are gone in the giraffe's first frame and nothing from the panda's effects remains

### Requirement: Season from the date
When the local date is known, the scene SHALL show an ambient decoration for the season. Northern-hemisphere dates are used.

| Dates | Decoration |
|---|---|
| Dec 1 – Jan 31, Feb 15 – end of Feb | snow falling, snow along the horizon |
| Feb 1 – Feb 14 | little hearts drifting up |
| Mar 1 – May 31 | blossom petals drifting down |
| Jun 1 – Aug 31 | none |
| Sep 1 – Nov 30 | leaves drifting down |

The decoration SHALL update when the date changes without a reboot.

#### Scenario: Winter
- **WHEN** the date is January 10
- **THEN** snowflakes fall gently over the scene and snow lines the horizon

#### Scenario: February hearts
- **WHEN** the date is February 5
- **THEN** little hearts drift up instead of snow

#### Scenario: Summer
- **WHEN** the date is July 4
- **THEN** no seasonal particles or props are shown

### Requirement: Special days
On special dates, the scene SHALL add a decoration on top of the season:

- Oct 24–31: a pumpkin on the ground.
- Dec 20–26: a string of twinkling lights across the top of the scene.
- Jan 1: a "Gelukkig Nieuwjaar!" ("Happy New Year!" in English) banner with a star burst, the first time the screen is on that day.

A special-day decoration SHALL NOT cover the pet or any control.

#### Scenario: Halloween week
- **WHEN** the date is October 30
- **THEN** a pumpkin sits on the ground beside the pet, and falling leaves continue

#### Scenario: New Year
- **WHEN** the screen is first on, on January 1
- **THEN** a "Gelukkig Nieuwjaar!" banner (in Dutch, the default) shows with a star burst, once that day

### Requirement: The birthday
On the birthday given by the compiled-in birthday setting (owned by `care-rules`), the scene SHALL show:

- a birthday cake on the ground beside the pet;
- bunting across the top of the scene;
- a birthday banner with a heart and star burst, the first time the screen is on that day. A restart that day shows it once more.

On the birthday, these replace any other special-day prop. The season's ambient decoration still shows.

#### Scenario: Birthday morning
- **WHEN** the birthday setting is March 14 and the screen is first on, on March 14
- **THEN** a cake and bunting are shown, and a birthday banner with a burst appears once

#### Scenario: Banner not repeated
- **WHEN** the dimmed screen is woken again later on the birthday
- **THEN** the cake and bunting are still shown, and the banner does not show again that day

#### Scenario: No birthday configured
- **WHEN** no birthday setting is present in the build
- **THEN** no birthday decoration or banner is ever shown, and everything else works normally

### Requirement: Birthday greeting by name
The birthday banner SHALL greet the child by name when a name is known: "Fijne verjaardag, <naam>!" in Dutch or "Happy birthday, <name>!" in English. With no name known, it SHALL read "Fijne verjaardag!" or "Happy birthday!".

#### Scenario: Birthday banner with the child's name
- **WHEN** it is the birthday, the language is Dutch, and the child's name is known to be "Lotte"
- **THEN** the banner reads "Fijne verjaardag, Lotte!"

#### Scenario: Birthday banner without a name
- **WHEN** it is the birthday, the language is English, and no name is known
- **THEN** the banner reads "Happy birthday!"

### Requirement: Effect texts in the child's language
Every text this change's effects show, such as greeting banners and speech-bubble text, SHALL come from the shared string table (`ui-text`, owned by `care-rules`). It SHALL be shown in the current language: Dutch by default, or English. A banner or bubble requested by another feature SHALL show that feature's text as given, so each feature translates its own strings.

#### Scenario: New Year in English
- **WHEN** the language is English and the screen is first on, on January 1
- **THEN** the banner reads "Happy New Year!"

#### Scenario: Language follows the setting
- **WHEN** the language is changed from Dutch to English
- **THEN** the next greeting banner or bubble text this change shows is in English

### Requirement: Unknown date shows no decoration
When the local date is not known, no seasonal, special-day or birthday decoration SHALL be shown. This happens, for example, when the time sync failed at boot. All other effects SHALL work normally.

#### Scenario: Offline boot
- **WHEN** the device boots without WiFi and so never learns the date
- **THEN** no snow, petals, leaves, pumpkin, lights, cake or birthday banner appear, and bursts, bubbles and banners still work

### Requirement: Effects fit the frame and memory budget
Effects SHALL NOT allocate memory while running; everything they use SHALL be reserved at boot. Effects SHALL NOT use full-screen fades or blurs. With the particle cap reached and a bubble and banner both showing, scene motion SHALL stay smooth and button taps SHALL be acted on immediately.

#### Scenario: Everything at once
- **WHEN** 8 particles, a speech bubble and a banner are all showing while the grass sways
- **THEN** motion stays smooth and a button tap is acted on at once

#### Scenario: Long run with effects
- **WHEN** the device runs for 30 minutes with frequent care bursts, bubbles, banners and seasonal snow
- **THEN** free heap does not trend downward and the device never reboots or freezes
