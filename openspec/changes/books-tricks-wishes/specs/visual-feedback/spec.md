## ADDED Requirements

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

## MODIFIED Requirements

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
