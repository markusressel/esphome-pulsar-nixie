# Supported hardware

The maker sells the clock with different boards. Their pins differ, so the firmware has to be made for each one.

| Board | Controller | Tubes | Status |
|---|---|---|---|
| [IN-16x6 v1.0](in-16x6-v1.0/index.md), with a black controller board like in our photo | ESP32-C3 SuperMini | 6 x IN-16 | **Supported** |
| IN-16x6 v1.0 with a red controller board, see [Variants](in-16x6-v1.0/index.md#variants) | Not identified | 6 x IN-16 | Untested, **[findings wanted](add-a-board.md)** |
| Older IN-16 board: a large ESP-WROOM-32 at the top left and a К155ИД1 driver chip. In the photos, "…2324237A_Y41_240715" is printed at the bottom, probably an order number that can be different on yours. | ESP-WROOM-32 | 6 x IN-16 | Not supported yet, **[findings wanted](add-a-board.md)** |
| [IN-2 clock][in-2]: К155ИД1 driver chip, laid out like the older IN-16 board | ESP32-WROOM module, the end of its name is hidden | 4 x IN-2 | Not supported yet, **[findings wanted](add-a-board.md)** |
| [IV-3 clock][iv-3]: round board, PT6311B display driver | ESP-12E (ESP8266) | 4 x IV-3 (VFD) | Not supported, needs another driver |
| [IV-9 clock][iv-9]: 12 chips in two rows below the tubes | ESP8266MOD | 6 x IV-9 (Numitron) | Not supported, needs another driver |

Everything except the first row was only seen in the [photos of the shop][product] (2026-12-27). They show parts, but no pins. The listing of the
IN-16 clock shows both the older board and IN-16x6 v1.0, so its photos don't tell which one you get. The boards of the maker's other clocks aren't
visible in their photos.

## Which board do I have?

Unplug the clock, let the capacitors discharge, and look for the print on the board. A photo of each supported board is on its page. Compare
the parts as well, not only the name: boards with the same name come with different modules.

!!! danger "Your board isn't in the list?"
    Don't flash this firmware. Wrong pins can damage the tubes or the driver.

    You can help to get it supported, even without knowing much about electronics: a coding agent like Claude can read the pins
    from the original firmware. See [Add your board](add-a-board.md).

[in-2]: https://www.etsy.com/de-en/listing/1118658857
[iv-3]: https://www.etsy.com/de-en/listing/4369481389
[iv-9]: https://www.etsy.com/de-en/listing/1118673155
[product]: https://www.etsy.com/de-en/listing/1688699031/nixie-tube-clock-pulsar-in-16-6-tubes
