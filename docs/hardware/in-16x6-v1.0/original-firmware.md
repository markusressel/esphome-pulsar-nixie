# The original firmware of IN-16x6 v1.0

Of the PulsarNixieClock with six IN-16 tubes, board "IN-16x6 v1.0".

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

## Effects

Both effects block the clock loop (`0x42004e4a`) while they run. `components/nixie_tubes/effects.h` has the same timings.

| Effect | What it does | Where |
|---|---|---|
| Shift left, right | Old digits, one dark tube and the new digits pass by in 7 steps of 100 ms | `0x4200a25c`, `0x4200a2fa` |
| Flip all | 0 to 9 on all tubes at once, 50 ms each | `0x4200a1d4` |
| Flip in sequence | 0 to 9 on one tube after the other, 10 ms each | `0x4200a0c2` |

- "Digit effect" (`0x42004a68`): every second, only on the digits that change. Flip all or in sequence.
- "Nixie effect" (`0x42004b2e`): on all tubes, when "Show every" is due (`0x42004ac0`): at second 0 and 30, or at second 30 of
  every 1st, 2nd, 5th, 10th, 20th or 30th minute. It also leads to the date, temperature, pressure and humidity, if they are
  switched on, for 2 s each. Ours has them too, rounded instead of cut off.
- The date (`0x42004c52`) is DD MM YY or MM DD YY, with both dots lit.
- The temperature (`0x42004d50`) is on tubes 2 and 3, counted from 0. Below 0 it shows 0, ours leaves it out.
- With 12 hours, 0 is shown as 12, and the leading zero stays (`0x42004870`). Ours leaves it out then, unless **Leading Zero** is "Show".

## Cathode protection ("repair mode")

Runs for 1 minute to 12 hours with full brightness, also at night, with the dots off (`0x420056e4` to `0x42005898`). The digit is
fixed or changes every second from 0 to 9 (`0x4200505a`). With a single tube, this tube is lit all the time without multiplexing
(`0x4200a034`). It only runs when somebody starts it. So a single digit that stays lit is within what the maker allows.

## Hour beep

500 ms at 3 kHz with 25 % duty (`0x420044c4`), once in the first minute of an hour, not at night (`0x42004e6a`).

## Timer

Counts down in hours, minutes and seconds, rounded down, with the digit effect (`0x420050c4`). At the end it beeps for 5 s if the alarm is
on, 200 ms with 100 ms of silence between (`0x42004516`), and shows zeros until somebody switches it off. Ours rounds up, and gives the
time back after a while.

## Wi-Fi

- At the start it waits up to 60 s for the connection. If the result is `WL_CONNECT_FAILED`, it assumes a wrong password and
  saves access point mode **permanently** (`0x42006c0a`).
- The task "reconnect wifi task" (`0x420069b6`) calls `WiFi.disconnect()` and `WiFi.reconnect()` every 60 s while the status
  is not "connected". It never restarts the chip. Both versions have it. Why the clock stays offline is not known.
