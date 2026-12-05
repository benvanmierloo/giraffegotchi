# care-rules Specification

## Purpose

Defines the pet's care rules: how its four needs change over time, school mode, sickness and recovery, going to grandma's instead of dying, meals, snacks and weight, bedtime, gentle catch-up after power loss, and how care state is saved. The rules are kind: the pet never dies and never punishes.

## Requirements

### Requirement: World clock
All need timers (decay, poop, sick onset, time sick) SHALL run on a world clock. The world clock SHALL be paused while the pet sleeps at night or is at grandma's. It SHALL run at 1/4 speed while the pet is at school. Otherwise it SHALL run at real-time speed.

#### Scenario: Night pauses the world
- **WHEN** the pet sleeps through a 10-hour night
- **THEN** no need decays, no poop appears and no sick timer advances during that night

#### Scenario: School slows the world
- **WHEN** the pet spends 4 real hours at school
- **THEN** its needs, poop and sick timers advance as if 1 hour had passed

### Requirement: Slow need decay
Hunger, Thirst and Fun SHALL each lose 1 point per 4.8 minutes of world time, so a full need (100) empties in about 8 hours awake. Each need SHALL stay within 0–100.

#### Scenario: A full need empties in about a working day
- **WHEN** Hunger is 100 and 8 hours of world time pass with no care
- **THEN** Hunger is 0

#### Scenario: One step
- **WHEN** Hunger is 80 and 4.8 minutes of world time pass
- **THEN** Hunger is 79

### Requirement: Hygiene through poop
A poop SHALL appear every 70 minutes of world time, up to 4 on screen. Each poop timer tick SHALL lower Hygiene by 15, also when 4 poops are already showing. Hygiene SHALL NOT decay on a timer of its own. Cleaning SHALL remove all poop and restart the poop timer.

#### Scenario: Poop keeps counting at the cap
- **WHEN** 4 poops are showing, Hygiene is 40 and the poop timer ticks
- **THEN** no fifth poop appears and Hygiene drops to 25

#### Scenario: Hygiene empties in about 8 hours
- **WHEN** Hygiene is 100 and 8 h 10 min of world time pass with no cleaning
- **THEN** Hygiene is 0 and 4 poops are showing

### Requirement: Configured bedtime
The pet's night SHALL run from the configured bedtime to the configured wake time, in local time, every day. The compiled defaults from `care_config.h` are 20:00 and 07:00. The night window SHALL be independent of the sky's sunset/sunrise colours. Outside that window, the pet SHALL NOT sleep for the night.

#### Scenario: Bedtime starts the night
- **WHEN** the local clock reaches 20:00
- **THEN** the pet's night begins and it gets drowsy, waiting to be tucked in

#### Scenario: Summer evening
- **WHEN** it is 20:30 in summer and the sky still shows sunset colours
- **THEN** the pet is in its night window

### Requirement: Tuck in and lights out
During the night window, a tuck-in care action SHALL put the pet to sleep at once and turn the lights out: the screen dims at once. A tap SHALL restore full brightness, and normal idle dimming then applies. A care action at night SHALL still wake the pet for 5 minutes, then it SHALL sleep again. Outside the night window, the tuck-in action SHALL NOT be offered. The world SHALL be paused at night whether or not the pet is tucked in.

#### Scenario: Tucked in
- **WHEN** it is 20:10 and the child uses tuck-in
- **THEN** the pet sleeps immediately and the screen dims

#### Scenario: Night snack after tuck-in
- **WHEN** the pet is tucked in and the child gives it a meal at 22:00
- **THEN** it eats, stays awake for 5 minutes, then sleeps again without needing another tuck-in

#### Scenario: Untucked night still pauses needs
- **WHEN** it is 21:30, nobody has tucked the pet in, and an hour passes
- **THEN** the pet dozes and none of its needs change

### Requirement: Missed bedtime makes a grumpy morning
If the pet is not tucked in within 60 minutes after bedtime, it SHALL be grumpy after the next wake time. A tuck-in SHALL survive a reboot. A boot during the night SHALL NOT count as a new bedtime. A missed bedtime SHALL only affect the morning that directly follows it. Grumpy SHALL be a mood only. It SHALL show for up to 30 minutes of awake time, and only while no need is low and the pet is not sick. Any care action SHALL end it early. Grumpiness SHALL NOT change any need, weight or timer.

