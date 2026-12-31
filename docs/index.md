# esphome-pulsar-nixie

A custom firmware for the [PulsarNixieClock][product] with six IN-16 tubes, based on [ESPHome](https://esphome.io). It brings the
clock into Home Assistant: brightness, animations, tube care, and any number you want to show. Like the original it works
locally, but it reports changes by itself (push), while the original has to be polled.

![Six nixie tubes wake up one after the other, show the time and fall asleep again](images/animation-one-by-one-flipping.svg)

!!! warning "Check your board first"
    The clock exists with different boards, and wrong pins can damage the tubes or the driver. See
    [Supported hardware](hardware/index.md). Yours isn't there? [Help to add it](hardware/add-a-board.md).

## Why?

- **Open source**: the original firmware is closed. Here you can read, change and share everything.
- **Easy to modify**: it is an [ESPHome](https://esphome.io) configuration. Entities, automations and pins are YAML, and what the tubes
  show is a small, tested C++ component.
- **More features** than the original: animations for switching on and off, brightness in 1 % steps and for each tube, any number from
  Home Assistant on the tubes, and an estimate of the tube wear.
- **No custom integration needed**: the clock uses the ESPHome integration that is part of Home Assistant. Every setting is an entity
  for your dashboards and automations, and changes arrive at once.

## What it does

- **Brightness**: from 1 to 100 %, also for each tube and the dots, to even out differences.
- **Animations** when the tubes switch on and off, and effects when the digits change: those of the original firmware, and new ones
  like a slot machine, an odometer, or digits that move through the depth of the tube. See [Animations and
  effects](guides/animations.md).
- **Ambient effects**: now and then a wave of light, a sparkle or a flicker, or candlelight all the time, each with its own switch. See [Ambient
  effects](guides/ambient-effects.md).
- **A display for Home Assistant**: an action shows any number, e.g. a temperature. See [Show a text](guides/show-text.md) and [Show
  values on cue](guides/show-values.md).
- **Clock faces**: a countdown to New Year with hundredths of a second at the end, the days since a date, the percent of the day, Unix time, binary, random digits, a number of your own and more. See [Clock
  faces](guides/clock-faces.md).
- **Timer** with an alarm, the **date**, and 12 or 24 hours. See [Timer](guides/timer.md).
- **Tube care**: estimates the wear of each tube, warns about neglected digits, and cleans them, also by itself. See
  [Digit cleaning](guides/digit-cleaning.md).
- **Climate**: temperature, humidity and pressure of the sensor in the clock.
- **Backlight**: the 12 LEDs as a light with colors and a rainbow effect.
- **Keeps time without a network**: from its battery-backed clock chip.
- **Shows its state** on the tubes: the start, a missing Wi-Fi, and the end of its IP address until Home Assistant connects. See
  [States](guides/status.md).

## Which project do I need?

| | [ha-pulsar-nixie][ha-pulsar-nixie] | esphome-pulsar-nixie (this one) |
|---|---|---|
| Firmware of the clock | The original one stays | **Replaced** |
| Integration | A custom one, from the Home Assistant Marketplace. It asks the clock every 30 s. | **None to install**: ESPHome is part of Home Assistant. Changes arrive at once. |
| Installation | The clock stays closed | USB cable, tubes have to come out once |

They don't work together: ha-pulsar-nixie needs the original firmware.

## Where to go

| I want to | Go to |
|---|---|
| See whether my clock fits, and what I lose | [Before you start](getting-started/before-you-start.md) |
| Get my board supported | [Add your board](hardware/add-a-board.md) |
| Install the firmware | [Install](getting-started/install.md) |
| Get the original firmware back | [Back to the original](getting-started/restore.md) |
| Know what an entity does | [Entities](reference/entities.md) |
| Know what the tubes show at the start | [States](guides/status.md) |
| Fix a problem | [Troubleshooting](guides/troubleshooting.md) |
| Know how it works | [Development](development/index.md) |

This is a hobby project, not made or supported by the maker of the clock.

[product]: https://www.etsy.com/de-en/listing/1688699031/nixie-tube-clock-pulsar-in-16-6-tubes
[ha-pulsar-nixie]: https://github.com/markusressel/ha-pulsar-nixie
