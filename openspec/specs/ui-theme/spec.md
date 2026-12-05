# ui-theme Specification

## Purpose

Defines the candy look of the pet's on-screen controls:

- one shared palette with day and night variants;
- a rounded font;
- the top bar with the pet's name and slots;
- the round, list-driven action bar with its picture icons;
- the themed state message.

Which actions exist, and what the meters mean, are defined elsewhere (`touch-controls`, `care-rules`).

## Requirements

### Requirement: Shared candy palette
Every on-screen control SHALL take its colours from one shared theme: bubblegum pink, mint, sunshine yellow, cream/white surfaces and dark ink text. No control SHALL use its own hard-coded colours outside the theme. This covers the top bar, meters, buttons, speech bubble, banner, state message and species picker.

#### Scenario: Controls share the palette
- **WHEN** the main screen and the species picker are each shown in daytime
- **THEN** both use only the theme's pink, mint, yellow, cream and ink colours for their panels, tiles, buttons and text

### Requirement: Day and night chrome
The theme SHALL have a day variant and a night variant. During the night phases (dusk and night), the top bar SHALL switch to a navy surface with light text, and back at dawn. The speech bubble, banner and state message SHALL stay light, so they read against the dark sky. The switch SHALL happen with the scene's day/night change, without disturbing the pet or controls.

#### Scenario: Dusk switches the chrome
- **WHEN** the day/night phase changes from sunset to dusk
- **THEN** the top bar turns navy with light text in the same frame the sky changes, and every button stays where it was and keeps working

#### Scenario: Dawn switches back
- **WHEN** the phase changes from night to dawn
- **THEN** the top bar returns to its light day surface with dark text

### Requirement: Biome palettes harmonise with the theme
Each shipped animal's biome SHALL keep its own sky and ground palette. Its day phases SHALL read as a soft pastel sky, and its night phases as a deep navy sky, so the candy controls sit well on every world. Every animal SHALL still have a visibly distinct world.

#### Scenario: Every world reads pastel by day
- **WHEN** each shipped animal is selected in turn during the day phase
- **THEN** each sky is a soft pastel shade, and no two animals share the same sky and ground pair

#### Scenario: Every world reads navy at night
- **WHEN** each shipped animal is selected in turn during the night phase
- **THEN** each sky is a deep navy shade on which the stars, the moon and the navy top bar are clearly visible

### Requirement: Rounded readable font
All on-screen text SHALL use one rounded display typeface, in no more than three sizes, legible on the device at arm's length. Every printable ASCII character, every Latin-1 accented letter (À–ÿ, such as é ë è ê ï í ö ó ü ú á à ç and their capitals) and the curly apostrophe ’ SHALL render. No character SHALL show as a missing-glyph box.

#### Scenario: Name and banner text render
- **WHEN** the pet's name, a bubble's text and a banner are shown
- **THEN** all three render in the rounded typeface with every character visible

#### Scenario: Dutch and accented names render
- **WHEN** the text "Chloë’s café" and the name "Inès" are shown
- **THEN** every accented letter and the apostrophe render correctly, with no missing-glyph boxes

### Requirement: Top bar
The top of the screen SHALL show a bar with the pet's name at the left and the four care meters at the right. The bar SHALL have two optional text slots after the name: an age line and a small status badge. Each slot SHALL take no space while empty. The meters SHALL NOT move when the name or slots change.

#### Scenario: Plain bar
- **WHEN** no age and no badge have been set
- **THEN** the bar shows only the name and the four meters

#### Scenario: Badge shown
- **WHEN** another feature sets the badge text to "school"
- **THEN** a small yellow badge reading "school" appears after the name, and the meters do not move

#### Scenario: Long name does not push the meters off-screen
- **WHEN** the name is 12 characters long
- **THEN** the name is shortened to fit and every heart of all four meters stays fully on-screen