#### Scenario: Forgot to tuck in
- **WHEN** bedtime was 20:00 and nobody tucked the pet in by 21:00
- **THEN** at 07:00 the next morning the pet shows a grumpy mood

#### Scenario: Cheered up
- **WHEN** the pet is grumpy and the child plays with it
- **THEN** the grumpy mood ends and needs are exactly what play alone gives

#### Scenario: Reboot after tuck-in
- **WHEN** the pet was tucked in at 20:15 and the device reboots at 23:00
- **THEN** it is still tucked in and not grumpy the next morning

#### Scenario: Tucked in late but within the hour
- **WHEN** bedtime was 20:00 and the child tucked the pet in at 20:45
- **THEN** the pet is not grumpy the next morning

### Requirement: School mode
On the configured school days, between the configured start and end times, the pet SHALL be at school. The compiled defaults from `care_config.h` are Monday–Friday, 08:30–15:30 local. While it is at school, the pet SHALL be hidden and the after-school message SHALL show (NL "Tot na school!", EN "See you after school!"). The world clock SHALL run at 1/4 speed. At the end time, the pet SHALL be home again.

#### Scenario: School morning
- **WHEN** it is Tuesday 08:30
- **THEN** the pet leaves for school and "see you after school!" shows

#### Scenario: Weekend
- **WHEN** it is Saturday 10:00
- **THEN** the pet is home and the world clock runs at normal speed

#### Scenario: After school
- **WHEN** it is Tuesday 15:30
- **THEN** the pet is home, and its needs show the slowed-down school-day decay

### Requirement: Calling home early from school
While the pet is at school, a call-home action SHALL bring it home for the rest of that day's school window, so that holidays and sick days still work. The world clock SHALL then run at normal speed. The early return SHALL end when the school window ends.

#### Scenario: Holiday
- **WHEN** it is a weekday holiday at 10:00 and the child uses call-home
- **THEN** the pet comes home, care works normally, and it does not leave for school again until the next school day

### Requirement: Sickness starts after two hours at zero
The pet SHALL become sick after Hunger or Hygiene has stayed at 0 for 2 hours of world time. The onset timer SHALL reset whenever neither need is at 0. Once sick, the pet SHALL stay sick, even after the needs rise, until it recovers. Thirst and Fun at 0 SHALL NOT cause sickness.

#### Scenario: Two hours hungry
- **WHEN** Hunger has been 0 for 2 hours of world time
- **THEN** the pet becomes sick

#### Scenario: Fed in time
- **WHEN** Hunger has been 0 for 1 h 50 min and the child gives a meal
- **THEN** the onset timer resets and the pet does not become sick

#### Scenario: Sickness is not cured by the stat alone
- **WHEN** the pet is sick and only one meal raises Hunger to 100
- **THEN** the pet is still sick

### Requirement: Recovering from sickness
A sick pet SHALL recover when it is given medicine, or after it has received two care actions since becoming sick. Care actions are meal, snack, drink, play, clean and tuck-in. Reading does not count. On recovery, the sick state and both sick timers SHALL reset. Medicine SHALL do nothing when the pet is not sick.

#### Scenario: Medicine
- **WHEN** the pet is sick and the child gives medicine
- **THEN** the pet is no longer sick

#### Scenario: Two care actions
- **WHEN** the pet is sick and the child gives a meal and then cleans it
- **THEN** the pet is no longer sick after the second action

#### Scenario: Still empty after recovery
- **WHEN** the pet recovers through two drinks while Hunger is still 0
- **THEN** it is not sick, and the 2-hour onset timer starts again from zero

### Requirement: Going to grandma's instead of dying
The pet SHALL never die. After the pet has been sick for 24 hours of world time, it SHALL go to grandma's. At grandma's, the world clock SHALL be paused: no decay, poop or sickness. The pet SHALL be hidden, and a house the child can tap SHALL show.

#### Scenario: A day sick
- **WHEN** the pet has been sick for 24 hours of world time without recovering
- **THEN** it goes to grandma's, the pet is hidden and the house shows

#### Scenario: Nothing changes while away
- **WHEN** the pet has been at grandma's for three days
- **THEN** its needs, poop count and weight are exactly what they were when it left

### Requirement: Coming home from grandma's
Tapping the house SHALL bring the pet home. Each of Hunger, Thirst, Fun and Hygiene SHALL become at least 50 (a need already above 50 keeps its value). Poop SHALL be 0. The pet SHALL not be sick, and both sick timers SHALL be 0. Weight, name, age and every progress or care counter SHALL keep their values: nothing is lost.

