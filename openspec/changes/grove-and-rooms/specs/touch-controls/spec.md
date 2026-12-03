# Spec Delta

## MODIFIED Requirements

### Requirement: Action buttons
The bottom of the screen SHALL show a row of round picture buttons built from the current room's ordered action list (`world-rooms` names each room's actions). It SHALL be rebuilt when the room changes. A press on a button SHALL trigger its care action and animation on the press edge, not on release. The play menu's tiles SHALL be the Games corner's buttons, and the bath SHALL be the Bathroom's.

#### Scenario: Feed press
- **WHEN** the Kitchen is shown and the user presses the meal (FEED) button while the pet is home
- **THEN** the pet is fed and the eat animation starts on that press

#### Scenario: Play press rotates play kinds
- **WHEN** the Games corner is shown and the user presses quick play again and again
- **THEN** each press runs the next supported play animation in rotation for the active animal

#### Scenario: Play press opens the play menu
- **WHEN** the Games corner is shown
- **THEN** its bar offers catch, memory and quick play directly, instead of a menu panel

#### Scenario: Clean press starts a bath
- **WHEN** the Bathroom is shown and the user presses the bath button
- **THEN** a sponge appears and the bath starts on that press

#### Scenario: Buttons show pictures
- **WHEN** any room is shown
- **THEN** its buttons are round, spaced evenly across the bottom, and each shows its picture icon rather than a text label

#### Scenario: Room change swaps the bar
- **WHEN** the user moves from the Kitchen to the Bathroom
- **THEN** the meal, drink and snack buttons are replaced by the bath and medicine buttons, with no button of the Kitchen left
