# Digit cleaning

Deposits build up on digits that are rarely lit. Such a digit gets dark spots, which is called cathode poisoning. In a clock this
happens to the first tube, which never shows more than 2. Lighting the digit burns the deposits off.

## The warning

The clock can't measure this. It estimates it from what the tubes showed, as **neglect**: how many hours a tube was lit without showing a
certain digit. Each minute in which the digit is lit takes away an hour.

When a digit reaches the **Neglect Warning Threshold** (100 hours by default), **Neglect Warning** switches on. **Most Neglected Digit** says
which one it is. Nothing starts by itself.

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

## Clean the digits

Choose **Cleaning Tube**, **Cleaning Digit** and **Cleaning Duration**, and switch **Clean Digits Now** on. The clock then lights
these digits with full brightness instead of showing the time, also when "Tubes" is off, and goes back by itself. "All" digits take
turns, one second each.

Automations can do it in one step. `tube` is 1 to 6 or `all`, `digit` is 0 to 9 or `all`, and `minutes` goes up to 720 (12 hours):

```yaml
action: esphome.nixiepixel_start_digit_cleaning
data:
  tube: "1"
  digit: "7"
  minutes: 10
```

Switching **Clean Digits Now** off stops it early.

The flipping [effects and animations](animations.md) light each digit only for a fraction of a second. That is too short to clean it.

!!! warning "A single tube"
    It is lit without a pause, which is harder on it than normal operation. Use this only for a digit that needs it.

## The numbers behind it

There is little data about these tubes, and the factor of an hour per minute is a guess. Lower the threshold if a digit has dark spots
without a warning. Sources and the model: [Tube wear](../development/tube-wear.md). What this means for the lifetime:
[How long the tubes last](tube-lifetime.md).
