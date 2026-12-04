# Spec Delta

## MODIFIED Requirements

### Requirement: Smooth animation rate
While the screen is at full brightness, ongoing scene animation (grass sway, clouds, birds, critters, idle poses, play effects) SHALL update at a rate that reads as smooth motion. It SHALL NOT slow touch response perceptibly. While the screen is dimmed to save power, animation MAY step at about 5 frames per second, and the first tap SHALL restore the smooth rate at once.

#### Scenario: Busy frame stays responsive
- **WHEN** a play animation runs while the grass sways and clouds drift
- **THEN** motion stays smooth and a button tap during it is acted on immediately

#### Scenario: Dimmed screen steps slowly
- **WHEN** the screen is dimmed and the pet dozes
- **THEN** the Z's and the scenery move in slower steps, and a tap brings smooth motion back at once
