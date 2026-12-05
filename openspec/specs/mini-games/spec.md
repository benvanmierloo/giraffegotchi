# mini-games Specification

## Purpose

Defines the play menu and the full-screen mini-games: catch the food and memory match. Covers when a game can start, how it is entered and left, the paused care clock while playing, the cheerful result and personal best, and what a game gives the pet. Games are just for fun, with no currency or rewards to collect.

## Requirements

### Requirement: Play menu
The device SHALL offer three play choices as large controls: Catch, Memory and Quick play. With today's single scene, the play action SHALL open them as a menu with a close control and tiles of at least 64 × 64 px. Quick play SHALL run the next supported short play animation, as PLAY did before.

#### Scenario: Open and close
- **WHEN** the child presses PLAY and then the close control
- **THEN** the menu shows three tiles, then closes with the pet and scene unchanged

#### Scenario: Quick play
- **WHEN** the child chooses Quick play twice
- **THEN** each choice runs the next supported play animation for the active animal and counts as a play

### Requirement: When games are available
Games and Quick play SHALL NOT start while the pet is an egg, at school or at grandma's. While the pet sleeps after a tuck-in, the play action SHALL show a sleepy picture bubble and start nothing. A sick pet SHALL be able to play.

#### Scenario: Play at bedtime
- **WHEN** the pet is tucked in and the child presses the play action
- **THEN** a sleepy bubble shows, no menu or game opens, and the pet stays asleep

#### Scenario: At grandma's
- **WHEN** the pet is at grandma's
- **THEN** no game can be started

### Requirement: Games take over the screen
Starting a game SHALL hide the care controls and the top bar. While a game is open, the species picker SHALL NOT open and no care action SHALL run. Each game SHALL show a close control of at least 44 × 44 px that is always visible.

#### Scenario: Buttons are hidden
- **WHEN** a catch round is running
- **THEN** no care button or meter is visible, and the close control is at a screen corner

### Requirement: No care decay while playing
While a game is open, no need SHALL decay, no poop SHALL appear and no sick or away timer SHALL advance. The time spent in the game SHALL NOT be charged to the needs when the game ends.

#### Scenario: Long memory game
- **WHEN** Hunger is 50 and the child plays memory for 4 minutes
- **THEN** Hunger is 50 when the child leaves the game, apart from what the game itself gives

### Requirement: Games end on their own
A game SHALL end when its round is over, when the child taps close, or after 60 s without a touch. Ending a game SHALL return to the scene the child came from, with the pet's state otherwise unchanged.

#### Scenario: Walked away
- **WHEN** a memory game with two pairs found is left untouched for 60 s
- **THEN** it closes by itself, counts as a play, and the pet's needs start changing again

### Requirement: A game counts as play
A game with at least one catch or one pair found SHALL count once as a play action when it ends. Fun rises and weight burns as the care rules define for play, and the animal gets one play point. A game with nothing caught or found SHALL change nothing and SHALL NOT show a failure. Games SHALL give no currency, prizes or items.

#### Scenario: Short round
- **WHEN** a catch round ends with 4 catches
- **THEN** the pet gets one play's Fun and weight burn and one play point, and nothing else is awarded

#### Scenario: Nothing caught
- **WHEN** the child closes a catch round with no catches
- **THEN** no play is counted and a kind "let's try again!" bubble shows

### Requirement: Cheerful result
When a game ends with something caught or found, a banner SHALL praise the result: the number caught for catch, or that all pairs were found for a complete memory board.

#### Scenario: Catch result
- **WHEN** a catch round ends with 15 catches
- **THEN** a banner shows 15 caught and a word of praise

### Requirement: Personal best
Each animal SHALL keep its best catch count. When a round beats it, the result banner SHALL add a "new best!" line and the new best SHALL be saved. A round that doesn't beat it SHALL show no comparison.

#### Scenario: New best
- **WHEN** the panda's best is 12 and a round ends with 14 catches
- **THEN** the banner adds "new best!" and the panda's best becomes 14, also after a reboot

#### Scenario: Below best
- **WHEN** the panda's best is 14 and a round ends with 9 catches
- **THEN** the banner praises 9 caught and says nothing about the best

### Requirement: Catch round
A catch round SHALL last 15 s and show the time left and the catch count. Items SHALL fall from the top at about 60 to 110 px per second. A new item SHALL appear about every 0.7 s, with at most 5 falling at once. Items that reach the ground SHALL vanish without penalty.

