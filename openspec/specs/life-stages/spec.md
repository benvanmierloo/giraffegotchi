# life-stages Specification

## Purpose

Gives each pet a life: it hatches from an egg, is named by its owner, grows from baby to grown-up over real days, celebrates each step with a party and a gift, and settles a style from how it was cared for. All of this survives power loss and species swaps.

## Requirements

### Requirement: First boot starts with an egg
When no valid life record exists, the panda SHALL be the active animal and SHALL appear as an egg in its world, instead of the pet. Every other animal SHALL be recorded as not yet started: its egg begins only when it is first picked.

#### Scenario: Brand-new device
- **WHEN** the device boots with no life record saved
- **THEN** the panda's world is shown with an egg where the pet would stand, and no pet is drawn

#### Scenario: Old save without life data
- **WHEN** the device boots with a valid care save from before this change but no life records
- **THEN** the panda is made the active animal and starts as an egg, the other animals are not yet started, and the care save is left untouched

### Requirement: Egg warms and hatches
The egg SHALL gain warmth on its own while the device is on, and SHALL gain extra warmth from each tap on it, up to a cap. It SHALL hatch when warmth is full. Taps SHALL shorten hatching to about 3–4 minutes, but SHALL NOT make it shorter than that. Untouched, it SHALL hatch in about 8–10 minutes.

#### Scenario: Tapping speeds hatching
- **WHEN** the user taps the egg steadily
- **THEN** the egg wobbles on each tap and hatches in about 3–4 minutes

#### Scenario: Left alone
- **WHEN** nobody touches the egg
- **THEN** it still hatches in about 8–10 minutes

#### Scenario: Cracks show progress
- **WHEN** the egg's warmth passes one third, two thirds, and nearly full
- **THEN** a first, second and third crack appear on the egg

### Requirement: Egg pauses care
While the active animal is an egg, its needs SHALL NOT change, it SHALL NOT become sick or go away, and boot catch-up SHALL NOT apply to it. When it hatches, its needs SHALL start full.

#### Scenario: Egg overnight
- **WHEN** the egg sits through a night, or the device is off for a day before the egg hatches
- **THEN** the egg is unchanged apart from its warmth, and the hatched baby starts with full needs

### Requirement: Egg survives power loss
Warmth and cracks SHALL be saved, so the egg resumes where it was after a power loss. The egg SHALL NOT gain warmth while the device is off.

#### Scenario: Battery runs flat mid-egg
- **WHEN** the egg is two-thirds warm and the battery runs flat, and the device is later powered again
- **THEN** the egg returns with its two cracks and two-thirds warmth, and continues from there

### Requirement: Egg screen replaces the care controls
While the active animal is an egg, the care buttons SHALL NOT be usable and the species picker SHALL NOT open. A press anywhere on the egg SHALL count as warming it.

#### Scenario: Press where a button would be
- **WHEN** the active animal is an egg and the user presses where the FEED button normally is
- **THEN** no care action happens and no picker opens

### Requirement: Hatch day is a home day
School mode SHALL NOT apply to an egg, SHALL NOT interrupt hatching or naming, and SHALL NOT apply to a baby on day 1. From day 2, the pet SHALL follow school mode as usual.

#### Scenario: Hatched on a school morning
- **WHEN** the egg hatches at 09:00 on a Tuesday and the baby is named
- **THEN** the baby stays home for the rest of Tuesday and goes to school on Wednesday at the usual time

#### Scenario: School starts while naming
- **WHEN** the naming keyboard is open on day 2 and the school start time passes
- **THEN** the keyboard stays open, and school mode begins only after OK

### Requirement: Hatching moment
When the egg hatches, it SHALL burst open with a sparkle effect and a short hatch banner, and the pet SHALL appear at baby size. The naming keyboard SHALL then open.

#### Scenario: Egg hatches
- **WHEN** the egg's warmth becomes full
- **THEN** the egg breaks open, the baby panda appears at baby proportions, and the naming keyboard opens

