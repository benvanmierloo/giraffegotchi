# Spec Delta

## MODIFIED Requirements

### Requirement: Action buttons
The bottom of the screen SHALL show round picture buttons: FEED, DRINK, PLAY, CLEAN, BOOK, and the care-rules context button, whose picture shows its current action. A press SHALL trigger the action and its animation on the press edge, not on release. PLAY SHALL open the play menu, and CLEAN SHALL start the sponge bath. While the pet is away, the care buttons SHALL do nothing except the context button and BOOK's hold.

#### Scenario: Feed press
- **WHEN** the user presses FEED while the pet is home
- **THEN** the pet is fed and the eat animation starts on that press

#### Scenario: Play press rotates play kinds
- **WHEN** the user presses PLAY and chooses Quick play, again and again
- **THEN** each choice runs the next supported play animation in rotation for the active animal

#### Scenario: Play press opens the play menu
- **WHEN** the user presses PLAY
- **THEN** the play menu opens on that press, offering Catch, Memory and Quick play

#### Scenario: Clean press starts a bath
- **WHEN** the user presses CLEAN
- **THEN** a sponge appears and the bath starts on that press, and Hygiene changes only when the bath completes

#### Scenario: Buttons show pictures
- **WHEN** the main screen is shown
- **THEN** the buttons are round, spaced evenly across the bottom, and show the pictures:

  | Button | Picture |
  |---|---|
  | FEED | food bowl |
  | DRINK | water drop |
  | PLAY | ball |
  | CLEAN | soap bubbles |
  | BOOK | open book |

#### Scenario: Context button picture follows the state
- **WHEN** the pet is at grandma's, then home and sick, then home at bedtime before tuck-in, then home otherwise
- **THEN** the context button shows a house, then medicine, then a moon, then a treat, and each press performs the matching action

#### Scenario: Care buttons rest while away
- **WHEN** the pet is at school and the user presses FEED
- **THEN** nothing happens, and pressing the context button (house) calls the pet home
