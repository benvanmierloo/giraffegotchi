## ADDED Requirements

### Requirement: Counted books
Every BOOK tap SHALL start reading as today. A read SHALL count as one book when it ends, if at the tap the pet was hatched, home, awake (before the tap wakes it from a nap) and not already reading, and at the end the same animal is active and home with the picker closed. Each animal SHALL keep its own count, and its counted books SHALL be at least 20 minutes apart. The first read after power-up SHALL not wait. Reading keeps its care and style effects.

#### Scenario: First book counts
- **WHEN** the hatched panda is awake at home, the child taps BOOK, and the reading ends
- **THEN** the panda's book count rises by one

#### Scenario: Tapping again right away
- **WHEN** the panda's last counted book was 3 minutes ago and the child taps BOOK again
- **THEN** the panda reads, and its book count stays the same

#### Scenario: Tap while already reading
- **WHEN** the panda is reading and the child taps BOOK again
- **THEN** the read goes on and counts at most once

#### Scenario: Reading in bed
- **WHEN** the pet is asleep and the child taps BOOK
- **THEN** the book does not count

#### Scenario: Holding BOOK for the picker
- **WHEN** the child holds BOOK until the species picker opens
- **THEN** the read that the press started does not count

#### Scenario: Swapped during the read
- **WHEN** the child taps BOOK on the panda and swaps to the duck before the reading ends
- **THEN** neither the panda nor the duck gains a book

#### Scenario: After a power cut
- **WHEN** the panda's last counted book was 5 minutes before the device lost power, and the child reads right after it boots
- **THEN** that book counts

#### Scenario: Books per animal
- **WHEN** the panda has read 5 books and the child swaps to the duck, which has read none
- **THEN** the duck's book count is 0 and the panda's stays 5

#### Scenario: Each animal waits on its own
- **WHEN** the panda's book counted 2 minutes ago and the child swaps to the duck and reads a book
- **THEN** the duck's book counts

### Requirement: The learning moment after a book
When a counted book's reading ends, a small spark burst SHALL show at the pet's head. If that book taught a new trick, the trick's banner SHALL show then, and the pet SHALL perform the trick once if a trick may start. A trick that may not start SHALL stay learned without being performed. An uncounted read SHALL end with no spark.

#### Scenario: A book that teaches
- **WHEN** the panda has read 1 counted book and finishes reading its second
- **THEN** sparks show at its head, a banner says it learned to wink, and it winks

#### Scenario: Learned while sick
- **WHEN** a sick panda finishes the counted book that teaches bow
- **THEN** the banner says it learned to bow, it does not bow now, and a later tap when it is well can make it bow

## MODIFIED Requirements

### Requirement: Learning tricks
Each animal SHALL earn play points: one per counted game, and one per cuddle session of at least 3 beats in one touch. At 3 points it SHALL learn flip, and at 7 points dance. Each animal SHALL also learn from counted books: wink at 2 books, bow at 4, peekaboo at 7, wiggle at 10 and the big jump at 14. A newly learned trick SHALL be announced by a banner and performed once.

#### Scenario: Learn flip
- **WHEN** the panda has 2 play points and the child finishes a catch round
- **THEN** a banner says the panda learned to flip, and the panda flips

#### Scenario: Points per animal
- **WHEN** the panda has learned dance and the child swaps to the duck, which has 1 play point
- **THEN** the duck knows no tricks yet

#### Scenario: Learn from books
- **WHEN** the panda has read 13 counted books and reads its fourteenth
- **THEN** it learns the big jump, and its play points are unchanged

#### Scenario: Two ways to learn
- **WHEN** the duck has 0 play points and has read 4 counted books
- **THEN** it knows wink and bow, and not flip or dance

### Requirement: Tricks are rig motion
A trick SHALL be a short series of held poses of the rig: whole-pixel steps of the whole pet and of the head, plus the rig's existing parts (ears or crest, tail flick, grin, shut eyes, a one-eye wink, star eyes, the "O" mouth and the tongue). Only the flip's top pose SHALL be turned (upside down). A trick SHALL keep the pet's blink and eye-follow, need no new art, and not replace the pet's pose. Only rigged animals SHALL perform tricks.

