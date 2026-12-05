# Spec Delta

## MODIFIED Requirements

### Requirement: Screen wake
The backlight SHALL dim after the idle timeout with no touch. Any tap on a dimmed screen SHALL restore full brightness, and the same tap SHALL still be handled as normal input. A tap on a dark (sleeping) screen SHALL only wake it: the screen lights at full brightness and the tap SHALL NOT be handled as input.

#### Scenario: Tap while dimmed
- **WHEN** the screen is dimmed and the user presses FEED
- **THEN** the backlight returns to full and the pet is fed

#### Scenario: Tap while dark
- **WHEN** the screen is dark and the user presses where FEED is
- **THEN** the screen lights at full brightness and the pet is not fed