### Requirement: Naming keyboard
The naming screen SHALL show an on-screen keyboard of the letters A–Z, an accent key, a delete key, an OK key, and the name typed so far. It SHALL accept at most 8 letters, counted as letters (an accented letter counts as one), and no digits, spaces or symbols. The first letter SHALL be shown in upper case and the rest in lower case.

#### Scenario: Type a name
- **WHEN** the user types M, O, C, H, I
- **THEN** the name field shows "Mochi"

#### Scenario: Ninth letter refused
- **WHEN** the name already has 8 letters and the user presses another letter
- **THEN** the name stays at 8 letters

#### Scenario: Eight letters with accents
- **WHEN** the user types "Anaïsëlé" (8 letters, three of them accented)
- **THEN** all 8 letters are accepted and shown

#### Scenario: Delete a letter
- **WHEN** the user presses delete
- **THEN** the last letter is removed

### Requirement: Accented letters for names
The accent key SHALL switch the keyboard to a row of accented letters, at least é, è, ê, ë, à, ç, ï, ö and ü, and back to the plain letters. This allows Dutch, Belgian and French names such as Zoë, Noë, Chloë, Loïc, Inès and François. An accented first letter SHALL also be capitalised.

#### Scenario: Type Zoë
- **WHEN** the user types Z, O, then presses the accent key and ë
- **THEN** the name field shows "Zoë"

#### Scenario: Accented first letter
- **WHEN** the user's first letter is é
- **THEN** it is shown as "É"

### Requirement: Names are saved whole
The saved name SHALL keep every letter, accents included, for the full 8 letters. It SHALL be shown the same way everywhere after a restart.

#### Scenario: Accented name after power loss
- **WHEN** the panda is named "Loïc" and the device is powered off and on
- **THEN** the picker tile and the top bar still read "Loïc"

### Requirement: Life texts in Dutch and English
Every text this capability shows SHALL come from the shared Dutch/English text table, in the language chosen there (Dutch by default). This covers the egg hint, the naming title and OK key, the hatch and growing-up banners, and the day in the age slot. A pet's own name SHALL never be translated.

#### Scenario: Dutch by default
- **WHEN** the language is Dutch and the egg is shown
- **THEN** the hint reads "Tik op mij, dan word ik warm!"

#### Scenario: English
- **WHEN** the language is English and a kid party plays for "Bao"
- **THEN** the banner reads "Bao is a kid now!"

#### Scenario: Name is not translated
- **WHEN** the panda is named "Mochi" and the language changes
- **THEN** the name stays "Mochi" and only the surrounding text changes

### Requirement: Naming is confirmed with OK
OK SHALL save the name and close the keyboard. OK SHALL do nothing while the name is empty. The keyboard SHALL open pre-filled with the animal's default name, so pressing OK straight away keeps that name.

#### Scenario: Accept the suggestion
- **WHEN** the keyboard opens for the newly hatched panda and the user presses OK at once
- **THEN** the panda is named with its default name and the keyboard closes

#### Scenario: Empty name
- **WHEN** the user deletes every letter and presses OK
- **THEN** the keyboard stays open and no name is saved

### Requirement: Naming survives power loss
An animal that has hatched or been picked but not yet named SHALL reopen the naming keyboard at the next boot, or whenever it becomes active.

#### Scenario: Power lost while naming
- **WHEN** the battery runs flat while the naming keyboard is open
- **THEN** after power returns, the baby is shown and the naming keyboard opens again

### Requirement: The pet's name is shown
Once an animal is named, its name SHALL be used, in place of the built-in default name, everywhere the screen shows the pet's name: its species picker tile, its growing-up banners, and the top bar's name slot when the top bar exists.

#### Scenario: Picker shows the given name
- **WHEN** the panda is named "Bao" and the picker is opened
- **THEN** the panda's tile reads "Bao"

### Requirement: The pet's age is shown
When the screen has an age slot (the candy top bar), it SHALL show the active animal's day, for example "dag 2" in Dutch. The stage word is left out: the top bar has no room for it next to the name and the meters, and the stage shows in the pet's size and its growing-up party. It SHALL stay empty for an egg.

#### Scenario: Kid on day 3
- **WHEN** the active panda is a kid on day 3
- **THEN** the age slot reads "dag 3" in Dutch, or "day 3" in English