### Requirement: List-driven action bar
The bottom row SHALL be built from an ordered list of one to six actions, each with a picture icon and a candy background colour. Buttons SHALL be spread evenly across the width in list order. A list of more than six SHALL log an error and show only the first six. An action's icon SHALL be changeable while running. Adding an action SHALL need only a new list entry.

#### Scenario: Buttons follow the list
- **WHEN** the bar is built from a list of five actions
- **THEN** five round buttons appear, evenly spaced across the bottom, in list order

#### Scenario: Six actions fit
- **WHEN** the list has six actions
- **THEN** six buttons appear, evenly spaced, with no overlap and every button fully on-screen

#### Scenario: Too many actions
- **WHEN** a list of seven actions is given
- **THEN** an error is logged and only the first six buttons are shown

#### Scenario: Icon changes with state
- **WHEN** a feature changes one action's icon while the bar is shown
- **THEN** that button shows the new picture on the next frame, and its position and touch area stay the same

### Requirement: Round candy buttons
Each action button SHALL be a round, 36 px "bubble" with a darker rim at its lower edge and its picture icon centred. Pressing it SHALL push it visibly down and darken it until release. An action can be latched on (for a mode such as bath or bedtime); a latched button SHALL show a white ring.

#### Scenario: Press feedback
- **WHEN** the user presses and holds any button
- **THEN** the button visibly sinks and darkens until the finger lifts

#### Scenario: Latched action
- **WHEN** a feature marks an action as latched on
- **THEN** that button shows a white ring until it is unlatched

### Requirement: Generous button touch areas
Each button's touch area SHALL be larger than its visible circle. It SHALL extend sideways to its share of the row and down to the bottom screen edge. Taps slightly off the circle, or on the flaky bottom edge, SHALL still hit it. Neighbouring touch areas SHALL NOT overlap, and none SHALL reach up into the pet's area.

#### Scenario: Off-circle tap
- **WHEN** the user taps 8 px to the side of a button's circle, still within its share of the row
- **THEN** that button is pressed

#### Scenario: Bottom-edge tap
- **WHEN** the user taps the bottom screen edge below the rightmost button's circle
- **THEN** that button is pressed

#### Scenario: Pet's feet are not a button
- **WHEN** the user taps the pet's feet just above the button row
- **THEN** no button is pressed

### Requirement: Picture icons for every control
Every action in the action list, and every need meter, SHALL show a picture icon rather than a text label. The theme SHALL also provide the filled and empty heart, and the star, sparkle and seasonal particle pictures. All icons SHALL be built into the firmware, so no file on the filesystem is needed to show them.

#### Scenario: Every button has a picture
- **WHEN** the action bar is shown
- **THEN** every button shows a picture icon and no text label

#### Scenario: Icons without the filesystem
- **WHEN** the device boots with an empty sprite filesystem
- **THEN** every button, meter and effect icon still appears

### Requirement: Control text in the child's language
Every text label this theme shows, such as the picker's title and its back, more and swapping texts, SHALL come from the shared string table (`ui-text`, owned by `care-rules`). It SHALL be shown in the current language: Dutch by default, or English. Icons SHALL stay the main way controls are recognised; text is secondary.

#### Scenario: Dutch by default
- **WHEN** the device runs with the default language and the species picker is opened
- **THEN** the picker's title reads "Kies je dier" and its back control reads "Terug"

#### Scenario: English selected
- **WHEN** the language is set to English and the species picker is opened
- **THEN** the title reads "Choose your animal" and the back control reads "Back"

### Requirement: Themed state message
A short state message shown over the scene SHALL be drawn as a themed pill: cream surface, rounded ends, ink text in the rounded font, centred in the scene area. Examples are "see you after school!" or "I napped while you were gone!". It SHALL NOT cover the top bar or the action bar.

#### Scenario: Away message
- **WHEN** a feature shows the message "see you after school!"
- **THEN** it appears as a cream rounded pill in the middle of the scene, clear of the top bar and the buttons
