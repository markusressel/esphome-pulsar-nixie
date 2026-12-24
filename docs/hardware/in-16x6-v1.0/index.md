# IN-16x6 v1.0

![Board IN-16x6 v1.0, front](../../images/board-in-16x6-v1.0.jpg)

| | |
|---|---|
| Status | **Supported**, runs on the author's clock |
| How to recognize it | "IN-16x6 v1.0" is printed above the connectors at the bottom right |
| Tubes | 6 x IN-16 |
| Controller | ESP32-C3 SuperMini, 4 MB flash |
| Original firmware | `6c3sq-1.4.0`. `1.2.0` uses the same pins. |
| Configuration | [`packages/clock.yaml`](https://github.com/markusressel/esphome-pulsar-nixie/blob/main/packages/clock.yaml) |

## Parts

| Part | What it is | Certainty |
|---|---|---|
| Top center | ESP32-C3 SuperMini | seen |
| U3, BT1 | DS3231SN real-time clock with a CR1220 | seen |
| Bottom center | BME280/BMP280 on I2C (the original firmware reports a BME280) | seen |
| Buzzer, Q15 | Hour beep | seen |
| Top right | Converter with trimmer, probably the high voltage. **Don't turn the trimmer.** | likely |
| Q1-Q6, Q9-Q14 | Six identical pairs, one high-side switch per tube | likely |
| Q7, Q8 | Separator dots | likely |
| U5-U8 | Two 8 bit shift registers and the drivers for the digits | likely |

"Likely" means that it follows from the photo and the original firmware, but nobody has traced it on the board.

## Pins

| GPIO | Use |
|---|---|
| 0, 1, 2 | Shift registers: data, clock, latch |
| 3 | 12 LEDs (WS2812) |
| 4, 8 | I2C: SCL, SDA. The blue LED of the controller is on GPIO8 too: it blinks when the sensor or the real-time clock is used, and can't be switched off. |
| 5, 6 | Kept low like in the original firmware, purpose unknown |
| 7, 10 | The two dots, one after the second and one after the fourth tube (PWM) |
| 20 | Buzzer (PWM, 3 kHz), must be low when silent |

They come from the disassembly of the original firmware, see [The original firmware](original-firmware.md).

## Multiplexing

One tube is lit at a time, for up to 1 ms, so each tube gets a turn every 6 ms. A dimmed tube is lit for a shorter part of its turn.
A hardware timer switches the tubes, so a busy network never leaves a tube lit.