#### Scenario: Egg
- **WHEN** the active animal is still an egg
- **THEN** the age slot is empty

### Requirement: Every animal starts as its own egg
Every animal SHALL begin life as its own egg, and SHALL go through the same hatching, naming and stages as the panda. An animal's egg SHALL start the first time it is picked. Until it hatches, it has no day count.

#### Scenario: First pick of the duck
- **WHEN** the user picks the duck for the first time
- **THEN** the swap happens, and the duck's world shows the duck's egg

#### Scenario: Duck hatches
- **WHEN** the duck's egg hatches
- **THEN** a baby duck appears, the naming keyboard opens pre-filled with the duck's default name, and the duck's day 1 is that local date

#### Scenario: Second visit
- **WHEN** the user picks an already hatched and named duck again
- **THEN** the swap happens, and the duck is shown at its own stage with no keyboard

### Requirement: Each animal has its own egg look
Each animal's egg SHALL be drawn in code, with colours and a pattern from that animal's descriptor, so that each egg is recognisable without new art. For example: the giraffe's egg is cream with brown patches, the flamingo's is pink, the panda's is white with black patches, and the cheetah's is golden with black spots.

#### Scenario: Two different eggs
- **WHEN** the panda's egg and the flamingo's egg are each shown
- **THEN** the panda's egg is white with black patches and the flamingo's is pink, with no image files involved

### Requirement: Picker shows eggs for unhatched animals
In the species picker, an animal that has not hatched SHALL show its own small egg, in its egg look, in place of its icon. An animal that has no parts rig yet SHALL show a sleeping egg (dimmed, with a "z") and SHALL NOT be pickable. A tap on a sleeping egg SHALL do nothing.

#### Scenario: Unhatched tile
- **WHEN** the picker is opened and the flamingo has never been picked
- **THEN** the flamingo's tile shows a small pink egg

#### Scenario: Animal without parts
- **WHEN** an animal has no parts rig in the firmware and the picker is opened
- **THEN** its tile shows a dimmed sleeping egg, and tapping it does nothing

#### Scenario: Hatched tile
- **WHEN** the panda has hatched and is named "Bao"
- **THEN** its tile shows its icon and reads "Bao"

### Requirement: Stages follow real days
A hatched animal's stage SHALL come from its day number. Day 1 is the local calendar date it hatched, and each later local date adds one. Days 1–2 SHALL be baby, days 3–4 kid, days 5–6 teen, and day 7 onward grown-up.

#### Scenario: Late-evening hatch
- **WHEN** the egg hatches at 23:00 on Monday
- **THEN** the pet is a baby on Monday and Tuesday, a kid on Wednesday and Thursday, a teen on Friday and Saturday, and a grown-up from Sunday

#### Scenario: Days away still count
- **WHEN** a baby hatched on Monday spends Tuesday at grandma's, Wednesday at school, and Thursday with a flat battery, and boots with network time on Friday
- **THEN** it is on day 5 and is a teen: every calendar day counts, wherever the pet was

#### Scenario: Month and year boundary
- **WHEN** the egg hatches on 30 December
- **THEN** 1 January is day 3 and the pet is a kid

### Requirement: Stages never go backwards
The saved stage SHALL never decrease, even if the clock moves backwards or later reads as unknown.

#### Scenario: Clock goes back
- **WHEN** a teen boots with a clock set wrongly to before its hatch date
- **THEN** it stays a teen

### Requirement: Stages advance without a clock
If no valid clock is available, the pet SHALL count its powered-on time since hatching, and every 24 hours of it SHALL count as one more day. When a valid clock becomes available, the later of the two day counts SHALL be used.

#### Scenario: No WiFi ever
- **WHEN** the pet hatched and the device has never had a valid clock, but has been powered on for 48 hours since
- **THEN** it is on day 3 and is a kid

#### Scenario: Hatched offline, synced later
- **WHEN** the egg hatched with no clock, and a later boot gets a valid clock
- **THEN** the day count continues from the powered-on count and from then on follows the calendar, never stepping back

