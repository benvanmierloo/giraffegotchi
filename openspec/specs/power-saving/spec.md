# power-saving Specification

## Purpose

Makes the pet last on a battery: with nobody touching it, the pet dozes, the screen dims and slows down, and then the device goes dark and sleeps, waking instantly for a tap, the BOOT button or the day's schedule.

## Requirements

### Requirement: The pet dozes when left alone
After about 2.5 minutes without a touch, a pet that is home and on screen SHALL doze; the doze is the first idle step. A tap SHALL end the doze, and the tap SHALL still be handled as normal input.

#### Scenario: Left alone in the afternoon
- **WHEN** the pet is home and content at 16:00 and nobody touches the screen for 2.5 minutes
- **THEN** it dozes but still looks content (no nightcap, no Z's), and the screen stays bright

#### Scenario: Dozing does not stop the clock
- **WHEN** the pet dozes for 30 seconds during the day
- **THEN** its needs keep dropping at the normal rate

#### Scenario: Tap on a dozing pet
- **WHEN** the pet dozes and the child presses FEED
- **THEN** the doze ends and the pet is fed

### Requirement: The doze keeps the pet's real look
A dozing pet SHALL keep showing its real mood. It SHALL NOT show the sleeping look (closed eyes, nightcap, sleep mask, Z's), which belongs to real sleep only (night, a baby's or kid's nap, the clock-unknown nap).

#### Scenario: A grumpy pet dozes
- **WHEN** a grumpy pet is left alone in the morning until it dozes
- **THEN** it still looks grumpy, with no nightcap, sleep mask or Z's

#### Scenario: A real nap still looks asleep
- **WHEN** a baby pet's daytime nap starts
- **THEN** it shows the sleeping look, as it did before dozing existed

### Requirement: Dozing changes nothing else
While the pet dozes, the screen SHALL stay at full brightness and the full animation rate. Dozing SHALL NOT pause the world clock or change any need, mood or timer.

#### Scenario: Bright while dozing
- **WHEN** the pet has dozed for 20 seconds
- **THEN** the screen is at full brightness and the scenery moves at the normal rate

#### Scenario: Waking from a doze
- **WHEN** a happy pet dozes for 30 seconds and the child then taps the screen
- **THEN** the pet is still happy, and its poop and sick timers ran on as if it had never dozed

### Requirement: The screen dims and slows after the doze
About 30 seconds after the doze starts, the backlight SHALL dim to about 11%, and screen animation SHALL slow to about 5 frames per second. The pet SHALL keep dozing. A tap on a dimmed screen SHALL restore full brightness and the full animation rate, and the tap SHALL still be handled as normal input.

#### Scenario: Dim after the doze
- **WHEN** the pet has dozed for 30 seconds with no touch
- **THEN** the screen dims and the scenery moves in slower steps

#### Scenario: Tap while dimmed
- **WHEN** the screen is dimmed and the child presses PLAY
- **THEN** the screen is bright again, the pet wakes and the play starts

### Requirement: The device sleeps after the dim
About 1 minute after the screen dims with no touch, the device SHALL go dark. The backlight SHALL be off, the screen SHALL stop drawing and the device SHALL enter its low-power sleep. Before it sleeps, the pet's state SHALL be saved. Sleeping SHALL NOT restart the device or lose anything shown on the screen.

#### Scenario: Shelf for an hour
- **WHEN** nobody touches the device for an hour during the day
- **THEN** after about 4 minutes it is dark and stays dark, drawing only its sleep current

#### Scenario: Power lost while asleep
- **WHEN** the device sleeps and the battery runs flat
- **THEN** on the next power-up the pet comes back as it was saved when it went to sleep, under the normal boot rules

### Requirement: The away pet only dims and sleeps
While the pet is at school or at grandma's, it is hidden and SHALL NOT doze. The screen SHALL dim after the same idle time as the doze would start plus its 30 seconds, then go dark 1 minute later.

#### Scenario: At school
- **WHEN** the pet is at school and nobody touches the screen
- **THEN** no doze is shown, the screen dims after about 3 minutes and goes dark about 1 minute later

### Requirement: Lights out goes dark sooner
After a tuck-in turns the lights out, the device SHALL go dark about 1 minute later if nobody touches the screen, without the doze and dim stages. A tap SHALL wake it as from any dark screen.

#### Scenario: Tucked in and left
- **WHEN** the child tucks the pet in at 20:10 and does not touch the screen again
- **THEN** the screen goes dark at about 20:11 and stays dark until a tap or the morning wake time

### Requirement: Activity keeps the device awake
The idle chain SHALL NOT advance while the child is doing something or the pet is busy. This covers a game, the bath, bedtime with the blanket and lamp open, the play menu, eating, the growing-up party, a hatching egg, a finger on the screen and the kick ball. The idle time SHALL start counting when that activity ends.

#### Scenario: Long memory game
- **WHEN** the child thinks for 5 minutes without touching during a memory game
- **THEN** the screen does not dim or go dark while the game is open

#### Scenario: Party ends
- **WHEN** the growing-up party ends and nobody touches the screen
- **THEN** the pet dozes about 2.5 minutes after the party ended

### Requirement: Idle overlays close themselves
The species picker and the naming keyboard SHALL close after about 2.5 minutes without a touch, the same as cancelling them. The idle chain SHALL then continue from the normal scene.

#### Scenario: Forgotten picker
- **WHEN** the species picker is left open and nobody touches it
- **THEN** it closes without swapping the animal, and the pet then dozes, the screen dims and goes dark as usual

### Requirement: A tap wakes a dark screen
A tap anywhere on a dark screen SHALL wake the device at once. The screen SHALL light at full brightness and show the current scene. The waking tap SHALL only wake: it SHALL NOT press a button, touch the pet or start anything, also when it lands on a control. Input SHALL work normally from the next touch.

#### Scenario: Wake tap on FEED
- **WHEN** the screen is dark and the child taps where the FEED button is
- **THEN** the screen lights up and the pet is not fed

#### Scenario: Second tap acts
- **WHEN** the screen lit up from a tap and the child then presses FEED
- **THEN** the pet is fed

### Requirement: The BOOT button wakes a dark screen
A press of the board's BOOT button SHALL wake a dark screen in the same way as a tap. The BOOT holds for settings and factory reset SHALL keep working while the device is awake.

#### Scenario: BOOT press
- **WHEN** the screen is dark and a grown-up presses BOOT briefly
- **THEN** the screen lights up showing the pet

### Requirement: The schedule wakes the screen
When network time is known, a sleeping device SHALL light its screen by itself at the configured wake time, at bedtime, and at the end of the school window on a school day. The pet SHALL be shown as it really is at that moment: awake for the morning, sleepy at bedtime with tuck-in offered, or home from school. If nobody touches it, the idle chain SHALL run again.

#### Scenario: Morning
- **WHEN** the device has been dark since 20:31 and the wake time 07:00 arrives
- **THEN** the screen lights up at 07:00 and shows the pet waking up for the day

#### Scenario: Bedtime cue
- **WHEN** the device is dark at 19:58 and bedtime 20:00 arrives
- **THEN** the screen lights at 20:00 and offers tuck-in, so the child can tuck the pet in

#### Scenario: Home from school, nobody there
- **WHEN** the screen lights at 15:30 on a school day and nobody touches it
- **THEN** the pet dozes, the screen dims and then goes dark again

### Requirement: Other schedule changes happen in the dark
When network time is known, a sleeping device SHALL apply the start of the school window, and its own timed naps, at their times without lighting the screen. It SHALL then sleep again. The pet's care SHALL follow those changes exactly as if the screen had been on.

#### Scenario: School starts while dark
- **WHEN** the device is dark at 08:30 on a school day
- **THEN** the screen stays dark, and from 08:30 the pet's needs drop at school speed

### Requirement: Nightly time check
When network time was set at boot, the device SHALL check the time once a night while the pet sleeps, by restarting with the screen dark. It SHALL join the stored network, sync the time, turn Wi-Fi off and go back to sleep. The backlight SHALL stay off from the restart until the device sleeps again, not even a brief flash. The restart SHALL NOT count as a new bedtime, show "I napped" or change any need. If the check fails, the device SHALL keep its current clock.

#### Scenario: Clock corrected overnight
- **WHEN** the device has slept through two days and its clock has drifted by a minute
- **THEN** after the next night's check the clock is correct again, and the screen stayed dark throughout

#### Scenario: Router off at night
- **WHEN** the home network is off during the nightly check
- **THEN** the device keeps its clock, stays dark, and school and night keep working the next day

### Requirement: The screen never lights by itself at night
During the night window, the screen SHALL light only for a tap or a BOOT press. An unexpected restart during the night window, such as a crash, a watchdog reset or a low-battery reset, SHALL start with the screen dark and go back to sleep, as the nightly check does. A power-up by switching the device on, and a restart a grown-up asked for (settings), SHALL light the screen as usual.

#### Scenario: Nightly check in a dark bedroom
- **WHEN** the nightly time check restarts the device at 03:00
- **THEN** the screen shows no light at any moment, from the restart until the device sleeps again

#### Scenario: Low battery at night
- **WHEN** the battery is nearly flat and the device resets itself at 02:00
- **THEN** it starts with the screen dark, and keeps the screen dark if it resets again

#### Scenario: Switched on at night
- **WHEN** a grown-up switches the device on at 22:00
- **THEN** the screen lights and shows the sleeping pet

### Requirement: Setup mode never sleeps
Setup and settings mode SHALL keep their own idle dimming and SHALL NOT go dark or sleep.

#### Scenario: Setup left open
- **WHEN** the setup screen waits 10 minutes for a phone
- **THEN** the screen is dimmed but still visible, and the setup network stays up

### Requirement: Developer builds can stay awake
A developer build SHALL be able to switch the sleep stage off, so the device dims but never goes dark and serial debug keys keep working. A debug key SHALL move the device to the next idle stage at once. Each stage change SHALL be logged on the serial port.

#### Scenario: No-sleep build
- **WHEN** a no-sleep developer build is left alone for 10 minutes
- **THEN** the pet dozes and the screen dims, but it never goes dark
