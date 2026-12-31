<h1 align="center">
  <img src="docs/images/icon-animated.svg" width="144" height="144" alt="The icon of esphome-pulsar-nixie: a nixie tube that counts">
  <br>
  esphome-pulsar-nixie
  <br>
</h1>

<h4 align="center">An ESPHome firmware for the PulsarNixieClock with six IN-16 tubes.</h4>

<div align="center">

[![ESPHome](https://img.shields.io/badge/ESPHome-2026.12-000000?logo=esphome&logoColor=white)](https://esphome.io)
[![Release](https://img.shields.io/github/v/release/markusressel/esphome-pulsar-nixie?label=release)](https://github.com/markusressel/esphome-pulsar-nixie/releases)
[![Board](https://img.shields.io/badge/board-IN--16x6_v1.0-ff6a1a)](docs/getting-started/before-you-start.md)
[![CI](https://github.com/markusressel/esphome-pulsar-nixie/actions/workflows/ci.yml/badge.svg)](https://github.com/markusressel/esphome-pulsar-nixie/actions/workflows/ci.yml)
[![Documentation](https://img.shields.io/badge/docs-online-1793d1)](https://markusressel.github.io/esphome-pulsar-nixie/)
[![License](https://img.shields.io/badge/license-AGPLv3-blue.svg)](/LICENSE)

</div>

<p align="center">
  <a href="https://markusressel.github.io/esphome-pulsar-nixie/"><b>Documentation</b></a> ·
  <a href="docs/getting-started/before-you-start.md"><b>Does my clock fit?</b></a> ·
  <a href="docs/getting-started/install.md"><b>Install</b></a> ·
  <a href="docs/reference/entities.md"><b>Entities</b></a>
</p>

<p align="center"><img src="docs/images/animation-one-by-one-flipping.svg" width="80%" alt="Six nixie tubes wake up one after the other, show the time and fall asleep again"></p>

<p align="center"><img src="https://github.com/user-attachments/assets/dc26b52f-6da8-4b92-8503-02cc8602415c" width="380" alt="The PulsarNixieClock: six nixie tubes in a wooden case"><br>
<sub>The PulsarNixieClock. The board in this product photo is not the IN-16x6 v1.0: compare yours with <a href="docs/images/board-in-16x6-v1.0.jpg">our photo</a>.</sub></p>

It replaces the original firmware of the [PulsarNixieClock][product] and brings the clock into Home Assistant.
Like the original it works locally, but it reports changes by itself (push), while the original has to be polled.

## Why?

- **Open source**: the original firmware is closed. Here you can read, change and share everything.
- **Easy to modify**: it is an [ESPHome](https://esphome.io) configuration. Entities, automations and pins are YAML, and what the tubes
  show is a small, tested C++ component.
- **More features** than the original: animations for switching on and off, brightness in 1 % steps and for each tube, any number from
  Home Assistant on the tubes, and an estimate of the tube wear.
- **No custom integration needed**: the clock uses the ESPHome integration that is part of Home Assistant. Every setting is an entity
  for your dashboards and automations, and changes arrive at once.

## Supported hardware

| Board | Controller | Status |
|---|---|---|
| **[IN-16x6 v1.0](docs/hardware/in-16x6-v1.0/index.md)**, printed above the connectors at the bottom right, with modules like in [our photo](docs/images/board-in-16x6-v1.0.jpg) | ESP32-C3 SuperMini | Supported |
| [Others](docs/hardware/index.md), also those in the photos of the shop | | [Findings wanted](docs/hardware/add-a-board.md) |

> [!CAUTION]
> Only flash a supported board: others may use other pins, and wrong pins can damage the tubes or the driver.
> The tubes run on about 170 V: read [Before you start](docs/getting-started/before-you-start.md) before you open the clock.

**You have another board?** Let Claude or another coding agent analyse its original firmware, and open an issue with the findings, so that
support for it can be added here. [Add your board](docs/hardware/add-a-board.md) has the steps and a prompt to copy.

## Features

- **Brightness** from 1 to 100 %, also for [each tube and the dots](docs/guides/brightness.md), to even out differences.
- **[Animations](docs/guides/animations.md)** when the tubes switch on and off, with or without a fade, and effects when the digits
  change: those of the original firmware, and new ones like a slot machine, an odometer, or digits that move through the depth of the tube.
- **[Ambient effects](docs/guides/ambient-effects.md)**: now and then a wave of light, a sparkle or a flicker, or candlelight all the time, each with its own switch.
- **A display for Home Assistant**: the action [`show_text`](docs/guides/show-text.md) shows any number, and
  [`show_value`](docs/guides/show-values.md) the date, a value of the sensor or a clock face on cue.
- **[Clock faces](docs/guides/clock-faces.md)**: a countdown to New Year with hundredths of a second at the end, the days since a date, the percent of the day, Unix time, binary, random digits, a number of your own and more.
- **[Timer](docs/guides/timer.md)** with an alarm, the **date**, and 12 or 24 hours.
- **[Tube care](docs/guides/digit-cleaning.md)**: estimates the wear of each tube, warns about neglected digits, and cleans them, also by
  itself.
- **Climate**: temperature, humidity and pressure, in Home Assistant and on the tubes.
- **Backlight** with colors and a rainbow effect, and an hour beep.
- **Keeps time without a network**, from the battery-backed clock chip.
- **[Shows its state](docs/guides/status.md)** on the tubes: the start, a missing Wi-Fi, and the end of its IP address until Home Assistant connects.

The web interface and [a few other features](docs/getting-started/before-you-start.md#what-you-lose) of the original firmware
are missing.

## Related project

[ha-pulsar-nixie][ha-pulsar-nixie] is a Home Assistant integration for the clock with its **original firmware**: nothing is flashed, and the
clock stays closed. The two don't work together.

## Installation

```shell
git clone --branch 1.2.0 https://github.com/markusressel/esphome-pulsar-nixie
cd esphome-pulsar-nixie
just secrets      # creates secrets.yaml: enter your Wi-Fi there
just backup       # saves the original firmware over USB, only reads
just flash        # builds, tests and writes the new one
```

The tubes have to come out for the USB port. Follow [Install](docs/getting-started/install.md) step by step. `just restore`
[brings the original back](docs/getting-started/restore.md). What is new in each version: [Releases](https://github.com/markusressel/esphome-pulsar-nixie/releases).

## Documentation

- [Before you start](docs/getting-started/before-you-start.md), [Install](docs/getting-started/install.md),
  [Back to the original](docs/getting-started/restore.md)
- [Animations and effects](docs/guides/animations.md), [Ambient effects](docs/guides/ambient-effects.md)
- [Clock faces](docs/guides/clock-faces.md)
- [Show values on cue](docs/guides/show-values.md)
- [Show a text](docs/guides/show-text.md)
- [Timer](docs/guides/timer.md)
- [Brightness](docs/guides/brightness.md)
- [Digit cleaning](docs/guides/digit-cleaning.md)
- [How long the tubes last](docs/guides/tube-lifetime.md)
- [States: start, Wi-Fi, Home Assistant](docs/guides/status.md)
- [Troubleshooting](docs/guides/troubleshooting.md)
- [Entities](docs/reference/entities.md)
- [Supported hardware](docs/hardware/index.md), [Add your board](docs/hardware/add-a-board.md)
- [Development](docs/development/index.md), [Contributing](CONTRIBUTING.md)

This is a hobby project, not made or supported by the maker of the clock.

## License

[AGPL-3.0](LICENSE)

[product]: https://www.etsy.com/de-en/listing/1688699031/nixie-tube-clock-pulsar-in-16-6-tubes
[ha-pulsar-nixie]: https://github.com/markusressel/ha-pulsar-nixie