#### Scenario: Half needs
- **WHEN** the pet comes home with Hunger 0, Thirst 12, Fun 70 and Hygiene 0
- **THEN** Hunger is 50, Thirst is 50, Fun is 70, Hygiene is 50, and poop is 0

#### Scenario: Nothing lost
- **WHEN** the pet comes home after a week at grandma's
- **THEN** its weight and all saved progress counters equal their values before it left

### Requirement: Care while away or at school
While the pet is at school or at grandma's, FEED, DRINK, PLAY, CLEAN and a BOOK tap SHALL stay on screen but do nothing. The context control SHALL offer only call-home. Holding BOOK SHALL still open the species picker.

#### Scenario: Buttons rest while away
- **WHEN** the pet is at grandma's and the child presses FEED
- **THEN** nothing happens to the pet's needs

#### Scenario: Picker still works
- **WHEN** the pet is at school and the child holds BOOK
- **THEN** the species picker opens

### Requirement: Meal fills the tummy
The FEED action SHALL be a meal: it SHALL set Hunger to 100 and leave weight unchanged.

#### Scenario: Meal
- **WHEN** Hunger is 20 and the child gives a meal
- **THEN** Hunger is 100 and weight is unchanged

### Requirement: Snack adds happiness and weight
A snack SHALL add 15 Fun, 10 Hunger and 2 weight, each clamped to its range.

#### Scenario: Snack
- **WHEN** Fun is 40, Hunger is 50, weight is 20 and the child gives a snack
- **THEN** Fun is 55, Hunger is 60 and weight is 22

### Requirement: Weight
Weight SHALL be a whole number between 10 and 40. A new pet SHALL start at 20. Play SHALL burn 1 weight per play, and a snack SHALL add 2. Weight SHALL have no penalty and SHALL NOT make the pet sick, sad or leave.

#### Scenario: Play burns weight
- **WHEN** weight is 22 and the child plays
- **THEN** weight is 21 and Fun rises as play always does

#### Scenario: Clamped
- **WHEN** weight is 40 and the child gives a snack
- **THEN** weight stays 40

### Requirement: Gentle catch-up after power loss
On boot, if network time is known and a valid last-seen time is saved, the active pet SHALL catch up the time it was off. The rules for the gap SHALL be the same as for awake time: night counts 0, school counts 1/4, and the result is capped at 4 hours of world time. If the device was off for at least 15 minutes, the pet SHALL say "I napped while you were gone!" A shorter gap, such as an ordinary reset or reflash, SHALL be caught up silently.

#### Scenario: Battery died overnight
- **WHEN** the battery died at 21:00 and the device is plugged in at 07:30 the next day
- **THEN** only the 30 minutes after wake time count, so the needs barely change

#### Scenario: Off for a weekend
- **WHEN** the device was off for two days
- **THEN** at most 4 hours of world time is caught up and the pet says it napped

### Requirement: Catch-up is kind
Catch-up SHALL NOT lower any need below 25, and SHALL NOT lower a need that is already below 25. It SHALL NOT advance the sick-onset or time-sick timers. It SHALL NOT send the pet to grandma's, and it SHALL NOT make the pet grumpy. Poop and Hygiene SHALL follow the normal poop timer for the caught-up time, within the same floor.

#### Scenario: Catch-up never empties a need
- **WHEN** Hunger was 30 and 4 hours of world time are caught up
- **THEN** Hunger is 25 and the pet is not sick

#### Scenario: A pet at grandma's stays there unchanged
- **WHEN** the pet was at grandma's when power was lost
- **THEN** nothing is caught up and it is still at grandma's on boot

### Requirement: Implausible gaps are ignored
Catch-up SHALL be skipped if the saved last-seen time is unknown, earlier than 2025-01-01, or later than the current time.

#### Scenario: Clock went backwards
- **WHEN** the saved last-seen time is later than the network time at boot
- **THEN** nothing is caught up and the pet loads exactly as saved

### Requirement: Clock-unknown fallback
When network time could not be set at boot, the pet SHALL skip catch-up, school mode and bedtime grumpiness, and SHALL save last-seen as unknown. Instead of the night window, the pet SHALL fall asleep (world paused) after 2 hours without a touch, and wake on the next touch.

#### Scenario: Offline night
- **WHEN** there is no WiFi at boot and nobody touches the device from 21:00 until 07:00
- **THEN** the pet sleeps from about 23:00, its needs pause, and it is not sick in the morning