### Requirement: Stage recomputed at boot
At every boot, the stage of each hatched animal SHALL be recomputed before the care rules' boot catch-up runs. The catch-up SHALL then use the recomputed stage's needs multiplier.

#### Scenario: Off for four days
- **WHEN** a baby on day 2 is switched off and powered again on day 6
- **THEN** it boots as a teen, its catch-up uses the teen multiplier, and one party for becoming a teen is pending

### Requirement: Stage sizes
Each stage SHALL draw the pet with the same parts at a stage-specific scale, with the feet staying in place:
- baby: body about 0.45, head about 0.62, eyes about 1.15 times the head;
- kid: about 70% of grown-up;
- teen: about 85% of grown-up;
- grown-up: native size.

#### Scenario: Kid size
- **WHEN** the active panda is a kid
- **THEN** it is drawn at about 70% of its grown-up height, standing on the same ground line

#### Scenario: Grown-up size
- **WHEN** the active panda is a grown-up
- **THEN** it is drawn at its native size

### Requirement: Growing-up party
A stage change SHALL be recorded at once, but its party SHALL wait until the pet is home (not at school or grandma's), awake, and the screen is touched. The party SHALL show confetti, a banner naming the pet and its new stage, and the pet growing to its new size. Each stage SHALL be celebrated at most once.

#### Scenario: Midnight boundary
- **WHEN** a baby becomes a kid at midnight while sleeping, and the user touches the screen the next morning after it wakes
- **THEN** a confetti burst plays, a banner reads, for example, "Bao is nu een kind!", and the pet grows to kid size

#### Scenario: Stage changes during school
- **WHEN** a party is pending while the pet is at school
- **THEN** the party waits until the pet is home and the screen is touched

#### Scenario: Party survives power loss
- **WHEN** a stage change is pending and the battery runs flat before anyone sees it
- **THEN** the party plays after power returns, when the pet is awake and the screen is touched

#### Scenario: Several stages skipped
- **WHEN** the pet crosses more than one stage boundary while off
- **THEN** exactly one party plays, for the newest stage

### Requirement: Party gifts
Each party SHALL give a gift accessory:
- becoming a kid gives a bow;
- becoming a teen gives a star clip;
- becoming a grown-up gives the accessory of the pet's style.

Gifts for skipped stages SHALL still be given. The pet SHALL wear its most recent gift.

#### Scenario: Teen party gift
- **WHEN** the teen party plays
- **THEN** a star clip appears on the pet's head and replaces the bow

#### Scenario: Skipped kid party
- **WHEN** a baby jumps straight to teen across a power loss
- **THEN** both the bow and the star clip are recorded as received, and the star clip is worn

### Requirement: Accessory follows the head
A worn accessory SHALL be drawn at the rig's head anchor. It SHALL move with the head's breathing and lean, and scale with the head across stages. Animals without a rig SHALL wear no accessory.

#### Scenario: Head leans toward the finger
- **WHEN** the pet wearing a bow leans its head toward a touch
- **THEN** the bow moves with the head and stays in the same place on it

### Requirement: Style counters
While a hatched animal is a baby, kid or teen and is active, its care actions SHALL add to style counters:
- clean adds to sparkly;
- play adds to sporty;
- reading, and a tuck-in within the bedtime hour, add to sleepyhead;
- a snack adds to foodie.

Meals and drinks SHALL NOT count, since they are needs. The counters SHALL saturate rather than overflow, and SHALL be saved.

#### Scenario: Snack counts toward foodie
- **WHEN** a kid is given a snack
- **THEN** its foodie counter increases and the other counters do not

#### Scenario: Grown-ups stop counting
- **WHEN** a grown-up is played with
- **THEN** no style counter changes

### Requirement: Style settled at grown-up
When an animal becomes a grown-up, its style SHALL be chosen and then never change:
- each counter is weighted by how often that kind of care normally happens;
- the highest weighted counter wins;
- ties go in the order sparkly, sporty, sleepyhead, foodie;
- a pet with no counted care is sparkly.

#### Scenario: Lots of play
- **WHEN** a pet reaches grown-up after far more play than its other weighted care
- **THEN** its style is sporty, and its grown-up gift is a sweatband

#### Scenario: Tie
- **WHEN** the sparkly and foodie weighted counters are equal and highest
- **THEN** the style is sparkly

### Requirement: Style is shown
A grown-up's style SHALL show as its accessory: a tiara for sparkly, a sweatband for sporty, a nightcap for sleepyhead and a chef hat for foodie. Every few minutes, while the pet is home, content and awake, it SHALL also do one small idle flourish for its style:
- sparkly: a sparkle burst;
- sporty: a hop;
- sleepyhead: a yawn;
- foodie: a snack picture bubble.

No new body art SHALL be needed.

#### Scenario: Sleepyhead grown-up idles
- **WHEN** a sleepyhead grown-up is content and awake for several minutes
- **THEN** it wears a nightcap and now and then gives a yawn

### Requirement: Babies need more
Need decay and poop timing SHALL be sped up by the stage's factor, on top of every other rate change such as school mode. The factors are about 1.5 for a baby, 1.25 for a kid, and 1.0 for a teen or grown-up. The stage factor SHALL NOT change the sick or grandma timers.

#### Scenario: Baby gets hungry sooner
- **WHEN** a baby and a grown-up start with the same full needs, under the same conditions
- **THEN** the baby's needs empty in about two-thirds of the grown-up's time

#### Scenario: Baby at school time
- **WHEN** a baby is in school-mode hours
- **THEN** its decay is the school-mode rate multiplied by 1.5

#### Scenario: Sick timer unchanged
- **WHEN** a baby's need sits at zero
- **THEN** it takes the same time to become sick as a grown-up's would

### Requirement: Little ones nap
During the day, outside school-mode hours, a baby SHALL nap for about 20 minutes after about 90 minutes awake, and a kid after about 3 hours awake. While napping, the pet SHALL look asleep and its needs SHALL NOT drop. Any tap or care action SHALL end the nap gently. Teens and grown-ups SHALL NOT nap.

#### Scenario: Baby nap
- **WHEN** a baby has been awake for about 90 minutes in the daytime
- **THEN** it falls asleep for about 20 minutes, and its needs hold steady meanwhile

#### Scenario: Tap ends a nap
- **WHEN** the user taps a napping baby
- **THEN** it wakes, and its next nap is a full awake period away

### Requirement: Every animal keeps its own life
Every animal SHALL keep its own life record: hatch time, name, stage, egg warmth, style counters, style, gifts and pending party. Swapping animals SHALL NOT change another animal's record. A hatched animal's age SHALL follow its own hatch date, whether or not it is active. An inactive animal's needs SHALL stay frozen as saved, as care already does, and an inactive egg SHALL NOT gain warmth.

#### Scenario: Away for a day
- **WHEN** the baby panda is swapped out on day 2 and picked again on day 3
- **THEN** the panda is a kid with its kid party pending, and the duck's record is unchanged

#### Scenario: Needs frozen, age not
- **WHEN** the kid duck is swapped out with Hunger 60 for three days
- **THEN** when picked again it is three days older, with Hunger still 60 before any catch-up

#### Scenario: Swap during a pending party
- **WHEN** a party is pending for the panda and the user swaps to the duck
- **THEN** no party plays for the duck, and the panda's party plays the next time it is active, awake and touched

### Requirement: Life data has its own versioned save
The life records SHALL be saved in their own versioned save, separate from the care save. A missing life save SHALL be treated as a first boot. A change to the life save layout SHALL migrate the records, never reset them. A life save in no known format SHALL start fresh, without a boot loop. A care-save change SHALL never touch the life save.

#### Scenario: Upgrade from the care-only save
- **WHEN** the device boots with a valid care save from before this change and no life save
- **THEN** every animal keeps its needs, poop and weight, the panda becomes the active egg, and the other animals are not yet started

#### Scenario: A later life-save version
- **WHEN** a future update changes the life save layout on a device whose panda is a named teen
- **THEN** after the update the panda is still a teen with the same name, style counters and gifts

#### Scenario: Care save changes
- **WHEN** a future update changes only the care save layout
- **THEN** every animal keeps its name, stage, style and gifts