#### Scenario: Flip
- **WHEN** a rigged pet flips
- **THEN** it crouches, stretches up, shows upside down at the top with its eyes shut, and lands with a squash and sparks, about 1.1 s in all

#### Scenario: Dance
- **WHEN** a rigged pet dances
- **THEN** its head bops left, down and right to a steady beat, grinning with ear and tail flicks, then it does a small jump with sparks, about 1.6 s in all, and returns to its rest pose

#### Scenario: Wink
- **WHEN** a rigged pet winks
- **THEN** it glances aside with its head tilted, shuts one eye while grinning, then opens it again, about 1 s in all, and the pet as a whole does not move

#### Scenario: Bow
- **WHEN** a rigged pet bows
- **THEN** its head dips down with its eyes shut, holds there, and rises again with a grin and its ears up, about 1.4 s in all

#### Scenario: Peekaboo
- **WHEN** a rigged pet plays peekaboo
- **THEN** its head ducks with its eyes shut and holds, then pops up with star eyes, an "O" mouth and sparks, and settles with a grin, about 1.5 s in all

#### Scenario: Wiggle
- **WHEN** a rigged pet wiggles
- **THEN** its head wiggles quickly left and right with its tongue out, its eyes glancing and its tail flicking, about 1.2 s in all, and the pet as a whole does not move

#### Scenario: Big jump
- **WHEN** a rigged pet does the big jump
- **THEN** it crouches, its body leaps clearly higher than in the dance's jump (the head tucked in at the top) with star eyes and its ears up, and lands with a squash and sparks, about 1.2 s in all, without touching the top bar

#### Scenario: An animal without ears
- **WHEN** a rigged animal with no ears or crest does a trick that raises its ears
- **THEN** the trick plays without that cue and nothing is drawn in its place

### Requirement: Play progress survives power loss
Each animal's play points, learned tricks and counted books SHALL be saved and restored across power loss and species swaps. A device with no saved play record SHALL start with no points, no tricks and no books for every animal. A play record from before books existed SHALL keep its points, tricks and best catch counts, and start every animal at 0 books.

#### Scenario: Reboot keeps tricks
- **WHEN** the panda knows flip and the device loses power and boots again
- **THEN** the panda still knows flip

#### Scenario: Reboot keeps books
- **WHEN** the panda has read 6 counted books and the device loses power and boots again
- **THEN** the panda has 6 books, and its next counted book teaches peekaboo

#### Scenario: Update keeps old progress
- **WHEN** a device whose panda knows flip and dance, with a best catch of 12, is updated to this firmware
- **THEN** the panda still knows flip and dance, its best catch is still 12, and it has 0 books

### Requirement: Play text in Dutch and English
Every message from cuddles, the bath, bedtime and tricks SHALL come from the shared text table in Dutch and English, with the pet's name filled in. Dutch texts: "Hihi!", "Schrob me!", "Blinkend schoon!", "{name} kan nu een salto!", "{name} kan nu dansen!", "{name} kan nu knipogen!", "{name} kan nu buigen!", "{name} kan nu kiekeboe spelen!", "{name} kan nu wiebelen!", "{name} kan nu hoog springen!".

#### Scenario: Dutch trick banner
- **WHEN** the language is Dutch and Mochi learns flip
- **THEN** the banner reads "Mochi kan nu een salto!"

#### Scenario: English trick banner
- **WHEN** the language is English and Mochi learns dance
- **THEN** the banner reads "Mochi learned to dance!"

#### Scenario: Dutch book trick banner
- **WHEN** the language is Dutch and Mochi learns peekaboo from a book
- **THEN** the banner reads "Mochi kan nu kiekeboe spelen!"

#### Scenario: English book trick banner
- **WHEN** the language is English and Mochi learns the big jump
- **THEN** the banner reads "Mochi learned the big jump!"
