# play-activities Specification

## Purpose

Defines how the child plays with the pet by touch in its world: rubbing to cuddle, tapping for a hop or trick, a sponge bath, the bedtime blanket and lights out, and the tricks the pet learns from play and cuddles.

## Requirements

### Requirement: Rub to cuddle
A drag that starts on the pet SHALL be a cuddle. The finger's travel over the pet SHALL be summed. Each 60 px of travel SHALL be one cuddle beat. Each beat SHALL add 3 Fun and show a heart at the finger, at most one beat every 300 ms.

#### Scenario: Rubbing earns hearts
- **WHEN** the child rubs back and forth across the pet for about two strokes
- **THEN** hearts appear under the finger, Fun rises by 3 per beat, and the pet looks happy

#### Scenario: Fast rubbing is paced
- **WHEN** the child rubs very fast
- **THEN** no more than one heart appears every 300 ms and the particle cap is never exceeded

### Requirement: Touch noise does not cuddle
Rub and scrub travel SHALL ignore movements under 2 px between touch samples. A single sample's movement SHALL count as at most 24 px. A finger resting still on the pet SHALL NOT produce cuddle beats.

#### Scenario: Resting finger
- **WHEN** the child holds a finger still on the pet for 5 s
- **THEN** no cuddle beat happens, while the eyes still follow the finger as the rig defines

#### Scenario: Touch glitch on release
- **WHEN** the panel reports a single 150 px jump as the finger lifts
- **THEN** it counts as no more than 24 px of travel

### Requirement: Tap on the pet
A touch on the pet that moves less than 10 px and lifts within 400 ms SHALL be a tap. A tap SHALL perform one of the animal's learned tricks at random. If none is known, or the animal has no rig, the pet SHALL do a small hop instead.

#### Scenario: Tap with a trick learned
- **WHEN** the rigged panda knows flip and the child taps it
- **THEN** the panda does a flip

#### Scenario: Tap an unrigged animal
- **WHEN** the active animal has no parts rig and the child taps it
- **THEN** it hops up and lands, with no rotation

### Requirement: Pet touch respects state
Cuddles, taps and the bath SHALL be inactive while the pet is an egg, at school or at grandma's. While the pet sleeps, a cuddle beat SHALL show a heart only, SHALL NOT change any need and SHALL NOT wake it.

#### Scenario: Cuddle a sleeping pet
- **WHEN** the pet is tucked in and the child rubs it
- **THEN** a heart appears, needs are unchanged, and the pet stays asleep

#### Scenario: At school
- **WHEN** the pet is at school and the child rubs where it would be
- **THEN** nothing happens

### Requirement: Sponge bath
The clean action SHALL start a bath. A sponge SHALL follow the finger wherever it touches. Scrub travel over the pet SHALL fill a visible progress bar. Soap bubbles SHALL rise from the sponge while it scrubs. About 500 px of scrubbing SHALL complete the bath.

#### Scenario: A full scrub
- **WHEN** the child starts a bath and scrubs the pet for about four strokes
- **THEN** the progress bar fills, bubbles rise along the way, and the bath completes

#### Scenario: Scrubbing beside the pet
- **WHEN** the child moves the sponge only over empty scene
- **THEN** the sponge follows but the progress bar does not grow

### Requirement: Bath result
A completed bath SHALL apply the core clean action once: Hygiene rises, and all poop sparkles away. It SHALL then end the bath with a sparkle burst and a picture bubble. Leaving a bath early SHALL change nothing and SHALL NOT be shown as a failure.

#### Scenario: Bath clears poop
- **WHEN** there are 3 poops and the child completes a bath
- **THEN** Hygiene rises as a clean gives, the 3 poops sparkle away, and the pet shows a clean picture bubble

#### Scenario: Left early
- **WHEN** the child ends a bath at half progress
- **THEN** Hygiene and poop are unchanged and the scene returns to normal

### Requirement: Bath ends cleanly
A bath SHALL end when it completes, when the child presses the bath control again, or after 30 s without a touch. While a bath is running, other care buttons SHALL end the bath first and then act.

#### Scenario: Forgotten sponge
- **WHEN** a bath is started and nobody touches the screen for 30 s
- **THEN** the sponge and progress bar disappear and nothing else changes

