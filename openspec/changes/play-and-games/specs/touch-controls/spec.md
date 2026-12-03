# Spec Delta

## MODIFIED Requirements

### Requirement: Action buttons
The bottom of the screen SHALL show a row of round picture buttons built from an ordered action list. The current list is five buttons:

- FEED (food bowl)
- DRINK (water drop)
- PLAY (ball)
- CLEAN (soap bubbles)
- BOOK (open book)

A press on a button SHALL trigger its care action and animation on the press edge, not on release. PLAY SHALL open the play menu, and CLEAN SHALL start the sponge bath.

#### Scenario: Feed press
- **WHEN** the user presses FEED while the pet is alive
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
- **THEN** the five buttons are round, spaced evenly across the bottom, and each shows its picture icon rather than a text label
