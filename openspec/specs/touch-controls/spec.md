# touch-controls Specification

## Purpose

Defines the pet's on-screen controls and their touch behavior: the care meters, the five action buttons, the long-press species picker, tap handling while dead, screen wake, and touch mapping.

## Requirements

### Requirement: Care meters
The top of the screen SHALL show four labeled meters: Hunger (H), Thirst (T), Fun (F) and Hygiene. Each SHALL be filled in proportion to its 0–100 value, shown in its own color, and turn red while the value is below the pet's low threshold. The meters SHALL update whenever a value changes.

#### Scenario: Meter goes low
- **WHEN** the Hunger value drops below the low threshold
- **THEN** the Hunger meter's fill turns red and its length matches the value

#### Scenario: Meter refills
- **WHEN** FEED is pressed and Hunger rises above the low threshold
- **THEN** the Hunger meter grows to the new value in its normal color

### Requirement: Action buttons
The bottom of the screen SHALL show five buttons: FEED, DRINK, PLAY, CLEAN and BOOK (shown with a book glyph). A press on a button SHALL trigger its care action and animation on the press edge, not on release.

#### Scenario: Feed press
- **WHEN** the user presses FEED while the pet is alive
- **THEN** the pet is fed and the eat animation starts on that press

#### Scenario: Play press rotates play kinds
- **WHEN** the user presses PLAY repeatedly
- **THEN** successive presses run the next supported play animation in rotation for the active animal

### Requirement: Fast-mash death and revival
Six fast taps in a row on care buttons SHALL kill the pet. While the pet is dead, care buttons SHALL do nothing, and six fast taps in a row on BOOK SHALL revive it.

#### Scenario: Mash kills
- **WHEN** the user taps care buttons six times in a row, each within the fast-tap window of the previous one
- **THEN** the pet dies and shows its dead pose

#### Scenario: Mash revives
- **WHEN** the pet is dead and the user taps BOOK six times in a row within the fast-tap window
- **THEN** the pet revives

### Requirement: BOOK tap and hold
While the pet is alive, a BOOK tap SHALL start reading immediately. Holding BOOK for the long-press duration SHALL open the species picker. Brief touch dropouts during a hold, as at the flaky panel edge, SHALL NOT cancel it.

#### Scenario: Hold opens picker
- **WHEN** the user holds BOOK for at least the long-press duration with momentary contact flicker
- **THEN** the species picker opens

### Requirement: Species picker
The picker SHALL take over the screen and show one tile per shipped animal, each with its icon and display name, plus a back control. Tapping a tile SHALL show a brief swapping indication and then swap to that animal. Tapping back SHALL return to the unchanged scene. Taps SHALL NOT reach the care buttons while the picker is open.

#### Scenario: Pick an animal
- **WHEN** the picker is open and the user taps the duck tile
- **THEN** a swapping indication appears and the duck becomes the active animal with its own saved stats

#### Scenario: Back out
- **WHEN** the picker is open and the user taps back
- **THEN** the picker closes and the same animal and scene are shown

#### Scenario: Picker layout adapts to species count
- **WHEN** the number of shipped animals changes
- **THEN** every animal still has a tile and the back control stays visible and tappable, with no tile overlapping another or going off-screen

### Requirement: Screen wake
The backlight SHALL dim after the idle timeout with no touch. Any tap SHALL restore full brightness, and the same tap SHALL still be handled as normal input.

#### Scenario: Tap while dimmed
- **WHEN** the screen is dimmed and the user presses FEED
- **THEN** the backlight returns to full and the pet is fed

### Requirement: Accurate touch mapping
The firmware SHALL use a single upright display orientation, and touch coordinates SHALL map to the control under the finger anywhere on the screen.

#### Scenario: Corner taps
- **WHEN** the user taps a control at each of the four screen corners (a meter at top-left, BOOK at bottom-right, FEED at bottom-left, the top-right meter)
- **THEN** each tap is handled by the control drawn under the finger