### Requirement: Bedtime blanket
During the night window, the tuck-in control SHALL open bedtime instead of tucking in at once. Bedtime SHALL show a blanket and a lamp beside the pet. Dragging the blanket onto the pet, or tapping it, SHALL lay it over the pet's body.

#### Scenario: Blanket by drag
- **WHEN** bedtime is open and the child drags the blanket over the pet and lets go
- **THEN** the blanket settles over the pet's body and the pet closes its eyes contentedly

#### Scenario: Blanket by tap
- **WHEN** bedtime is open and the child taps the blanket
- **THEN** the blanket moves onto the pet by itself

### Requirement: Lights out completes the tuck-in
Tapping the lamp during bedtime SHALL perform the tuck-in care action, which puts the pet to sleep and dims the screen. If the blanket is not on yet, it SHALL first be laid on automatically. Closing bedtime without the lamp SHALL leave the pet not tucked in, with no other effect.

#### Scenario: Blanket then lamp
- **WHEN** the blanket is on the pet and the child taps the lamp
- **THEN** the pet is tucked in, falls asleep under the blanket and the screen dims

#### Scenario: Lamp first
- **WHEN** the child taps the lamp before moving the blanket
- **THEN** the blanket lays itself on the pet and the pet is tucked in

### Requirement: Blanket follows sleep
The blanket SHALL stay drawn over the pet while it sleeps after a tuck-in. It SHALL be hidden while the pet is awake, including during a 5-minute night wake. At wake time, it SHALL be removed for the day.

#### Scenario: Morning
- **WHEN** a tucked-in pet reaches wake time
- **THEN** the blanket is gone and the pet is awake

### Requirement: Learning tricks
Each animal SHALL earn play points: one per counted game, and one per cuddle session of at least 3 beats in one touch. At 3 points it SHALL learn flip, and at 7 points dance. A newly learned trick SHALL be announced by a banner and performed once.

#### Scenario: Learn flip
- **WHEN** the panda has 2 play points and the child finishes a catch round
- **THEN** a banner says the panda learned to flip, and the panda flips

#### Scenario: Points per animal
- **WHEN** the panda has learned dance and the child swaps to the duck, which has 1 play point
- **THEN** the duck knows no tricks yet

### Requirement: Tricks are rig motion
A trick SHALL move the pet as a whole: offset, rotation, squash and stretch about a pivot. It SHALL keep the pet's current face, blink and eye-follow. A trick SHALL NOT need new art and SHALL NOT replace the pet's pose. Only animals with a parts rig SHALL perform tricks.

#### Scenario: Flip
- **WHEN** a rigged pet flips
- **THEN** it crouches, rises while turning one full rotation, and lands with a small squash, about 1 s in all

#### Scenario: Dance
- **WHEN** a rigged pet dances
- **THEN** it tilts and sways side to side with small hops on four beats, about 1.6 s in all, and returns to its rest pose

### Requirement: Tricks when happy
A rigged pet that knows a trick SHALL perform one after a finished game. Tricks SHALL NOT start while the pet is sick, asleep, eating, or in a full-screen game.

#### Scenario: Sick pet tapped
- **WHEN** a sick pet that knows flip is tapped
- **THEN** it does not flip

### Requirement: Play progress survives power loss
Each animal's play points and learned tricks SHALL be saved and restored across power loss and species swaps. A device with no saved play record SHALL start with no points and no tricks for every animal.

#### Scenario: Reboot keeps tricks
- **WHEN** the panda knows flip and the device loses power and boots again
- **THEN** the panda still knows flip

### Requirement: Play text in Dutch and English
Every message from cuddles, the bath, bedtime and tricks SHALL come from the shared text table in Dutch and English, with the pet's name filled in. Dutch texts: "Hihi!", "Schrob me!", "Blinkend schoon!", "{name} kan nu een salto!", "{name} kan nu dansen!".

#### Scenario: Dutch trick banner
- **WHEN** the language is Dutch and Mochi learns flip
- **THEN** the banner reads "Mochi kan nu een salto!"

#### Scenario: English trick banner
- **WHEN** the language is English and Mochi learns dance
- **THEN** the banner reads "Mochi learned to dance!"
