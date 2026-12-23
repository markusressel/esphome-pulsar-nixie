# Before you start

## Does your clock fit?

| | |
|---|---|
| Device | [PulsarNixieClock][product] with 6 x IN-16 |
| Board revision | **IN-16x6 v1.0** |
| Controller | ESP32-C3 SuperMini, 4 MB flash |
| Original firmware | `6c3sq-1.4.0`. `1.2.0` uses the same pins. |

The revision is printed on the board, above the connectors at the bottom right:

![The board, with "IN-16x6 v1.0" at the bottom right](../images/board-front.jpg)

!!! danger "Another revision or model?"
    Don't flash it. The clock exists with other boards: the one in the product photos has another ESP32 module. The pins may differ, and wrong pins can damage the tubes or the driver.

## High voltage

!!! danger "The tubes run on about 170 V"
    - Unplug the clock and let the capacitors discharge before you touch the board, or remove or insert tubes.
    - Without the tubes the high voltage is exposed: don't touch the board or the sockets while it has power.
    - USB probably also powers the high voltage. Unplug the normal supply first, and don't touch the board while USB is connected.

You do this at your own risk.

## What you lose

These features of the original firmware are missing:

- its web interface and its Wi-Fi access point
- the timer
- showing the date and the temperature by itself. [Show a text](../guides/show-text.md) can do both from Home Assistant.
- the night times. An automation can dim or switch off the tubes instead.
- the LED effects "color change" and "fade"
- a 12 hour display

[Back to the original](restore.md) works with the backup you make during the installation.

## What you need

- A USB-C cable and a PC with Linux. macOS may work, nobody has tried it.
- Home Assistant, which also sets the clock
- [ESPHome](https://esphome.io) 2026.9 or newer and [esptool](https://github.com/espressif/esptool)
- [just](https://github.com/casey/just), and for the tests, which run before flashing: `cmake`, `ninja`, `gtest` and
  [uv](https://docs.astral.sh/uv/)

[product]: https://www.etsy.com/de-en/listing/1688699031/nixie-tube-clock-pulsar-in-16-6-tubes
