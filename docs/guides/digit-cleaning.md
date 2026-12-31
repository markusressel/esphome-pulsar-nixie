# Digit cleaning

Deposits build up on digits that are rarely lit. Such a digit gets dark spots, which is called cathode poisoning. In a clock this
happens to the first tube, which never shows more than 2. Lighting the digit burns the deposits off.

## The warning

The clock can't measure this. It estimates it from what the tubes showed, as **neglect**: how many hours a tube was lit without showing a
certain digit. Each minute in which the digit is lit takes away an hour.

When a digit reaches the **Neglect Warning Threshold** (100 hours by default), **Neglect Warning** switches on. **Most Neglected Digit** says
which one it is.

An automation can send you a message:

```yaml
triggers:
  - trigger: state
    entity_id: binary_sensor.nixiepixel_digit_cleaning_neglect_warning
    to: "on"
actions:
  - action: notify.notify
    data:
      message: "A digit of the nixie clock needs cleaning."
```

The entity ID may differ on your system.

## Automatic cleaning

Switch **Automatic Cleaning** on, and the clock cleans neglected digits by itself. It is off by default, because the time disappears
meanwhile. The clock keeps this setting over restarts and updates.

- It cleans one digit of a single tube at a time, for a minute, beginning with the most neglected one. That takes away 6 hours of neglect,
  see [Cleaning Effect](#the-numbers-behind-it).
- It starts when a digit reaches the **Automatic Cleaning Threshold**, 24 hours by default. Digits that the time shows wait up to about
  20 hours for their turn, so a lower value cleans them for nothing. Keep the Neglect Warning Threshold above it: the warning then tells
  you that the cleaning doesn't keep up.
- It also works while "Tubes" is off.
- While "Tubes" is on, the time is back for at least 4 minutes between two cleanings. While it is off, they follow each other without a
  pause. After a start of the clock it waits for 5 minutes.
- It goes before the [states](status.md) of the clock, e.g. the wait for the Wi-Fi.
- It never hides a timer, a text with a duration, or values on cue, and ends at once when one of them starts. The same goes for
  **Calibration**, and for the last minute of a [countdown](clock-faces.md#nothing-gets-in-the-way) and the first one after it.
- Switching **Clean Digits Now** off while it runs stops it. The next one comes after an hour at the earliest.

### Not while somebody is in the room

As long as **Prevent Automatic Cleaning** is on, the clock starts no automatic cleaning, and it stops a running one at once. The time it
ran still counts. This automation follows a presence sensor:

```yaml
mode: restart
triggers:
  - trigger: state
    entity_id: binary_sensor.living_room_presence
  # the clock forgets it when it restarts
  - trigger: state
    entity_id: switch.nixiepixel_digit_cleaning_prevent_automatic_cleaning
    from: "unavailable"
  # and after 24 hours
  - trigger: time_pattern
    hours: "/1"
actions:
  # also on while the presence is unknown
  - action: "switch.turn_{{ 'off' if is_state('binary_sensor.living_room_presence', 'off') else 'on' }}"
    target:
      entity_id: switch.nixiepixel_digit_cleaning_prevent_automatic_cleaning
```

The switch goes off by itself 24 hours after it was last switched on, so that a broken automation can't block the cleaning for good.
Switching it on again starts the 24 hours anew, also while it is on. To switch the automatic cleaning off for good, use **Automatic
Cleaning**.

### Suggested settings

The defaults fit together: **Automatic Cleaning Threshold** 24 hours, **Cleaning Effect** 6 hours per minute and **Neglect Warning
Threshold** 100 hours. If you change one, look at the others:

| You want | Change | Mind |
|---|---|---|
| More cleaning, because of dark spots | **Cleaning Effect** to 3 | About twice as much cleaning, and wear from it |
| Less cleaning | **Cleaning Effect** to 12 | About half as much, and dark spots become more likely |
| Less neglect in between | **Automatic Cleaning Threshold**, not below 20 hours | Doesn't change how much is cleaned in the long run, only how early |
| An earlier or later warning | **Neglect Warning Threshold**, at least 24 hours above the higher one of the other two | **Prevent Automatic Cleaning** can hold the cleaning back for 24 hours |

In a bedroom, prevent the automatic cleaning at night too: it lights a digit with full brightness, also while "Tubes" is off.

## Clean the digits by hand

Choose **Cleaning Tube**, **Cleaning Digit** and **Cleaning Duration**, and switch **Clean Digits Now** on. The clock then lights
these digits with full brightness instead of showing the time, also when "Tubes" is off, and goes back by itself. "All" digits take
turns, one second each.

Choose a single tube and digit, the ones of **Most Neglected Digit**. The minutes it needs are its neglect divided by the **Cleaning
Effect**: 10 minutes for 60 hours. The defaults, "All" tubes and digits for 1 minute, light each digit for only 6 seconds. Even a whole hour of
that takes away only about 5 hours of neglect.

Automations can do it in one step. `tube` is 1 to 6 or `all`, `digit` is 0 to 9 or `all`, and `minutes` goes up to 720 (12 hours):

```yaml
action: esphome.nixiepixel_start_digit_cleaning
data:
  tube: "1"
  digit: "7"
  minutes: 10
```

Switching **Clean Digits Now** off stops it early. A cleaning by hand always runs, whatever the switches for the automatic one say.

The flipping [effects and animations](animations.md) light each digit only for a fraction of a second. That is too short to clean it.

!!! warning "A single tube"
    It is lit without a pause, which is harder on it than normal operation. Use this only for a digit that needs it.

## The numbers behind it

**Cleaning Effect** says how many hours of neglect a minute of cleaning on a single tube takes away: 6 by default, 1 to 70 are possible.
With a higher value the clock cleans less, which spares the tubes, but dark spots become more likely. A digit that lights up unevenly
although it is cleaned needs a lower value. The automatic cleaning waits until a digit has at least as much neglect as a cleaning takes
away, also if its threshold is lower. When the time shows a digit, its neglect falls by a sixth of the value per minute (at full brightness).

There is little data about these tubes, and how much a cleaning helps is a guess. Lower the threshold if a digit has dark spots
without a warning. Sources and the model: [Tube wear](../development/tube-wear.md). What this means for the lifetime:
[How long the tubes last](tube-lifetime.md).