#### Scenario: Offline then online
- **WHEN** the device ran offline, lost power, and later boots with network time
- **THEN** no catch-up happens, because last-seen was saved as unknown

### Requirement: Care state survives power loss
For each animal, the save SHALL hold these values:
- the four needs and the poop count;
- weight;
- whether the pet is sick or at grandma's;
- the sick-onset and time-sick timers to the minute;
- tonight's tuck-in and grumpy-morning flags.

It SHALL also hold the active animal and a last-seen time. Last-seen SHALL be rewritten at least every 5 minutes while the clock is known.

#### Scenario: Reboot doesn't cure
- **WHEN** the pet is sick and the device reboots
- **THEN** it is still sick, and its time-sick timer continues from the saved minute

#### Scenario: Last-seen stays fresh
- **WHEN** the device runs for 30 minutes with no need changing
- **THEN** the saved last-seen time is no more than 5 minutes old

### Requirement: Save migration keeps every animal
On the first boot after the update, a save in the previous format SHALL be migrated, not reset. Each animal's needs and poop SHALL be kept. Weight SHALL start at 20. Sick SHALL be cleared. A pet saved as dead SHALL become at grandma's. Last-seen SHALL be unknown. A save in neither format SHALL start fresh, without a boot loop.

#### Scenario: Upgrade keeps stats
- **WHEN** the giraffe was saved in the previous format with Hunger 40 and 2 poops
- **THEN** after the update it boots with Hunger 40, 2 poops and weight 20

#### Scenario: Prank-dead pet
- **WHEN** the panda was saved as dead in the previous format
- **THEN** after the update the panda is at grandma's and can be called home

### Requirement: Inactive animals stay frozen
Only the active animal SHALL follow the world clock and catch-up. Every other animal's care state SHALL stay exactly as saved until it becomes active again.

#### Scenario: Swap back later
- **WHEN** the child swaps from the panda to the duck, and swaps back to the panda a day later
- **THEN** the panda's needs, weight and sick state equal what they were at the swap

### Requirement: Configured care settings
The care rules SHALL read their schedule from one configured schedule. Its defaults SHALL be compiled in from one configuration header (`care_config.h`):
- the school days and the school start and end times;
- bedtime and wake time;
- the child's birthday (month and day).

This change offers no on-device editing. A later change, such as first-time setup, MAY override the configured values at runtime.

#### Scenario: Change the school schedule
- **WHEN** a developer changes the school end time in the configuration header and reflashes
- **THEN** the pet comes home from school at the new time

### Requirement: Every care action is reachable
The screen SHALL offer one context control besides today's five buttons. It SHALL show the call-home action while the pet is away or at school. Otherwise it SHALL show medicine while the pet is sick, tuck-in during the night window before tuck-in, and snack in all other cases.

#### Scenario: Sick pet
- **WHEN** the pet is home and sick
- **THEN** the context control offers medicine, and pressing it gives medicine

#### Scenario: Ordinary afternoon
- **WHEN** the pet is home, well and it is daytime
- **THEN** the context control offers a snack

### Requirement: Care runs on while the screen is dark
While the device sleeps with its screen dark, the active pet SHALL follow the care rules exactly as if the screen were on: night counts 0, school counts 1/4, and decay, poop, sickness, grandma's and the missed-bedtime rule all apply. The catch-up cap and its floor of 25 SHALL NOT apply to time spent dark, and waking SHALL NOT show "I napped".

#### Scenario: Dark through a school day
- **WHEN** the device goes dark at 08:00 on a school day with every need at 100, and the child taps it at 16:30
- **THEN** the needs show 30 minutes at full speed, 7 hours at 1/4 speed and 1 hour at full speed, exactly as if the screen had stayed on

#### Scenario: Dark overnight
- **WHEN** the device goes dark at 19:50 and wakes at 07:10
- **THEN** only the 10 minutes before bedtime and the 10 minutes after the wake time count against the needs

#### Scenario: Forgotten for two days
- **WHEN** the device is dark and untouched for two days with network time known
- **THEN** the pet gets hungry, can get sick and can go to grandma's exactly as if the screen had been on, and it never dies

#### Scenario: Missed bedtime while dark
- **WHEN** the device is dark from 19:00, lights up at bedtime, and nobody tucks the pet in within the hour
- **THEN** the pet is grumpy after the next wake time, as with the screen on
