# Supported hardware

The maker sells the clock with different boards. Their pins differ, so the firmware has to be made for each one.

| Board | Controller | Tubes | Status |
|---|---|---|---|
| [IN-16x6 v1.0](in-16x6-v1.0/index.md) | ESP32-C3 SuperMini | 6 x IN-16 | **Supported** |
| The one in the [product photos][product]: no name known, a large ESP32 module at the top left, a К155ИД1 driver chip, probably "240715" printed at the bottom | ESP32, type unknown | 6 x IN-16 | Not supported yet, **[findings wanted](add-a-board.md)** |

## Which board do I have?

Unplug the clock, let the capacitors discharge, and look for the print on the board. A photo of each supported board is on its page. Compare
the parts as well, not only the name.

!!! danger "Your board isn't in the list?"
    Don't flash this firmware. Wrong pins can damage the tubes or the driver.

    You can help to get it supported, even without knowing much about electronics: a coding agent like Claude can read the pins
    from the original firmware. See [Add your board](add-a-board.md).

[product]: https://www.etsy.com/de-en/listing/1688699031/nixie-tube-clock-pulsar-in-16-6-tubes
