# ui-text Specification

## Purpose

Defines how user-visible text is chosen and shown. Every message lives in one compiled table in Dutch (NL) and English (EN). Dutch is the default, because the pet's owner is a Dutch-speaking Belgian child.

## Requirements

### Requirement: Compiled string table
Every user-visible string SHALL come from one compiled table, keyed by a message id. Each entry SHALL hold an English text and a Dutch text. Firmware code SHALL NOT show user-visible text that is not in the table. Animal names are proper names and stay out of the table.

#### Scenario: A message has both languages
- **WHEN** a developer adds a new on-screen message
- **THEN** it is added to the table with an EN text and an NL text, and the UI shows it by its id

### Requirement: Current language with Dutch default
The firmware SHALL show text in the current language. When nothing else has chosen a language, the current language SHALL be a compiled default, set to Dutch. A later setting, such as the language choice that first-time setup adds, SHALL be able to override it.

#### Scenario: Fresh device
- **WHEN** the device boots with no language chosen
- **THEN** every message from the table shows in Dutch

#### Scenario: English chosen
- **WHEN** the current language is set to English
- **THEN** every message from the table shows in English

### Requirement: Fallback to English
If a message's Dutch text is missing or empty, the lookup SHALL return the English text. A lookup SHALL never return an empty or invalid string for a known id.

#### Scenario: Untranslated message
- **WHEN** the language is Dutch and a message has no Dutch text yet
- **THEN** its English text shows

### Requirement: Language change updates the screen
When the current language changes, every label currently on screen that comes from the table SHALL show the new language, without a reboot.

#### Scenario: Switch at runtime
- **WHEN** the language changes from Dutch to English while the scene is showing
- **THEN** the care button labels and any visible state message switch to English

### Requirement: Only characters the font can draw
Table text SHALL be UTF-8. Until a font with the Latin-1 glyph range ships (é ë è ï ö ü), every table text SHALL use only printable ASCII. A missing glyph would otherwise be dropped silently. Once that font ships, Dutch texts MAY use those diacritics.

#### Scenario: No vanished letters
- **WHEN** any Dutch message is shown with today's font
- **THEN** every character of the message is drawn