#### Scenario: Round timing
- **WHEN** a catch round starts
- **THEN** items begin to fall, the timer counts down from 15, and the round ends at 0 with the result banner

### Requirement: Catch uses the animal's own food
Falling items SHALL be the active animal's own food image, with about one in seven being a star. If the animal's food art is missing, every item SHALL be a star. The game SHALL NOT use another animal's food or a generic fallback food.

#### Scenario: Panda catches bamboo
- **WHEN** the panda plays catch
- **THEN** bamboo stalks and the occasional star fall

#### Scenario: Missing food art
- **WHEN** the active animal's food image is absent
- **THEN** only stars fall and the game runs normally

### Requirement: Pet follows the finger
During catch, the pet SHALL stand on the bottom of the screen and move left and right toward the finger's x position at no more than about 400 px per second. It SHALL stay fully on-screen. A touch anywhere on the screen, except the close control, SHALL steer.

#### Scenario: Steering
- **WHEN** the child touches near the left edge
- **THEN** the pet glides left until its centre is under the finger or it reaches the edge, and stays visible

### Requirement: Catching
An item SHALL be caught when it passes the pet's mouth within a catch zone. The zone's width SHALL scale with the pet's current drawn size. A caught item SHALL vanish with a small burst and add 1 to the catch count, or 2 for a star.

#### Scenario: Catch a star
- **WHEN** a star falls into the pet's mouth
- **THEN** it vanishes with a sparkle and the count rises by 2

#### Scenario: Smaller pet
- **WHEN** the pet is drawn at a kid's smaller size
- **THEN** the catch zone is narrower in proportion, and items it visibly reaches are still caught

### Requirement: Memory match board
Memory SHALL show 12 face-down cards in a 4 × 3 grid: six different animal icons, two of each, shuffled. If more than six animals ship, six SHALL be chosen at random each game. There SHALL be no timer and no limit on tries.

#### Scenario: New board
- **WHEN** memory starts
- **THEN** 12 face-down cards fill the screen in four columns and three rows, each at least 64 px wide

### Requirement: Flipping cards
A tap on a face-down card SHALL turn it face up. When two cards are face up:
- if they match, they SHALL stay up with a sparkle;
- if they differ, they SHALL turn back down after about 0.8 s, and taps on other cards in that time SHALL be ignored.

#### Scenario: A pair
- **WHEN** the child turns up two duck cards
- **THEN** both stay face up and sparkle

#### Scenario: Not a pair
- **WHEN** the child turns up a duck and a giraffe
- **THEN** both turn back down after a short moment, with no sound or sign of failure

### Requirement: Board complete
When all six pairs are found, the game SHALL end with the result banner.

#### Scenario: All pairs
- **WHEN** the sixth pair is found
- **THEN** a banner says all pairs were found and the game returns to the scene

### Requirement: Best scores survive power loss
Each animal's best catch count SHALL be saved in the play record when it changes, and restored at boot. A device with no saved play record SHALL start every animal with no best.

#### Scenario: Battery runs flat
- **WHEN** the panda's best is 14 and the battery runs flat
- **THEN** after charging and booting, the panda's best is still 14

### Requirement: Game text in Dutch and English
Every game message SHALL come from the shared text table in Dutch and English, with numbers filled in. Dutch texts: "Vangen", "Memory", "Snel spelen", "{n} gevangen! Goed gedaan!", "Alle paren gevonden!", "Nieuw record!", "Nog eens proberen?", "Sst... slapen".

#### Scenario: Dutch round end
- **WHEN** the language is Dutch and a catch round ends with 15 catches
- **THEN** the banner reads "15 gevangen! Goed gedaan!"

#### Scenario: English round end
- **WHEN** the language is English and the same round ends
- **THEN** the banner reads "15 caught! Well done!"

### Requirement: Games fit the device
Games SHALL NOT allocate more than about 4 KB in any single allocation at runtime. They SHALL NOT need more free heap than the species picker. With a full catch round running, motion SHALL stay smooth and the close control SHALL respond at once.

#### Scenario: Repeated games
- **WHEN** the child plays ten catch rounds and ten memory games in a row
- **THEN** the device never reboots or freezes, and free heap after the last game matches free heap before the first
