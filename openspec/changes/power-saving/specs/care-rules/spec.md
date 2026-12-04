# Spec Delta

## ADDED Requirements

### Requirement: Care runs on while the screen is dark
While the device sleeps with its screen dark, the active pet SHALL follow the care rules exactly as if the screen were on: night counts 0, school counts 1/4, and decay, poop, sickness, grandma's and the missed-bedtime rule all apply. The catch-up cap and its floor of 25 SHALL NOT apply to time spent dark, and waking SHALL NOT show "I napped".

#### Scenario: Dark through a school day
- **WHEN** the device goes dark at 08:00 on a school day with every need at 100, and the child taps it at 16:30
- **THEN** the needs show 30 minutes at full speed, 7 hours at 1/4 speed and 1 hour at full speed, exactly as if the screen had stayed on

#### Scenario: Dark overnight
- **WHEN** the device goes dark at 19:50 and wakes at 07:10
- **THEN** only the 10 minutes before bedtime and the 10 minutes after the wake time count against the needs

#### Scenario: Forgotten for two days
- **WHEN** the device is dark and untouched for two days with network time known
- **THEN** the pet gets hungry, can get sick and can go to grandma's exactly as if the screen had been on, and it never dies

#### Scenario: Missed bedtime while dark
- **WHEN** the device is dark from 19:00, lights up at bedtime, and nobody tucks the pet in within the hour
- **THEN** the pet is grumpy after the next wake time, as with the screen on
