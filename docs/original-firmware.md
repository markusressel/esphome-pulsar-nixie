# The original firmware

Read from the disassembly (`tools/disassemble.py`) of `6c3sq-1.4.0`; the pin setup of `1.2.0` is the same. Arduino core 2.0.x,
ESP-IDF 4.4.6. A second, independent disassembly came to the same pins and tube data. Addresses are those of `firmware.bin` (1.4.0).

## Files (`backups/2026-10-21_original/`, not in git)

| File | What it is |
|---|---|
| `backup.bin` | Whole flash (4 MB) with firmware 1.2.0, unencrypted. Contains the Wi-Fi password. |
| `old_app0.bin` | The app partition of `backup.bin` |
| `firmware.bin`, `spiffs.bin` | Update files of 1.4.0: app and web interface |

## Pins

| GPIO | Use | Where |
|---|---|---|
| 0 | Shift registers: data | `0x42009f26` |
| 1 | Shift registers: clock | `0x42009f26` |
| 2 | Shift registers: latch | `0x42009f26` |
| 3 | 12 LEDs, WS2812 timing (FastLED). The color order is probably GRB. | `0x420064b2` |
| 4 | I2C clock (SCL) | `0x42006f1a` |
| 5, 6 | Set as outputs, never written: they stay low. Purpose unknown, maybe an enable line. **Keep them low.** | `0x4200a082` |
| 7, 10 | Dots, active high, PWM with 1 kHz and 8 bits: always on during the day (1023), 25 % at night (64) | `0x4200589a` |
| 8 | I2C data (SDA) | `0x42006f1a` |
| 20 | Buzzer, active high, PWM at 3 kHz. Low when silent: **don't leave it floating.** | `0x4200457a` |

1.4.0 swaps SDA and SCL when it finds no I2C device. On this clock it doesn't: `/api/i2c` of the running firmware reports SDA 8,
SCL 4, a BME280 at `0x76` and the DS3231 at `0x68` (2026-12-23). The DS3231 holds local time, ESPHome expects UTC.
There is no separate pin for the high voltage, unless it is 5 or 6.

## Tubes

One 16 bit word, high byte first, highest bit first, shown with the rising edge of the latch:

- bits 0-9: the digit
- bits 10-15: the tube. 0 is the left one (the firmware shows the end of its IP address on tubes 3 to 5).
- 0 is dark

A task with priority 24 (`0x42009fb4`) shows one tube per 1 ms, so 6 ms for all. At night it adds 2 ms of darkness after each
tube. There is no pause between two tubes.

The "repair" mode lights one digit of one tube continuously for up to 12 hours (`0x4200a034`), so a single digit that stays lit
for a while is within what the maker allows.

## Wi-Fi

- At the start it waits up to 60 s for the connection. If the result is `WL_CONNECT_FAILED`, it assumes a wrong password and
  saves access point mode **permanently** (`0x42006c0a`).
- The task "reconnect wifi task" (`0x420069b6`) calls `WiFi.disconnect()` and `WiFi.reconnect()` every 60 s while the status
  is not "connected". It never restarts the chip. Both versions have it. Why the clock stays offline is not known.
