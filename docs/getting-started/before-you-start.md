# Before you start

## Does your clock fit?

Look at the print on the board and compare it with [Supported hardware](../hardware/index.md). So far that is one board:

- **[IN-16x6 v1.0](../hardware/in-16x6-v1.0/index.md)**, printed above the connectors at the bottom right. The controller and the other
  modules have to look like in this photo too:

![The board, with "IN-16x6 v1.0" at the bottom right](../images/board-in-16x6-v1.0.jpg)

!!! danger "Another board?"
    Don't flash it. The clock exists with other boards: the photos of the shop show an older one with a large ESP32 module,
    and one that is also called IN-16x6 v1.0 but has a red controller board. The pins may differ, and wrong pins can damage the tubes or the
    driver.

    You can help to get yours supported, with a coding agent: [Add your board](../hardware/add-a-board.md).

## High voltage

!!! danger "The tubes run on about 170 V"
    - Unplug the clock and let the capacitors discharge before you touch the board, or remove or insert tubes.
    - Without the tubes the high voltage is exposed: don't touch the board or the sockets while it has power.
    - USB also powers the high voltage. Unplug the normal supply first, and don't touch the board while USB is connected.

You do this at your own risk.

## What you lose

These features of the original firmware are missing:

- its web interface and its Wi-Fi access point
- the correction of the temperature
- the night times. An automation can dim or switch off the tubes instead.
- the LED effects "color change" and "fade"

[Back to the original](restore.md) works with the backup you make during the installation.

## What you need

- A USB-C cable and a PC with Linux. macOS may work, nobody has tried it.
- Home Assistant 2026.9 or newer, which also sets the clock. An older one creates all entities anew when the firmware
  is updated, because ESPHome 2026.12 identifies them differently.
- [ESPHome](https://esphome.io) 2026.12 or newer and [esptool](https://github.com/espressif/esptool)
- [just](https://github.com/casey/just), and for the tests, which run before flashing: `cmake`, `ninja`, `gtest` and
  [uv](https://docs.astral.sh/uv/)
